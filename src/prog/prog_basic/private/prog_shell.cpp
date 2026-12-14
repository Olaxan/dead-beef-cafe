#include "prog_basic.h"

#include "os.h"
#include "net_types.h"
#include "filesystem.h"
#include "race_awaiter.h"
#include "sync_awaiter.h"
#include "sync_awaiter_dynamic.h"
#include "input_field.h"
#include "scoped_fd.h"

#include "CLI/CLI.hpp"

#include <unicode/utypes.h>
#include <unicode/ucol.h>
#include <unicode/usearch.h>
#include <unicode/ustring.h>
#include <unicode/ustream.h>
#include <unicode/brkiter.h>

#include <csignal>
#include <string>
#include <vector>
#include <print>
#include <chrono>
#include <format>
#include <ranges>
#include <array>
#include <functional>
#include <algorithm>
#include <atomic>
#include <memory>

using SubCmdRange = std::ranges::split_view<std::string_view, std::ranges::single_view<char>>;
using ArgList = std::vector<std::string>;

class ShellInputBroker
{
	enum class PumpEvent
	{
		ReadRequested,
		PipelineStarted,
		Stop
	};

public:

	explicit ShellInputBroker(Proc& proc) : proc_(proc)
	{
		ReaderFn upstream_reader = proc_.exchange_reader(ReaderFn{});

		if (upstream_reader)
		{
			upstream_reader_ = std::make_shared<ReaderFn>(std::move(upstream_reader));
		}

		if (upstream_reader_ || proc_.host)
		{
			proc_.set_reader([this](Proc& rproc) -> Task<ReadResult>
			{
				return read_command_input(rproc);
			});
			pump_.emplace(pump_input());
		}
	}

	~ShellInputBroker()
	{
		stopping_.store(true);

		if (pump_)
		{
			events_.push(PumpEvent::Stop);
			stop_.push(true);
		}

		ReaderFn restored_reader;
		if (upstream_reader_)
		{
			restored_reader = [reader = upstream_reader_](Proc& rproc) -> Task<ReadResult>
			{
				return invoke_reader(reader, rproc);
			};
		}

		proc_.exchange_reader(std::move(restored_reader));

		if (pump_ && pump_->handle && pump_->is_done())
		{
			pump_->handle.destroy();
			pump_->handle = nullptr;
		}
	}

	bool available() const
	{
		return pump_.has_value();
	}

	void set_pipeline_active(bool active)
	{
		if (active)
		{
			pipeline_input_.copy_clear();
		}

		pipeline_active_.store(active);

		if (active && pump_)
		{
			events_.push(PumpEvent::PipelineStarted);
		}
		else if (not active)
		{
			pipeline_input_.copy_clear();
		}
	}

	Task<ReadResult> read_pipeline(Proc& reader_proc)
	{
		auto res = co_await when_any(pipeline_input_.async_pop(), reader_proc.await_signal());
		if (res.index == 0)
		{
			co_return std::get<1>(res.value);
		}
		co_return std::unexpected{std::error_condition{EINTR, std::generic_category()}};
	}

private:

	Task<ReadResult> read_command_input(Proc& reader_proc)
	{
		if (not pipeline_active_.load() && not source_read_pending_.load())
		{
			events_.push(PumpEvent::ReadRequested);
		}

		auto res = co_await when_any(command_input_.async_pop(), reader_proc.await_signal());
		if (res.index == 0)
		{
			co_return std::get<1>(res.value);
		}

		co_return std::unexpected{std::error_condition{EINTR, std::generic_category()}};
	}

	static Task<ReadResult> invoke_reader(std::shared_ptr<ReaderFn> reader, Proc& reader_proc)
	{
		co_return (co_await (*reader)(reader_proc));
	}

	static Task<ReadResult> read_upstream(std::shared_ptr<ReaderFn> reader, Proc* reader_proc, Proc* host)
	{
		if (reader)
			co_return (co_await invoke_reader(std::move(reader), *reader_proc));

		if (host)
			co_return (co_await host->read());

		co_return std::unexpected{std::error_condition{ENOSYS, std::generic_category()}};
	}

	Task<int32_t> pump_input()
	{
		while (not stopping_.load())
		{
			if (not pipeline_active_.load())
			{
				PumpEvent event = co_await events_.async_pop();
				if (event == PumpEvent::Stop || stopping_.load())
				{
					co_return 0;
				}

				if (event == PumpEvent::PipelineStarted && not pipeline_active_.load())
				{
					continue;
				}
			}

			if (stopping_.load())
				co_return 0;

			source_read_pending_.store(true);
			auto input = co_await when_any(read_upstream(upstream_reader_, &proc_, proc_.host), stop_.async_pop());
			if (input.index != 0)
			{
				source_read_pending_.store(false);
				co_return 0;
			}

			ReadResult result = std::get<1>(input.value);
			if (result && pipeline_active_.load() && result->find(EOT) != std::string::npos)
			{
				// Child signal callbacks may resume the shell before signal_children returns.
				source_read_pending_.store(false);
				set_pipeline_active(false);
				proc_.signal_children(SIGTERM);
				continue;
			}

			source_read_pending_.store(false);
			bool failed = not result;

			if (pipeline_active_.load())
			{
				pipeline_input_.push(std::move(result));

				if (not pipeline_active_.load())
				{
					pipeline_input_.copy_clear();
				}
			}
			else
			{
				command_input_.push(std::move(result));
			}

			if (failed) co_return 0;
		}

		co_return 0;
	}

	Proc& proc_;
	std::shared_ptr<ReaderFn> upstream_reader_;
	MessageQueue<ReadResult> command_input_;
	MessageQueue<ReadResult> pipeline_input_;
	MessageQueue<PumpEvent> events_;
	MessageQueue<bool> stop_;
	std::atomic_bool pipeline_active_{false};
	std::atomic_bool source_read_pending_{false};
	std::atomic_bool stopping_{false};
	std::optional<Task<int32_t>> pump_;
};


// trim from left
inline std::string_view ltrim(std::string_view s)
{
	while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front())))
		s.remove_prefix(1);
    
	return s;
}

// trim from right
inline std::string_view rtrim(std::string_view s)
{
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back())))
		s.remove_suffix(1);
    
	return s;
}

// trim from left & right
inline std::string_view trim(std::string_view s)
{
    return ltrim(rtrim(s));
}

/* For handling shell navigation via 'cd'. */
auto CmdCd(Proc& proc, std::vector<std::string> args) -> Task<int32_t>
{
	FileSystem* fs = proc.owning_os->get_filesystem();

	if (fs == nullptr)
	{
		proc.errln("No file system.");
		co_return 1;
	}

	CLI::App app{"Change present working directory (PWD)"};
	app.allow_windows_style_options(false);

	struct CdArgs
	{
		bool logical_dot_dot{false};
		bool physical_dot_dot{false};
		std::string path{};
	} params{};

	app.add_option("path", params.path, "Directory to move to (full or relative paths)")->required();
	app.add_flag("-L", params.logical_dot_dot, "Handle the operand dot-dot logically");
	app.add_flag("-P", params.physical_dot_dot, "Handle the operand dot-dot physically");
	
	try
	{
		std::ranges::reverse(args);
		args.pop_back();
		app.parse(std::move(args));
	}
	catch(const CLI::ParseError& e)
	{
		int32_t res = app.exit(e, proc.s_out, proc.s_err);
		co_return res;
	}

	/* Filepath resolution */
	FilePath new_path = proc.fs.resolve(params.path);
	
	if (auto exp_fid = proc.fs.query(new_path, FileAccessFlags::Execute))
	{
		proc.set_var("PWD", fs->get_path(*exp_fid));
		co_return 0;
	}
	else
	{
		proc.warnln("cd '{}': {}.", new_path, exp_fid.error().message());
		co_return 1;
	}
};

Task<int32_t> ProcessSubCmdPipeline(Proc& proc, SubCmdRange& cmds, ShellInputBroker* input_broker, bool background = false)
{
	using Pipe = MessageQueue<WriteInput>;
	using namespace std::string_view_literals;

	struct Redirection
	{
		FilePath to;
		FileAccessFlags flags;
	};

	FileSystem* fs = proc.owning_os->get_filesystem();

	std::size_t num_tasks = std::ranges::distance(cmds);
	std::size_t num_pipes = num_tasks - 1;

	std::vector<Pipe> pipes(num_pipes);
	std::vector<Task<int32_t>> jobs;
	jobs.reserve(num_tasks);

	std::size_t idx = 0;
	for (auto&& subcmd : cmds)
	{
		std::string_view cmd_sv{subcmd};
		trim(cmd_sv);

		ArgList args = proc.sys.make_args(cmd_sv);

		if (args.empty())
			co_return 1;

		std::string_view name = *args.begin();

		auto redirect_to = std::invoke([&]() -> std::optional<Redirection>
		{
			auto begin_find = std::ranges::find_if(args, [](auto&& arg){ return std::string_view(arg).starts_with(">"sv); });

			if (begin_find == args.end())
				return std::nullopt;

			auto end_find = std::ranges::next(begin_find);

			if (end_find == args.end())
				return std::nullopt;

			FilePath where{*end_find};
			FileAccessFlags flags = FileAccessFlags::Create | FileAccessFlags::Write;

			if (where.is_relative())
				where.make_absolute(proc.get_var("PWD"));

			if (*begin_find == ">>"sv)
				flags |= FileAccessFlags::Append;

			args.erase(begin_find, std::ranges::next(end_find));

			return Redirection
			{
				.to = std::move(where),
				.flags = flags
			};
		});

		if (name.compare("cd") == 0)
		{
			co_return (co_await CmdCd(proc, args));
		}

		auto exp_path = proc.sys.find_in_path(name);

		if (not exp_path)
		{
			proc.warnln("'{}': {}.", name, exp_path.error().message());
			co_return 1;
		}

		ExecParams params;
		params.run_in_background = background;
		params.is_tty = (idx == 0);

		if (idx == 0 && input_broker && input_broker->available())
		{
			params.reader = [input_broker](Proc& rproc) -> Task<ReadResult>
			{
				return input_broker->read_pipeline(rproc);
			};
		}

		/* Unless this is the first program in the pipeline, read from the pipe. */
		if (idx > 0)
		{
			params.reader = [pipe = &pipes[idx - 1]](Proc& rproc) -> Task<ReadResult>
			{
				auto res = co_await when_any(pipe->async_pop(), rproc.await_signal());
				if (res.index == 0)
				{
					if (auto msg = std::get<1>(res.value); msg.has_value())
					{
						co_return msg.value();
					}
					else
					{
						rproc.signal(SIGTERM);
						co_return std::unexpected{msg.error()};
					}
				}
				else
				{
					co_return std::unexpected{std::error_condition{EPIPE, std::generic_category()}};
				}
			};
		}

		std::optional<FileScope> file; 	// Output write file
		Pipe* pipe = nullptr;			// Output write pipe

		/* If the user requested redirection,
		we should write to the specified file. */
		if (redirect_to)
		{
			if (auto scope = proc.fs.open(redirect_to->to, redirect_to->flags))
			{
				file.emplace(std::move(*scope));
			}
			else
			{
				proc.errln("'{}': {}.", name, redirect_to->to, scope.error().message());
				co_return 1;
			}
		}

		/* Unless this is the last program in the pipeline,
		we should write to the pipeline. */
		if (idx < num_pipes)
		{
			pipe = &pipes[idx];
		}

		if (file || pipe)
		{
			params.writer =
				[pipe, file = std::move(file)](Proc&, WriteInput str) mutable
				{
					if (file && str)
					{
						std::ignore = file->write(*str);
					}

					if (pipe)
					{
						pipe->push(std::move(str));
					}
				};
		}

		Task<int32_t> job = proc.sys.exec(*exp_path, std::move(args), std::move(params));
		jobs.push_back(std::move(job));
		
		++idx;
	}

	if (not background && input_broker && input_broker->available())
		input_broker->set_pipeline_active(true);

	auto res = co_await when_all_dynamic(std::move(jobs));

	co_return std::ranges::max(res);
}

FilePath get_longest_matching(const std::vector<FilePath>& paths, const FilePath& pwd, std::string_view search)
{
	FilePath search_path = FilePath{search};
	FilePath abs_search_path = FilePath{pwd, search};

	if (paths.empty())
		return search_path;

	auto res = std::invoke([&]() -> std::string_view
	{
		if (paths.size() == 1)
			return paths[0].get_view();

		/* Filter paths that are identical to the search string,
		so that the user can tab-complete through directories containing only a single directory.*/
		auto filtered_paths = paths 
		| std::views::filter([&](const FilePath& path)
		{ 
			return (path.get_view() != search) && path != abs_search_path;
		});

		if (filtered_paths.empty())
			return paths[0].get_view();
		
		const std::string_view& base = filtered_paths.begin()->get_view();

		for (size_t idx = 0; idx < base.length(); ++idx)
		{
			char c = base[idx];

			for (auto&& path : filtered_paths)
			{
				const std::string_view& name = path.get_view();

				if (name.length() <= idx || name[idx] != base[idx])
				{
					return name.substr(0, idx);
				}
			}
		}

		return base;
	});

	return FilePath{res};
}

std::string get_autocomplete_string(Proc& proc, std::string_view tab_str)
{
	using namespace std::string_view_literals;

	std::string_view pwd = proc.get_var("PWD");

	bool is_absolute = tab_str.starts_with("/"sv);
	FilePath search_from = is_absolute ? FilePath{"/"} : FilePath{pwd};

	if (auto paths = proc.sys.scan_for(tab_str, search_from); paths.size() > 0)
	{
		FilePath path = get_longest_matching(paths, pwd, tab_str);

		if (not is_absolute)
		{
			path.make_relative(pwd);
		}

		return path.get_string();
	}

	if (auto paths = proc.sys.scan_in_path(tab_str); paths.size() > 0)
	{
		FilePath path = get_longest_matching(paths, pwd, tab_str);
		return std::string(path.get_name());
	}

	return std::string(tab_str);
}

ProcessTask Programs::CmdShell(Proc& proc, std::vector<std::string> args)
{
	using namespace std::string_view_literals;

	OS& os = *proc.owning_os;
	UsersManager* users = os.get_users_manager();

	CLI::App app{"Standard shell."};
	app.allow_windows_style_options(false);

	struct ShellArgs
	{
		std::string exec_str;
	} params{};

	app.add_option("-e", params.exec_str, "Execute statement (non-interactive).");
	
	try
	{
		std::ranges::reverse(args);
		args.pop_back();
		app.parse(std::move(args));
	}
	catch(const CLI::ParseError& e)
	{
		int32_t res = app.exit(e, proc.s_out, proc.s_err);
		co_return res;
	}

	bool is_interactive = params.exec_str.empty();

	std::string cmd_buf;
	icu::UnicodeString buffer;
	std::vector<std::string> history;
	history.emplace_back("");
	int32_t history_idx{0};
	int32_t last_history_idx{0};

	/* Set the history at the current point. 
	Create a new entry if the history is empty. */
	auto set_history = [&](std::string_view str)
	{
		if (history.empty())
		{
			history.emplace_back(str);
		}
		else
		{
			history[history_idx] = str;
		}
	};

	/* Intercept input events from the terminal stream.
	We handle some of them here, such as tab for auto-complete, and stepping history. */
	auto filter_fn = [&](InputField& field, const com::CommandQuery& query, CmdReadEvent event) -> CmdEventResponse
	{
		
		/* First, update terminal parameters if we're being passed configuration data. */
		if (query.has_screen_data())
		{
			com::ScreenData screen = query.screen_data();
			proc.set_var("TERM_W", screen.size_x());
			proc.set_var("TERM_H", screen.size_y());
		}

		InputField::Word word = field.get_current_word();
		set_history(field.line_utf8());

		switch (event)
		{
			case CmdReadEvent::Tab:
			{
				std::string tab_str = get_autocomplete_string(proc, word.second);
				field.replace_utf8(tab_str, word.first);
				field.move_end();

				return CmdEventResponse::Handled;
			}
			case CmdReadEvent::MoveUp:
			{
				history_idx = std::clamp(--history_idx, 0, static_cast<int32_t>(history.size()) - 1);
				field.set_text(history[history_idx]);
				field.move_end();
				
				return CmdEventResponse::Handled;
			}
			case CmdReadEvent::MoveDown:
			{
				history_idx = std::clamp(++history_idx, 0, static_cast<int32_t>(history.size()) - 1);
				field.set_text(history[history_idx]);
				field.move_end();
				
				return CmdEventResponse::Handled;
			}
			default: return CmdEventResponse::Unhandled;
		}
	};

	if (proc.get_var("PWD").empty())
		proc.set_var("PWD", "/");
		
	proc.set_var("PATH", "/bin;/usr/bin;/sbin");

	CmdReaderParams read_params
	{
		.filter = filter_fn
	};

	ShellInputBroker input_broker{proc};

	do
	{
		FilePath path(proc.get_var("PWD"));
		std::string_view home_dir = proc.get_var("HOME");

		if (not proc.fs.query(path, FileAccessFlags::Read | FileAccessFlags::Execute))
		{
			path = "/";
			proc.set_var("PWD", "/");
		}

		cmd_buf.clear();

		if (is_interactive)
		{
			/* A little dirty but the path variable is only used to print the command line,
			so just modify it directly. */
			path.substitute(home_dir, "~");

			int32_t uid = proc.get_uid();
			int32_t gid = proc.get_gid();

			std::optional<std::string_view> username = users->get_username(uid);

			std::string usr_str = std::format("{}", TermUtils::text(std::format("{}@{}", username.value_or("?"), os.get_hostname()))
				| TermUtils::foreground(TermColor::BrightMagenta));
			std::string path_str = (TermUtils::text(path.get_string())
				| TermUtils::foreground(TermColor::BrightBlue)).str();

			proc.put("{}:{}$ ", usr_str, path_str);

			auto exp_out_cmd = co_await proc.io.read_cmd_utf8(read_params);
	
			if (not exp_out_cmd)
			{
				proc.putln("Read failure.");
				break;
			}

			cmd_buf = *exp_out_cmd;
		}
		else
		{
			cmd_buf = params.exec_str;
		}

		std::string_view out_cmd = trim(cmd_buf);

		if (out_cmd.empty())
		{
			continue;
		}

		set_history(out_cmd);

		if (history_idx == last_history_idx)
		{
			history.emplace_back("");
		}

		last_history_idx = static_cast<int32_t>(history.size()) - 1;
		history_idx = last_history_idx;

		/* Exit shell ('exit') */
		if (out_cmd.compare("exit") == 0)
		{
			proc.putln("Goodbye...");
			break;
		}

		/* Print history ('history') */
		if (out_cmd.compare("history") == 0)
		{
			for (size_t i = 0; i < history.size(); ++i)
			{
				proc.putln("{}\t{}", i, history[i].empty() ? "..." : history[i]);
			}

			proc.write("\n");
			continue;
		}

		bool background = std::invoke([&]() -> bool
		{
			if (out_cmd.empty()) 
				return false;

			if (out_cmd.back() == '&')
			{
				out_cmd.remove_suffix(1);
				return true;
			}
			
			return false;
		});

		auto subcmd = std::views::split(out_cmd, '|');

		/* At this point we have a valid command -- attempt to execute it. */
		int32_t ret = co_await ProcessSubCmdPipeline(proc, subcmd, &input_broker, background);
		input_broker.set_pipeline_active(false);
		proc.set_var("RET_VAL", ret);

		if (proc.has_signal(SIGTERM))
		{
			break;
		}

		/* --- COMMAND DONE, print status line --- */
		if (is_interactive)
		{
			if (int32_t term_w = proc.get_var<int32_t>("TERM_W"))
			{
				/* Print a prettier result line if the terminal width parameter is set. */
				auto const current_time = std::chrono::current_zone()->to_local(std::chrono::system_clock::now());
				std::string ret_sym = (TermUtils::text(ret == 0 ? "✓" : "✕")
					| TermUtils::foreground(ret == 0 ? TermColor::Green : TermColor::Red)).str();
				std::string time_str = std::format("{:%Y-%m-%d %X}", current_time);
				std::string line_str = std::format("{} {}", ret_sym, time_str);
	
				proc.putln("\n{}", TermUtils::msg_line(line_str, term_w));
			}
			else
			{
				proc.put("\n{}", (TermUtils::text(ret == 0 ? "✓ " : "✕ ")
					| TermUtils::foreground(ret == 0 ? TermColor::Green : TermColor::Red)).str());
			}
		}

	} while (is_interactive && not proc.has_signal(SIGTERM));

	proc.detach_children();

	co_return 0;
}
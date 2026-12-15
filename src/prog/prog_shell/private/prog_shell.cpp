#include "prog_shell.h"

#include "input_broker.h"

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

using namespace Programs::Shell;

ProcessTask Programs::Shell::CmdShell(Proc& proc, std::vector<std::string> args)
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
				std::string tab_str = Utils::get_autocomplete_string(proc, word.second);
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
				proc.putln("shell: {}", exp_out_cmd.error().message());
				break;
			}

			cmd_buf = *exp_out_cmd;
		}
		else
		{
			cmd_buf = params.exec_str;
		}

		std::string_view out_cmd = Utils::trim(cmd_buf);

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
		int32_t ret = co_await SubCmd::ProcessPipeline(proc, subcmd, &input_broker, background);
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
#include "prog_shell.h"

#include "proc.h"
#include "filepath.h"
#include "filesystem_types.h"

#include "input_broker.h"

#include <string>
#include <vector>
#include <format>
#include <ranges>
#include <functional>
#include <algorithm>


using namespace Programs::Shell;

Task<int32_t> SubCmd::ProcessPipeline(Proc& proc, SubCmdRange& cmds, ShellInputBroker* input_broker, bool background)
{
	using namespace std::string_view_literals;

	using Pipe = MessageQueue<WriteInput>;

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
		std::string_view cmd_sv{ subcmd };
		Utils::trim(cmd_sv);

		ArgList args = proc.sys.make_args(cmd_sv);

		if (args.empty())
			co_return 1;

		std::string_view name = *args.begin();

		auto redirect_to = std::invoke([&]() -> std::optional<Redirection>
			{
				auto begin_find = std::ranges::find_if(args, [](auto&& arg) { return std::string_view(arg).starts_with(">"sv); });

				if (begin_find == args.end())
					return std::nullopt;

				auto end_find = std::ranges::next(begin_find);

				if (end_find == args.end())
					return std::nullopt;

				FilePath where{ *end_find };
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

		if (name.compare("cd"sv) == 0)
		{
			co_return (co_await SubCmd::CmdCd(proc, args));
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
							co_return std::unexpected{ msg.error() };
						}
					}
					else
					{
						co_return std::unexpected{ std::error_condition{ EPIPE, std::generic_category() } };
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
				proc.errln("{}: '{}': {}.", name, redirect_to->to, scope.error().message());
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
			params.invoke = [pipe, file = std::move(file)](Proc* child) mutable
			{
				assert(child);

				if (file) 
				{
					file->migrate(child);
				}

				child->set_writer([pipe, file = std::move(file)](Proc&, WriteInput str) mutable
				{
					if (file && str)
					{
						std::ignore = file->write(*str);
					}

					if (pipe)
					{
						pipe->push(std::move(str));
					}
				});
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
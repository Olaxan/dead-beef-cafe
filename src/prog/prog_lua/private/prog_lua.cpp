#include "prog_lua.h"
#include "lua_runtime.h"

#include "filesystem.h"

#include <CLI/CLI.hpp>

#include <string>
#include <vector>

std::string_view skip_shebang(std::string_view original)
{
	using namespace std::string_view_literals;

	if (original.empty())
		return original;

	if (original.starts_with("#!"sv))
	{
		if (std::size_t pos = original.find_first_of("\n\t "sv); pos != std::string_view::npos)
		{
			return original.substr(pos);
		}
	}

	return original;
}

ProcessTask Programs::CmdLua(Proc& proc, std::vector<std::string> args)
{
	CLI::App app{"Run Lua scripts."};
	app.allow_windows_style_options(false);

	struct LuauArgs
	{
		FilePath path{};
	} params{};

	app.add_option("-p,--path,PATH", params.path, "Path to the script to run.")->required();

	try
	{
		std::ranges::reverse(args);
		args.pop_back();
        app.parse(std::move(args));
    }
	catch(const CLI::ParseError& e)
	{
		co_return app.exit(e, proc.s_out, proc.s_err);
    }

	auto path = params.path;
	if (path.is_relative())
			path.prepend(proc.get_var("PWD"));

	if (auto scope = proc.fs.open(path, FileAccessFlags::Read))
	{
		FileDescriptor fd = scope->fd();

		if (auto exp_read = proc.fs.read(fd))
		{
			co_return (co_await LuaRuntime::run_script(proc, path, skip_shebang(*exp_read)));
		}
		else
		{
			proc.warnln("lua: '{}': {}.", path, exp_read.error().message());
			co_return 1;	
		}
	}
	else
	{
		proc.warnln("lua: '{}': {}.", path, scope.error().message());
		co_return 1;
	}

	co_return 1;
}
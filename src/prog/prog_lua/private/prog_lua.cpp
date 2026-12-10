#include "prog_lua.h"

#include "filesystem.h"

#include <CLI/CLI.hpp>
#include <sol/sol.hpp>

#include <string>
#include <vector>
#include <print>

ProcessTask Programs::CmdLua(Proc& proc, std::vector<std::string> args)
{
	CLI::App app{"Run Luau scripts."};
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

	if (auto exp_fd = proc.fs.open(path, FileAccessFlags::Read))
	{
		if (auto exp_read = proc.fs.read(*exp_fd))
		{
			/* compile and run the script */
			proc.putln("=== opening a state ===");

			sol::state lua;

			// open some common libraries
			lua.open_libraries(sol::lib::base, sol::lib::package);
			lua.script(*exp_read);

			auto result = lua.script(*exp_read, [](lua_State*, sol::protected_function_result pfr) 
			{
				return pfr;
			});

			/* TODO:
			0. Ensure safe execution of script, and correctly pass return type as process result.
			1. Add a bindings file, which to begin with binds the OS function "os_shutdown". 
			2. Override the LUA print function to utilise "proc.putln"
			*/
			
			co_return 0; /* TODO: Return value from lua func. */

		}
		else
		{
			proc.warnln("luau: '{}': {}.", path, exp_read.error().message());
			co_return 1;	
		}
	}
	else
	{
		proc.warnln("luau: '{}': {}.", path, exp_fd.error().message());
		co_return 1;
	}

	co_return 1;
}
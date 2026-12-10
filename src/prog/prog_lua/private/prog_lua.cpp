#include "prog_lua.h"
#include "prog_lua_bindings.h"

#include "filesystem.h"

#include <CLI/CLI.hpp>
#include <sol/sol.hpp>

#include <cmath>
#include <limits>
#include <string>
#include <vector>

namespace
{
	void instruction_limit_hook(lua_State* lua, lua_Debug*)
	{
		luaL_error(lua, "script exceeded the instruction limit");
	}

	int32_t lua_result_to_process_result(
		Proc& proc,
		const sol::protected_function_result& result)
	{
		if (result.return_count() == 0)
			return 0;

		sol::object value = result[0];

		if (value.is<bool>())
			return value.as<bool>() ? 0 : 1;

		if (value.is<double>() || value.is<float>() || value.is<int>() || value.is<long long>())
		{
			double numeric = value.as<double>();
			if (!std::isfinite(numeric) || std::trunc(numeric) != numeric)
			{
				proc.warnln("luau: script return value must be an integer.");
				return 1;
			}

			if (numeric < std::numeric_limits<int32_t>::min() ||
				numeric > std::numeric_limits<int32_t>::max())
			{
				proc.warnln("luau: script return value is outside the process exit-code range.");
				return 1;
			}

			return static_cast<int32_t>(numeric);
		}

		proc.warnln("luau: script return value must be a boolean or integer.");
		return 1;
	}
}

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
			sol::state lua;

			lua.open_libraries(
				sol::lib::base,
				sol::lib::table,
				sol::lib::string,
				sol::lib::math);

			// These entry points can bypass the process and filesystem abstractions.
			lua["dofile"] = sol::lua_nil;
			lua["load"] = sol::lua_nil;
			lua["loadfile"] = sol::lua_nil;
			lua["collectgarbage"] = sol::lua_nil;

			LuaBindings::bind_core(lua, proc);
			lua_sethook(lua.lua_state(), instruction_limit_hook, LUA_MASKCOUNT, 100000);

			auto result = lua.script(*exp_read, [](lua_State*, sol::protected_function_result pfr) 
			{
				return pfr;
			});

			if (!result.valid())
			{
				sol::error error = result;
				proc.warnln("lua: '{}': {}.", path, error.what());
				co_return 1;
			}

			co_return lua_result_to_process_result(proc, result);
		}
		else
		{
			proc.warnln("lua: '{}': {}.", path, exp_read.error().message());
			co_return 1;	
		}
	}
	else
	{
		proc.warnln("lua: '{}': {}.", path, exp_fd.error().message());
		co_return 1;
	}

	co_return 1;
}
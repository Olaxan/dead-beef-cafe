#include "prog_lua.h"

#include "filesystem.h"
#include "prog_lua_bindings.h"

#include "CLI/CLI.hpp"
#include "Luau/Compiler.h"
#include "lua.h"
#include "lualib.h"

#include <memory>
#include <string>
#include <vector>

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
			std::unique_ptr<lua_State, decltype(&lua_close)> state(luaL_newstate(), lua_close);
			if (!state)
			{
				proc.errln("luau: '{}': failed to create Luau state.", path);
				co_return 1;
			}

			luaL_openlibs(state.get());
			Programs::Lua::register_bindings(state.get(), proc);

			const std::string source(*exp_read);
			const std::string chunk_name = path.get_string();
			const std::string bytecode = Luau::compile(source);

			int status = luau_load(state.get(), chunk_name.c_str(), bytecode.data(), bytecode.size(), 0);
			if (status == LUA_OK)
				status = lua_pcall(state.get(), 0, LUA_MULTRET, 0);

			if (status != LUA_OK)
			{
				const char* error = lua_tostring(state.get(), -1);
				proc.errln("luau: '{}': {}", path, error ? error : luaL_typename(state.get(), -1));
				co_return 1;
			}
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

	co_return 0;
}

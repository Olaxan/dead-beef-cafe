#include "lua_awaitable.h"
#include "lua_bindings.h"

#include "proc.h"

#include <sol/sol.hpp>

#include <cmath>
#include <limits>
#include <memory>
#include <string>
#include <ranges>
#include <algorithm>

using namespace std::string_view_literals;

namespace
{
	class WaitAwaitable final : public LuaRuntime::LuaAwaitable
	{
	public:
		explicit WaitAwaitable(float seconds) : seconds_(seconds) {}

		Task<int> resume(Proc& proc, lua_State* lua) override
		{
			std::error_condition result = co_await proc.wait(seconds_);
			lua_pushboolean(lua, !result);
			if (result)
			{
				std::string message = result.message();
				lua_pushlstring(lua, message.data(), message.size());
			}
			else
			{
				lua_pushnil(lua);
			}
			co_return 2;
		}

	private:
		float seconds_;
	};

	class SignalAwaitable final : public LuaRuntime::LuaAwaitable
	{
	public:
		Task<int> resume(Proc& proc, lua_State* lua) override
		{
			SignalType signal = co_await proc.await_signal();
			lua_pushinteger(lua, signal);
			co_return 1;
		}
	};

	std::string quotify(std::string_view view)
	{
		return view 
		| std::views::split("'"sv)
		| std::views::join_with("\""sv)
		| std::ranges::to<std::string>();
	}

	class ExecAwaitable final : public LuaRuntime::LuaAwaitable
	{
	public:
		explicit ExecAwaitable(std::string cmd, bool run_in_shell = false) : cmd_(std::move(cmd)), shell_(run_in_shell) {}

		Task<int> resume(Proc& proc, lua_State* lua) override
		{
			auto get_cmd = [&proc](std::string_view cmd, bool run_in_shell)
			{
				if (run_in_shell)
				{
					std::string_view sh_path = proc.get_var_or("EXEC_SHELL", "shell"sv);
					return std::format("{} -e \"{}\"", sh_path, cmd);
				}
				else
				{
					return quotify(cmd);
				}
			};

			int res = co_await proc.sys.exec(get_cmd(cmd_, shell_));
			lua_pushinteger(lua, res);
			co_return 1;
		}

	private:
		std::string cmd_;
		bool shell_{false};
	};

	int lua_proc_wait(lua_State* lua)
	{
		if (lua_gettop(lua) < 1 || lua_type(lua, 1) != LUA_TNUMBER)
			return luaL_argerror(lua, 1, "number of seconds expected");

		lua_Number seconds = lua_tonumber(lua, 1);
		if (!std::isfinite(seconds) || seconds < 0 ||
			seconds > std::numeric_limits<float>::max())
		{
			return luaL_argerror(lua, 1, "seconds must be finite and non-negative");
		}

		LuaRuntime::push_awaitable(
			lua,
			std::make_unique<WaitAwaitable>(static_cast<float>(seconds)));
		return 1;
	}

	int lua_proc_await_signal(lua_State* lua)
	{
		LuaRuntime::push_awaitable(lua, std::make_unique<SignalAwaitable>());
		return 1;
	}

	int lua_proc_await_exec(lua_State* lua)
	{
		if (lua_gettop(lua) < 1 || lua_type(lua, 1) != LUA_TSTRING)
			return luaL_argerror(lua, 1, "execution string expected");

		std::string exec_str = lua_tostring(lua, 1);

		LuaRuntime::push_awaitable(lua, std::make_unique<ExecAwaitable>(exec_str));
		return 1;
	}

	int lua_proc_await_shexec(lua_State* lua)
	{
		if (lua_gettop(lua) < 1 || lua_type(lua, 1) != LUA_TSTRING)
			return luaL_argerror(lua, 1, "execution string expected");

		std::string exec_str = lua_tostring(lua, 1);

		LuaRuntime::push_awaitable(lua, std::make_unique<ExecAwaitable>(exec_str, true));
		return 1;
	}
}

void LuaBindings::bind_process_awaitables(lua_State* lua)
{
	lua_pushcfunction(lua, lua_proc_wait);
	lua_setfield(lua, -2, "wait");
	lua_pushcfunction(lua, lua_proc_await_signal);
	lua_setfield(lua, -2, "await_signal");
	lua_pushcfunction(lua, lua_proc_await_exec);
	lua_setfield(lua, -2, "exec");
	lua_pushcfunction(lua, lua_proc_await_shexec);
	lua_setfield(lua, -2, "shexec");
}

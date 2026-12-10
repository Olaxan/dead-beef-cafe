#include "lua_runtime.h"

#include "lua_awaitable.h"
#include "lua_bindings.h"

#include <sol/sol.hpp>

#include <cmath>
#include <format>
#include <limits>
#include <string>

namespace
{
	constexpr const char* awaitable_metatable = "dead-beef-cafe.lua-awaitable";

	int destroy_awaitable(lua_State* lua)
	{
		auto** awaitable = static_cast<LuaRuntime::LuaAwaitable**>(lua_touserdata(lua, 1));
		if (awaitable != nullptr)
		{
			delete *awaitable;
			*awaitable = nullptr;
		}
		return 0;
	}

	void register_awaitable_metatable(lua_State* lua)
	{
		if (luaL_newmetatable(lua, awaitable_metatable))
		{
			lua_pushcfunction(lua, destroy_awaitable);
			lua_setfield(lua, -2, "__gc");
			lua_pushboolean(lua, false);
			lua_setfield(lua, -2, "__metatable");
		}
		lua_pop(lua, 1);
	}

	int resume_await(lua_State* lua, int, lua_KContext request_reference)
	{
		luaL_unref(lua, LUA_REGISTRYINDEX, static_cast<int>(request_reference));
		return lua_gettop(lua);
	}

	int lua_await(lua_State* lua)
	{
		if (lua_gettop(lua) < 1 || LuaRuntime::test_awaitable(lua, 1) == nullptr)
			return luaL_argerror(lua, 1, "awaitable expected");

		lua_pushvalue(lua, 1);
		int request_reference = luaL_ref(lua, LUA_REGISTRYINDEX);
		lua_settop(lua, 0);
		lua_rawgeti(lua, LUA_REGISTRYINDEX, request_reference);
		return lua_yieldk(lua, 1, request_reference, resume_await);
	}

	void instruction_limit_hook(lua_State* lua, lua_Debug*)
	{
		luaL_error(lua, "script exceeded the instruction limit");
	}

	std::string lua_error_message(lua_State* lua)
	{
		if (lua_type(lua, -1) == LUA_TSTRING)
		{
			size_t length = 0;
			const char* message = lua_tolstring(lua, -1, &length);
			return {message, length};
		}

		return std::format("Lua error ({})", lua_typename(lua, lua_type(lua, -1)));
	}

	int32_t lua_result_to_process_result(Proc& proc, lua_State* lua, int result_count)
	{
		if (result_count == 0)
			return 0;

		int result_index = lua_gettop(lua) - result_count + 1;
		int value_type = lua_type(lua, result_index);

		if (value_type == LUA_TBOOLEAN)
			return lua_toboolean(lua, result_index) ? 0 : 1;

		if (value_type == LUA_TNUMBER)
		{
			double numeric = lua_tonumber(lua, result_index);
			if (!std::isfinite(numeric) || std::trunc(numeric) != numeric)
			{
				proc.warnln("lua: script return value must be an integer.");
				return 1;
			}

			if (numeric < std::numeric_limits<int32_t>::min() ||
				numeric > std::numeric_limits<int32_t>::max())
			{
				proc.warnln("lua: script return value is outside the process exit-code range.");
				return 1;
			}

			return static_cast<int32_t>(numeric);
		}

		proc.warnln("lua: script return value must be a boolean or integer.");
		return 1;
	}
}

void LuaRuntime::push_awaitable(lua_State* lua, std::unique_ptr<LuaAwaitable> awaitable)
{
	auto** storage = static_cast<LuaAwaitable**>(
		lua_newuserdatauv(lua, sizeof(LuaAwaitable*), 0));
	*storage = awaitable.release();
	luaL_getmetatable(lua, awaitable_metatable);
	lua_setmetatable(lua, -2);
}

LuaRuntime::LuaAwaitable* LuaRuntime::test_awaitable(lua_State* lua, int index)
{
	if (lua_type(lua, index) != LUA_TUSERDATA || lua_getmetatable(lua, index) == 0)
		return nullptr;

	luaL_getmetatable(lua, awaitable_metatable);
	bool matches = lua_rawequal(lua, -1, -2) != 0;
	lua_pop(lua, 2);
	if (!matches)
		return nullptr;

	auto** storage = static_cast<LuaAwaitable**>(lua_touserdata(lua, index));
	return storage == nullptr ? nullptr : *storage;
}

Task<int32_t> LuaRuntime::run_script(Proc& proc, FilePath path, std::string_view source)
{
	sol::state lua;
	lua.open_libraries(
		sol::lib::base,
		sol::lib::table,
		sol::lib::string,
		sol::lib::math);

	lua["dofile"] = sol::lua_nil;
	lua["load"] = sol::lua_nil;
	lua["loadfile"] = sol::lua_nil;
	lua["collectgarbage"] = sol::lua_nil;

	LuaBindings::bind_core(lua, proc);

	lua_State* main_state = lua.lua_state();
	register_awaitable_metatable(main_state);
	lua_newtable(main_state);
	LuaBindings::bind_process_awaitables(main_state);
	lua_setglobal(main_state, "proc");
	lua_pushcfunction(main_state, lua_await);
	lua_setglobal(main_state, "await");

	lua_State* script_state = lua_newthread(main_state);
	luaL_ref(main_state, LUA_REGISTRYINDEX);
	lua_sethook(script_state, instruction_limit_hook, LUA_MASKCOUNT, 100000);

	std::string source_name = path.get_string();
	int status = luaL_loadbufferx(
		script_state,
		source.data(),
		source.size(),
		source_name.c_str(),
		"t");
	if (status != LUA_OK)
	{
		proc.warnln("lua: '{}': {}.", path, lua_error_message(script_state));
		co_return 1;
	}

	int result_count = 0;
	status = lua_resume(script_state, main_state, 0, &result_count);
	while (status == LUA_YIELD)
	{
		int yielded_index = lua_gettop(script_state) - result_count + 1;
		LuaAwaitable* awaitable = result_count == 1
			? test_awaitable(script_state, yielded_index)
			: nullptr;
		if (awaitable == nullptr)
		{
			proc.warnln("lua: '{}': unsupported coroutine yield; use await(proc.*(...)).", path);
			co_return 1;
		}

		lua_settop(script_state, 0);
		int resume_arguments = co_await awaitable->resume(proc, script_state);
		status = lua_resume(script_state, main_state, resume_arguments, &result_count);
	}

	if (status != LUA_OK)
	{
		proc.warnln("lua: '{}': {}.", path, lua_error_message(script_state));
		co_return 1;
	}

	co_return lua_result_to_process_result(proc, script_state, result_count);
}

#pragma once

#include "task.h"

#include <memory>

struct lua_State;
class Proc;

namespace LuaRuntime
{
	class LuaAwaitable
	{
	public:
		virtual ~LuaAwaitable() = default;

		/* Push the values to be returned by Lua's await(...) and return their count. */
		virtual Task<int> resume(Proc& proc, lua_State* lua) = 0;
	};

	/* Stores an awaitable in Lua-managed userdata until await(...) resumes. */
	void push_awaitable(lua_State* lua, std::unique_ptr<LuaAwaitable> awaitable);
	LuaAwaitable* test_awaitable(lua_State* lua, int index);
}

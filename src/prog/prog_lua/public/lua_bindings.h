#pragma once

class Proc;
struct lua_State;

namespace sol
{
	class state;
}

namespace LuaBindings
{
	/* Bind core programs. */
	void bind_core(sol::state& lua, Proc& proc);
	
	/* Adds process awaitable constructors to the proc table at the stack top. */
	void bind_process_awaitables(lua_State* lua);
}

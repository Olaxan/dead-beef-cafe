#include "prog_lua_bindings.h"

#include "os.h"
#include "proc.h"

#include "lualib.h"

#include <string>

namespace
{
	Proc& get_proc(lua_State* state)
	{
		return *static_cast<Proc*>(lua_touserdata(state, lua_upvalueindex(1)));
	}

	int lua_print(lua_State* state)
	{
		Proc& proc = get_proc(state);
		const int arg_count = lua_gettop(state);
		std::string output;

		for (int i = 1; i <= arg_count; ++i)
		{
			if (i > 1)
				output.push_back('\t');

			size_t length = 0;
			const char* value = luaL_tolstring(state, i, &length);
			output.append(value, length);
			lua_pop(state, 1);
		}

		proc.putln("{}", output);
		return 0;
	}

	int lua_os_shutdown(lua_State* state)
	{
		get_proc(state).owning_os->shutdown_os();
		return 0;
	}

	void register_proc_function(lua_State* state, Proc& proc, lua_CFunction function, const char* name)
	{
		lua_pushlightuserdata(state, &proc);
		lua_pushcclosure(state, function, name, 1);
		lua_setglobal(state, name);
	}
}

void Programs::Lua::register_bindings(lua_State* state, Proc& proc)
{
	register_proc_function(state, proc, lua_print, "print");
	register_proc_function(state, proc, lua_os_shutdown, "os_shutdown");
}

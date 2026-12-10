#pragma once

#include "lua.h"

class Proc;

namespace Programs::Lua
{
	void register_bindings(lua_State* state, Proc& proc);
}

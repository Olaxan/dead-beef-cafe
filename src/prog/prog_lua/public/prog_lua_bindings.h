#pragma once

class Proc;

namespace sol
{
	class state;
}

namespace LuaBindings
{
	void bind_core(sol::state& lua, Proc& proc);
}

#include "lua_bindings.h"

#include "proc.h"
#include "os.h"

#include <sol/sol.hpp>

#include <sstream>
#include <string>

namespace LuaBindings
{
	void bind_core(sol::state& lua, Proc& proc)
	{
		lua.set_function("print", [&proc](sol::this_state current_state, sol::variadic_args args)
		{
			std::ostringstream output;
			bool first = true;
			sol::state_view current_lua(current_state);
			sol::protected_function tostring = current_lua["tostring"];

			for (const sol::object& arg : args)
			{
				if (!first)
					output << '\t';
				first = false;

				sol::protected_function_result text = tostring(arg);
				if (text.valid())
					output << text.get<std::string>();
				else
					output << "<unprintable>";
			}

			proc.putln(output.str());
		});

		auto shutdown = [&proc]()
		{
			if (proc.owning_os == nullptr)
				return false;

			proc.owning_os->shutdown_os();
			return true;
		};

		auto start = [&proc]()
		{
			if (proc.owning_os == nullptr)
				return false;

			proc.owning_os->start_os();
			return true;
		};

		sol::table os = lua.create_named_table("os");
		os["shutdown"] = shutdown;
		os["start"] = start;
	}
}

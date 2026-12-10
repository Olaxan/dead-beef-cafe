#include "prog_lua_bindings.h"

#include "proc.h"
#include "os.h"

#include <sol/sol.hpp>

#include <sstream>
#include <string>

namespace LuaBindings
{
	void bind_core(sol::state& lua, Proc& proc)
	{
		lua.set_function("print", [&lua, &proc](sol::variadic_args args)
		{
			std::ostringstream output;
			bool first = true;
			sol::protected_function tostring = lua["tostring"];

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

		lua["os_shutdown"] = shutdown;
		lua.create_named_table("os", "shutdown", shutdown);
	}
}

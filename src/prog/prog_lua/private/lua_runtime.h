#pragma once

#include "filesystem.h"
#include "proc.h"

#include <string_view>

namespace LuaRuntime
{
	Task<int32_t> run_script(Proc& proc, FilePath path, std::string_view source);
}

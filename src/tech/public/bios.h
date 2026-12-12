#pragma once

#include "proc_types.h"

#include <iso646.h>

namespace Programs
{
	ProcessTask SysStart(Proc& proc, std::vector<std::string> args);
	ProcessTask SysStop(Proc& proc, std::vector<std::string> args);
};
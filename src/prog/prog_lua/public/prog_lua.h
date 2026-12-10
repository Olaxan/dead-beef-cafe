#pragma once

#include "os.h"
#include "proc.h"

#include <coroutine>
#include <vector>
#include <string>

#include <iso646.h>




namespace Programs
{
	ProcessTask CmdLua(Proc& proc, std::vector<std::string> args);
};

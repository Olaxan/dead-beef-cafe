#pragma once

#include "os.h"
#include "proc.h"
#include "task.h"

#include <coroutine>
#include <vector>

#include <iso646.h>

namespace Programs
{
	Task<int32_t> CmdCd(Proc& proc, std::vector<std::string> args);
	ProcessTask CmdShell(Proc& proc, std::vector<std::string> args);
}
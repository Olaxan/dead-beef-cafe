#pragma once

#include "os.h"
#include "proc.h"

#include <coroutine>
#include <vector>

#include <iso646.h>

namespace Programs
{
	ProcessTask SrvBoot(Proc& proc, std::vector<std::string> args);
	ProcessTask SrvNetRx(Proc& proc, std::vector<std::string> args);
	ProcessTask SrvNetTx(Proc& proc, std::vector<std::string> args);
	ProcessTask SrvNetArp(Proc& proc, std::vector<std::string> args);
};
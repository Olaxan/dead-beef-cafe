#pragma once

#include "os.h"
#include "proc.h"

#include <coroutine>
#include <vector>

#include <iso646.h>

namespace Programs::Editor
{
	ProcessTask CmdEdit(Proc& proc, std::vector<std::string> args);
}
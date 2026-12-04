#pragma once

#include "os.h"
#include "proc.h"

#include <coroutine>
#include <vector>

#include <iso646.h>

namespace Programs
{
	ProcessTask CmdSave(Proc& proc, std::vector<std::string> args);
	ProcessTask CmdLoad(Proc& proc, std::vector<std::string> args);
	ProcessTask CmdWorld(Proc& proc, std::vector<std::string> args);
	ProcessTask CmdArchive(Proc& proc, std::vector<std::string> args);
};
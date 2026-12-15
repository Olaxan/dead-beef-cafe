#pragma once

#include "os.h"
#include "proc.h"
#include "task.h"

#include <coroutine>
#include <string_view>
#include <ranges>
#include <vector>

#include <iso646.h>

class ShellInputBroker;

namespace Programs::Shell
{
	using SubCmdRange = std::ranges::split_view<std::string_view, std::ranges::single_view<char>>;
	using ArgList = std::vector<std::string>;

	namespace SubCmd
	{
		Task<int32_t> CmdCd(Proc& proc, std::vector<std::string> args);
		Task<int32_t> ProcessPipeline(Proc& proc, SubCmdRange& cmds, ::ShellInputBroker* input_broker, bool background = false);
	}

	namespace Utils
	{
		std::string_view ltrim(std::string_view s);
		std::string_view rtrim(std::string_view s);
		std::string_view trim(std::string_view s);
		std::string get_autocomplete_string(Proc& proc, std::string_view tab_str);
		FilePath get_longest_matching(const std::vector<FilePath>& paths, const FilePath& pwd, std::string_view search);
	}

	ProcessTask CmdShell(Proc& proc, std::vector<std::string> args);
}
#include "prog_sys.h"

#include "os.h"
#include "net_types.h"
#include "filesystem_types.h"

#include <string>
#include <vector>
#include <format>
#include <ranges>
#include <functional>
#include <tuple>

#include <iso646.h>

ProcessTask Programs::SrvBoot(Proc& proc, std::vector<std::string> args)
{
	co_return 1;
}
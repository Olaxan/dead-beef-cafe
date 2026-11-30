#include "prog_world.h"

#include "proc.h"
#include "world.h"
#include "host_utils.h"
#include "os.h"
#include "os_basic.h"
#include "archive.h"
#include "filesystem_types.h"

#include "CLI/CLI.hpp"

#include <optional>
#include <expected>

#include <iso646.h>


ProcessTask Programs::CmdArchive(Proc& proc, std::vector<std::string> args)
{
	FileArchive* ar = proc.owning_os->get_context().archive;
	ProcFsApi& fs = proc.fs;

	if (not ar)
	{
		proc.errln("Failed to acquire archive.");
		co_return 1;
	}

	CLI::App app{"A utility for interacting with the global file archive."};
	app.allow_windows_style_options(false);
	app.require_subcommand(1);

	struct FetchParams
	{
		std::vector<std::string> tags;
	} fetch_params;

	CLI::App* fetch = app.add_subcommand("fetch", "Get a file from the archive based on tags.");
	fetch->add_option("TAGS", fetch_params.tags, "The tags to query for.")->required();

	try
	{
		std::ranges::reverse(args);
		args.pop_back();
        app.parse(std::move(args));
    }
	catch(const CLI::ParseError& e)
	{
		int res = app.exit(e, proc.s_out, proc.s_err);
        co_return res;
    }

	if (app.got_subcommand(fetch))
	{
		proc.putln("Querying archive for: {}.", fetch_params.tags);

		auto data = ar->get_by_tags(fetch_params.tags, RequireTagMode::AnyOrdered)
		.and_then([&](ArHandle h) -> std::optional<ArHandle>
		{
			proc.putln("Found matching archive entry '{}/{}'.", h.archive_id, h.index);
			return h;
		})
		.or_else([&]() -> std::optional<ArHandle>
		{
			proc.warnln("No matches found.");
			return std::nullopt;
		});
	}

	co_return 0;
}
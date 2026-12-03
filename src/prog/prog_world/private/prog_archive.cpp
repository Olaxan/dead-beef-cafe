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

template<typename T, typename E>
std::expected<T, E> to_expected(std::optional<T> opt, E error)
{
    if (opt)
        return std::move(*opt);

    return std::unexpected{std::move(error)};
}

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
		FilePath out_path;
	} fetch_params;

	CLI::App* fetch = app.add_subcommand("fetch", "Get a file from the archive based on tags.");
	fetch->add_option("TAGS", fetch_params.tags, "The tags to query for.")->required();
	fetch->add_option("-o,--output-file", fetch_params.out_path, "Where to download the queried file.");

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

	auto fetch_file = [&](ArHandle h, FilePath path)
	{
		path.make_absolute(proc.get_var("PWD"));

		if (auto res = fs.open(path, FileAccessFlags::Create | FileAccessFlags::Write))
		{
			std::ignore = to_expected(ar->try_get_bytes(h), std::make_error_condition(std::errc::bad_address))
			.and_then([&](std::string_view bytes) -> std::expected<std::size_t, std::error_condition>
			{
				return fs.write(*res, std::string(bytes));
			})
			.and_then([&](std::size_t wrote) -> std::expected<std::size_t, std::error_condition>
			{
				proc.putln("Wrote {} bytes to {}.", wrote, path);
				return wrote;
			})
			.or_else([&](std::error_condition err) -> std::expected<std::size_t, std::error_condition>
			{
				proc.errln("arget: {}.", err.message());
				return std::unexpected{err};
			});

			fs.close(*res);
		}
		else
		{
			proc.errln("arget: {}: {}.", path, res.error().message());
		}
	};

	if (app.got_subcommand(fetch))
	{
		proc.putln("Querying archive for: {}.", fetch_params.tags);

		auto data = ar->get_one_by_tags(fetch_params.tags, RequireTagMode::Any)
		.and_then([&](ArHandle h) -> std::optional<ArHandle>
		{
			proc.putln("Found matching archive entry '{}/{}'.", h.archive_id, h.index);
			fetch_file(h, fetch_params.out_path);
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
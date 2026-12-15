#include "prog_world.h"

#include "proc.h"
#include "world.h"
#include "host_utils.h"
#include "os.h"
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

	struct ListParams
	{
		std::vector<std::string> tags;
		RequireTagMode tag_mode = RequireTagMode::All;
	} list_params;

	CLI::App* list = app.add_subcommand("list", "Get a file from the archive based on tags.");
	list->add_option("TAGS", list_params.tags, "The tags to query for.")->required();
	list->add_option("-m,--mode", list_params.tag_mode, "Whether to require all tags matched, or only some.")->capture_default_str();
	
	struct FetchParams
	{
		std::vector<std::string> filenames;
		std::vector<std::string> tags;
		RequireTagMode tag_mode = RequireTagMode::All;
		FilePath out_path{};
	} fetch_params;
	
	CLI::App* fetch = app.add_subcommand("fetch", "Fetch a specific file from the archive.");
	fetch->add_option("FILENAMES", fetch_params.filenames, "Names of assets to download.");
	fetch->add_option("-t,--tags", fetch_params.tags, "Download all assets matching these tags.");
	fetch->add_option("-m,--mode", fetch_params.tag_mode, "Whether to require all tags matched, or only some.")->capture_default_str();
	fetch->add_option("-o,--output-file", fetch_params.out_path, "Where to download a single queried file.");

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

		if (auto scope = fs.open(path, FileAccessFlags::Create | FileAccessFlags::Write))
		{
			std::ignore = to_expected(ar->try_get_bytes(h), std::make_error_condition(std::errc::bad_address))
			.and_then([&](std::string_view bytes) -> std::expected<std::size_t, std::error_condition>
			{
				return scope->write(std::string(bytes));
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
		}
		else
		{
			proc.errln("arget: {}: {}.", path, scope.error().message());
		}
	};

	if (app.got_subcommand(list))
	{
		proc.putln("Querying archive for: {}.", list_params.tags);

		std::size_t c = 0;
		for (auto h : ar->get_by_tags(list_params.tags, list_params.tag_mode))
		{
			if (auto name = ar->try_get_name(h))
			{
				proc.putln("{}: {}", c, *name);
				++c;
			}
		}

		if (c == 0)
		{
			proc.warnln("No files found.");
		}
	}

	if (app.got_subcommand(fetch))
	{
		if (fetch_params.filenames.empty() && fetch_params.tags.empty())
		{
			proc.errln("Specify asset filenames or use -t/--tags.");
			co_return 1;
		}

		if (not fetch_params.filenames.empty() && not fetch_params.tags.empty())
		{
			proc.errln("Asset filenames and -t/--tags cannot be used together.");
			co_return 1;
		}

		if (not fetch_params.tags.empty() && fetch_params.out_path.is_valid_path())
		{
			proc.errln("The -o/--output-file option cannot be used with -t/--tags.");
			co_return 1;
		}

		if (fetch_params.filenames.size() > 1 && fetch_params.out_path.is_valid_path())
		{
			proc.errln("The -o/--output-file option cannot be used when fetching multiple files.");
			co_return 1;
		}

		bool failed = false;
		std::vector<ArHandle> handles;

		if (not fetch_params.tags.empty())
		{
			handles = ar->get_by_tags(fetch_params.tags, fetch_params.tag_mode);
			if (handles.empty())
			{
				proc.warnln("No files found.");
			}
		}
		else
		{
			for (const std::string& filename : fetch_params.filenames)
			{
				auto handle = ar->get_by_name(filename);
				if (not handle)
				{
					proc.errln("No archive asset named '{}'.", filename);
					failed = true;
					continue;
				}
				handles.push_back(*handle);
			}
		}

		for (ArHandle handle : handles)
		{
			FilePath out_path = fetch_params.out_path;
			if (not out_path.is_valid_path())
			{
				auto archive_name = ar->try_get_name(handle);
				if (not archive_name)
				{
					proc.errln("Could not determine archive filename for asset.");
					failed = true;
					continue;
				}

				std::string_view name = *archive_name;
				auto slash = name.find_last_of("/\\");
				if (slash != std::string_view::npos)
					name.remove_prefix(slash + 1);

				out_path = FilePath(std::string(name));
			}

			fetch_file(handle, out_path);
		}

		if (failed)
			co_return 1;
	}

	co_return 0;
}
#include "proc_sysapi.h"

#include "os.h"
#include "filesystem.h"

#include "CLI/CLI.hpp"

#include <string>
#include <vector>
#include <print>
#include <format>
#include <ranges>
#include <algorithm>
#include <functional>
#include <optional>
#include <system_error>
#include <tuple>

#include <iso646.h>

ProcSysApi::ProcSysApi(Proc* owner)
: proc(*owner), os(*proc.owning_os), fs(*os.get_filesystem()) { }

ProcSysApi::~ProcSysApi() = default;

std::vector<FilePath> ProcSysApi::scan_for(std::string_view search, FilePath search_from) const
{
	FileSystem& fs = *proc.owning_os->get_filesystem();

	auto [search_dir, search_full] = std::invoke([&]() -> std::pair<FilePath, FilePath>
	{
		if (search.starts_with("/"))
		{
			FilePath full_path{search};
			FilePath part_path = full_path.get_parent_path();
			return std::make_pair(part_path, full_path);
		}
		else return std::make_pair(search_from, FilePath{search_from, search});
	});

	return fs.get_paths(search_dir, true)
	| std::views::filter([&](const FilePath& path)
	{ 
		return path.get_view().starts_with(search_full.get_view());
	})
	| std::ranges::to<std::vector>();
}

std::vector<FilePath> ProcSysApi::scan_in_path(std::string_view search) const
{
	FileSystem& fs = *proc.owning_os->get_filesystem();

	std::vector<FilePath> candidates;

	auto dirs = proc.get_var("PATH")
	| std::views::split(';')
	| std::views::transform([](auto&& str) { return FilePath{std::string_view(str)}; });

	for (auto&& dir : dirs)
	{
		auto p = fs.get_paths(dir)
		| std::views::filter([search](const FilePath& path){ return path.get_name().starts_with(search); });
		candidates.insert_range(candidates.end(), p);
	}

	return candidates;
}

std::expected<FilePath, std::error_condition> ProcSysApi::find_in_path(std::string_view name) const
{
	FileSystem& fs = *proc.owning_os->get_filesystem();
	
	std::vector<std::string> candidates = proc.get_var("PATH")
	| std::views::split(';')
	| std::views::transform([&name](auto&& path) { return std::format("{}/{}", std::string_view(path), name); })
	| std::ranges::to<std::vector>();
	
	candidates.emplace_back(name);

	if (std::string_view pwd = proc.get_var("PWD"); not pwd.empty())
	{
		candidates.emplace_back(std::format("{}/{}", pwd, name));
	}

	for (auto&& path : candidates)
	{
		if (auto exp_file = proc.fs.query(path, FileAccessFlags::Execute))
		{
			return fs.get_path(*exp_file);
		}
	}

	return std::unexpected{std::error_condition{ENOENT, std::generic_category()}};
}

std::vector<std::string> ProcSysApi::make_args(std::string_view cmd) const
{
	std::string temp{};
	std::vector<std::string> args{};
	
	std::stringstream ss(std::string{cmd});

	while (ss >> std::quoted(temp))
	{
		args.push_back(std::move(temp));
	}

	return args;
}

std::optional<FilePath> ProcSysApi::find_shebang(FilePath path) const
{
	using namespace std::string_view_literals;

	auto find_shebang_in_view = [](std::string_view view) -> std::optional<FilePath>
	{
		if (view.empty())
			return std::nullopt;

		if (not view.starts_with("#!"sv))
			return std::nullopt;
			
		if (std::size_t endl = view.find_first_of('\n'); endl != std::string_view::npos)
		{
			return view.substr(2U, endl - 2U);
		}

		return std::nullopt;
	};

	if (auto exp_fd = proc.fs.open(path, FileAccessFlags::Read))
	{
		FileDescriptor fd = exp_fd.value();

		if (auto exp_read = proc.fs.read(fd))
		{
			return find_shebang_in_view(*exp_read);
		}
	}

	return std::nullopt;
}

Task<int32_t> ProcSysApi::exec(FilePath path, std::vector<std::string>&& args, ExecParams&& params)
{
	if (auto exp_fd = proc.fs.open(path, FileAccessFlags::Execute))
	{
		FileDescriptor fd = exp_fd.value();

		auto exp_meta = proc.fs.get_metadata(fd);
		if (not exp_meta)
		{
			proc.errln("exec: failed to retrieve program metadata: {}.", exp_meta.error().message());
			co_return 1;
		}

		FileMeta* meta = exp_meta.value();
		bool setuid = fs.has_flag<ExtraFileFlags>(meta->extra, ExtraFileFlags::SetUid);
		bool setgid = fs.has_flag<ExtraFileFlags>(meta->extra, ExtraFileFlags::SetGid);
		int32_t exec_uid = setuid ? meta->owner_uid : proc.get_uid();
		int32_t exec_gid = setgid ? meta->owner_gid : proc.get_gid();
	
		OS::CreateProcessParams proc_params
		{
			.invoke = std::move(params.invoke),
			.writer = std::move(params.writer),
			.reader = std::move(params.reader),
			.leader_id = proc.get_pid(),
			.uid = exec_uid,
			.gid = exec_gid,
			.tty = params.is_tty
		};

		if (auto exp_shebang = find_shebang(path))
		{
			args.insert(args.begin(), exp_shebang->get_string());
			co_return (co_await exec(*exp_shebang, std::move(args), std::move(params)));
		}

		auto&& prog = proc.fs.read_exe(fd);
		if (not prog)
		{
			proc.errln("exec: {}.", prog.error().message());
			proc.fs.close(fd);
			co_return 1;
		}

		proc.fs.close(fd);

		if (params.run_in_background)
		{
			os.run_process(*prog, std::move(args), std::move(proc_params));
			co_return 0;
		}
		else
		{
			co_return (co_await os.run_process(*prog, std::move(args), std::move(proc_params)));
		}
	}
	else
	{
		proc.warnln("exec: failed to open '{}': {}.", path, exp_fd.error().message());
		co_return 1;
	}
}

Task<int32_t> ProcSysApi::exec(std::vector<std::string>&& args)
{
	std::string_view name{*std::begin(args)};

	/* Try to find a file that matches on the PATH (or directly specified) */
	auto match = find_in_path(name);
	
	if (not match)
	{
		proc.warnln("'{}': {}.", name, match.error().message());
		co_return 1;
	}

	co_return (co_await exec(*match, std::move(args)));
}

Task<int32_t> ProcSysApi::exec(std::string argstr)
{
	std::vector<std::string> args = make_args(argstr);

	if (args.empty())
		co_return 1;

	co_return (co_await proc.sys.exec(std::move(args)));
}

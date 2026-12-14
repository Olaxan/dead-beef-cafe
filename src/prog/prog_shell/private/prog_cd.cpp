#include "prog_shell.h"

#include "os.h"
#include "proc.h"
#include "filesystem.h"

#include "CLI/CLI.hpp"


using namespace Programs::Shell;

Task<int32_t> SubCmd::CmdCd(Proc& proc, std::vector<std::string> args)
{
	FileSystem* fs = proc.owning_os->get_filesystem();

	if (fs == nullptr)
	{
		proc.errln("No file system.");
		co_return 1;
	}

	CLI::App app{"Change present working directory (PWD)"};
	app.allow_windows_style_options(false);

	struct CdArgs
	{
		bool logical_dot_dot{false};
		bool physical_dot_dot{false};
		std::string path{};
	} params{};

	app.add_option("path", params.path, "Directory to move to (full or relative paths)")->required();
	app.add_flag("-L", params.logical_dot_dot, "Handle the operand dot-dot logically");
	app.add_flag("-P", params.physical_dot_dot, "Handle the operand dot-dot physically");
	
	try
	{
		std::ranges::reverse(args);
		args.pop_back();
		app.parse(std::move(args));
	}
	catch(const CLI::ParseError& e)
	{
		int32_t res = app.exit(e, proc.s_out, proc.s_err);
		co_return res;
	}

	/* Filepath resolution */
	FilePath new_path = proc.fs.resolve(params.path);
	
	if (auto exp_fid = proc.fs.query(new_path, FileAccessFlags::Execute))
	{
		proc.set_var("PWD", fs->get_path(*exp_fid));
		co_return 0;
	}
	else
	{
		proc.warnln("cd '{}': {}.", new_path, exp_fid.error().message());
		co_return 1;
	}
};
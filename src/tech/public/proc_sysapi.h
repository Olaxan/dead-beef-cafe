#pragma once

#include "task.h"
#include "filepath.h"
#include "proc_types.h"

#include <vector>
#include <string>
#include <cstdint>

class Proc;
class OS;
class FileSystem;

struct ExecParams
{
	ReaderFn reader{nullptr};
	WriterFn writer{nullptr};
	InvokeFn invoke{nullptr};
	bool run_in_background{false};
	bool is_tty{true};
};

class ProcSysApi
{
public:

	ProcSysApi() = delete;
	ProcSysApi(Proc* owner);
	~ProcSysApi();

	std::vector<FilePath> scan_for(std::string_view search, FilePath path) const;
	std::vector<FilePath> scan_in_path(std::string_view search) const;

	std::expected<FilePath, std::error_condition> find_in_path(std::string_view name) const;
	std::vector<std::string> make_args(std::string_view cmd) const;

	std::optional<FilePath> find_shebang(FilePath path) const;
	
	Task<int32_t> exec(FilePath path, std::vector<std::string>&& args, ExecParams&& params = {});
	Task<int32_t> exec(std::vector<std::string>&& args);
	Task<int32_t> exec(std::string argstr);

protected:

	Proc& proc;
	OS& os;
	FileSystem& fs;
	
};

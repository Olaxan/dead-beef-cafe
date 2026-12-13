#pragma once

#include "proc_types.h"
#include "filesystem_types.h"
#include "scoped_fd.h"
#include "filepath.h"
#include "task.h"

#include <cstdint>
#include <memory>
#include <unordered_map>
#include <system_error>
#include <expected>

class Proc;
class OS;
class FileSystem;
class FileArchive;

using FileQueryResult = std::expected<NodeIdx, std::error_condition>;
using FileRemoverFn = std::function<bool(const FilePath&, std::error_condition)>;

class ProcFsApi
{
public:

	ProcFsApi() = delete;
	ProcFsApi(Proc* owner);
	~ProcFsApi();

	void copy_descriptors_from(const ProcFsApi& other);
	void register_descriptors();
	bool is_valid_descriptor(FileDescriptor fd) const;

	std::expected<FileScope, std::error_condition> open(FilePath path, FileAccessFlags flags = FileAccessFlags::Read);
	
	std::error_condition close(FileDescriptor fd);
	std::expected<size_t, std::error_condition> write(FileDescriptor fd, std::string data) const;
	std::expected<std::string_view, std::error_condition> read(FileDescriptor fd) const;
	std::expected<ProcessFn, std::error_condition> read_exe(FileDescriptor fd) const;
	std::expected<FileMeta*, std::error_condition> get_metadata(FileDescriptor fd) const;

	FilePath resolve(FilePath path);
	std::expected<NodeIdx, std::error_condition> query(const FilePath& path, FileAccessFlags flags);
	std::error_condition remove(const FilePath& path, bool recurse = false);
	bool remove_using(const FilePath& path, FileRemoverFn&& func);
	Task<bool> remove_using_slow(const FilePath& path, FileRemoverFn&& func);

	OpenFileHandle get_file_handle(FileDescriptor fd) const;
	NodeIdx get_node(FileDescriptor fd) const;
	
	bool check_permission(NodeIdx node, FileAccessFlags mode) const;

	void close_all();

protected:

	NodeIdx check_remove_using(const FilePath& path, FileRemoverFn&& func) const;

	FileArchive& get_archive() const;

protected:

	Proc& proc;
	OS& os;
	FileSystem& fs;

protected:

	std::unordered_map<FileDescriptor, OpenFileTablePair> fd_table_{};


	friend Proc;
};

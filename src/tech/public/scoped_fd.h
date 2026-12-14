#pragma once

#include "filesystem_types.h"
#include "filepath.h"

#include <expected>
#include <system_error>

class Proc;
class FileScope
{
public:

	FileScope(Proc& proc, FileDescriptor fd);
	FileScope(const FileScope&) = delete;
	FileScope& operator=(const FileScope&) = delete;
	FileScope(FileScope&& other) noexcept;
	FileScope& operator=(FileScope&& other) noexcept;
	~FileScope();

	std::expected<size_t, std::error_condition> write(std::string data) const;
	std::expected<std::string_view, std::error_condition> read() const;

	void migrate(Proc* owner);

	FileDescriptor fd() const { return fd_; }

	void reset();

protected:

	Proc* proc_{nullptr};
	FileDescriptor fd_{-1};
};
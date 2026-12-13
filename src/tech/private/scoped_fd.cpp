#include "scoped_fd.h"

#include "proc.h"
#include "proc_fsapi.h"

#include <print>

FileScope::FileScope(Proc& proc, FileDescriptor fd)
: proc_(proc), fd_(fd)
{ }

FileScope::FileScope(FileScope&& other)
: proc_(other.proc_), fd_(other.fd_)
{
	other.reset();
}

FileScope::~FileScope()
{
	if (fd_ != -1)
	{
		proc_.fs.close(fd_);
	}
}

std::expected<size_t, std::error_condition> FileScope::write(std::string data) const
{
	assert(proc_.fs.is_valid_descriptor(fd_));
	return proc_.fs.write(fd_, data);
}

std::expected<std::string_view, std::error_condition> FileScope::read() const
{
	assert(proc_.fs.is_valid_descriptor(fd_));
	return proc_.fs.read(fd_);
}

void FileScope::reset()
{
	fd_ = -1;
}

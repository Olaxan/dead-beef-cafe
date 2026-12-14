#include "scoped_fd.h"

#include "proc.h"
#include "proc_fsapi.h"

#include <cassert>
#include <print>

FileScope::FileScope(Proc& proc, FileDescriptor fd)
: proc_(&proc), fd_(fd)
{ }

FileScope::FileScope(FileScope&& other) noexcept
: proc_(other.proc_), fd_(other.fd_)
{
	other.proc_ = nullptr;
	other.fd_ = -1;
}

FileScope& FileScope::operator=(FileScope&& other) noexcept
{
	if (this != &other)
	{
		reset();
		proc_ = other.proc_;
		fd_ = other.fd_;
		other.proc_ = nullptr;
		other.fd_ = -1;
	}
	return *this;
}

FileScope::~FileScope()
{
	reset();
}

std::expected<size_t, std::error_condition> FileScope::write(std::string data) const
{
	assert(proc_ && proc_->fs.is_valid_descriptor(fd_));
	return proc_->fs.write(fd_, data);
}

std::expected<std::string_view, std::error_condition> FileScope::read() const
{
	assert(proc_ && proc_->fs.is_valid_descriptor(fd_));
	return proc_->fs.read(fd_);
}

void FileScope::migrate(Proc* owner)
{
	proc_ = owner;
}

void FileScope::reset()
{
	if (proc_ && fd_ != -1)
	{
		proc_->fs.close(fd_);
	}
	fd_ = -1;
	proc_ = nullptr;
}

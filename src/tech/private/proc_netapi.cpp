#include "proc_netapi.h"

#include "os.h"
#include "net_mgr.h"
#include "race_awaiter.h"

#include <iso646.h>

ProcNetApi::ProcNetApi(Proc* owner)
: owner_(owner), os_(owner_->owning_os), net_(os_->get_network_manager()) { }

ProcNetApi::~ProcNetApi() = default;

void ProcNetApi::copy_descriptors_from(const ProcNetApi& other)
{
	fd_table_ = other.fd_table_;
}

void ProcNetApi::register_descriptors()
{
	for (auto&& [fd, pair] : fd_table_)
	{
		OpenSocketEntry* entry = pair.second;
		++entry->instances;
	}
}

std::expected<FileDescriptor, std::error_condition> ProcNetApi::create_socket(SocketType type)
{
	Proc& proc = *owner_;

	if (auto exp_sock = net_->create_socket(type))
	{
		OpenSocketEntry* page = exp_sock->second;
		FileDescriptor fd = proc.get_descriptor();
		fd_table_[fd] = *exp_sock;
		++page->instances;
		return fd;
	}
	else return std::unexpected{exp_sock.error()};
}

std::error_condition ProcNetApi::close_socket(FileDescriptor fd)
{
	if (auto it = fd_table_.find(fd); it != fd_table_.end())
	{
		const OpenSocketPair& pair = it->second;
		OpenSocketHandle h = pair.first;
		OpenSocketEntry* page = pair.second;
		fd_table_.erase(it);
		if (--page->instances == 0)
		{
			net_->async_close_socket(h);
		}
		return {};
	}
	else return std::error_condition{EBADF, std::generic_category()};
}

Task<std::error_condition> ProcNetApi::async_close_socket(FileDescriptor fd)
{
	if (auto it = fd_table_.find(fd); it != fd_table_.end())
	{
		const OpenSocketPair& pair = it->second;
		OpenSocketHandle h = pair.first;
		OpenSocketEntry* page = pair.second;
		fd_table_.erase(it);
		if (--page->instances == 0)
		{
			co_return (co_await net_->async_close_socket(h));
		}
		else co_return {};
	}
	else co_return std::error_condition{EBADF, std::generic_category()};
}

std::error_condition ProcNetApi::bind_socket(FileDescriptor sock, AddressPair addr)
{
	if (auto it = fd_table_.find(sock); it != fd_table_.end())
	{
		const OpenSocketPair& pair = it->second;
		OpenSocketHandle h = pair.first;
		return net_->bind_socket(h, addr);
	}
	else return std::error_condition{EBADF, std::generic_category()};
}

std::error_condition ProcNetApi::bind_socket(FileDescriptor sock, Address6 addr, int32_t port)
{
	return bind_socket(sock, {addr, port});
}

Task<std::error_condition> ProcNetApi::async_connect_socket(FileDescriptor sock, AddressPair addr)
{
	if (auto it = fd_table_.find(sock); it != fd_table_.end())
	{
		const OpenSocketPair& pair = it->second;
		OpenSocketHandle h = pair.first;
		co_return (co_await net_->async_connect_socket(h, addr));
	}
	else co_return std::error_condition{EBADF, std::generic_category()};
}

Task<std::error_condition> ProcNetApi::async_connect_socket(FileDescriptor sock, Address6 addr, int32_t port)
{
	return async_connect_socket(sock, {addr, port});
}

Task<DescriptorResult> ProcNetApi::async_accept_socket(FileDescriptor sock)
{
	Proc& proc = *owner_;
	if (auto it = fd_table_.find(sock); it != fd_table_.end())
	{
		const OpenSocketPair& pair = it->second;
		OpenSocketHandle h = pair.first;
		auto res = co_await when_any(net_->async_accept_socket(h), ProcSignalAwaiter{owner_});
		if (res.index == 0)
		{
			if (auto exp_sock = std::get<1>(res.value))
			{
				FileDescriptor fd = proc.get_descriptor();
				OpenSocketEntry* entry = exp_sock->second;
				fd_table_[fd] = *exp_sock;
				++entry->instances;
				co_return fd;
			}
			else co_return std::unexpected{exp_sock.error()};
		}
		else co_return std::unexpected{std::make_error_condition(std::errc::interrupted)};
	}
	else co_return std::unexpected{std::make_error_condition(std::errc::bad_file_descriptor)};
}

Task<NetReadResult> ProcNetApi::async_read_socket(FileDescriptor sock) const
{
	if (auto it = fd_table_.find(sock); it != fd_table_.end())
	{
		const OpenSocketPair& pair = it->second;
		OpenSocketHandle h = pair.first;
		co_return (co_await net_->async_read_socket(h));
	}
	else co_return std::unexpected{std::error_condition{EBADF, std::generic_category()}};
}

Task<NetReadResultTcp> ProcNetApi::async_read_socket_tcp(FileDescriptor sock) const
{
	if (auto it = fd_table_.find(sock); it != fd_table_.end())
	{
		const OpenSocketPair& pair = it->second;
		OpenSocketHandle h = pair.first;
		co_return (co_await net_->async_read_socket_tcp(h));
	}
	else co_return std::unexpected{std::error_condition{EBADF, std::generic_category()}};
}

Task<NetReadResultIp> ProcNetApi::async_read_socket_raw(FileDescriptor sock) const
{
	if (auto it = fd_table_.find(sock); it != fd_table_.end())
	{
		const OpenSocketPair& pair = it->second;
		OpenSocketHandle h = pair.first;
		co_return (co_await net_->async_read_socket_raw(h));
	}
	else co_return std::unexpected{std::error_condition{EBADF, std::generic_category()}};
}

Task<NetReadResultFrame> ProcNetApi::async_read_rx() const
{
	auto res = co_await when_any(net_->async_read_rx(), ProcSignalAwaiter{owner_});
	if (res.index == 0)
	{
		co_return std::get<1>(res.value);
	}
	else co_return std::unexpected{std::error_condition{EINTR, std::generic_category()}};
}

Task<NetReadResultIp> ProcNetApi::async_read_tx() const
{
	auto res = co_await when_any(net_->async_read_tx(), ProcSignalAwaiter{owner_});
	if (res.index == 0)
	{
		co_return std::get<1>(res.value);
	}
	else co_return std::unexpected{std::error_condition{EINTR, std::generic_category()}};
}

Task<size_t> ProcNetApi::async_write_socket(FileDescriptor sock, std::string bytes) const
{
	if (auto it = fd_table_.find(sock); it != fd_table_.end())
	{
		const OpenSocketPair& pair = it->second;
		OpenSocketHandle h = pair.first;
		co_return (co_await net_->async_write_socket(h, std::move(bytes)));
	}
	else co_return 0;
}

Task<size_t> ProcNetApi::async_write_socket_raw(FileDescriptor sock, ip::IpPackage&& package) const
{
	if (auto it = fd_table_.find(sock); it != fd_table_.end())
	{
		const OpenSocketPair& pair = it->second;
		OpenSocketHandle h = pair.first;
		co_return (co_await net_->async_write_socket_raw(h, std::move(package)));
	}
	else co_return 0;
}

Task<bool> ProcNetApi::async_socket_test_alive(FileDescriptor fd, size_t test_count) const
{
	if (auto it = fd_table_.find(fd); it != fd_table_.end())
	{
		const OpenSocketPair& pair = it->second;
		OpenSocketHandle h = pair.first;

		for (size_t i = 0; i < test_count; ++i)
		{
			bool connected = co_await net_->async_socket_test_alive(h);
			if (connected)
			{ 
				co_return true; 
			}
			else
			{
				// Probably shouldn't write to our owner without asking.
				owner_->warnln("Connection failure ({}/{} retries)...", i + 1, test_count);
			}
		}
		
		co_return false;
	}
	else co_return false;
}

int32_t ProcNetApi::listen(FileDescriptor sock)
{
	if (auto it = fd_table_.find(sock); it != fd_table_.end())
	{
		const OpenSocketPair& pair = it->second;
		OpenSocketHandle h = pair.first;
		return net_->listen(h);
	}
	else return 0;
}

bool ProcNetApi::socket_is_open(FileDescriptor sock) const
{
	if (auto it = fd_table_.find(sock); it != fd_table_.end())
	{
		const OpenSocketPair& pair = it->second;
		OpenSocketHandle h = pair.first;
		return net_->socket_is_open(h);
	}
	else return false;
}

Address6 ProcNetApi::get_primary_ip() const
{
	return net_->get_primary_ip();
}

void ProcNetApi::close_all()
{
	while (not fd_table_.empty())
	{
		auto front = fd_table_.begin();
		close_socket(front->first);
	}
}

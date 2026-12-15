#include "proc.h"
#include "os.h"
#include "task.h"
#include "race_awaiter.h"
#include "proc_signal_awaiter.h"

#include <coroutine>
#include <iostream>
#include <iomanip>
#include <sstream>
#include <string>
#include <algorithm>

#include <signal.h>
#include <iso646.h>


Proc::Proc(int32_t pid, OS* owner)
	: owning_os(owner), pid(pid) {}

Proc::~Proc()
{
	s_err << std::flush;
	s_out << std::flush;
}

void Proc::set_leader(Proc* leader)
{
	host = leader;
	
	if (leader)
	{
		leader_pid_ = leader->get_pid();
		sid = leader->get_sid();
	} 	
}

std::string_view Proc::get_var(std::string key, EnvVarAccessMode mode) const
{
	if (auto it = envvars_.find(key); it != envvars_.end())
		return it->second;

	if (host && mode == EnvVarAccessMode::Inherit)
		return host->get_var(key, mode);
	
	return {};
}

std::string_view Proc::get_var_or(std::string key, std::string_view or_value, EnvVarAccessMode mode) const
{
	std::string_view get = get_var(key, mode);
	return !get.empty() ? get : or_value;
}

void Proc::set_reader(ReaderFn&& reader)
{
	reader_ = std::move(reader);
}

ReaderFn Proc::exchange_reader(ReaderFn&& reader)
{
	std::swap(reader_, reader);
	return reader;
}

Task<ReadResult> Proc::read(EnvVarAccessMode mode)
{
	if (has_signal(SIGTERM))
		co_return std::unexpected{std::error_condition{EPIPE, std::generic_category()}};

	if (reader_)
	{
		auto res = co_await when_any(reader_(*this), ProcSignalAwaiter{this});
		if (res.index == 0)
		{
			co_return std::get<1>(res.value);
		}
		else co_return std::unexpected{std::error_condition{EINTR, std::generic_category()}};
	}

	if (host && mode == EnvVarAccessMode::Inherit)
	{
		auto res = co_await when_any(host->read(), ProcSignalAwaiter{this});
		if (res.index == 0)
		{
			co_return std::get<1>(res.value);
		}
		else co_return std::unexpected{std::error_condition{EINTR, std::generic_category()}};
	}

	co_return std::unexpected{std::error_condition{ENOSYS, std::generic_category()}};
}

Task<ReadResult> Proc::read(float timeout, EnvVarAccessMode mode)
{
	auto res = co_await when_any(read(mode), wait(timeout));
	if (res.index == 0)
	{
		co_return std::get<1>(res.value);
	}
	else co_return std::unexpected{std::error_condition{ETIMEDOUT, std::generic_category()}};
}

void Proc::set_writer(WriterFn&& writer)
{
	writer_ = std::move(writer); 
}

bool Proc::write(const std::string& msg)
{
	if (writer_)
	{
		writer_(*this, msg);
		return true;
	}

	if (host)
		return host->write(msg);

	return false;
}

bool Proc::write(std::error_condition err)
{
	if (writer_)
	{
		writer_(*this, std::unexpected{err});
		return true;
	}

	if (host)
		return host->write(err);

	return false;
}

bool Proc::write(const char* msg)
{
	return write(std::string(msg));
}

bool Proc::write(const com::CommandQuery& com)
{
	std::string out;
	if (com.SerializeToString(&out))
	{
		return write(out);
	}
	return false;
}

bool Proc::write(const com::CommandReply& com)
{
	std::string out;
	if (com.SerializeToString(&out))
	{
		return write(out);
	}
	return false;
}

void Proc::dispatch(ProcessFn& program, std::vector<std::string> args, bool resume)
{
	this->args = std::move(args);
	task = std::move(std::invoke(program, *this, args));
	if (resume) task->handle.resume();
}

EagerTask<int32_t> Proc::await_dispatch(ProcessFn& program, std::vector<std::string> args)
{
	assert(program);
	this->args = std::move(args);
	task = std::move(std::invoke(program, *this, this->args));
	task->handle.resume();
	co_return (co_await *task);
}

void Proc::detach_children()
{
	for (auto&& c : children)
		c->set_leader(nullptr);

	children.clear();
}

Task<std::error_condition> Proc::wait(float seconds) const
{
	auto res = co_await when_any(owning_os->wait(seconds), ProcSignalAwaiter{this});
	co_return (res.index == 0) ? std::error_condition{} : std::error_condition{EINTR, std::generic_category()};
}

ProcSignalAwaiter Proc::await_signal() const
{
	return ProcSignalAwaiter{this};
}

SignalCallbackId Proc::add_signal_callback(SignalCallbackFn&& fn) const
{
	const SignalCallbackId id = next_signal_callback_id_++;
	signal_callbacks_.emplace_back(id, std::move(fn));
	return id;
}

void Proc::remove_signal_callback(SignalCallbackId id) const
{
	std::erase_if(signal_callbacks_, [id](const auto& callback)
	{
		return callback.first == id;
	});
}

void Proc::signal(SignalType sig)
{
	owning_os->dispatch_signal(*this, sig);
}

void Proc::signal_children(SignalType sig)
{
	std::vector<Proc*> child_snapshot(children.begin(), children.end());
	for (Proc* c : child_snapshot)
	{
		c->signal(sig);
	}
}

void Proc::signal_mask(SignalType sig)
{
	signal_mask_.insert(sig);
}

void Proc::signal_unmask(SignalType sig)
{
	signal_mask_.erase(sig);
}

void Proc::signal_impl(SignalType sig)
{
	if (not signal_mask_.contains(sig))
	{
		signals_.insert(sig);
	}

	std::vector<std::pair<SignalCallbackId, SignalCallbackFn>> empty_{};
	std::swap(signal_callbacks_, empty_);

	for (auto&& callback : empty_)
	{
		callback.second(sig);
	}

	signal_children(sig);
}

bool Proc::has_signal(SignalType sig, EnvVarAccessMode mode)
{
	if (signals_.contains(sig))
		return true;

	if (host && mode == EnvVarAccessMode::Inherit)
		return host->has_signal(sig);

	return false;
}

bool Proc::is_tty() const
{
	return tty;
}

void Proc::set_tty(bool b)
{
	tty = b;
}

int32_t Proc::set_sid()
{
	sid = owning_os->create_sid();
	return sid;
}

int32_t Proc::get_sid() const
{
	return sid;
}

void Proc::set_uid(int32_t new_uid)
{
	uid = new_uid;
}

int32_t Proc::get_uid() const
{
	return uid;
}

void Proc::set_gid(int32_t new_gid)
{
	gid = new_gid;
}

int32_t Proc::get_gid() const
{
	return gid;
}

Proc* Proc::get_session_leader()
{
	return (host) ? host->get_session_leader() : this;
}

FileDescriptor Proc::get_descriptor()
{
	if (returned_descriptors_.empty())
		return descriptor_counter_++;

	auto h = returned_descriptors_.extract(returned_descriptors_.begin());
	return h.value();
}

void Proc::return_descriptor(FileDescriptor fs)
{
	returned_descriptors_.emplace(fs);
}

void Proc::copy_descriptors_from(const Proc& other)
{
	fs.copy_descriptors_from(other.fs);
	net.copy_descriptors_from(other.net);
}

void Proc::enter()
{
	fs.register_descriptors();
	net.register_descriptors();

	if (host)
		host->add_child(this);
}

void Proc::exit()
{
	signal(SIGTERM);

	write(std::error_condition{EPIPE, std::generic_category()});

	writer_ = nullptr;
	reader_ = nullptr;

	fs.close_all();
	net.close_all();

	if (host)
		host->remove_child(this);
}

void Proc::add_child(Proc* c)
{
	children.insert(c);
}

void Proc::remove_child(Proc* c)
{
	children.erase(c);
}

int ProcCoutBuf::sync()
{
	if (this->in_avail() == 0)
		return 0;

	proc_->put("{}", this->str());
	this->str("");
	return 0;
}

int ProcCerrBuf::sync()
{
	if (this->in_avail() == 0)
		return 0;

	proc_->err("{}", this->str());
	this->str("");
	return 0;
}

#pragma once

#include "task.h"
#include "proc_types.h"
#include "proc_fsapi.h"
#include "proc_ioapi.h"
#include "proc_netapi.h"
#include "proc_sysapi.h"
#include "proc_signal_awaiter.h"
#include "term_utils.h"
#include "session.h"

#include "proto/query.pb.h"
#include "proto/reply.pb.h"

#include <print>
#include <coroutine>
#include <optional>
#include <functional>
#include <vector>
#include <string>
#include <iostream>
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <sstream>
#include <ostream>
#include <expected>
#include <system_error>
#include <utility>

class Proc;
class OS;

enum class EnvVarAccessMode
{
	Local,
	Inherit
};

class ProcCoutBuf : public std::stringbuf
{
public:
	ProcCoutBuf(Proc* proc)
		: proc_(proc) {}

	virtual int sync() override;

protected:
	Proc* proc_;

};

class ProcCerrBuf : public std::stringbuf
{
public:
	ProcCerrBuf(Proc* proc)
		: proc_(proc) {}

	virtual int sync() override;

protected:
	Proc* proc_;

};

class Proc
{
public:

	Proc(int32_t pid, OS* owner);
	Proc(Proc&) = delete;

	~Proc();

	void set_leader(Proc* leader);

	std::string_view get_name() const { return args.empty() ?  "?" : std::string_view(args[0]); }

	/* --- FUNCTIONS THAT RELATE TO ENVIRONMENT VARIABLES ---- */

	/* Sets an environment variable in the process. */
	template<typename T>
	void set_var(std::string key, T val, EnvVarAccessMode mode = EnvVarAccessMode::Inherit)
	{
		envvars_[key] = std::format("{}", val);
		
		if (host && mode == EnvVarAccessMode::Inherit)
			host->set_var(key, val, mode);
	}

	/* Reads the value of an environment variable in the process, or empty if not found. */
	template<typename T>
	T get_var(std::string key, EnvVarAccessMode mode = EnvVarAccessMode::Inherit) const
	{
		if (auto it = envvars_.find(key); it != envvars_.end())
		{
			std::stringstream ss;
			ss << it->second;
			T ret;
			ss >> ret;
			return ret;
		}

		if (host && mode == EnvVarAccessMode::Inherit)
			return host->get_var<T>(key, mode);
		
		return {};
	}

	/* Default version of get_var, returning a string (no converstion). */
	std::string_view get_var(std::string key, EnvVarAccessMode mode = EnvVarAccessMode::Inherit) const;

	std::string_view get_var_or(std::string key, std::string_view or_value, EnvVarAccessMode mode = EnvVarAccessMode::Inherit) const;


	/* ---- FUNCTIONS THAT RELATE TO GETTING INPUT FROM THE USER --- */

	/* Add a reader of a certain type, which can be used in read function calls. */
    void set_reader(ReaderFn&& reader);
	/* Replace the current reader and return the previous one. */
	ReaderFn exchange_reader(ReaderFn&& reader);

	/* Try to read something from a reader function, if it has been provided. 
	The data type must be specified and match, or an exception will be raised. */
	Task<ReadResult> read(EnvVarAccessMode mode = EnvVarAccessMode::Inherit);

	/* Optionally read with timeout. */
	Task<ReadResult> read(float timeout, EnvVarAccessMode mode = EnvVarAccessMode::Inherit);


	/* ---- FUNCTIONS THAT RELATE TO PUTTING THINGS ON THE TERMINAL --- */

	/* Register a writer of a certain type, to be used in put/write function calls instead of standard out. */
    void set_writer(WriterFn&& writer);

	/* Static type functions for writing to writer. */
	bool write(const std::string& msg);

	/* Function accepting a error condition, writes an unexpected to stream (such as EOS). */
	bool write(std::error_condition err);

	/* Overload to ensure string literals work. */
    bool write(const char* msg);
	bool write(const com::CommandQuery& com);
	bool write(const com::CommandReply& com);


	/* Write to the process 'standard output'. */
	void put(const std::string& msg)
	{
		write(msg);
	}

	void putln(const std::string& msg)
	{
		write(std::format("{}\n", msg));
	}

	/* Write to the process 'standard output'. */
	template<typename ...Args>
	void put(std::format_string<Args...> fmt, Args&& ...args)
	{
		write(std::format(fmt, std::forward<Args>(args)...));
	}

	/* Write to the process 'standard output', with  a \n at the end. */
	template<typename ...Args>
	void putln(std::format_string<Args...> fmt, Args&& ...args)
	{
		write(std::format(fmt, std::forward<Args>(args)...).append("\n"));
	}

	/* Write to the process 'standard output', with a yellow marker. */
	template<typename ...Args>
	void warn(std::format_string<Args...> fmt, Args&& ...args)
	{
		put("({}) {}", (TermUtils::text("!") | TermUtils::foreground(TermColor::Yellow)).str(), std::format(fmt, std::forward<Args>(args)...));
	}

	/* Write to the process 'standard output', with a yellow marker and a newline. */
	template<typename ...Args>
	void warnln(std::format_string<Args...> fmt, Args&& ...args)
	{
		putln("({}) {}", (TermUtils::text("!") | TermUtils::foreground(TermColor::Yellow)).str(), std::format(fmt, std::forward<Args>(args)...));
	}

	/* Write to the process 'standard output', with a red marker. */
	template<typename ...Args>
	void err(std::format_string<Args...> fmt, Args&& ...args)
	{
		put("({}) {}", (TermUtils::text("!") | TermUtils::foreground(TermColor::Red)).str(), std::format(fmt, std::forward<Args>(args)...));
	}

	/* Write to the process 'standard output', with a red marker and a newline. */
	template<typename ...Args>
	void errln(std::format_string<Args...> fmt, Args&& ...args)
	{
		putln("({}) {}", (TermUtils::text("!") | TermUtils::foreground(TermColor::Red)).str(), std::format(fmt, std::forward<Args>(args)...));
	}


	/* --- FUNCTIONS THAT RELATE TO EXECUTING SUB-PROCESSES --- */

	/* Set this process running with a function and function arguments. 
	Optionally resume the provided coroutine immediately, if it is lazy. */
	void dispatch(ProcessFn& program, std::vector<std::string> args, bool resume = true);

	/* Variant of 'dispatch' which awaits its own hosted process task. */
	EagerTask<int32_t> await_dispatch(ProcessFn& program, std::vector<std::string> args);

	/* Clear the child process list, so that child processes won't be 
	terminated upon exit of this procedure. */
	void detach_children();

	/* --- FUNCTIONS THAT RELATE TO OS --- */
	[[nodiscard]] Task<std::error_condition> wait(float seconds) const;

	[[nodiscard]] ProcSignalAwaiter await_signal() const;

	SignalCallbackId add_signal_callback(SignalCallbackFn&& fn) const;
	void remove_signal_callback(SignalCallbackId id) const;

	void signal(SignalType sig);
	void signal_children(SignalType sig);
	void signal_mask(SignalType sig);
	void signal_unmask(SignalType sig);
	bool has_signal(SignalType sig, EnvVarAccessMode mode = EnvVarAccessMode::Inherit);

	bool is_tty() const;
	void set_tty(bool is_tty);


	/* --- FUNCTIONS THAT RELATE TO SESSION --- */

	int32_t get_pid() const { return pid; }
	int32_t get_leader_pid() const { return leader_pid_; };

	int32_t set_sid();
	int32_t get_sid() const;

	void set_uid(int32_t new_uid);
	int32_t get_uid() const;

	void set_gid(int32_t new_gid);
	int32_t get_gid() const;

	Proc* get_session_leader();

	/* --- FUNCTIONS THAT RELATE TO FILE DESCRIPTORS --- */

	FileDescriptor get_descriptor();
	void return_descriptor(FileDescriptor fs);
	void copy_descriptors_from(const Proc& other);

	/* --- PUBLICALLY ACCESSIBLE API:s --- */

protected:

	void enter();
	void exit();
	void signal_impl(SignalType sig);

	void add_child(Proc* c);
	void remove_child(Proc* c);

public:

	Proc* host{nullptr};
	std::set<Proc*> children;
	OS* owning_os{nullptr};
	int32_t pid{0};

	int32_t sid{0};
	int32_t uid{0};
	int32_t gid{0};

	bool tty{true};

	ProcFsApi fs{this};
	ProcIoApi io{this};
	ProcNetApi net{this};
	ProcSysApi sys{this};

	ProcCoutBuf buf_out{this};
	ProcCerrBuf buf_err{this};
	std::ostream s_out{&buf_out};
	std::ostream s_err{&buf_err};
	std::optional<ProcessTask> task{nullptr};
	std::vector<std::string> args{};
	
protected:
	
	WriterFn writer_{nullptr};
	ReaderFn reader_{nullptr};

	std::set<SignalType> signals_;
	std::set<SignalType> signal_mask_;
	mutable std::vector<std::pair<SignalCallbackId, SignalCallbackFn>> signal_callbacks_;
	mutable SignalCallbackId next_signal_callback_id_{1};
	
	std::set<FileDescriptor> returned_descriptors_{};
	FileDescriptor descriptor_counter_{3};

	std::unordered_map<std::string, std::string> envvars_;

	int32_t leader_pid_{-1};

	friend OS;
};
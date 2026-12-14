#pragma once

#include "proc_types.h"

#include <coroutine>
#include <memory>

class Proc;
class ProcSignalAwaiter
{
public:

	explicit ProcSignalAwaiter(const Proc* proc);
	ProcSignalAwaiter(const ProcSignalAwaiter&) = delete;
	ProcSignalAwaiter& operator=(const ProcSignalAwaiter&) = delete;
	ProcSignalAwaiter(ProcSignalAwaiter&& other) noexcept;
	ProcSignalAwaiter& operator=(ProcSignalAwaiter&&) = delete;

	~ProcSignalAwaiter();

	bool await_ready() const { return false; }
	bool await_suspend(std::coroutine_handle<> h);
	SignalType await_resume() const;
	void cancel();

private:
	struct State;
	void cancel_impl(bool resume_continuation);

	const Proc* proc_{nullptr};
	std::shared_ptr<State> state_;

};
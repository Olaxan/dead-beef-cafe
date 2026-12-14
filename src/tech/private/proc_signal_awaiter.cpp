#include "proc_signal_awaiter.h"

#include "proc.h"

#include <mutex>
#include <utility>

struct ProcSignalAwaiter::State
{
	std::mutex mutex;
	std::coroutine_handle<> continuation;
	SignalCallbackId callback_id{};
	SignalType signal{};
	bool active{false};
	bool cancelled{false};
	bool registered{false};
};

ProcSignalAwaiter::ProcSignalAwaiter(const Proc* proc)
	: proc_(proc), state_(std::make_shared<State>()) {}

ProcSignalAwaiter::ProcSignalAwaiter(ProcSignalAwaiter&& other) noexcept
	: proc_(std::exchange(other.proc_, nullptr)), state_(std::move(other.state_)) {}

ProcSignalAwaiter::~ProcSignalAwaiter()
{
	cancel_impl(false);
}

bool ProcSignalAwaiter::await_suspend(std::coroutine_handle<> h)
{
	assert(proc_);

	const Proc* proc = proc_;
	auto state = state_;
	{
		std::lock_guard lock(state->mutex);
		if (state->cancelled)
			return false;

		state->continuation = h;
		state->active = true;
	}

	const SignalCallbackId id = proc->add_signal_callback([state](SignalType sig)
	{
		std::coroutine_handle<> continuation;
		{
			std::lock_guard lock(state->mutex);
			if (!state->active)
				return;

			state->signal = sig;
			state->active = false;
			state->registered = false;
			continuation = state->continuation;
		}

		if (continuation)
			continuation.resume();
	});

	bool remove_callback = false;
	{
		std::lock_guard lock(state->mutex);
		if (state->active)
		{
			state->callback_id = id;
			state->registered = true;
		}
		else
		{
			remove_callback = true;
		}
	}

	if (remove_callback)
		proc->remove_signal_callback(id);

	return true;
}

SignalType ProcSignalAwaiter::await_resume() const
{
	std::lock_guard lock(state_->mutex);
	return state_->signal;
}

void ProcSignalAwaiter::cancel()
{
	cancel_impl(true);
}

void ProcSignalAwaiter::cancel_impl(bool resume_continuation)
{
	if (!state_)
		return;

	auto state = state_;
	std::coroutine_handle<> continuation;
	SignalCallbackId callback_id{};
	bool remove_callback = false;
	{
		std::lock_guard lock(state->mutex);
		state->cancelled = true;
		if (state->active)
		{
			state->active = false;
			continuation = state->continuation;
		}
		if (state->registered)
		{
			state->registered = false;
			callback_id = state->callback_id;
			remove_callback = true;
		}
	}

	if (remove_callback)
		proc_->remove_signal_callback(callback_id);

	if (resume_continuation && continuation)
		continuation.resume();
}
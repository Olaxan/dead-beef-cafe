#pragma once

#include <algorithm>
#include <coroutine>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <utility>
#include <vector>

template<typename T>
using MessageCallbackFn = std::function<void(const T&)>;

template<typename T>
using MessageCallbackList = std::vector<MessageCallbackFn<T>>;

template<typename T>
struct MessageQueueAwaiter;

template<typename T>
class MessageQueue
{
	struct Callback
	{
		uint64_t id;
		MessageCallbackFn<T> fn;
	};

	struct State
	{
		std::deque<T> queue;
		std::mutex mutex;
		std::vector<Callback> callbacks;
		uint64_t next_callback_id{0};
	};

	friend struct MessageQueueAwaiter<T>;

public:
	MessageQueue() = default;
	MessageQueue(const MessageQueue&) = delete;
	MessageQueue& operator=(const MessageQueue&) = delete;
	MessageQueue(MessageQueue&&) = delete;
	MessageQueue& operator=(MessageQueue&&) = delete;

	~MessageQueue()
	{
		broadcast_clear(T{});
	}

	void push(T&& message)
	{
		MessageCallbackList<T> callbacks;
		{
			std::lock_guard<std::mutex> lock(state_->mutex);
			if (state_->callbacks.empty())
			{
				state_->queue.emplace_back(std::move(message));
				return;
			}

			take_callbacks(callbacks);
		}

		for (auto& callback : callbacks)
			callback(message);
	}

	std::optional<T> pop()
	{
		std::lock_guard<std::mutex> lock(state_->mutex);
		if (state_->queue.empty())
			return std::nullopt;

		T message = state_->queue.front();
		state_->queue.pop_front();
		return message;
	}

	std::optional<T> peek() const
	{
		std::lock_guard<std::mutex> lock(state_->mutex);
		if (state_->queue.empty())
			return std::nullopt;

		return state_->queue.front();
	}

	MessageQueueAwaiter<T> async_pop()
	{
		return MessageQueueAwaiter<T>(state_);
	}

	bool empty() const
	{
		std::lock_guard<std::mutex> lock(state_->mutex);
		return state_->queue.empty();
	}

	std::deque<T> copy()
	{
		std::lock_guard<std::mutex> lock(state_->mutex);
		return std::deque<T>(state_->queue);
	}

	std::deque<T> copy_clear()
	{
		std::lock_guard<std::mutex> lock(state_->mutex);
		std::deque<T> copy(state_->queue);
		state_->queue.clear();
		return copy;
	}

	void broadcast_clear(const T&& message)
	{
		MessageCallbackList<T> callbacks;
		{
			std::lock_guard<std::mutex> lock(state_->mutex);
			take_callbacks(callbacks);
		}

		for (auto& callback : callbacks)
			callback(message);
	}

private:
	void take_callbacks(MessageCallbackList<T>& callbacks)
	{
		callbacks.reserve(state_->callbacks.size());
		for (auto& entry : state_->callbacks)
			callbacks.emplace_back(std::move(entry.fn));
		state_->callbacks.clear();
	}

	std::shared_ptr<State> state_{std::make_shared<State>()};
};

template<typename T>
struct MessageQueueAwaiter
{
	using OwningQueue = MessageQueue<T>;
	using QueueState = typename OwningQueue::State;

	struct AwaiterState
	{
		explicit AwaiterState(std::shared_ptr<QueueState> queue_state)
			: queue(std::move(queue_state)) { }

		std::shared_ptr<QueueState> queue;
		std::mutex mutex;
		std::condition_variable dispatch_complete;
		std::optional<T> next;
		std::coroutine_handle<> continuation;
		uint64_t callback_id{0};
		bool registered{false};
		bool active{true};
		bool dispatching{false};
		std::thread::id dispatch_thread;
	};

	explicit MessageQueueAwaiter(std::shared_ptr<QueueState> owner)
		: state_(std::make_shared<AwaiterState>(std::move(owner))) { }

	MessageQueueAwaiter(const MessageQueueAwaiter&) = delete;
	MessageQueueAwaiter& operator=(const MessageQueueAwaiter&) = delete;

	MessageQueueAwaiter(MessageQueueAwaiter&& other) noexcept
		: state_(std::move(other.state_)) { }

	MessageQueueAwaiter& operator=(MessageQueueAwaiter&& other)
	{
		if (this != &other)
		{
			cancel_impl(true);
			state_ = std::move(other.state_);
		}
		return *this;
	}

	~MessageQueueAwaiter()
	{
		cancel_impl(false);
	}

	bool await_ready()
	{
		state_->next = pop();
		return state_->next.has_value();
	}

	bool await_suspend(std::coroutine_handle<> continuation)
	{
		auto awaiter_state = state_;
		{
			std::lock_guard<std::mutex> lock(awaiter_state->mutex);
			awaiter_state->continuation = continuation;
			awaiter_state->active = true;
		}

		auto queue_state = awaiter_state->queue;
		std::lock_guard<std::mutex> queue_lock(queue_state->mutex);
		if (!queue_state->queue.empty())
		{
			std::lock_guard<std::mutex> awaiter_lock(awaiter_state->mutex);
			awaiter_state->next = queue_state->queue.front();
			queue_state->queue.pop_front();
			awaiter_state->continuation = nullptr;
			awaiter_state->active = false;
			return false;
		}

		const uint64_t id = ++queue_state->next_callback_id;
		std::weak_ptr<AwaiterState> weak_state = awaiter_state;
		queue_state->callbacks.push_back(typename OwningQueue::Callback
		{
			id,
			[weak_state](const T& message)
			{
				auto state = weak_state.lock();
				if (!state)
					return;

				std::coroutine_handle<> continuation;
				{
					std::lock_guard<std::mutex> lock(state->mutex);
					if (!state->active)
						return;

					state->next = message;
					state->active = false;
					state->registered = false;
					continuation = std::exchange(state->continuation, nullptr);
					if (continuation)
					{
						state->dispatching = true;
						state->dispatch_thread = std::this_thread::get_id();
					}
				}

				if (continuation)
				{
					continuation.resume();
					{
						std::lock_guard<std::mutex> lock(state->mutex);
						state->dispatching = false;
						state->dispatch_thread = {};
					}
					state->dispatch_complete.notify_all();
				}
			}
		});

		{
			std::lock_guard<std::mutex> awaiter_lock(awaiter_state->mutex);
			awaiter_state->callback_id = id;
			awaiter_state->registered = true;
		}
		return true;
	}

	T await_resume()
	{
		return state_->next.value();
	}

	void cancel()
	{
		cancel_impl(true);
	}

private:
	void cancel_impl(bool resume_continuation)
	{
		if (!state_)
			return;

		uint64_t callback_id = 0;
		bool remove_callback = false;
		std::coroutine_handle<> continuation;
		{
			std::unique_lock<std::mutex> lock(state_->mutex);
			state_->active = false;
			continuation = std::exchange(state_->continuation, nullptr);
			if (state_->registered)
			{
				state_->registered = false;
				callback_id = state_->callback_id;
				remove_callback = true;
			}

			if (state_->dispatching && state_->dispatch_thread != std::this_thread::get_id())
			{
				state_->dispatch_complete.wait(lock, [this]
				{
					return !state_->dispatching;
				});
			}
		}

		if (remove_callback)
		{
			std::lock_guard<std::mutex> lock(state_->queue->mutex);
			auto& callbacks = state_->queue->callbacks;
			auto it = std::find_if(callbacks.begin(), callbacks.end(),
				[callback_id](const typename OwningQueue::Callback& callback)
				{
					return callback.id == callback_id;
				});
			if (it != callbacks.end())
				callbacks.erase(it);
		}

		if (resume_continuation && continuation)
			continuation.resume();
	}

private:
	std::optional<T> pop()
	{
		std::lock_guard<std::mutex> lock(state_->queue->mutex);
		if (state_->queue->queue.empty())
			return std::nullopt;

		T message = state_->queue->queue.front();
		state_->queue->queue.pop_front();
		return message;
	}

	std::shared_ptr<AwaiterState> state_;
};

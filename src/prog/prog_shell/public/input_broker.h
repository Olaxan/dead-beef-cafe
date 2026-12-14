#pragma once

#include "os.h"
#include "race_awaiter.h"
#include "sync_awaiter.h"
#include "sync_awaiter_dynamic.h"

#include <csignal>
#include <string>
#include <vector>
#include <print>
#include <chrono>
#include <format>
#include <ranges>
#include <array>
#include <functional>
#include <algorithm>
#include <atomic>
#include <memory>

class ShellInputBroker
{
	enum class PumpEvent
	{
		ReadRequested,
		PipelineStarted,
		Stop
	};

public:

	explicit ShellInputBroker(Proc& proc);
	~ShellInputBroker();

	void set_pipeline_active(bool active);

	Task<ReadResult> read_pipeline(Proc& reader_proc);

	bool available() const;

private:

	Task<ReadResult> read_command_input(Proc& reader_proc);

	static Task<ReadResult> invoke_reader(std::shared_ptr<ReaderFn> reader, Proc& reader_proc);
	static Task<ReadResult> read_upstream(std::shared_ptr<ReaderFn> reader, Proc* reader_proc, Proc* host);

	Task<int32_t> pump_input();

private:

	Proc& proc_;
	std::shared_ptr<ReaderFn> upstream_reader_;
	MessageQueue<ReadResult> command_input_;
	MessageQueue<ReadResult> pipeline_input_;
	MessageQueue<PumpEvent> events_;
	MessageQueue<bool> stop_;
	std::atomic_bool pipeline_active_{false};
	std::atomic_bool source_read_pending_{false};
	std::atomic_bool stopping_{false};
	std::optional<Task<int32_t>> pump_;
};
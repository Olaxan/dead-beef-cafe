#include "input_broker.h"

#include "proc_types.h"

#include <csignal>
#include <vector>
#include <ranges>
#include <functional>
#include <algorithm>
#include <atomic>
#include <memory>

ShellInputBroker::ShellInputBroker(Proc& proc) : proc_(proc)
{
	ReaderFn upstream_reader = proc_.exchange_reader(ReaderFn{});

	if (upstream_reader)
	{
		upstream_reader_ = std::make_shared<ReaderFn>(std::move(upstream_reader));
	}

	if (upstream_reader_ || proc_.host)
	{
		proc_.set_reader([this](Proc& rproc) -> Task<ReadResult>
		{
			return read_command_input(rproc);
		});
		pump_.emplace(pump_input());
	}
}

ShellInputBroker::~ShellInputBroker()
{
	stopping_.store(true);

	if (pump_)
	{
		events_.push(PumpEvent::Stop);
		stop_.push(true);
	}

	ReaderFn restored_reader;
	if (upstream_reader_)
	{
		restored_reader = [reader = upstream_reader_](Proc& rproc) -> Task<ReadResult>
		{
			return invoke_reader(reader, rproc);
		};
	}

	proc_.exchange_reader(std::move(restored_reader));

	if (pump_ && pump_->handle && pump_->is_done())
	{
		pump_->handle.destroy();
		pump_->handle = nullptr;
	}
}

bool ShellInputBroker::available() const
{
	return pump_.has_value();
}

void ShellInputBroker::set_pipeline_active(bool active)
{
	if (active)
	{
		pipeline_input_.copy_clear();
	}

	pipeline_active_.store(active);

	if (active && pump_)
	{
		events_.push(PumpEvent::PipelineStarted);
	}
	else if (not active)
	{
		pipeline_input_.copy_clear();
	}
}

Task<ReadResult> ShellInputBroker::read_pipeline(Proc& reader_proc)
{
	auto res = co_await when_any(pipeline_input_.async_pop(), reader_proc.await_signal());
	if (res.index == 0)
	{
		co_return std::get<1>(res.value);
	}
	co_return std::unexpected{std::error_condition{EINTR, std::generic_category()}};
}

Task<ReadResult> ShellInputBroker::read_command_input(Proc& reader_proc)
{
	if (not pipeline_active_.load() && not source_read_pending_.load())
	{
		events_.push(PumpEvent::ReadRequested);
	}

	auto res = co_await when_any(command_input_.async_pop(), reader_proc.await_signal());
	if (res.index == 0)
	{
		co_return std::get<1>(res.value);
	}

	co_return std::unexpected{std::error_condition{EINTR, std::generic_category()}};
}

Task<ReadResult> ShellInputBroker::invoke_reader(std::shared_ptr<ReaderFn> reader, Proc& reader_proc)
{
	co_return (co_await (*reader)(reader_proc));
}

Task<ReadResult> ShellInputBroker::read_upstream(std::shared_ptr<ReaderFn> reader, Proc* reader_proc, Proc* host)
{
	if (reader)
		co_return (co_await invoke_reader(std::move(reader), *reader_proc));

	if (host)
		co_return (co_await host->read());

	co_return std::unexpected{std::error_condition{ENOSYS, std::generic_category()}};
}

Task<int32_t> ShellInputBroker::pump_input()
{
	while (not stopping_.load())
	{
		if (not pipeline_active_.load())
		{
			PumpEvent event = co_await events_.async_pop();
			if (event == PumpEvent::Stop || stopping_.load())
			{
				co_return 0;
			}

			if (event == PumpEvent::PipelineStarted && not pipeline_active_.load())
			{
				continue;
			}
		}

		if (stopping_.load())
			co_return 0;

		source_read_pending_.store(true);
		auto input = co_await when_any(read_upstream(upstream_reader_, &proc_, proc_.host), stop_.async_pop());
		if (input.index != 0)
		{
			source_read_pending_.store(false);
			co_return 0;
		}

		ReadResult result = std::get<1>(input.value);
		if (result && pipeline_active_.load() && result->find(EOT) != std::string::npos)
		{
			// Child signal callbacks may resume the shell before signal_children returns.
			source_read_pending_.store(false);
			set_pipeline_active(false);
			proc_.signal_children(SIGTERM);
			continue;
		}

		source_read_pending_.store(false);
		bool failed = not result;

		if (pipeline_active_.load())
		{
			pipeline_input_.push(std::move(result));

			if (not pipeline_active_.load())
			{
				pipeline_input_.copy_clear();
			}
		}
		else
		{
			command_input_.push(std::move(result));
		}

		if (failed) co_return 0;
	}

	co_return 0;
}
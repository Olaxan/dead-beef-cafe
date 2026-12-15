#include "prog_basic.h"

#include "net_types.h"
#include "filesystem.h"

#include <unicode/utypes.h>
#include <unicode/ucol.h>
#include <unicode/usearch.h>
#include <unicode/ustring.h>
#include <unicode/ustream.h>
#include <unicode/brkiter.h>

#include <string>
#include <vector>
#include <print>
#include <chrono>
#include <format>


ProcessTask Programs::CmdBoot(Proc& proc, std::vector<std::string> args)
{
	OS& os = *proc.owning_os;
	FileSystem* fs = os.get_filesystem();

	if (fs == nullptr)
	{
		proc.errln("No filesystem!");
		co_return 1;
	}

	if (DeviceState state = os.get_state(); state != DeviceState::PoweredOff)
	{
		proc.warnln("Invalid boot state '{}'.", DeviceUtils::get_state_name(state));
		co_return 1;
	}

	proc.putln("Sending wake-on-LAN request to {0}...", os.get_hostname());
	
	co_await os.wait(2.f);

	os.set_state(DeviceState::PoweredOn);

	co_return 0;
}

ProcessTask Programs::CmdShutdown(Proc& proc, std::vector<std::string> args)
{
	OS* os = proc.owning_os;
	assert(os);

	std::vector<std::pair<int32_t, std::string>> running;
	os->get_processes([&running](const Proc& process)
	{
		running.emplace_back(process.get_pid(), process.get_name());
	});

	for (auto&& [pid, name] : running)
	{
		if (pid == proc.get_pid())
			continue;
	
		proc.putln("Stopping '{}' ({})...", name, pid);
		co_await proc.wait(.5f);
		
		os->kill_process(pid);

		if (pid == proc.get_leader_pid())
			continue;
	
		std::size_t attempts{0};
		while(os->process_is_running(pid))
		{
			co_await proc.wait(1.f);
			proc.putln("{}: awaiting process exit ({}).", name, attempts);
			if (++attempts > 10)
			{
				proc.errln("shutdown: failed to stop process.");
				co_return 1;
			}
		}
	}

	proc.putln("Executing ACPI shutdown handler:");
	
	os->shutdown_os();

	co_return 0;
}
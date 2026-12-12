#include "bios.h"

#include "os.h"
#include "proc.h"

ProcessTask Programs::SysStart(Proc& proc, std::vector<std::string> args)
{
	OS* os = proc.owning_os;
	assert(os);
	
	co_await proc.sys.exec("sbin/netrx", {"netrx"}, ExecParams
	{
		.run_in_background = true
	});
	
	co_await proc.sys.exec("sbin/nettx", {"nettx"}, ExecParams
	{
		.run_in_background = true
	});
	
	co_await proc.sys.exec("bin/ssh", {"ssh"}, ExecParams
	{
		.run_in_background = true
	});

	proc.detach_children();

	os->set_state(DeviceState::PoweredOn);

	co_return 0;
}

ProcessTask Programs::SysStop(Proc& proc, std::vector<std::string> args)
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
	
		os->kill_process(pid);
	
		while(os->process_is_running(pid))
		{
			co_await proc.wait(1.f);
		}
	}

	os->set_state(DeviceState::PoweredOff);

	co_return 0;
}

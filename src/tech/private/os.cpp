#include "os.h"

#include "host.h"
#include "proc.h"
#include "filesystem.h"

#include "bios.h"

#include "game_srv.h"
#include "timer_base.h"

#include "proto/host.pb.h"
#include "proto/files.pb.h"

#include <sstream>
#include <string>
#include <coroutine>
#include <chrono>
#include <iostream>
#include <print>
#include <unordered_set>

#include <signal.h>

OS::OS() = default;
OS::~OS() = default;

void OS::setup(GameServices serv, HostContext ctx)
{
    services_ = std::move(serv);
    context_ = std::move(ctx);
}

void OS::start_os()
{
    if (state_ == DeviceState::PoweredOn || state_ == DeviceState::Starting)
        return;

    state_ = DeviceState::Starting;
    run_process(Programs::SysStart, {"init"});
}

void OS::shutdown_os()
{
    if (state_ == DeviceState::PoweredOff || state_ == DeviceState::Stopping)
        return;

    state_ = DeviceState::Stopping;
    run_process(Programs::SysStop, {"stop"});
}

std::string_view OS::get_hostname() const
{
	return hostname_;
}

Proc* OS::create_process(CreateProcessParams&& params)
{
    /* Here, we create the process object, which will hold data for the running process. 
    The process function itself, however, is not run yet. */
    int32_t pid = ++pid_counter_;

    auto [iproc, success] = processes_.try_emplace(pid, std::make_unique<Proc>(pid, this));

    if (!success)
        return nullptr;

    Proc* proc = iproc->second.get();

    proc->set_uid(params.uid);
    proc->set_gid(params.gid);
    proc->set_tty(params.tty);

    /* Run invoker, if set. */
    if (params.invoke)
    {
        params.invoke(proc);
    }

    /* Setup writer, if none is set (eg. by invoker). */
    if (proc->writer_ == nullptr && params.writer)
    {
        proc->set_writer(std::move(params.writer));
    }

    /* Setup writer, if none is set (eg. by invoker). */
    if (proc->reader_ == nullptr && params.reader)
    {
        proc->set_reader(std::move(params.reader));
    }

    /* Setup leader, if specified. */
    if (auto ihost = processes_.find(params.leader_id); ihost != processes_.end())
    {
        Proc* leader = ihost->second.get();
        proc->set_leader(leader);
    }

    /* Fork fd:s, if fork is specified. */
    if (auto ifork = processes_.find(params.fork_pid); ifork != processes_.end())
    {
        proc->copy_descriptors_from(*ifork->second.get());
    }

    return proc;
}

void OS::kill_process(int32_t pid)
{
    if (auto it = processes_.find(pid); it != processes_.end())
    {
        Proc* proc = it->second.get();
        proc->signal(SIGTERM);
    }
}

void OS::dispatch_signal(Proc& proc, SignalType sig)
{
    ++signal_dispatch_depth_;
    proc.signal_impl(sig);
    finish_signal_dispatch();
}

void OS::finish_signal_dispatch()
{
    assert(signal_dispatch_depth_ > 0);
    if (--signal_dispatch_depth_ != 0)
        return;

    auto pending_reaps = std::move(pending_process_reaps_);
    pending_process_reaps_.clear();
    for (int32_t pid : pending_reaps)
        processes_.erase(pid);
}

void OS::reap_process(int32_t pid)
{
    if (signal_dispatch_depth_ > 0)
        pending_process_reaps_.insert(pid);
    else
        processes_.erase(pid);
}

EagerTask<int32_t> OS::run_process(ProcessFn program, std::vector<std::string> args, CreateProcessParams&& params)
{
    Proc* proc = create_process(std::forward<CreateProcessParams>(params));
    int32_t pid = proc->get_pid();

    if (proc == nullptr)
        co_return 1;
        
    /* Now we actually run (and await) the process. */
    proc->enter();
    int32_t ret = co_await proc->await_dispatch(program, std::move(args));
    proc->exit();

    reap_process(pid);
    co_return ret;
}

int32_t OS::create_sid()
{
    return ++pid_counter_;
}

void OS::get_processes(std::function<void(const Proc&)> reader) const
{
    for (const auto& [pid, proc] : processes_)
        std::invoke(reader, *proc);
}

bool OS::process_is_running(int32_t pid) const
{
	return processes_.contains(pid);
}

FileSystem* OS::get_filesystem()
{
	return &fs_;
}

UsersManager* OS::get_users_manager()
{
	return &users_;
}

SessionManager* OS::get_session_manager()
{
	return &sess_;
}

NetManager* OS::get_network_manager()
{
	return &net_;
}

GameServices& OS::get_services()
{
	return services_;
}

HostContext& OS::get_context()
{
	return context_;
}

IAudioBase* OS::get_audio()
{
    assert(services_.audio);
    return services_.audio;
}

TimerAwaiter OS::wait(float seconds)
{
    assert(services_.timers);
	return services_.timers->wait(seconds);
}

void OS::schedule(float seconds, SchedulerFn callback)
{
    assert(services_.timers);
    services_.timers->set_timer(seconds, callback);
}

bool OS::serialize(world::Host* to)
{
    to->set_hostname(std::string(get_hostname()));
    to->set_addr(net_.get_primary_ip().data_str());

	world::FileSystem* to_fs = to->mutable_files();
    if (FileSystem* fs = get_filesystem())
        fs->serialize(to_fs);

	return true;
}

bool OS::deserialize(const world::Host& from)
{
    hostname_ = from.hostname();
    // Set Ip

    const world::FileSystem& from_fs = from.files();
    if (FileSystem* fs = get_filesystem())
        fs->deserialize(from_fs);

	return true;
}

// run_process(Programs::SrvNetTx, {"nettx"}, {});
// run_process(Programs::SrvNetRx, {"netrx"}, {});
// run_process(Programs::SrvNetArp, {"netarp"}, {});
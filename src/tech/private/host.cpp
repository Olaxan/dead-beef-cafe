#include "host.h"

#include "game_srv.h"
#include "task.h"
#include "proc.h"
#include "file.h"
#include "filesystem.h"
#include "os.h"

#include "proto/host.pb.h"

#include <optional>
#include <sstream>
#include <string>
#include <iostream>
#include <chrono>



Host::Host(std::string hostname)
    : hostname_(hostname) { }

Host::~Host() = default;

void Host::setup(GameServices services, HostContext context)
{
    if (os_)
    {
        os_->setup(services, context);
    }

    services_ = std::move(services);
    context_ = std::move(context);
}

OS& Host::get_os()
{
	return *os_;
}

bool Host::start_host()
{
    if (state_ != DeviceState::PoweredOff)
        return false;

    state_ = DeviceState::Starting;

    if (os_)
    {
        os_->start_os();
    }
    else
    {
        std::println("Warning: Host {} has no OS.", context_.uid);
    }

    state_ = DeviceState::PoweredOn;

    return true;
}

bool Host::shutdown_host()
{
    if (state_ == DeviceState::PoweredOff)
        return false;

    state_ = DeviceState::PoweredOff;
    return true;
}

void Host::set_os(std::unique_ptr<OS>&& os)
{
	os_ = std::move(os);
}

bool Host::serialize(world::Host* to)
{
	return os_->serialize(to);
}

bool Host::deserialize(const world::Host& from)
{
	return os_->deserialize(from);
}

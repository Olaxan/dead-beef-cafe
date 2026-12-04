#pragma once

#include "os.h"
#include "host_context.h"

#include <vector>
#include <string>
#include <memory>

namespace world { class Host; }

struct GameServices;
struct HostContext;
struct Command;

class OS;
class World;
class File;

class Host
{
public:

	Host() = delete;
	Host(std::string hostname);
	~Host();

	void setup(GameServices services, HostContext context);

	const std::string& get_hostname() const { return hostname_; }
	OS& get_os();
	DeviceState get_state() const { return state_; }

	bool start_host();
	bool shutdown_host();

	Uid64 get_uid() const { return context_.uid; }

	void set_os(std::unique_ptr<OS>&& os);

	bool serialize(world::Host* to);
	bool deserialize(const world::Host& from);

private:
	
	GameServices services_;
	HostContext context_;

	std::string hostname_ = {};
	std::unique_ptr<OS> os_{nullptr};
	DeviceState state_{DeviceState::PoweredOff};

};
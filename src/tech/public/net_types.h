#pragma once

#include "msg_queue.h"
#include "addr.h"
#include "uid64.h"

#include "proto/ip_packet.pb.h"
#include "proto/tcp_packet.pb.h"
#include "proto/dataframe.pb.h"

#include <cstdint>
#include <memory>
#include <coroutine>
#include <functional>
#include <optional>
#include <print>
#include <tuple>

#define MAC_BROADCAST uint64_t(-1)

class NIC;
class NetManager;
class SocketFile;

using NetQueue = MessageQueue<ip::IpPackage>;
using FrameQueue = MessageQueue<ip::DataFrame>;
using NetMessageAwaiter = MessageQueueAwaiter<ip::IpPackage>;
using NetFrameAwaiter = MessageQueueAwaiter<ip::DataFrame>;

using OpenSocketHandle = int64_t;
using OpenSocketPair = std::pair<OpenSocketHandle, struct OpenSocketEntry*>;

enum class SocketType
{
	Stream,
	Datagram,
	Raw
};

struct OpenSocketEntry
{
	OpenSocketHandle handle{-1};
	int32_t instances{0};

	SocketType type{SocketType::Raw};

	NetQueue rx_queue{};
	NetQueue tx_queue{};

	AddressPair local_endpoint{};
	AddressPair remote_endpoint{};

	std::set<AddressTuple> sessions{};
	std::optional<AddressPair> binding{};

	bool open{false};
	bool listen{false};
};

using NetReadResult = std::expected<std::string, std::error_condition>;
using NetReadResultIp = std::expected<ip::IpPackage, std::error_condition>;
using NetReadResultTcp = std::expected<ip::TcpPacket, std::error_condition>;
using NetReadResultFrame = std::expected<ip::DataFrame, std::error_condition>;

enum class RouteType
{
	Static,
	Dynamic
};

struct RoutingTableEntry
{
	Address6 address{};
	uint8_t prefix{64};

	Address6 via{};
	RouteType type{RouteType::Static};
};
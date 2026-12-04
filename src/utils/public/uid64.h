#pragma once

#include <array>
#include <string>
#include <vector>
#include <sstream>
#include <iomanip>
#include <stdexcept>
#include <algorithm>

#include <format>

#include <random>
#include <sstream>
#include <iomanip>
#include <array>
#include <string>
#include <istream>
#include <string_view>
#include <expected>
#include <ranges>


class Uid64 
{
public:

	union
	{
		std::array<uint8_t, 8> bytes{};
		uint64_t num;
	};

	Uid64() = default;

	Uid64(uint64_t num) 
		: num(num) { }

    Uid64(std::array<uint8_t, 8>&& bytes) 
		: bytes(std::move(bytes)) { }

	auto operator<=>(const Uid64& other) const 
	{
        return num <=> other.num;
    }

    bool operator==(const Uid64& other) const 
	{
        return this->num == other.num;
    }

    static std::expected<Uid64, std::invalid_argument> try_parse(std::string_view address);
};


template<>
struct std::formatter<Uid64> : std::formatter<std::string> 
{
    auto format(const Uid64& addr, auto& ctx) const
	{
        std::ostringstream oss;
        for (size_t i = 0; i < 8; i += 2) 
		{
            uint16_t segment = (addr.bytes[i] << 8) | addr.bytes[i + 1];
            oss << std::hex << std::setw(4) << std::setfill('0') << segment;
            if (i < 6) oss << ":";
        }

        return std::formatter<std::string>::format(oss.str(), ctx);
    }
};


template <>
struct std::hash<Uid64>
{
  	std::size_t operator()(const Uid64& k) const
	{
    	return std::hash<uint64_t>()(k.num);
	}
};

class Uid64Generator 
{
public:

    static Uid64 generate() 
	{
		Uid64 out;
        std::array<uint8_t, 8>& bytes = out.bytes;
        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_int_distribution<> dis(0, 255);

        for (auto& byte : bytes) {
            byte = static_cast<uint8_t>(dis(gen));
        }

		return out;
    }
};
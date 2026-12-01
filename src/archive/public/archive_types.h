#pragma once

#include "uid64.h"

#include <string>
#include <cstdint>
#include <compare>

using SourceIdx = int64_t;

struct ArHandle
{
	ArHandle() = default;

	ArHandle(Uid64 archive, SourceIdx h)
	: archive_id(archive), index(h) { }

	Uid64 archive_id{0};
	SourceIdx index{-1};
	auto operator <=> (const ArHandle&) const = default;

	bool is_valid() const
	{
		return index != -1;
	}
};

template <>
struct std::hash<ArHandle>
{
  	std::size_t operator()(const ArHandle& k) const
	{
    	return std::hash<Uid64>()(k.archive_id) ^ std::hash<uint64_t>()(k.index);
	}
};

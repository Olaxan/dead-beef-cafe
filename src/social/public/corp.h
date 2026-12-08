#pragma once

#include <cstdint>
#include <string>

struct CorpId
{
	int32_t h{-1};
	auto operator <=> (const CorpId&) const = default;
};

template <>
struct std::hash<CorpId>
{
  	std::size_t operator()(const CorpId& k) const
	{
    	return std::hash<int32_t>()(k.h);
	}
};

struct Corp
{
	std::string name{"Business"};
};
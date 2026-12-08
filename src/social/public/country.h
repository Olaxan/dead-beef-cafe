#pragma once

#include <cstdint>
#include <string>

struct CountryId
{
	int32_t h{-1};
	auto operator <=> (const CountryId&) const = default;
};

template <>
struct std::hash<CountryId>
{
  	std::size_t operator()(const CountryId& k) const
	{
    	return std::hash<int32_t>()(k.h);
	}
};

struct Country
{
	std::string name{"Unnamed Country"};
	std::string locale_tag;
	std::string lang_tag;
};

#pragma once

#include "interval.h"

#include <random>
#include <concepts>
#include <cassert>
#include <span>

#include <iso646.h>

class GenerationRandom
{
public:

	GenerationRandom();
	GenerationRandom(std::uint32_t seed);

	template<std::integral T>
	T get_between(T lo, T hi);

	template<std::integral T>
	T get_between(const Interval<T>& span);

	template<typename T>
	const T& get_from(std::span<const T> vec);

protected:

	std::mt19937 gen_;

};

template<std::integral T>
inline T GenerationRandom::get_between(T lo, T hi)
{
	assert(lo < hi && "Invalid random range.");

	if (lo == 0 && hi == 0)
		return 0;

	std::uniform_int_distribution<T> dist{lo, hi};
	return dist(gen_);
}

template<std::integral T>
inline T GenerationRandom::get_between(const Interval<T>& span)
{
	return get_between(span.low(), span.high());
}

template<typename T>
inline const T& GenerationRandom::get_from(std::span<const T> span)
{
	assert(span.size() > 0 && "Cannot get random element from empty span.");

	return span[get_between<std::size_t>(0, span.size() - 1)];
}

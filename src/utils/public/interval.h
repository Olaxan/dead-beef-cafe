#pragma once

#include <concepts>
#include <exception>
#include <utility>
#include <stdexcept>
#include <algorithm>
#include <cstdint>
#include <array>

#include <iso646.h>

template<typename T> requires std::totally_ordered<T> && std::movable<T>
class Interval
{
public:

	Interval() : has_value_(true), lo_(T{}), hi_(T{}) { }
	Interval(T lo, T hi) : has_value_(true), lo_(lo), hi_(hi) 
	{
		enforce_invariant();
	};
	Interval(std::initializer_list<T> init)
	{
		if (init.size() != 2) throw std::invalid_argument("interval takes two parameters");
		has_value_ = true;
		std::ranges::copy(init, arr_.begin());
		enforce_invariant();
	}
	~Interval() = default;
	Interval(Interval const&) = default;
	Interval(Interval&& z)
		: has_value_(std::exchange(z.has_value_, false)), lo_(std::move(z.lo_)), hi_(std::move(z.hi_)) { }
	Interval& operator=(Interval const&) = default;
	Interval& operator=(Interval&& z)
	{
		has_value_ = std::exchange(z.has_value_, false);
		lo_ = std::move(z.lo_);
		hi_ = std::move(z.hi_);
		return *this;
	}

	bool has_value() const { return has_value_; }
	const T& low() const { enforce_has_value(); return lo_; }
	const T& high() const { enforce_has_value(); return hi_; }

protected:

	void enforce_invariant() const
	{
		if (has_value_ && not (lo_ <= hi_)) throw std::runtime_error("invariant failed");
	}

	void enforce_has_value() const
	{
		if (not has_value_) throw std::runtime_error("get from no no-value interval");
	}

private:

	bool has_value_;
	union 
	{
		std::array<T, 2> arr_;
		struct
		{
			T lo_;
			T hi_;
		};
	};
};

using Int32Interval = Interval<int32_t>;
using UInt32Interval = Interval<uint32_t>;
using FloatInterval = Interval<float>;
using SizeInterval = Interval<std::size_t>;
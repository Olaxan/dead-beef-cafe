#pragma once

#include <algorithm>
#include <cstddef>
#include <random>
#include <ranges>
#include <string>
#include <string_view>

using namespace std::string_view_literals;

template<typename URBG = std::mt19937>
class RandChars
{
public:
	using seed_type = typename URBG::result_type;

	RandChars()
		: rand_(make_engine()) { }

	explicit RandChars(seed_type seed)
		: rand_(seed) { }

	void seed(seed_type seed)
	{
		rand_.seed(seed);
	}

	void reseed()
	{
		rand_ = make_engine();
	}

	std::string get(std::size_t length)
	{
		std::string result(length, '\0');
		std::uniform_int_distribution<std::size_t> distribution{0, charset_.size() - 1};

		std::ranges::generate(result, [&]() 
		{
			return charset_[distribution(rand_)];
		});

		return result;
	}

	std::string operator ()(std::size_t length)
	{
		return get(length);
	}

private:

	static URBG make_engine()
	{
		std::random_device random_device;
		std::seed_seq seed{
			random_device(),
			random_device(),
			random_device(),
			random_device()
		};
		URBG engine;
		engine.seed(seed);
		return engine;
	}

	URBG rand_;
	
	static constexpr std::string_view charset_ =
		"0123456789"
		"ABCDEFGHIJKLMNOPQRSTUVWXYZ"
		"abcdefghijklmnopqrstuvwxyz"sv;
};
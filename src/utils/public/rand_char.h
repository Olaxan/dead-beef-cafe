#pragma once

#include <algorithm>
#include <cstddef>
#include <random>
#include <ranges>
#include <string>
#include <string_view>
#include <type_traits>

using namespace std::string_view_literals;

template<typename URBG = std::mt19937, typename String = std::string>
class RandChars
{
public:
	using seed_type = typename URBG::result_type;
	using char_type = typename String::value_type;

	static_assert(std::is_same_v<char_type, char> || std::is_same_v<char_type, char8_t>,
		"RandChars supports std::string and std::u8string character types");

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

	String get(std::size_t length)
	{
		String result(length, char_type{});
		std::uniform_int_distribution<std::size_t> distribution{0, charset_.size() - 1};

		std::ranges::generate(result, [&]() 
		{
			return charset_[distribution(rand_)];
		});

		return result;
	}

	String operator ()(std::size_t length)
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
	
	static constexpr std::basic_string_view<char_type> make_charset()
	{
		if constexpr (std::is_same_v<char_type, char8_t>)
		{
			return u8"0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz"sv;
		}
		else
		{
			return "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz"sv;
		}
	}

	static constexpr auto charset_ = make_charset();
};
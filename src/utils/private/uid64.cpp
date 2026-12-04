#include "uid64.h"

std::istream& operator>>(std::istream& in, Uid64& out) 
{
    std::string value;
    in >> value;
    if (auto exp_parse = Uid64::try_parse(value); exp_parse.has_value())
    {
        out = *exp_parse;
    }
    else
    {
        in.setstate(std::ios::failbit);
    }
    return in;
}

void split(std::string_view str, std::vector<std::string>& out)
{
    for (auto segment : str | std::views::split(':')) 
    {
        if (!segment.empty())
            out.emplace_back(segment.begin(), segment.end());
    }
}

std::expected<Uid64, std::invalid_argument> Uid64::try_parse(std::string_view address)
{
	std::array<uint8_t, 8> bytes;
	std::vector<std::string> parts;

	size_t double_colon = address.find("::");

	if (double_colon != std::string::npos) 
	{
		std::string_view before = address.substr(0, double_colon);
		std::string_view after = address.substr(double_colon + 2);

		split(before, parts);
		size_t head_count = parts.size();
		split(after, parts);

		size_t tail_count = parts.size() - head_count;
		size_t missing = 4 - (head_count + tail_count);

		if (missing < 0)
			return std::unexpected{std::invalid_argument("Too many octets in UID64")};

		parts.insert(parts.begin() + head_count, missing, "0");
	} 
	else 
	{
		split(address, parts);
		if (parts.size() != 4)
			return std::unexpected{std::invalid_argument("Invalid UID64 format")};
	}

	for (size_t i = 0; i < parts.size(); ++i) 
	{
		uint16_t value = std::stoi(parts[i], nullptr, 16);
		bytes[i * 2] = static_cast<uint8_t>(value >> 8);
		bytes[i * 2 + 1] = static_cast<uint8_t>(value & 0xFF);
	}

	return Uid64{std::move(bytes)};
}

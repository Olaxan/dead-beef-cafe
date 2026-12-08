#pragma once

#include <optional>
#include <string>

class NameGenerator
{
public:

	std::optional<std::string> get_name() const;
};
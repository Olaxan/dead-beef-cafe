#pragma once

#include <string>
#include <vector>

struct LocaleNamePool
{
	std::vector<std::string> tags;
	std::vector<std::string> names;
};

struct GenerationLocale
{
	std::string name;
	std::string tag;
	std::string lang_code;
	std::vector<LocaleNamePool> tagged_names;
};

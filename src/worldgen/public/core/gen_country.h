#pragma once

#include "tag_mgr.h"

#include <string>
#include <string_view>

struct GenerationCountry
{
	std::string name;
	std::string locale_tag;
	std::string language_tag;
	TagManager<std::string> tagged_name_pool;
};

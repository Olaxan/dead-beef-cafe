#pragma once

#include "country.h"
#include "person.h"
#include "corp.h"
#include "uid64.h"

#include "tag_mgr.h"

#include <string_view>
#include <print>
#include <optional>

struct GenerationScope
{
	std::string_view scope_tag;
	std::string_view locale_tag;

	std::optional<CountryId> country_in_scope;
	std::optional<PersonId> person_in_scope;
	std::optional<CorpId> corp_in_scope;
	std::optional<Uid64> host_in_scope;

	TagManager<std::string> tagged_data;

	static GenerationScope make_subscope(std::string_view parent)
	{
		std::println("opening scope '{}':", parent);
		return GenerationScope{.scope_tag = parent};
	}
};
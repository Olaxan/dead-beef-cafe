#include "modules/gen_handler_country.h"

#include "core/gen_context.h"
#include "core/gen_config.h"
#include "core/gen_scope.h"

#include "core/gen_country_registry.h"

#include "country.h"
#include "world_data.h"

#include <print>

void CountryGenerator::generate(const GenerationContext& context, GenerationScope& scope)
{
	auto&& data = context.world;

	CountryId id{++id_count_};
	scope.country_in_scope = id;

	Country c{
		.name = "Sweden",
		.locale_tag = "sv-SE",
		.lang_tag = "swedish"
	};

	std::println("Generated country {}, id={}.", c.name, id.h);

	data.countries.try_emplace(id, std::move(c));

}
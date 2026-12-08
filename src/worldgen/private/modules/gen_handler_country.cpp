#include "modules/gen_handler_country.h"

#include "core/gen_context.h"
#include "core/gen_config.h"
#include "core/gen_scope.h"

#include "core/gen_country_registry.h"

#include "country.h"

#include <print>

void CountryGenerator::generate(const GenerationContext& context, GenerationScope& scope)
{
	CountryId id{++id_count_};
	scope.country_in_scope = id;

	std::println("Generated country, id={}.", id.h);
}
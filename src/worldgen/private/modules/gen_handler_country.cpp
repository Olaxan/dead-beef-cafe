#include "modules/gen_handler_country.h"

#include "core/gen_context.h"
#include "core/gen_config.h"
#include "core/gen_scope.h"
#include "core/gen_random.h"

#include "core/gen_country_registry.h"

#include "country.h"
#include "world_data.h"

#include <print>
#include <span>

void CountryGenerator::generate(const GenerationContext& context, GenerationScope& scope)
{
	auto&& data = context.world;

	CountryId id{++id_count_};
	scope.country_in_scope = id;

	if (const GenerationLocale* loc = context.countries.get_random(context.random))
	{
		Country c{
			.name = loc->name,
			.locale_tag = loc->tag,
			.lang_tag = loc->lang_code
		};

		for (auto&& pool : loc->tagged_names)
		{
			/* TODO: This is a bit iffy. */
			scope.tagged_data.add_tag_source([&pool, random = &context.random]() -> std::string
			{
				if (pool.names.empty()) return "<unnamed>";
				return random->get_from(std::span<const std::string>(pool.names));
			}, pool.tags);
		}
		
		std::println("Generated country {}, id={}.", c.name, id.h);
		data.countries.try_emplace(id, std::move(c));
	}
}

#include "modules/gen_handler_corp.h"

#include "core/gen_context.h"
#include "core/gen_config.h"
#include "core/gen_scope.h"

#include "corp.h"
#include "world_data.h"

#include <print>
#include <sstream>
#include <optional>

void CorpGenerator::generate(const GenerationContext& context, GenerationScope& scope)
{
	auto&& names = scope.tagged_data;
	auto&& data = context.world;

	CorpId id{++id_count_};
	scope.corp_in_scope = id;

	std::stringstream ss;

	if (auto prefix = names.get_one_by_tag("business_prefix"))
	{
		ss << *prefix;
	}

	if (auto suffix = names.get_one_by_tag("business_suffix"))
	{
		ss << " " << *suffix;
	}

	Corp c{
		.name = ss.str()
	};

	std::println("Generated business '{}', id={}.", c.name, id.h);
	data.corps.try_emplace(id, std::move(c));

}

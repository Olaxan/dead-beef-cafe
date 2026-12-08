#include "modules/gen_handler_person.h"

#include "core/gen_context.h"
#include "core/gen_scope.h"

#include "world_data.h"
#include "tag_provider.h"
#include "person.h"

#include <print>
#include <optional>
#include <string_view>

void PersonGenerator::generate(const GenerationContext& context, GenerationScope& scope)
{
	using namespace std::literals::string_literals;

	auto&& data = context.world;

	PersonId id{++id_count_};
	scope.person_in_scope = id;

	Person p{
		.forename = scope.tagged_data.get_one_by_tags({"person"s, "given_name"s}).value_or("Anonymous"),
		.surname = scope.tagged_data.get_one_by_tags({"person"s, "family_name"s}).value_or("Ghost"),
		.salary = 0
	};

	std::println("Generated person: {} {}, id={}.", p.forename, p.surname, id.h);

	data.people.try_emplace(id, std::move(p));

}
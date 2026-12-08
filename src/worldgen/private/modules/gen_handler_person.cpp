#include "modules/gen_handler_person.h"

#include "core/gen_context.h"
#include "core/gen_scope.h"

#include "person.h"

#include <print>
#include <optional>
#include <string_view>

void PersonGenerator::generate(const GenerationContext& context, GenerationScope& scope)
{
	PersonId id{++id_count_};
	scope.person_in_scope = id;

	std::println("Generated person, id={}.", id.h);
}
#include "modules/gen_handler_corp.h"

#include "core/gen_context.h"
#include "core/gen_config.h"
#include "core/gen_scope.h"

#include "corp.h"

#include <print>

void CorpGenerator::generate(const GenerationContext& context, GenerationScope& scope)
{
	CorpId id{++id_count_};
	scope.corp_in_scope = id;
	
	std::println("Generated business, id={}.", id.h);
}
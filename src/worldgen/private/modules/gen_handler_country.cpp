#include "modules/gen_handler_country.h"

#include "core/gen_context.h"
#include "core/gen_config.h"

#include <print>

void CountryGenerator::generate(GenerationContext& context) const
{
	GenerationConfig& cfg = context.config;
	WorldData& data = context.world;

	std::println("Generate country.");
}
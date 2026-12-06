#include "core/worldgen.h"
#include "core/gen_handler.h"
#include "core/gen_context.h"

#include <print>

void WorldGenerator::mock()
{
	GenerationConfig cfg{
		
	};
}

void WorldGenerator::generate(WorldData& world)
{
	GenerationContext ctx
	{
		.world = world,
		.config = config_,
	};

	for (auto&& step : config_.steps)
	{
		std::println("Generating '{}'.", step.name);

		if (const IGenerationHandler* handler = registry_.find(step.handler))
		{
			handler->generate(ctx);
		}
		else
		{
			std::println(std::cerr, "Unable to locate generation handler '{}'.", step.handler);
		}
	}
}

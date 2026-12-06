#include "core/worldgen.h"
#include "core/gen_handler.h"
#include "core/gen_context.h"
#include "core/gen_config.h"

#include "modules/gen_handler_corp.h"
#include "modules/gen_handler_person.h"
#include "modules/gen_handler_country.h"
#include "modules/gen_handler_host.h"

#include <print>

void WorldGenerator::mock()
{
	std::vector<GenerationStep> steps {
		{
			.name = "Country",
			.handler = "country",
			.phase = "context",
			.instances = {1, 3},
			.substeps = {
				{
					.name = "Person",
					.handler = "person",
					.phase = "context",
					.instances = {1, 3},
					.substeps = {}
				},
				{
					.name = "Business",
					.handler = "business",
					.phase = "context",
					.instances = {1, 3},
					.substeps = {}
				}
			}
		}
	};

	config_  = GenerationConfig {
		.steps = std::move(steps)
	};
}

void WorldGenerator::setup()
{
	registry_.register_handler("country", std::make_unique<CountryGenerator>());
	registry_.register_handler("person", std::make_unique<PersonGenerator>());
	registry_.register_handler("host", std::make_unique<HostGenerator>());
	registry_.register_handler("business", std::make_unique<CorpGenerator>());
}

std::size_t random_interval(const SizeInterval& i)
{
	return i.high();
}

void WorldGenerator::generate(WorldData& world)
{
	GenerationContext ctx
	{
		.world = world,
		.config = config_,
	};

	auto process_step = [&](this auto& self, const GenerationStep& step)
	{
		std::println("Generating '{}' with handler id '{}'.", step.name, step.handler);

		const IGenerationHandler* handler = registry_.find(step.handler);

		if (handler == nullptr)
		{
			std::println(std::cerr, "Unable to locate generation handler '{}'.", step.handler);
			return;
		}

		std::size_t max_inst = random_interval(step.instances);
		for (std::size_t i = 0; i < max_inst; ++i)
		{
			handler->generate(ctx);
			for (auto&& substep : step.substeps)
			{
				self(substep);
			}
		}
	};

	for (auto&& step : config_.steps)
	{
		process_step(step);
	}
}

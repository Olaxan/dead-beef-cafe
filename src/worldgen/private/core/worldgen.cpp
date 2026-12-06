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

	TagManager<std::string> swedish_names;
	swedish_names.add_tag_source([]() -> std::string {
		return "Johan";
	}, {"first_name", "prefix", "given_name"});

	swedish_names.add_tag_source([]() -> std::string {
		return "Johansson";
	}, {"last_name", "suffix", "surname"});

	countries_.add_country({
		.name = "Sweden",
		.locale_tag = "sv-SE",
		.language_tag = "swedish"
	});

	config_  = GenerationConfig {
		.steps = std::move(steps)
	};
}

void WorldGenerator::setup()
{
	handlers_.register_handler("country", std::make_unique<CountryGenerator>());
	handlers_.register_handler("person", std::make_unique<PersonGenerator>());
	handlers_.register_handler("host", std::make_unique<HostGenerator>());
	handlers_.register_handler("business", std::make_unique<CorpGenerator>());
}

void WorldGenerator::generate(WorldData& world)
{
	GenerationContext ctx
	{
		.caller_tag = "generator",
		.world = world,
		.config = config_,
		.countries = countries_
	};

	for (auto&& step : config_.steps)
	{
		process_step(step, ctx);
	}
}

std::size_t random_interval(const SizeInterval& i)
{
	return i.high();
}

void WorldGenerator::process_step(const GenerationStep& step, GenerationContext& context)
{
	std::println("Generating '{}' with handler id '{}' (called by '{}').", step.name, step.handler, context.caller_tag);

	const IGenerationHandler* handler = handlers_.find(step.handler);

	if (handler == nullptr)
	{
		std::println(std::cerr, "Unable to locate generation handler '{}'.", step.handler);
		return;
	}

	std::size_t max_inst = random_interval(step.instances);
	for (std::size_t i = 0; i < max_inst; ++i)
	{
		handler->generate(context);

		GenerationContext substep_ctx{
			.caller_tag = step.handler,
			.world = context.world,
			.config = context.config,
			.countries = context.countries
		};

		for (auto&& substep : step.substeps)
		{
			process_step(substep, substep_ctx);
		}
	}
}

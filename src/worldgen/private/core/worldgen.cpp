#include "core/worldgen.h"
#include "core/gen_handler.h"
#include "core/gen_context.h"
#include "core/gen_config.h"
#include "core/gen_scope.h"
#include "core/gen_random.h"

#include "modules/gen_handler_corp.h"
#include "modules/gen_handler_person.h"
#include "modules/gen_handler_country.h"
#include "modules/gen_handler_host.h"

#include "tag_tree.h"

#include <print>

void WorldGenerator::set_config(GenerationConfig config)
{
	config_ = std::move(config);
}

const GenerationConfig& WorldGenerator::get_config() const noexcept
{
	return config_;
}

void WorldGenerator::add_locale(GenerationLocale&& locale)
{
	countries_.add_locale(std::move(locale));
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
	using namespace std::string_view_literals;

	auto root_random = GenerationRandom{config_.seed};

	GenerationContext root_ctx
	{
		.world = world,
		.config = config_,
		.random = root_random,
		.countries = countries_
	};

	auto root_scope = GenerationScope::make_subscope("generator"sv);

	for (auto&& step : config_.steps)
	{
		process_step(step, root_ctx, root_scope);
	}
}

void WorldGenerator::process_step(const GenerationStep& step, const GenerationContext& context, GenerationScope& scope)
{
	std::println("Generating '{}', handler: '{}', scope: '{}'.", step.name, step.handler, scope.scope_tag);

	IGenerationHandler* handler = handlers_.find(step.handler);

	if (handler == nullptr)
	{
		std::println(std::cerr, "Unable to locate generation handler '{}'.", step.handler);
		return;
	}

	auto process_one = [&](GenerationScope& selected_scope)
	{
		handler->generate(context, selected_scope);

		for (const auto& substep : step.substeps)
			process_step(substep, context, selected_scope);
	};

	const auto count = context.random.get_between(step.instances);

	switch (step.scope)
	{
		case ScopeMode::Inherit:
		{
			for (std::size_t i = 0; i < count; ++i)
			{
				process_one(scope);
			}
			break;
		}
		case ScopeMode::PerModule:
		{
			auto module_scope = GenerationScope::make_subscope(step.handler);
			for (std::size_t i = 0; i < count; ++i)
			{
				process_one(module_scope);
			}
			break;
		}
		case ScopeMode::PerInstance:
		{
			for (std::size_t i = 0; i < count; ++i)
			{
				auto instance_scope = GenerationScope::make_subscope(step.handler);
				process_one(instance_scope);
			}
			break;
		}
	}
}

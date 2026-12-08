#include "worldgen_config_source.h"

#include <worldgen_spec_generated.h>
#include <worldgen_spec_bfbs_generated.h>
#include <flatbuffers/idl.h>

#include <fstream>
#include <iterator>
#include <format>
#include <algorithm>
#include <iso646.h>

namespace
{
	std::string_view enum_name(DBC::WorldGen::GenerationPhase phase)
	{
		switch (phase)
		{
			case DBC::WorldGen::GenerationPhase::GenerationPhase_Context:
				return "context";
			case DBC::WorldGen::GenerationPhase::GenerationPhase_Social:
				return "social";
			case DBC::WorldGen::GenerationPhase::GenerationPhase_Infrastructure:
				return "infrastructure";
			case DBC::WorldGen::GenerationPhase::GenerationPhase_Network:
				return "network";
			case DBC::WorldGen::GenerationPhase::GenerationPhase_Enrichment:
				return "enrichment";
			default: assert(false && "Invalid GenerationPhase value.");
				return "unknown";
		}
	}

	ScopeMode enum_scope(DBC::WorldGen::GenerationScopeMode mode)
	{
		switch (mode)
		{
			case DBC::WorldGen::GenerationScopeMode::GenerationScopeMode_Inherit:
				return ScopeMode::Inherit;
			case DBC::WorldGen::GenerationScopeMode::GenerationScopeMode_PerModule:
				return ScopeMode::PerModule;
			case DBC::WorldGen::GenerationScopeMode::GenerationScopeMode_PerInstance:
				return ScopeMode::PerInstance;
			default: assert(false && "Invalid GenerationScopeMode value.");
				return ScopeMode::Inherit;
		}
	}

	std::vector<std::string> read_strings(const flatbuffers::Vector<flatbuffers::Offset<flatbuffers::String>>* values)
	{
		std::vector<std::string> result;
		if (values == nullptr)
			return result;

		result.reserve(values->size());
		for (std::size_t i = 0; i < values->size(); ++i)
			result.emplace_back(values->Get(static_cast<unsigned int>(i))->string_view());
		return result;
	}

	GenerationParameter read_parameter(const TypedParameter* parameter)
	{
		GenerationParameter result;
		if (parameter == nullptr)
			return result;

		result.key = parameter->key() ? parameter->key()->str() : std::string{};
		switch (parameter->value_type())
		{
			case TypedValue_StringValue:
				if (const auto* value = parameter->value_as_StringValue())
					result.value = value->value() ? value->value()->str() : std::string{};
				break;
			case TypedValue_IntValue:
				if (const auto* value = parameter->value_as_IntValue())
					result.value = value->value();
				break;
			case TypedValue_FloatValue:
				if (const auto* value = parameter->value_as_FloatValue())
					result.value = value->value();
				break;
			case TypedValue_BoolValue:
				if (const auto* value = parameter->value_as_BoolValue())
					result.value = value->value();
				break;
			case TypedValue_StringList:
				if (const auto* value = parameter->value_as_StringList())
					result.value = read_strings(value->values());
				break;
			default:
				break;
		}
		return result;
	}

	GenerationStep read_module(const DBC::WorldGen::GenerationModule* module)
	{
		GenerationStep step;
		if (module == nullptr)
			return step;

		step.id = module->id() ? module->id()->str() : std::string{};
		step.name = module->name() ? module->name()->str() : std::string{};
		step.handler = module->handler() ? module->handler()->str() : std::string{};
		step.phase = enum_name(module->phase());
		step.scope = enum_scope(module->scope());
		step.tags = read_strings(module->tags());

		if (const auto* range = module->instances())
		{
			const std::size_t min = static_cast<std::size_t>(std::max(range->min(), 0));
			const std::size_t max = std::max(min, static_cast<std::size_t>(std::max(range->max(), 0)));
			step.instances = SizeInterval(min, max);
		}
		else
		{
			step.instances = SizeInterval(1, 1);
		}

		if (const auto* parameters = module->parameters())
		{
			step.parameters.reserve(parameters->size());
			for (const auto* parameter : *parameters)
				step.parameters.emplace_back(read_parameter(parameter));
		}

		if (const auto* children = module->children())
		{
			step.substeps.reserve(children->size());
			for (const auto* child : *children)
				step.substeps.emplace_back(read_module(child));
		}

		return step;
	}
}

namespace DBC::WorldGen
{
	WorldgenConfigSource::WorldgenConfigSource(std::unique_ptr<flatbuffers::Parser> parser)
		: parser_(std::move(parser)) {}

	WorldgenConfigSource::~WorldgenConfigSource() = default;

	WorldgenConfigSource::OpenResult WorldgenConfigSource::open(const std::filesystem::path& path)
	{
		std::ifstream input(path, std::ios::in | std::ios::binary);
		if (not input)
			return std::unexpected{std::format("Failed to open worldgen config '{}'.", path.string())};

		const std::string json{
			std::istreambuf_iterator<char>{input},
			std::istreambuf_iterator<char>{}
		};
		if (input.bad())
			return std::unexpected{std::format("Failed to read worldgen config '{}'.", path.string())};

		auto parser = std::make_unique<flatbuffers::Parser>();
		parser->opts.strict_json = true;

		using Schema = DBC::WorldGen::GenerationPlan::BinarySchema;
		if (not parser->Deserialize(Schema::data(), Schema::size()))
			return std::unexpected{std::format("Failed to load worldgen schema: {}.", parser->error_)};

		if (not parser->ParseJson(json.c_str()))
			return std::unexpected{std::format("Failed to parse worldgen config '{}': {}.", path.string(), parser->error_)};

		return std::make_shared<WorldgenConfigSource>(std::move(parser));
	}

	std::expected<GenerationConfig, std::string> WorldgenConfigSource::load() const
	{
		if (parser_->builder_.GetSize() == 0)
			return std::unexpected{"Worldgen config is empty."};

		const auto* plan = DBC::WorldGen::GetGenerationPlan(parser_->builder_.GetBufferPointer());
		if (plan == nullptr)
			return std::unexpected{"Worldgen config has no valid generation plan."};

		GenerationConfig config;
		config.seed = plan->seed();

		if (const auto* modules = plan->modules())
		{
			config.steps.reserve(modules->size());
			for (const auto* module : *modules)
				config.steps.emplace_back(read_module(module));
		}

		return config;
	}
}

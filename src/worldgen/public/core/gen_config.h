#pragma once

#include "interval.h"

#include <vector>
#include <string>
#include <variant>
#include <cstdint>

enum class ScopeMode : uint8_t
{
	Inherit = 0,
	PerModule,
	PerInstance
};

struct GenerationStep
{
	std::string id;
	std::string name;
	std::string handler;
	std::string phase;
	ScopeMode scope{ScopeMode::Inherit};
	SizeInterval instances;
	std::vector<std::string> tags;
	std::vector<struct GenerationParameter> parameters;
	std::vector<GenerationStep> substeps;
};

struct GenerationParameter
{
	std::string key;
	std::variant<std::string, int64_t, double, bool, std::vector<std::string>> value;
};

struct GenerationConfig
{
	std::uint32_t seed{0};
	std::vector<GenerationStep> steps;
};

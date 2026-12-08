#pragma once

#include "interval.h"

#include <vector>
#include <string>

enum class ScopeMode : uint8_t
{
	Inherit = 0,
	PerModule,
	PerInstance
};

struct GenerationStep
{
	std::string name;
	std::string handler;
	std::string phase;
	ScopeMode scope{ScopeMode::Inherit};
	SizeInterval instances;
	std::vector<GenerationStep> substeps;
};

struct GenerationConfig
{
	std::vector<GenerationStep> steps;
};

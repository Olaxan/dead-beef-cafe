#pragma once

#include "interval.h"

#include <vector>
#include <string>

struct GenerationStep
{
	std::string name;
	std::string handler;
	std::string phase;
	SizeInterval instances;
	std::vector<GenerationStep> substeps;
};

struct GenerationConfig
{
	std::vector<GenerationStep> steps;
};
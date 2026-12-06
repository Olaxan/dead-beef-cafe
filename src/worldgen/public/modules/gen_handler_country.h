#pragma once

#include "core/gen_handler.h"

class CountryGenerator : public IGenerationHandler
{
public:

	CountryGenerator();

	void generate(GenerationContext& context) const override;
};
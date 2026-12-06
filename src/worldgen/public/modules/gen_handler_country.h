#pragma once

#include "core/gen_handler.h"

class CountryGenerator : public IGenerationHandler
{
public:
	void generate(GenerationContext& context) const override;
	
};
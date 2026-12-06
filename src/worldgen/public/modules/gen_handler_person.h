#pragma once

#include "core/gen_handler.h"

class PersonGenerator : public IGenerationHandler
{
public:
	void generate(GenerationContext& context) const override;
	
};
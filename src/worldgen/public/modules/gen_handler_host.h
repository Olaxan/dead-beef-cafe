#pragma once

#include "core/gen_handler.h"

class HostGenerator : public IGenerationHandler
{
public:
	void generate(GenerationContext& context) const override;
	
};
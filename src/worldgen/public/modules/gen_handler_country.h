#pragma once

#include "core/gen_handler.h"

#include <cstdint>

class CountryGenerator : public IGenerationHandler
{
public:

	void generate(const GenerationContext& context, GenerationScope& scope) override;
	
protected:

	int32_t id_count_{0};

};
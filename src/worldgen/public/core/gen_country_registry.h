#pragma once

#include "core/gen_country.h"

#include <string>
#include <string_view>
#include <unordered_map>
#include <memory>

class IGenerationHandler;

class GenerationCountryRegistry
{
public:

    GenerationCountryRegistry();
    ~GenerationCountryRegistry();

    void add_country(GenerationCountry&& country);

private:

    std::vector<GenerationCountry> countries_;
	
};
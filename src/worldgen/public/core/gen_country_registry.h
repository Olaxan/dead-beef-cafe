#pragma once

#include "core/gen_country.h"
#include "core/gen_locale.h"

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
    void dadd_country(GenerationCountry&& country) const;
    void add_locale(GenerationLocale&& locale);

private:

    std::vector<GenerationCountry> countries_;
    std::vector<GenerationLocale> locales_;
	
};
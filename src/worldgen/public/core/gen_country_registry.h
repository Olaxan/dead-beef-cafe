#pragma once

#include "core/gen_locale.h"

#include <string>
#include <string_view>
#include <unordered_map>
#include <optional>
#include <memory>

class GenerationCountryRegistry
{
public:

    GenerationCountryRegistry();
    ~GenerationCountryRegistry();

    void add_locale(GenerationLocale&& locale);
    const GenerationLocale* get_random(class GenerationRandom& rand) const;

private:

    std::vector<GenerationLocale> locales_;
	
};
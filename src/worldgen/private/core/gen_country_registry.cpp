#include "core/gen_country_registry.h"

GenerationCountryRegistry::GenerationCountryRegistry() = default;
GenerationCountryRegistry::~GenerationCountryRegistry() = default;

void GenerationCountryRegistry::add_country(GenerationCountry&& country)
{
	countries_.emplace_back(std::move(country));
}

void GenerationCountryRegistry::add_locale(GenerationLocale&& locale)
{
	locales_.emplace_back(std::move(locale));
}

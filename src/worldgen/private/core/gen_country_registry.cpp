#include "core/gen_country_registry.h"
#include "core/gen_random.h"

GenerationCountryRegistry::GenerationCountryRegistry() = default;
GenerationCountryRegistry::~GenerationCountryRegistry() = default;

void GenerationCountryRegistry::add_locale(GenerationLocale&& locale)
{
	locales_.emplace_back(std::move(locale));
}

const GenerationLocale* GenerationCountryRegistry::get_random(GenerationRandom& rand) const
{
	if (locales_.empty())
		return nullptr;

	std::size_t idx = rand.get_between<std::size_t>(0, locales_.size() - 1);

	return &locales_.at(idx);
		
}

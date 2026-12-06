#include "core/gen_registry.h"
#include "core/gen_handler.h"

GenerationRegistry::GenerationRegistry() = default;
GenerationRegistry::~GenerationRegistry() = default;

void GenerationRegistry::register_handler(std::string name, std::unique_ptr<IGenerationHandler>&& handler)
{
	handlers_.emplace(name, std::move(handler));
}

const IGenerationHandler* GenerationRegistry::find(std::string_view name) const
{
	if (auto it = handlers_.find(std::string(name)); it != handlers_.end())
	{
		return it->second.get();
	}

	return nullptr;
}

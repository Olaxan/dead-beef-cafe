#include "modules/gen_handler_host.h"

#include "core/gen_scope.h"
#include "uid64.h"

#include <print>

void HostGenerator::generate(const GenerationContext& context, GenerationScope& scope)
{
	Uid64 new_host_id = Uid64Generator::generate();
	scope.host_in_scope = new_host_id;
	
	std::println("Generated host, id={}.", new_host_id);
}

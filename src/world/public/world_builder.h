#pragma once

#include "uid64.h"
#include "addr.h"

#include <memory>
#include <vector>
#include <tuple>
#include <functional>
#include <unordered_map>
#include <random>
#include <string>

class Host;
struct WorldData;

namespace DBC::World
{

	using NameGenerator = std::function<std::string(void)>;
	
	class WorldBuilder
	{
	public:
	
		WorldBuilder(std::shared_ptr<WorldData> data);

		std::shared_ptr<WorldData> data() { return world_data_; }
	
	protected:
	
		std::shared_ptr<WorldData> world_data_{};

	};
};

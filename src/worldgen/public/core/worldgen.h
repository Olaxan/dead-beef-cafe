#pragma once

#include "core/gen_registry.h"
#include "core/gen_config.h"
#include "world_data.h"

class WorldGenerator
{
public:

    void mock();
    void setup();
    void generate(WorldData& world);

private:

    GenerationRegistry registry_;
    GenerationConfig config_;

};
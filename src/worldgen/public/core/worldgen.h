#pragma once

#include "core/gen_registry.h"
#include "core/gen_config.h"
#include "world.h"

class WorldGenerator
{
public:

    void mock();
    void generate(World& world);

private:

    GenerationRegistry registry_;
    GenerationConfig config_;

};
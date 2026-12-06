#pragma once

#include "gen_registry.h"

class WorldGenerator
{
public:

    void generate(World& world);

private:

    GenerationRegistry registry_;
    GenerationConfig config_;

};
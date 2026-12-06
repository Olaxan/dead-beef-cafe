#pragma once

#include "core/gen_registry.h"
#include "core/gen_config.h"
#include "world_data.h"

struct GenerationStep;
struct GenerationContext;

class WorldGenerator
{
public:

    void mock();
    void setup();
    void generate(WorldData& world);

    void process_step(const GenerationStep& step, GenerationContext& context);


private:

    GenerationRegistry registry_;
    GenerationConfig config_;

};
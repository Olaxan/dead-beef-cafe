#pragma once

#include <string>

struct GenerationContext
{
    struct WorldData& world;
    struct GenerationConfig& config;
    class GenerationRandom& random;
    class GenerationCountryRegistry& countries;
};
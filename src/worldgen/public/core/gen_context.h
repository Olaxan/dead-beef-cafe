#pragma once

#include <string>

struct GenerationContext
{
    struct WorldData& world;
    //class Random& random;
    struct GenerationConfig& config;
    class GenerationCountryRegistry& countries;
};
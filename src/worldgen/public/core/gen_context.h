#pragma once

struct WorldGenerationContext
{
    class World& world;
    class Random& random;
    class GenerationConfig& config;
    class NameGenerator& names;
    class CountryRegistry& countries;
};
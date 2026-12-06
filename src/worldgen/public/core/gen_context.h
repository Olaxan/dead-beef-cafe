#pragma once

#include <string>

struct GenerationContext
{
    std::string caller_tag{"none"};
    struct WorldData& world;
    //class Random& random;
    struct GenerationConfig& config;
    //class NameGenerator& names;
    class GenerationCountryRegistry& countries;
};
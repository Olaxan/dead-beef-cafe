#include "core/gen_random.h"

GenerationRandom::GenerationRandom()
: gen_(std::random_device{}()) { }

GenerationRandom::GenerationRandom(std::uint32_t seed)
: gen_(seed) { }
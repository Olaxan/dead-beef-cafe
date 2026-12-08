#pragma once

#include "core/gen_handler_registry.h"
#include "core/gen_country_registry.h"
#include "core/gen_config.h"
#include "core/gen_locale.h"
#include "world_data.h"

struct GenerationStep;
struct GenerationContext;
struct GenerationScope;

class WorldGenerator
{
public:

    void set_config(GenerationConfig config);
    const GenerationConfig& get_config() const noexcept;
    void add_locale(GenerationLocale&& locale);

    void setup();
    void generate(WorldData& world);

    void process_step(const GenerationStep& step, const GenerationContext& context, GenerationScope& scope);


private:

    GenerationHandlerRegistry handlers_;
    GenerationCountryRegistry countries_;
    GenerationConfig config_;

};
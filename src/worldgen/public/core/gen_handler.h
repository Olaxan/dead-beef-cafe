#pragma once

struct GenerationContext;
struct GenerationScope;

class IGenerationHandler
{
public:
    virtual ~IGenerationHandler() = default;

    virtual void generate(const GenerationContext& context, GenerationScope& scope) = 0;
};
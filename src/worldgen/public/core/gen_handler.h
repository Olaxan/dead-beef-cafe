#pragma once

struct GenerationContext;

class IGenerationHandler
{
public:
    virtual ~IGenerationHandler() = default;

    virtual void generate(GenerationContext& context) const = 0;
};
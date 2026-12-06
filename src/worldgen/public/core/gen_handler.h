#pragma once

class IGenerationHandler
{
public:
    virtual ~IGenerationHandler() = default;

    virtual void generate(const GenModule& module, GenerationContext& context) = 0;
};
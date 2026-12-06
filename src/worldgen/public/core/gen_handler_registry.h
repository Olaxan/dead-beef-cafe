#pragma once

#include <string>
#include <string_view>
#include <unordered_map>
#include <memory>

class IGenerationHandler;

class GenerationHandlerRegistry
{
public:

    GenerationHandlerRegistry();
    ~GenerationHandlerRegistry();

    void register_handler(std::string name, std::unique_ptr<IGenerationHandler>&& handler);

    const IGenerationHandler* find(std::string_view name) const;

private:

    std::unordered_map<std::string, std::unique_ptr<IGenerationHandler>> handlers_;
	
};
#pragma once

#include <string>
#include <unordered_map>
#include <memory

class GenerationRegistry
{
public:

    void register_handler(std::string name, std::unique_ptr<IGenerationHandler> handler);

    IGenerationHandler* find(std::string_view name) const;

private:

    std::unordered_map<std::string, std::unique_ptr<IGenerationHandler>> handlers_;
	
};
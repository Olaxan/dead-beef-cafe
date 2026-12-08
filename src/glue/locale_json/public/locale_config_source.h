#pragma once

#include "core/gen_locale.h"

#include <expected>
#include <filesystem>
#include <memory>
#include <string>

namespace flatbuffers
{
	class Parser;
}

class LocaleConfigSource
{
public:
	using OpenResult = std::expected<std::shared_ptr<LocaleConfigSource>, std::string>;

	LocaleConfigSource() = delete;
	explicit LocaleConfigSource(std::unique_ptr<flatbuffers::Parser> parser);
	~LocaleConfigSource();

	static OpenResult open(const std::filesystem::path& path);
	std::expected<GenerationLocale, std::string> load() const;

private:
	std::unique_ptr<flatbuffers::Parser> parser_;
};

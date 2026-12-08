#pragma once

#include "core/gen_config.h"

#include <expected>
#include <filesystem>
#include <memory>
#include <string>

namespace flatbuffers
{
	class Parser;
}

namespace DBC::WorldGen
{
	class IWorldgenConfigSource
	{
	public:
		virtual ~IWorldgenConfigSource() = default;
		virtual std::expected<GenerationConfig, std::string> load() const = 0;
	};

	class WorldgenConfigSource final : public IWorldgenConfigSource
	{
	public:
		using OpenResult = std::expected<std::shared_ptr<WorldgenConfigSource>, std::string>;

		WorldgenConfigSource() = delete;
		WorldgenConfigSource(std::unique_ptr<flatbuffers::Parser> parser);
		~WorldgenConfigSource() override;

		static OpenResult open(const std::filesystem::path& path);
		std::expected<GenerationConfig, std::string> load() const override;

	private:
		std::unique_ptr<flatbuffers::Parser> parser_;
	};
}

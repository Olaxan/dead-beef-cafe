#pragma once

#include <filesystem>

#include <os_spec_generated.h>

#include <expected>
#include <filesystem>
#include <system_error>
#include <memory>

namespace fs = std::filesystem;

class Host;
class FileArchive;

namespace flatbuffers
{
	class Parser;
};

namespace DBC
{

	class JsonHostConfigurator
	{
	public:

		using OpenRetVal = std::expected<std::shared_ptr<JsonHostConfigurator>, std::string>;

		JsonHostConfigurator() = delete;
		JsonHostConfigurator(FileArchive& ar, std::unique_ptr<flatbuffers::Parser>&& parser);
		~JsonHostConfigurator();

		static OpenRetVal open(FileArchive& ar, fs::path path);

		void configure(::Host* host);

	protected:

		FileArchive& archive_;
		std::unique_ptr<flatbuffers::Parser> parser_;
		const Host::OperatingSystemSpec* spec_{nullptr};
	};
};
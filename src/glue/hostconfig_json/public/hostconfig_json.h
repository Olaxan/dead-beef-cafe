#pragma once

#include <filesystem>

#include <os_spec_generated.h>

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

		JsonHostConfigurator(FileArchive& ar);
		~JsonHostConfigurator();

		void load(fs::path path);

		void configure(::Host* host);

	protected:

		FileArchive& archive_;
		std::unique_ptr<flatbuffers::Parser> parser_;
		const Host::OperatingSystemSpec* spec_{nullptr};
	};
};
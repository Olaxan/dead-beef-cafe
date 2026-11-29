#pragma once

#include <filesystem>

#include <os_spec_generated.h>

namespace fs = std::filesystem;

class Host;

namespace flatbuffers
{
	class Parser;
};

namespace DBC
{
	class JsonHostConfigurator
	{
	public:

		JsonHostConfigurator();
		~JsonHostConfigurator();

		void load(fs::path path);

		void configure(::Host* host);

	protected:
		
		std::unique_ptr<flatbuffers::Parser> parser_;
		const Host::OperatingSystemSpec* spec_{nullptr};
	};
};
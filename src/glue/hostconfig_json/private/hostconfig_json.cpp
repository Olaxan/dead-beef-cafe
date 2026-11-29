#include "hostconfig_json.h"

#include "host.h"
#include "filesystem.h"
#include "file_archive.h"

#include <flatbuffers/idl.h>

#include <string>
#include <iostream>
#include <fstream>
#include <print>

#include <iso646.h>


DBC::JsonHostConfigurator::JsonHostConfigurator(FileArchive& ar)
: archive_(ar), parser_(std::make_unique<flatbuffers::Parser>())
{
	parser_->opts.strict_json = true;
}

DBC::JsonHostConfigurator::~JsonHostConfigurator() = default;

void DBC::JsonHostConfigurator::load(fs::path path)
{
	using Schema = DBC::Host::OperatingSystemSpec::BinarySchema;

	std::ifstream f{path};
	if (not f)
	{
		std::println(std::cerr, "Failed to open file: '{}'.", path.string());
		return;
	}

	const std::string json{
		std::istreambuf_iterator<char>{f},
		std::istreambuf_iterator<char>{}
	};

	if (f.bad())
	{
		std::println(std::cerr, "Failed to read input file: '{}'.", path.string());
		return;
	}

	if (not parser_->Deserialize(Schema::data(), Schema::size()))
	{
		std::println(std::cerr, "Failed to load FlatBuffers schema: {}.", parser_->error_);
		return;
	}

	if (not parser_->ParseJson(json.c_str()))
	{
		std::println(std::cerr, "Failed to parse input file: {}.", parser_->error_);
		return;
	}

	std::println("Read OS template from {}.", path.string());

	spec_ = DBC::Host::GetOperatingSystemSpec(parser_->builder_.GetBufferPointer());
}

std::vector<std::string> flatten_tags(auto&& tags)
{
	std::vector<std::string> out;

	if (tags == nullptr)
		return out;

	out.reserve(tags->size());
	for (std::size_t j = 0; j < tags->size(); ++j)
	{
		out.emplace_back(tags->Get(j)->str());
	}

	return out;
}

void DBC::JsonHostConfigurator::configure(::Host* host)
{
	OS& os = host->get_os();
	FileSystem* fs = os.get_filesystem();

	/* Add default files. */
	auto default_files = spec_->default_files();
	for (std::size_t i = 0; i < default_files->size(); ++i)
	{
		auto&& file = default_files->Get(i);

		auto get_content = [&](auto&& file) -> FileSystem::CreateFileContent
		{
			using Var = FileSystem::CreateFileContent;

			auto&& type = file->data_type();

			switch(type)
			{
				case Host::FileData_Bytes:
				{
					auto&& data = file->data_as_Bytes();

					if (data && data->bytes())
						return Var{std::in_place_type<std::string>, data->bytes()->begin(), data->bytes()->end()};

					return Var{};
				}
				case Host::FileData_Text:
				{
					auto&& data = file->data_as_Text();

					if (data && data->content())
						return Var{std::in_place_type<std::string>, data->content()->str()};

					return Var{};
				}
				case Host::FileData_Directory:
				{
					return Var{};
				}
				case Host::FileData_Tagged:
				{
					auto&& data = file->data_as_Tagged();

					auto tags = flatten_tags(data->tags());
					if (auto opt_ar = archive_.get_by_tags(tags); opt_ar.has_value())
					{
						return Var{std::in_place_type<ArHandle>, *opt_ar};
					}

					return Var{};
				}
			}
			
			return Var{};
		};

		fs->create_file(file->path()->string_view(), FileSystem::CreateFileParams
		{
			.recurse = true,
			.meta = FileMeta
			{
				.owner_uid = file->owner_uid(),
				.owner_gid = file->owner_gid(),
				.perm_owner = static_cast<FilePermissionTriad>(file->perm_owner()),
				.perm_group = static_cast<FilePermissionTriad>(file->perm_group()),
				.perm_users = static_cast<FilePermissionTriad>(file->perm_users()),
				.extra = static_cast<ExtraFileFlags>(file->data_type() == DBC::Host::FileData_Directory ? 1U : 0U)
			},
			.content = get_content(file)
		});
	}
}

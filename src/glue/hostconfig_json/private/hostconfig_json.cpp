#include "hostconfig_json.h"

#include "host.h"
#include "filesystem.h"
#include "archive.h"

#include <flatbuffers/idl.h>

#include <string>
#include <iostream>
#include <fstream>
#include <print>

#include <iso646.h>


DBC::JsonHostConfigurator::JsonHostConfigurator(FileArchive& ar, std::unique_ptr<flatbuffers::Parser>&& parser)
: archive_(ar), parser_(std::move(parser)), spec_(DBC::Host::GetOperatingSystemSpec(parser_->builder_.GetBufferPointer()))
{
	parser_->opts.strict_json = true;
}

DBC::JsonHostConfigurator::~JsonHostConfigurator() = default;

std::expected<std::shared_ptr<DBC::JsonHostConfigurator>, std::string> DBC::JsonHostConfigurator::open(FileArchive& ar, fs::path path)
{
	using Schema = DBC::Host::OperatingSystemSpec::BinarySchema;

	std::ifstream f{path};
	if (not f)
	{
		return std::unexpected{std::format("Failed to open file '{}'.", path.string())};
	}

	const std::string json{
		std::istreambuf_iterator<char>{f},
		std::istreambuf_iterator<char>{}
	};

	if (f.bad())
	{
		return std::unexpected{std::format("Failed to read input file: '{}'.", path.string())};
	}

	auto parser = std::make_unique<flatbuffers::Parser>();

	if (not parser->Deserialize(Schema::data(), Schema::size()))
	{
		return std::unexpected{std::format("Failed to load FlatBuffers schema: {}.", parser->error_)};
	}

	if (not parser->ParseJson(json.c_str()))
	{
		return std::unexpected{std::format("Failed to parse input file: {}.", parser->error_)};
	}

	return std::make_shared<DBC::JsonHostConfigurator>(ar, std::move(parser));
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
					if (auto opt_ar = archive_.get_one_by_tags(tags); opt_ar.has_value())
					{
						return Var{std::in_place_type<ArHandle>, *opt_ar};
					}
					else
					{
						std::println(std::cerr, "Warning: no value found for tag {}!", tags);
					}

					return Var{};
				}
			}
			
			return Var{};
		};

		ExtraFileFlags extras = static_cast<ExtraFileFlags>(file->extra().value_or(0U));

		ExtraFileFlags dir_flag 
			= (file->data_type() == DBC::Host::FileData::FileData_Directory) 
			? ExtraFileFlags::Directory : ExtraFileFlags::None;

		FileSystem::set_flag(extras, dir_flag);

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
				.extra = extras
			},
			.content = get_content(file)
		});
	}

	
	/* Apply Users */
	UsersManager* umgr = os.get_users_manager();

	auto&& users = spec_->users();
	for (std::size_t i = 0; i < users->size(); ++i)
	{
		auto&& user = users->Get(i);

		umgr->add_user(user->username()->str(), user->password()->str(), CreateUserParams
		{
			.is_sudoer = user->sudoer(),
			.uid = user->uid().value_or(-1),
			.gid = user->gid().value_or(-1),
			.shell_path = user->shell_path() ? user->shell_path()->str() : "",
			.home_path = user->shell_path() ? user->home_path()->str() : "",
		});
	}
}

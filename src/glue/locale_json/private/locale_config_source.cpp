#include "locale_config_source.h"

#include <locale_spec_generated.h>
#include <locale_spec_bfbs_generated.h>
#include <flatbuffers/idl.h>

#include <fstream>
#include <iterator>
#include <format>
#include <iso646.h>

namespace
{
	std::vector<std::string> read_strings(const flatbuffers::Vector<flatbuffers::Offset<flatbuffers::String>>* values)
	{
		std::vector<std::string> result;
		if (values == nullptr)
			return result;

		result.reserve(values->size());
		for (std::size_t i = 0; i < values->size(); ++i)
			result.emplace_back(values->Get(static_cast<flatbuffers::uoffset_t>(i))->string_view());
		return result;
	}

	LocaleNamePool read_name_pool(const ::TaggedNamePool* pool)
	{
		LocaleNamePool result;
		if (pool == nullptr)
			return result;

		result.tags = read_strings(pool->tags());
		result.names = read_strings(pool->names());
		return result;
	}
}

LocaleConfigSource::LocaleConfigSource(std::unique_ptr<flatbuffers::Parser> parser)
	: parser_(std::move(parser)) {}

LocaleConfigSource::~LocaleConfigSource() = default;

LocaleConfigSource::OpenResult LocaleConfigSource::open(const std::filesystem::path& path)
{
	std::ifstream input(path, std::ios::in | std::ios::binary);
	if (not input)
		return std::unexpected{std::format("Failed to open locale spec '{}'.", path.string())};

	const std::string json{
		std::istreambuf_iterator<char>{input},
		std::istreambuf_iterator<char>{}
	};
	if (input.bad())
		return std::unexpected{std::format("Failed to read locale spec '{}'.", path.string())};

	auto parser = std::make_unique<flatbuffers::Parser>();
	parser->opts.strict_json = true;

	using Schema = DBC::WorldGen::LocaleSpec::BinarySchema;
	if (not parser->Deserialize(Schema::data(), Schema::size()))
		return std::unexpected{std::format("Failed to load locale schema: {}.", parser->error_)};

	if (not parser->ParseJson(json.c_str()))
		return std::unexpected{std::format("Failed to parse locale spec '{}': {}.", path.string(), parser->error_)};

	return std::make_shared<LocaleConfigSource>(std::move(parser));
}

std::expected<GenerationLocale, std::string> LocaleConfigSource::load() const
{
	if (parser_->builder_.GetSize() == 0)
		return std::unexpected{"Locale spec is empty."};

	const auto* spec = DBC::WorldGen::GetLocaleSpec(parser_->builder_.GetBufferPointer());
	if (spec == nullptr)
		return std::unexpected{"Locale spec has no valid data."};

	GenerationLocale locale;
	locale.name = spec->name() ? spec->name()->str() : std::string{};
	locale.tag = spec->tag() ? spec->tag()->str() : std::string{};
	locale.lang_code = spec->lang_code() ? spec->lang_code()->str() : std::string{};

	if (const auto* pools = spec->tagged_names())
	{
		locale.tagged_names.reserve(pools->size());
		for (std::size_t i = 0; i < pools->size(); ++i)
			locale.tagged_names.emplace_back(read_name_pool(pools->Get(static_cast<flatbuffers::uoffset_t>(i))));
	}

	return locale;
}

#pragma once

#include "datasource.h"
#include "tag_mgr.h"
#include "digest_mgr.h"

#include <mio/mmap.hpp>

#include <memory>
#include <filesystem>
#include <expected>
#include <system_error>
#include <unordered_map>

namespace fs = std::filesystem;

struct AssetData;
struct AssetDataItem;

class DatasourceFlatbuf final : public IDatasource<std::string_view>
{
public:

	using OpenRetVal = std::expected<std::shared_ptr<DatasourceFlatbuf>, std::error_code>;

	DatasourceFlatbuf() = delete;
	DatasourceFlatbuf(mio::mmap_source&& source);
	~DatasourceFlatbuf() = default;

	static OpenRetVal open(fs::path path);

	std::string_view get_source_name() const override;

	std::vector<SourceIdx> get_by_tags(std::span<const std::string> tags, RequireTagMode mode = RequireTagMode::All) const override;
	std::optional<SourceIdx> get_one_by_tags(std::span<const std::string> tags, RequireTagMode mode = RequireTagMode::All) const override;

	std::optional<SourceIdx> find_by_name(std::string_view name) const override;
	std::optional<SourceIdx> find_by_digest(std::string_view data) const override;

	std::optional<std::string_view> get(SourceIdx idx) const override;
	std::optional<std::string_view> get_bytes(SourceIdx h) const override;
	std::optional<std::string_view> get_asset_name(SourceIdx h) const override;

protected:
	
	const AssetDataItem* get_internal(SourceIdx idx) const;

	void generate_metadata();
	
protected:

	TagManager<SourceIdx> tags_;
	DigestManager<std::string_view, SourceIdx> digests_;
	std::unordered_map<std::string_view, SourceIdx> names_;

	mio::mmap_source view_;
	const AssetData* data_;

};
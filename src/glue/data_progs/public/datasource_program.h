#pragma once

#include "datasource.h"

#include "proc_types.h"
#include "tag_mgr.h"
#include "digest_mgr.h"

#include <string>
#include <span>

class DatasourcePrograms final : public IDatasource<ProcessFn>
{
	struct ProgData
	{
		std::string name;
		ProcessFn fn{nullptr};
		std::string bytes;
	};

public:

	DatasourcePrograms(std::string name = "Programs");
	~DatasourcePrograms() = default;

	SourceIdx add_program(std::string_view name, ProcessFn&& func, std::span<const std::string> tags);
	SourceIdx add_program(std::string_view name, ProcessFn&& func, std::initializer_list<std::string> tags);

	std::string_view get_source_name() const override;

	std::vector<SourceIdx> get_by_tags(std::span<const std::string> tags, RequireTagMode mode = RequireTagMode::All) const override;
	std::optional<SourceIdx> get_one_by_tags(std::span<const std::string> tags, RequireTagMode mode = RequireTagMode::All) const override;

	std::optional<SourceIdx> find_by_name(std::string_view name) const override;
	std::optional<SourceIdx> find_by_digest(std::string_view data) const override;

	std::optional<ProcessFn> get(SourceIdx handle) const override;
	std::optional<std::string_view> get_bytes(SourceIdx h) const override;
	std::optional<std::string_view> get_asset_name(SourceIdx h) const override;

protected:

	SourceIdx idx_counter_{0};
	TagManager<SourceIdx> tags_;
	DigestManager<std::string_view, SourceIdx> digests_;

	std::unordered_map<SourceIdx, ProgData> execs_;
	std::string name_;

};
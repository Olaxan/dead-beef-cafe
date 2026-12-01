#pragma once

#include "datasource.h"

#include "proc_types.h"
#include "tag_mgr.h"
#include "digest_mgr.h"

#include <string>

class DatasourcePrograms : public IDatasource<ProcessFn>
{
	struct ProgBytes
	{
		ProcessFn fn{nullptr};
		std::u8string bytes;
	};

public:

	DatasourcePrograms(std::string name = "Programs");
	~DatasourcePrograms() = default;

	SourceIdx add_program(ProcessFn&& func, std::vector<std::string>&& tags);

	std::string get_name() const override;

	std::vector<SourceIdx> get_by_tags(std::span<const std::string> tags, RequireTagMode mode = RequireTagMode::All) const override;
	std::optional<SourceIdx> get_one_by_tags(std::span<const std::string> tags, RequireTagMode mode = RequireTagMode::All) const override;

	std::optional<SourceIdx> find_by_digest(std::u8string_view data) const override;

	std::optional<ProcessFn> get(SourceIdx handle) const override;
	std::optional<std::u8string_view> get_bytes(SourceIdx h) const override;

protected:

	SourceIdx idx_counter_{0};
	TagManager<SourceIdx> tags_;
	DigestManager<std::u8string_view, SourceIdx> digests_;

	std::unordered_map<SourceIdx, ProgBytes> execs_;
	std::string name_;

};
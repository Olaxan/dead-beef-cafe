#pragma once

#include "datasource.h"

#include "proc_types.h"
#include "tag_mgr.h"

#include <string>

class DatasourcePrograms : public IDatasource<ProcessFn>
{
	struct ProgBytes
	{
		ProcessFn fn{nullptr};
		std::u8string bytes;
	};

public:

	DatasourcePrograms();

	void open() override;
	void close() override;

	SourceIdx add_program(ProcessFn&& func, std::vector<std::string>&& tags);

	std::string get_name() const override;

	std::optional<ProcessFn> get(SourceIdx handle) const override;
	std::optional<std::u8string_view> get_bytes(SourceIdx h) const override;

	~DatasourcePrograms() = default;

protected:

	SourceIdx idx_counter_{0};

	std::unordered_map<SourceIdx, ProgBytes> execs_;
	TagManager<SourceIdx> tags_;

};
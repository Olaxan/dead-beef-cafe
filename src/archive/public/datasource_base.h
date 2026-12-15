#pragma once

#include "archive_types.h"
#include "tag_provider.h"

#include <string_view>

class IDatasourceBase : public ITagProvider<SourceIdx>
{
public:

	virtual ~IDatasourceBase() = default;

	virtual std::string_view get_source_name() const = 0;

	virtual std::optional<SourceIdx> find_by_name(std::string_view name) const = 0;
	virtual std::optional<SourceIdx> find_by_digest(std::string_view data) const = 0;
	
	virtual std::optional<std::string_view> get_bytes(SourceIdx h) const = 0;
	virtual std::optional<std::string_view> get_asset_name(SourceIdx h) const = 0;

};

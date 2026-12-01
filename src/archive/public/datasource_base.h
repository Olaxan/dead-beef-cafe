#pragma once

#include "archive_types.h"
#include "tag_provider.h"

#include <string_view>

class IDatasourceBase : public ITagProvider<SourceIdx>
{
public:

	virtual ~IDatasourceBase() = default;

	virtual std::optional<SourceIdx> find_by_digest(std::u8string_view data) const = 0;
	virtual std::optional<std::u8string_view> get_bytes(SourceIdx h) const = 0;

};

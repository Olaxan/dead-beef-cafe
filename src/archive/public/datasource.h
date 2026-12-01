#pragma once

#include "datasource_base.h"

#include "archive_types.h"

#include <string>
#include <optional>
#include <string_view>

template<typename T>
class IDatasource : public IDatasourceBase
{
public:

	virtual std::string get_name() const = 0;
	
	virtual std::optional<T> get(SourceIdx h) const = 0;

	virtual ~IDatasource() = default;
};
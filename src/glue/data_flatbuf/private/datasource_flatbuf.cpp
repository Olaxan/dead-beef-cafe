#include "datasource_flatbuf.h"

#include <mio/mmap.hpp>

#include <asset_pack_generated.h>

#include <system_error>
#include <iostream>
#include <print>

#include <iso646.h>

DatasourceFlatbuf::DatasourceFlatbuf(mio::mmap_source&& source)
	: view_(std::move(source)), data_(GetAssetData(view_.data())) 
{
	generate_metadata();
};

std::expected<std::shared_ptr<DatasourceFlatbuf>, std::error_code> DatasourceFlatbuf::open(fs::path path)
{
	mio::mmap_source src;
	std::error_code error;

	if (src.map(path.string(), error); error)
	{
		return std::unexpected{std::move(error)};
	}

	return std::make_shared<DatasourceFlatbuf>(std::move(src));
}

std::optional<std::u8string_view> DatasourceFlatbuf::get(SourceIdx idx) const
{
	if (not data_)
		return std::nullopt;

	if (idx < 0 || idx >= data_->parts()->size())
		return std::nullopt;

	const AssetDataItem* item = data_->parts()->Get(static_cast<int32_t>(idx));

	return std::u8string_view(
		reinterpret_cast<const char8_t*>(item->bytes()->data()),
		item->bytes()->size());
}

std::optional<SourceIdx> DatasourceFlatbuf::find_by_digest(std::string_view data) const
{
	return std::optional<SourceIdx>();
}

std::optional<std::u8string_view> DatasourceFlatbuf::get_bytes(SourceIdx h) const
{
	return std::optional<std::u8string_view>();
}

void DatasourceFlatbuf::generate_metadata()
{
	for (std::size_t i = 0; i < data_->collections()->size(); ++i)
	{
		
	}
}

std::string DatasourceFlatbuf::get_name() const
{
	return data_->name()->str();
}

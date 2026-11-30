#include "datasource_flatbuf.h"

#include <mio/mmap.hpp>

#include <asset_pack_generated.h>

#include <system_error>
#include <iostream>
#include <print>

#include <iso646.h>

DatasourceFlatbuf::DatasourceFlatbuf() = default;

void DatasourceFlatbuf::init_from(fs::path path)
{
	std::error_code error;
	if (view_.map(path.string(), error); error)
	{
		std::println(std::cerr, "Failed to map {}!", path.string());
		return;
	}

	std::println("Mapped asset data from '{}' ({} bytes).", path.string(), view_.size());

	data_ = GetAssetData(view_.data());
}

void DatasourceFlatbuf::open()
{

}

void DatasourceFlatbuf::close()
{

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

std::string DatasourceFlatbuf::get_name() const
{
	return data_->name()->str();
}

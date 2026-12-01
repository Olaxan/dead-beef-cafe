#include "datasource_flatbuf.h"

#include <mio/mmap.hpp>

#include <asset_pack_generated.h>

#include <system_error>
#include <iostream>
#include <print>
#include <type_traits>

#include <iso646.h>

DatasourceFlatbuf::DatasourceFlatbuf(mio::mmap_source&& source)
	: view_(std::move(source)), data_(GetAssetData(view_.data())) 
{
	generate_metadata();
};

DatasourceFlatbuf::OpenRetVal DatasourceFlatbuf::open(fs::path path)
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

std::optional<SourceIdx> DatasourceFlatbuf::find_by_digest(std::u8string_view data) const
{
	return digests_.find(data);
}

std::optional<std::u8string_view> DatasourceFlatbuf::get_bytes(SourceIdx idx) const
{
	return get(idx);
}

template<typename T>
std::vector<T> vectorise(auto&& buf)
{
	std::vector<T> out;

	if (buf == nullptr)
		return out;

	out.reserve(buf->size());
	for (std::size_t j = 0; j < buf->size(); ++j)
	{
		if constexpr (std::is_same_v<T, std::string>)
			out.emplace_back(buf->Get(j)->str());
		else
			out.emplace_back(buf->Get(j));
	}

	return out;
}

void DatasourceFlatbuf::generate_metadata()
{
	/* Generate tag collections*/
	for (std::size_t i = 0; i < data_->collections()->size(); ++i)
	{
		auto&& collection = data_->collections()->Get(i);
		auto tags = vectorise<std::string>(collection->tags());

		for (uint64_t mem_idx : vectorise<uint64_t>(collection->members()))
		{
			tags_.add_tag_value(mem_idx, tags);
		}
	}

	/* Generate digests */
	for (std::size_t i = 0; i < data_->parts()->size(); ++i)
	{
		get(i)
		.and_then([&](std::u8string_view view) -> std::optional<std::u8string_view>
		{
			digests_.add(view, i);
			return view;
		});
	}
}

std::string DatasourceFlatbuf::get_name() const
{
	return data_->name()->str();
}

std::vector<SourceIdx> DatasourceFlatbuf::get_by_tags(std::span<const std::string> tags, RequireTagMode mode) const
{
	return tags_.get_by_tags(tags, mode);
}

std::optional<SourceIdx> DatasourceFlatbuf::get_one_by_tags(std::span<const std::string> tags, RequireTagMode mode) const
{
	return tags_.get_one_by_tags(tags, mode);
}

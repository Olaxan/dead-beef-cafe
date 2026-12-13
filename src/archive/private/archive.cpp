#include "archive.h"

#include "rand_char.h"

#include <string_view>
#include <cassert>
#include <print>

FileArchive::FileArchive() = default;

std::optional<ArHandle> FileArchive::get_by_name(std::string_view name) const
{
	for (auto&& src : sources_)
	{
		if (auto opt_idx = src.ptr->find_by_name(name); opt_idx.has_value())
		{
			return ArHandle{src.id, *opt_idx};
		}
	}
	return std::nullopt;
}

std::vector<ArHandle> FileArchive::get_by_tags(std::span<const std::string> tags, RequireTagMode mode) const
{
	std::vector<ArHandle> out;
	for (auto&& src : sources_)
	{
		for (SourceIdx idx : src.ptr->get_by_tags(tags, mode))
		{
			out.push_back(ArHandle{src.id, idx});
		}
	}
	return out;
}

std::optional<ArHandle> FileArchive::get_one_by_tags(std::span<const std::string> tags, RequireTagMode mode) const
{
	for (auto&& src : sources_)
	{
		if (auto opt_idx = src.ptr->get_one_by_tags(tags, mode); opt_idx.has_value())
		{
			return ArHandle{src.id, *opt_idx};
		}
	}
	return std::nullopt;
}

std::optional<ArHandle> FileArchive::find_by_digest(std::string_view data) const
{
	for (auto&& src : sources_)
	{
		if (auto opt_idx = src.ptr->find_by_digest(data); opt_idx.has_value())
		{
			return ArHandle{src.id, *opt_idx};
		}
	}
	return std::nullopt;
}

std::optional<std::string_view> FileArchive::try_get_bytes(ArHandle h) const
{
	if (const SourceEntry* entry = get_entry_internal(h))
	{
		return entry->ptr->get_bytes(h.index);
	}

	return std::nullopt;
}

std::optional<std::string_view> FileArchive::try_get_name(ArHandle h) const
{
	if (const SourceEntry* entry = get_entry_internal(h))
	{
		return entry->ptr->get_asset_name(h.index);
	}

	return std::nullopt;
}

const FileArchive::SourceEntry* FileArchive::get_entry_internal(ArHandle h) const
{
	if (auto it = source_map_.find(h.archive_id); it != source_map_.end())
	{
		std::size_t idx = it->second;
		assert(idx <= sources_.size());
		return &sources_.at(idx);
	}
	return nullptr;
}

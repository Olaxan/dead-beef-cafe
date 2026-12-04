#pragma once

#include "archive_types.h"

#include "uid64.h"
#include "tag_mgr.h"
#include "tag_provider.h"
#include "archive_base.h"
#include "datasource.h"

#include <variant>
#include <optional>
#include <unordered_map>
#include <string_view>
#include <typeinfo>
#include <typeindex>
#include <print>

#include <iso646.h>


class FileArchive : public IArchiveBase, ITagProvider<ArHandle>
{
	struct SourceEntry
	{
		Uid64 id{0};
		std::shared_ptr<IDatasourceBase> ptr{nullptr};
		std::type_index type;
	};

public:

	FileArchive();

	template<typename T>
	Uid64 add_datasource(std::shared_ptr<IDatasource<T>> source);

	template<typename T>
	std::optional<T> try_get_as(ArHandle h) const;

	std::vector<ArHandle> get_by_tags(std::span<const std::string> tags, RequireTagMode mode = RequireTagMode::All) const override;
	std::optional<ArHandle> get_one_by_tags(std::span<const std::string> tags, RequireTagMode mode = RequireTagMode::All) const override;

	std::optional<ArHandle> find_by_digest(std::string_view data) const;
	
	std::optional<std::string_view> try_get_bytes(ArHandle h) const;
	std::optional<std::string_view> try_get_name(ArHandle h) const;

protected:

	const SourceEntry* get_entry_internal(ArHandle h) const;

	std::vector<SourceEntry> sources_;
	std::unordered_map<Uid64, std::size_t> source_map_;

};

template<typename T>
inline Uid64 FileArchive::add_datasource(std::shared_ptr<IDatasource<T>> source)
{
	std::string_view name = source->get_source_name();
	Uid64 rand_id = Uid64Generator::generate();
	std::size_t idx = sources_.size();

	sources_.emplace_back(
		rand_id, 
		std::move(source), 
		std::type_index(typeid(T))
	);

	source_map_[rand_id] = idx;

	std::println("Installed datasource '{}' at {}.", name, rand_id);

	return rand_id;
}

template<typename T>
inline std::optional<T> FileArchive::try_get_as(ArHandle h) const
{
	if (const SourceEntry* src = get_entry_internal(h))
	{
		if (src->type != std::type_index(typeid(T)))
			return std::nullopt;

		auto* conv = static_cast<IDatasource<T>*>(src->ptr.get());
		
		return conv->get(h.index);
	}

	return std::nullopt;
}

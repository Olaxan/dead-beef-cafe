#pragma once

#include "tag_provider.h"

#include <vector>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <algorithm>
#include <functional>
#include <variant>
#include <utility>
#include <iterator>

template<typename T, typename TagT = std::string>
class TagManager : public ITagProvider<T, TagT>
{
public:

	using ITagProvider<T, TagT>::get_by_tag;
	using ITagProvider<T, TagT>::get_one_by_tag;
	using ITagProvider<T, TagT>::get_by_tags;
	using ITagProvider<T, TagT>::get_one_by_tags;

	void add_tag_value(T val, const TagT tag);
	void add_tag_value(T val, std::span<const TagT> tags);
	void add_tag_value(T val, std::initializer_list<TagT> tags);

	void add_tag_source(std::function<T()> source, const TagT tag);
	void add_tag_source(std::function<T()> source, std::span<const TagT> tags);
	void add_tag_source(std::function<T()> source, std::initializer_list<TagT> tags);

	std::vector<T> get_by_tags(std::span<const TagT> tags, RequireTagMode mode = RequireTagMode::All) const override;
	std::optional<T> get_one_by_tags(std::span<const TagT> tags, RequireTagMode mode = RequireTagMode::All) const override;

	std::optional<T> operator[](TagT tag) const;

protected:

	std::optional<T> get_by_index(std::size_t index) const;

	T resolve(std::size_t index) const;

	std::vector<std::size_t> find_indices(
    	std::span<const TagT> tags,
    	RequireTagMode mode) const;

	std::optional<std::size_t> find_one_index(
    	std::span<const TagT> tags,
    	RequireTagMode mode) const;

protected:

	std::vector<std::variant<T, std::function<T()>>> data_;
	std::unordered_map<TagT, std::unordered_set<std::size_t>> lookup_;

};

template<typename T, typename TagT>
inline void TagManager<T, TagT>::add_tag_value(T val, const TagT tag)
{
	std::size_t index = data_.size();
	data_.emplace_back(std::in_place_type<T>, std::move(val));
	lookup_[tag].emplace(index);
}

template<typename T, typename TagT>
inline void TagManager<T, TagT>::add_tag_value(T val, std::span<const TagT> tags)
{
	std::size_t index = data_.size();
	data_.emplace_back(std::in_place_type<T>, std::move(val));

	for (auto&& tag : tags)
	{
		lookup_[tag].emplace(index);
	}
}

template<typename T, typename TagT>
inline void TagManager<T, TagT>::add_tag_value(T val, std::initializer_list<TagT> tags)
{
	add_tag_value(std::move(val), std::span<const TagT>(tags.begin(), tags.size()));
}

template<typename T, typename TagT>
inline void TagManager<T, TagT>::add_tag_source(std::function<T()> source, const TagT tag)
{
	std::size_t index = data_.size();
	data_.emplace_back(std::in_place_type<std::function<T()>>, std::move(source));
	lookup_[tag].emplace(index);
}

template<typename T, typename TagT>
inline void TagManager<T, TagT>::add_tag_source(std::function<T()> source, std::span<const TagT> tags)
{
	std::size_t index = data_.size();
	data_.emplace_back(std::in_place_type<std::function<T()>>, std::move(source));

	for (auto&& tag : tags)
	{
		lookup_[tag].emplace(index);
	}
}

template<typename T, typename TagT>
inline void TagManager<T, TagT>::add_tag_source(std::function<T()> source, std::initializer_list<TagT> tags)
{
	add_tag_source(std::move(source), std::span<const TagT>(tags.begin(), tags.size()));
}

template<typename T, typename TagT>
inline std::vector<T> TagManager<T, TagT>::get_by_tags(std::span<const TagT> tags, RequireTagMode mode) const
{
	std::vector<T> out;
	for (auto&& idx : find_indices(tags, mode))
		out.emplace_back(resolve(idx));

	return out;
}

template<typename T, typename TagT>
inline std::optional<T> TagManager<T, TagT>::get_one_by_tags(std::span<const TagT> tags, RequireTagMode mode) const
{
	return find_one_index(tags, mode)
	.and_then([&](std::size_t idx) -> std::optional<T>
	{
		return resolve(idx);	
	});
}

template<typename T, typename TagT>
inline std::optional<T> TagManager<T, TagT>::operator[](TagT tag) const
{
	return get_one_by_tag(tag);
}

template<typename T, typename TagT>
inline std::optional<T> TagManager<T, TagT>::get_by_index(std::size_t index) const
{
	if (index >= data_.size())
	{
		return std::nullopt;
	}

	const auto& entry = data_[index];
	if (std::holds_alternative<T>(entry))
	{
		return std::get<T>(entry);
	}

	const auto& source = std::get<std::function<T()>>(entry);
	if (source)
	{
		return source();
	}

	return std::nullopt;
}

template<typename T, typename TagT>
inline T TagManager<T, TagT>::resolve(std::size_t index) const
{
    return std::visit([](const auto& value) -> T
	{
		using V = std::decay_t<decltype(value)>;

		if constexpr (std::same_as<V, T>)
			return value;
		else
			return value();
	},
	data_.at(index));
}

template<typename T, typename TagT>
inline std::vector<std::size_t> TagManager<T, TagT>::find_indices(std::span<const TagT> tags, RequireTagMode mode) const
{
    if (tags.empty())
        return {};

    // Gather the sets corresponding to the requested tags.
    std::vector<const std::unordered_set<std::size_t>*> sets;

    for (const auto& tag : tags)
    {
        if (auto it = lookup_.find(tag); it != lookup_.end())
		{
			sets.push_back(&it->second);
		}
		else if (mode == RequireTagMode::All)
        {
            return {};
        }
    }

    if (sets.empty())
        return {};

    if (mode == RequireTagMode::All)
    {
		std::vector<std::size_t> indices;

        // Start with the smallest set to minimize comparisons.
        auto smallest = std::ranges::min_element(sets, {}, [](const auto* set) { return set->size(); });

        for (auto index : **smallest)
        {
            if (std::ranges::all_of(sets, [index](const auto* set) { return set->contains(index); }))
            {
                indices.emplace_back(index);
            }
        }

		return indices;
    }
    else
    {
		std::unordered_set<std::size_t> indices;

        // ANY: collect indices from all sets, avoiding duplicates.
        for (const auto* set : sets)
		{
        	indices.insert(set->begin(), set->end());
		}

		return std::vector(indices.begin(), indices.end());
    }
}

template<typename T, typename TagT>
inline std::optional<std::size_t> TagManager<T, TagT>::find_one_index(std::span<const TagT> tags, RequireTagMode mode) const
{
	auto indices = find_indices(tags, mode);
	if (indices.empty()) return std::nullopt;
	return *indices.begin();
}

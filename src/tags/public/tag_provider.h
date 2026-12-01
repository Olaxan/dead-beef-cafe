#pragma once

#include <optional>
#include <vector>
#include <string>
#include <span>
#include <utility>

enum class RequireTagMode
{
	All = 0,
	Any
};

template<typename T, typename TagT = std::string>
class ITagProvider
{
public:

	virtual std::vector<T> get_by_tags(std::span<const TagT> tags, RequireTagMode mode = RequireTagMode::All) const = 0;
	virtual std::optional<T> get_one_by_tags(std::span<const TagT> tags, RequireTagMode mode = RequireTagMode::All) const = 0;

	std::vector<T> get_by_tag(TagT tag) const
	{
		return get_by_tags(std::span<const TagT>(&tag, 1));
	}

	std::optional<T> get_one_by_tag(TagT tag) const
	{
		return get_one_by_tags(std::span<const TagT>(&tag, 1));
	}

	std::vector<T> get_by_tags(std::initializer_list<TagT> tags, RequireTagMode mode = RequireTagMode::All) const
	{
		return get_by_tags(std::span<const TagT>(tags.begin(), tags.size()), mode);
	}

	std::optional<T> get_one_by_tags(std::initializer_list<TagT> tags, RequireTagMode mode = RequireTagMode::All) const
	{
		return get_one_by_tags(std::span<const TagT>(tags.begin(), tags.size()), mode);
	}
	
};

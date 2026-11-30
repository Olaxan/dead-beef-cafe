#pragma once

#include <optional>
#include <vector>
#include <string>
#include <span>

enum class RequireTagMode
{
	All = 0,
	AnyOrdered
};

template<typename T, typename TagT = std::string>
class ITagProvider
{
public:

	virtual std::optional<T> get_by_tags(std::span<const TagT> tags, RequireTagMode mode = RequireTagMode::All) const = 0;

	std::optional<T> get_by_tag(TagT tag) const
	{
		return get_by_tags(std::span(&tag, 1)); 
	}

	std::optional<T> get_by_tags(std::initializer_list<TagT> tags, RequireTagMode mode = RequireTagMode::All) const
	{
		return get_by_tags(std::span<const TagT>(tags.begin(), tags.size()), mode);
	}
	
};

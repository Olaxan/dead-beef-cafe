#pragma once

#include "tag_provider.h"

template<typename T, typename TagT = std::string>
class TagTree : public ITagProvider<T, TagT>
{
public:

	TagTree(TagTree<T, TagT>* parent = nullptr)
		: parent_(parent) {}

	TagTree(TagTree<T, TagT>& parent)
		: parent_(&parent) {}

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

	TagManager<T, TagT> tags_;
	TagTree<T, TagT>* parent_{nullptr};
	
};

template<typename T, typename TagT>
inline void TagTree<T, TagT>::add_tag_value(T val, const TagT tag)
{
	tags_.add_tag_value(val, tag);
}

template<typename T, typename TagT>
inline void TagTree<T, TagT>::add_tag_value(T val, std::span<const TagT> tags)
{
	tags_.add_tag_value(val, tags);
}

template<typename T, typename TagT>
inline void TagTree<T, TagT>::add_tag_value(T val, std::initializer_list<TagT> tags)
{
	tags_.add_tag_value(val, tags);
}

template<typename T, typename TagT>
inline void TagTree<T, TagT>::add_tag_source(std::function<T()> source, const TagT tag)
{
	tags_.add_tag_source(source, tag);
}

template<typename T, typename TagT>
inline void TagTree<T, TagT>::add_tag_source(std::function<T()> source, std::span<const TagT> tags)
{
	tags_.add_tag_source(source, tags);
}

template<typename T, typename TagT>
inline void TagTree<T, TagT>::add_tag_source(std::function<T()> source, std::initializer_list<TagT> tags)
{
	tags_.add_tag_source(source, tags);
}

template<typename T, typename TagT>
inline std::vector<T> TagTree<T, TagT>::get_by_tags(std::span<const TagT> tags, RequireTagMode mode) const
{
	auto out = tags_.get_by_tags(tags, mode);
	if (parent_)
	{
		auto parent_out = parent_->get_by_tags(tags, mode);
		out.insert(out.end(), parent_out.begin(), parent_out.end());
	}
	return out;
}

template<typename T, typename TagT>
inline std::optional<T> TagTree<T, TagT>::get_one_by_tags(std::span<const TagT> tags, RequireTagMode mode) const
{
	return tags_.get_one_by_tags(tags, mode).or_else([&](std::optional<T> val) -> std::optional<T>
	{
		if (parent_)
			return parent_->get_one_by_tags(tags, mode);

		return std::nullopt;
	});
}

template<typename T, typename TagT>
inline std::optional<T> TagTree<T, TagT>::operator[](TagT tag) const
{
	return tags_[tag].or_else([&](std::optional<T> val) -> std::optional<T>
	{
		if (parent_)
			return parent_->operator[](tag);

		return std::nullopt;
	});
}

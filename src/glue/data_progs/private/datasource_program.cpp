#include "datasource_program.h"

#include "rand_char.h"

#include <system_error>
#include <iostream>
#include <print>
#include <span>
#include <utility>

#include <iso646.h>

DatasourcePrograms::DatasourcePrograms(std::string name) 
: name_(std::move(name)) { }

SourceIdx DatasourcePrograms::add_program(std::string_view name, ProcessFn&& func, std::span<const std::string> tags)
{
	SourceIdx out = ++idx_counter_;
	std::string bytes = RandChars{}(2048);
	digests_.add(bytes, out);
	execs_.try_emplace(out, std::string(name), std::move(func), std::move(bytes));
	tags_.add_tag_value(out, tags);
	return out;
}

SourceIdx DatasourcePrograms::add_program(std::string_view name, ProcessFn&& func, std::initializer_list<std::string> tags)
{
	return add_program(name, std::forward<ProcessFn>(func), std::span<const std::string>(tags.begin(), tags.size()));
}

std::optional<ProcessFn> DatasourcePrograms::get(SourceIdx h) const
{
	if (auto it = execs_.find(h); it != execs_.end())
		return it->second.fn;

	return std::nullopt;
}

std::optional<std::string_view> DatasourcePrograms::get_bytes(SourceIdx h) const
{
	if (auto it = execs_.find(h); it != execs_.end())
		return it->second.bytes;

	return std::nullopt;
}

std::optional<std::string_view> DatasourcePrograms::get_asset_name(SourceIdx h) const
{
	if (auto it = execs_.find(h); it != execs_.end())
		return it->second.name;

	return std::nullopt;
}

std::string_view DatasourcePrograms::get_source_name() const
{
	return name_;
}

std::vector<SourceIdx> DatasourcePrograms::get_by_tags(std::span<const std::string> tags, RequireTagMode mode) const
{
	return tags_.get_by_tags(tags, mode);
}

std::optional<SourceIdx> DatasourcePrograms::get_one_by_tags(std::span<const std::string> tags, RequireTagMode mode) const
{
	return tags_.get_one_by_tags(tags, mode);
}

std::optional<SourceIdx> DatasourcePrograms::find_by_name(std::string_view name) const
{
	for (auto&& prog : execs_)
	{
		if (prog.second.name == name)
			return prog.first;
	}
	return std::nullopt;
}

std::optional<SourceIdx> DatasourcePrograms::find_by_digest(std::string_view data) const
{
	return digests_.find(data);
}

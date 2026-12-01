#include "datasource_program.h"

#include "rand_char.h"

#include <system_error>
#include <iostream>
#include <print>

#include <iso646.h>

DatasourcePrograms::DatasourcePrograms(std::string name) 
: name_(std::move(name)) { }

SourceIdx DatasourcePrograms::add_program(ProcessFn&& func, std::vector<std::string>&& tags)
{
	SourceIdx out = ++idx_counter_;
	std::u8string bytes = RandChars<std::mt19937, std::u8string>{}(2048);
	digests_.add(bytes, out);
	execs_.try_emplace(out, std::move(func), std::move(bytes));
	return out;
}

std::optional<ProcessFn> DatasourcePrograms::get(SourceIdx h) const
{
	if (auto it = execs_.find(h); it != execs_.end())
		return it->second.fn;

	return std::nullopt;
}

std::optional<std::u8string_view> DatasourcePrograms::get_bytes(SourceIdx h) const
{
	if (auto it = execs_.find(h); it != execs_.end())
		return it->second.bytes;

	return std::nullopt;
}

std::string DatasourcePrograms::get_name() const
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

std::optional<SourceIdx> DatasourcePrograms::find_by_digest(std::u8string_view data) const
{
	return digests_.find(data);
}

#include "datasource_program.h"

#include "rand_char.h"

#include <system_error>
#include <iostream>
#include <print>

#include <iso646.h>

DatasourcePrograms::DatasourcePrograms() = default;

SourceIdx DatasourcePrograms::add_program(ProcessFn&& func, std::vector<std::string>&& tags)
{
	SourceIdx out = ++idx_counter_;
	std::string bytes = RandChars{}(2048);
	execs_.try_emplace(out, std::move(func), std::move(bytes));
	return out;
}

void DatasourcePrograms::open() { }
void DatasourcePrograms::close() { }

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
	return "Programs";
}



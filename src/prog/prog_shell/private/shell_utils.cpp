#include "prog_shell.h"

#include "proc.h"
#include "filepath.h"

#include <string>
#include <vector>
#include <format>
#include <ranges>
#include <functional>
#include <algorithm>

using namespace Programs::Shell;

// trim from left
std::string_view Utils::ltrim(std::string_view s)
{
	while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front())))
		s.remove_prefix(1);
    
	return s;
}

// trim from right
std::string_view Utils::rtrim(std::string_view s)
{
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back())))
		s.remove_suffix(1);
    
	return s;
}

// trim from left & right
std::string_view Utils::trim(std::string_view s)
{
    return ltrim(rtrim(s));
}

std::string Utils::get_autocomplete_string(Proc& proc, std::string_view tab_str)
{
	using namespace std::string_view_literals;

	std::string_view pwd = proc.get_var("PWD");

	bool is_absolute = tab_str.starts_with("/"sv);
	FilePath search_from = is_absolute ? FilePath{"/"} : FilePath{pwd};

	if (auto paths = proc.sys.scan_for(tab_str, search_from); paths.size() > 0)
	{
		FilePath path = get_longest_matching(paths, pwd, tab_str);

		if (not is_absolute)
		{
			path.make_relative(pwd);
		}

		return path.get_string();
	}

	if (auto paths = proc.sys.scan_in_path(tab_str); paths.size() > 0)
	{
		FilePath path = get_longest_matching(paths, pwd, tab_str);
		return std::string(path.get_name());
	}

	return std::string(tab_str);
}

FilePath Utils::get_longest_matching(const std::vector<FilePath>& paths, const FilePath& pwd, std::string_view search)
{
	FilePath search_path = FilePath{search};
	FilePath abs_search_path = FilePath{pwd, search};

	if (paths.empty())
		return search_path;

	auto res = std::invoke([&]() -> std::string_view
	{
		if (paths.size() == 1)
			return paths[0].get_view();

		/* Filter paths that are identical to the search string,
		so that the user can tab-complete through directories containing only a single directory.*/
		auto filtered_paths = paths 
		| std::views::filter([&](const FilePath& path)
		{ 
			return (path.get_view() != search) && path != abs_search_path;
		});

		if (filtered_paths.empty())
			return paths[0].get_view();
		
		const std::string_view& base = filtered_paths.begin()->get_view();

		for (size_t idx = 0; idx < base.length(); ++idx)
		{
			char c = base[idx];

			for (auto&& path : filtered_paths)
			{
				const std::string_view& name = path.get_view();

				if (name.length() <= idx || name[idx] != base[idx])
				{
					return name.substr(0, idx);
				}
			}
		}

		return base;
	});

	return FilePath{res};
}
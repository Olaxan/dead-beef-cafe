#include "syntax_highlighter.h"

#include "syntax_highlighters/lua_syntax_highlighter.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <string>

namespace
{
	using SyntaxHighlighterFactory =
		std::expected<std::shared_ptr<const SyntaxHighlighter>, std::string>(*)();

	struct SyntaxHighlighterRegistration
	{
		std::string_view extension;
		SyntaxHighlighterFactory create;
	};

	constexpr std::array registrations{
		SyntaxHighlighterRegistration{".lua", &create_lua_syntax_highlighter},
	};
}

std::expected<std::shared_ptr<const SyntaxHighlighter>, std::string>
create_syntax_highlighter_for_file(std::string_view filename)
{
	const std::size_t extension_start = filename.rfind('.');
	
	if (extension_start == std::string_view::npos)
	{
		return std::shared_ptr<const SyntaxHighlighter>{};
	}

	std::string extension(filename.substr(extension_start));

	std::ranges::transform(extension, extension.begin(), [](unsigned char character)
	{
		return static_cast<char>(std::tolower(character));
	});

	const auto registration = std::ranges::find(registrations, extension, &SyntaxHighlighterRegistration::extension);

	if (registration == registrations.end())
	{
		return std::shared_ptr<const SyntaxHighlighter>{};
	}

	return registration->create();
}

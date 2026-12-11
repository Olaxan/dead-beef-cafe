#pragma once

#include <unicode/unistr.h>

#include <cstdint>
#include <memory>
#include <vector>

enum class SyntaxHighlightStyle : uint8_t
{
	Keyword,
	Comment,
	String,
	Number,
	Literal,
};

struct SyntaxHighlightSpan
{
	/* UTF-16 offsets into a source line. */
	int32_t start{};
	int32_t end{};
	SyntaxHighlightStyle style{};
};

class SyntaxHighlighter
{
public:
	virtual ~SyntaxHighlighter() = default;

	/* Return one ordered span list per input line. Whole-document input allows
	highlighters to preserve lexical state across line boundaries. */
	virtual std::vector<std::vector<SyntaxHighlightSpan>> highlight(
		const std::vector<icu::UnicodeString>& lines) const = 0;

	virtual std::string_view sgr(SyntaxHighlightStyle style) const = 0;
};

std::shared_ptr<const SyntaxHighlighter> create_lua_syntax_highlighter();

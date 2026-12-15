#include "syntax_highlighter.h"

#include "term_utils.h"

#include <unicode/regex.h>
#include <unicode/utf16.h>

#include <algorithm>
#include <array>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace
{
	std::unique_ptr<icu::RegexPattern> compile_pattern(const char* expression)
	{
		UErrorCode status = U_ZERO_ERROR;
		UParseError parse_error{};
		std::unique_ptr<icu::RegexPattern> pattern(icu::RegexPattern::compile(
			icu::UnicodeString::fromUTF8(expression), 0, parse_error, status));
		if (U_FAILURE(status) || !pattern)
			throw std::runtime_error(std::string("Failed to compile Lua syntax pattern: ") + u_errorName(status));
		return pattern;
	}

	std::unique_ptr<icu::RegexMatcher> create_matcher(
		const icu::RegexPattern& pattern,
		const icu::UnicodeString& text)
	{
		UErrorCode status = U_ZERO_ERROR;
		std::unique_ptr<icu::RegexMatcher> matcher(pattern.matcher(text, status));
		if (U_FAILURE(status) || !matcher)
			throw std::runtime_error(std::string("Failed to create Lua syntax matcher: ") + u_errorName(status));
		return matcher;
	}

	bool match_at(
		icu::RegexMatcher& matcher,
		int32_t start,
		int32_t limit,
		int32_t& end,
		UErrorCode& status)
	{
		matcher.region(start, limit, status);
		if (U_FAILURE(status) || !matcher.lookingAt(status))
			return false;

		end = matcher.end(status);
		return U_SUCCESS(status);
	}

	icu::UnicodeString long_bracket_closer(const icu::UnicodeString& equals)
	{
		icu::UnicodeString closer;
		closer.append(static_cast<UChar32>(']'));
		closer.append(equals);
		closer.append(static_cast<UChar32>(']'));
		return closer;
	}

	bool is_keyword(std::string_view token)
	{
		static constexpr std::array<std::string_view, 21> keywords{
			"and", "break", "do", "else", "elseif", "end", "for", "function",
			"goto", "if", "in", "local", "not", "or", "repeat", "return",
			"then", "until", "while", "await", "yield"
		};
		return std::find(keywords.begin(), keywords.end(), token) != keywords.end();
	}

	bool is_literal(std::string_view token)
	{
		return token == "true" || token == "false" || token == "nil";
	}

	class LuaSyntaxHighlighter final : public SyntaxHighlighter
	{
	public:
		LuaSyntaxHighlighter()
			: line_comment_opener_(compile_pattern("--\\[(=*)\\[")),
			long_string_opener_(compile_pattern("\\[(=*)\\[")),
			double_string_(compile_pattern("\"(?:[^\"\\\\]|\\\\.)*\"")),
			single_string_(compile_pattern("'(?:[^'\\\\]|\\\\.)*'")),
			identifier_(compile_pattern("[A-Za-z_][A-Za-z_0-9]*")),
			number_(compile_pattern("(?:0[xX][0-9A-Fa-f]+(?:\\.(?!\\.)[0-9A-Fa-f]*)?(?:[pP][+-]?[0-9]+)?|[0-9]+(?:\\.(?!\\.)[0-9]*)?(?:[eE][+-]?[0-9]+)?|\\.[0-9]+(?:[eE][+-]?[0-9]+)?)"))
		{}

		std::vector<std::vector<SyntaxHighlightSpan>> highlight(
			const std::vector<icu::UnicodeString>& lines) const override
		{
			std::vector<std::vector<SyntaxHighlightSpan>> result(lines.size());
			icu::UnicodeString active_closer;
			SyntaxHighlightStyle active_style{};

			for (std::size_t line_index = 0; line_index < lines.size(); ++line_index)
			{
				const icu::UnicodeString& text = lines[line_index];
				auto& spans = result[line_index];
				UErrorCode status = U_ZERO_ERROR;

				auto comment_opener = create_matcher(*line_comment_opener_, text);
				auto long_opener = create_matcher(*long_string_opener_, text);
				auto double_string = create_matcher(*double_string_, text);
				auto single_string = create_matcher(*single_string_, text);
				auto identifier = create_matcher(*identifier_, text);
				auto number = create_matcher(*number_, text);

				auto append_span = [&spans](int32_t start, int32_t end, SyntaxHighlightStyle style)
				{
					if (start >= end)
						return;
					if (!spans.empty() && spans.back().end == start && spans.back().style == style)
						spans.back().end = end;
					else
						spans.push_back({start, end, style});
				};

				int32_t position = 0;
				if (!active_closer.isEmpty())
				{
					const int32_t closing_start = text.indexOf(active_closer, position);
					if (closing_start == -1)
					{
						append_span(0, text.length(), active_style);
						continue;
					}

					const int32_t closing_end = closing_start + active_closer.length();
					append_span(0, closing_end, active_style);
					position = closing_end;
					active_closer.remove();
				}

				while (position < text.length())
				{
					const UChar32 character = text.char32At(position);
					int32_t match_end = position;

					if (character == '-' && position + 1 < text.length()
						&& text.charAt(position + 1) == '-')
					{
						if (match_at(*comment_opener, position, text.length(), match_end, status))
						{
							const icu::UnicodeString equals = comment_opener->group(1, status);
							if (U_FAILURE(status))
								throw std::runtime_error(std::string("Failed to read Lua comment delimiter: ") + u_errorName(status));

							const int32_t comment_start = position;
							active_closer = long_bracket_closer(equals);
							active_style = SyntaxHighlightStyle::Comment;
							const int32_t closing_start = text.indexOf(active_closer, match_end);
							if (closing_start == -1)
							{
								append_span(position, text.length(), active_style);
								break;
							}

							position = closing_start + active_closer.length();
							append_span(comment_start, position, active_style);
							active_closer.remove();
							continue;
						}

						append_span(position, text.length(), SyntaxHighlightStyle::Comment);
						break;
					}

					if (character == '[' && match_at(*long_opener, position, text.length(), match_end, status))
					{
						const icu::UnicodeString equals = long_opener->group(1, status);
						if (U_FAILURE(status))
							throw std::runtime_error(std::string("Failed to read Lua string delimiter: ") + u_errorName(status));

						const int32_t string_start = position;
						active_closer = long_bracket_closer(equals);
						active_style = SyntaxHighlightStyle::String;
						const int32_t closing_start = text.indexOf(active_closer, match_end);
						if (closing_start == -1)
						{
							append_span(position, text.length(), active_style);
							break;
						}

						position = closing_start + active_closer.length();
						append_span(string_start, position, active_style);
						active_closer.remove();
						continue;
					}

					if (character == '"' || character == '\'')
					{
						icu::RegexMatcher& matcher = character == '"' ? *double_string : *single_string;
						if (match_at(matcher, position, text.length(), match_end, status))
						{
							append_span(position, match_end, SyntaxHighlightStyle::String);
							position = match_end;
						}
						else
						{
							append_span(position, text.length(), SyntaxHighlightStyle::String);
							break;
						}
						continue;
					}

					if ((character >= 'A' && character <= 'Z')
						|| (character >= 'a' && character <= 'z')
						|| character == '_')
					{
						if (match_at(*identifier, position, text.length(), match_end, status))
						{
							std::string token;
							text.tempSubStringBetween(position, match_end).toUTF8String(token);
							if (is_keyword(token))
								append_span(position, match_end, SyntaxHighlightStyle::Keyword);
							else if (is_literal(token))
								append_span(position, match_end, SyntaxHighlightStyle::Literal);
							position = match_end;
						}
						else
						{
							position += U16_LENGTH(character);
						}
						continue;
					}

					const bool number_candidate = (character >= '0' && character <= '9')
						|| (character == '.' && position + 1 < text.length()
							&& text.char32At(position + 1) >= '0' && text.char32At(position + 1) <= '9');
					if (number_candidate
						&& match_at(*number, position, text.length(), match_end, status))
					{
						append_span(position, match_end, SyntaxHighlightStyle::Number);
						position = match_end;
						continue;
					}

					position += U16_LENGTH(character);
				}

				if (U_FAILURE(status))
					throw std::runtime_error(std::string("Failed to highlight Lua line: ") + u_errorName(status));
			}

			return result;
		}

		std::string_view sgr(SyntaxHighlightStyle style) const override
		{
			switch (style)
			{
				case SyntaxHighlightStyle::Keyword: return CSI "93m";
				case SyntaxHighlightStyle::Comment: return CSI "90m";
				case SyntaxHighlightStyle::String: return CSI "96m";
				case SyntaxHighlightStyle::Number: return CSI "91m";
				case SyntaxHighlightStyle::Literal: return CSI "95m";
			}
			return {};
		}

	private:
		std::unique_ptr<icu::RegexPattern> line_comment_opener_;
		std::unique_ptr<icu::RegexPattern> long_string_opener_;
		std::unique_ptr<icu::RegexPattern> double_string_;
		std::unique_ptr<icu::RegexPattern> single_string_;
		std::unique_ptr<icu::RegexPattern> identifier_;
		std::unique_ptr<icu::RegexPattern> number_;
	};
}

std::shared_ptr<const SyntaxHighlighter> create_lua_syntax_highlighter()
{
	static const std::shared_ptr<const SyntaxHighlighter> highlighter =
		std::make_shared<const LuaSyntaxHighlighter>();
	return highlighter;
}

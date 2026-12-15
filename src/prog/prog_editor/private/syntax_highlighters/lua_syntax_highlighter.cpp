#include "lua_syntax_highlighter.h"

#include "term_utils.h"

#include <unicode/regex.h>
#include <unicode/utf16.h>

#include <algorithm>
#include <array>
#include <expected>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

namespace
{
	std::string icu_error(std::string_view message, UErrorCode status)
	{
		return std::string(message) + ": " + u_errorName(status);
	}

	std::expected<std::unique_ptr<icu::RegexPattern>, std::string> compile_pattern(const char* expression)
	{
		UErrorCode status = U_ZERO_ERROR;
		UParseError parse_error{};
		std::unique_ptr<icu::RegexPattern> pattern(icu::RegexPattern::compile(
			icu::UnicodeString::fromUTF8(expression), 0, parse_error, status));
		if (U_FAILURE(status) || !pattern)
		{
			if (U_SUCCESS(status))
				status = U_INTERNAL_PROGRAM_ERROR;
			return std::unexpected(icu_error("Failed to compile Lua syntax pattern", status));
		}
		return pattern;
	}

	std::expected<std::unique_ptr<icu::RegexMatcher>, std::string> create_matcher(
		const icu::RegexPattern& pattern,
		const icu::UnicodeString& text)
	{
		UErrorCode status = U_ZERO_ERROR;
		std::unique_ptr<icu::RegexMatcher> matcher(pattern.matcher(text, status));
		if (U_FAILURE(status) || !matcher)
		{
			if (U_SUCCESS(status))
				status = U_INTERNAL_PROGRAM_ERROR;
			return std::unexpected(icu_error("Failed to create Lua syntax matcher", status));
		}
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
		static std::expected<std::shared_ptr<const SyntaxHighlighter>, std::string> create()
		{
			static constexpr std::array expressions{
				"--\\[(=*)\\[",
				"\\[(=*)\\[",
				"\"(?:[^\"\\\\]|\\\\.)*\"",
				"'(?:[^'\\\\]|\\\\.)*'",
				"[A-Za-z_][A-Za-z_0-9]*",
				"(?:0[xX][0-9A-Fa-f]+(?:\\.(?!\\.)[0-9A-Fa-f]*)?(?:[pP][+-]?[0-9]+)?|[0-9]+(?:\\.(?!\\.)[0-9]*)?(?:[eE][+-]?[0-9]+)?|\\.[0-9]+(?:[eE][+-]?[0-9]+)?)",
			};
			std::array<std::unique_ptr<icu::RegexPattern>, expressions.size()> patterns;
			for (std::size_t i = 0; i < expressions.size(); ++i)
			{
				auto pattern = compile_pattern(expressions[i]);
				if (!pattern)
					return std::unexpected(pattern.error());
				patterns[i] = std::move(*pattern);
			}

			return std::shared_ptr<const SyntaxHighlighter>(
				new LuaSyntaxHighlighter(std::move(patterns)));
		}

		std::expected<std::vector<std::vector<SyntaxHighlightSpan>>, std::string> highlight(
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

				auto comment_opener = create_matcher(*patterns_[0], text);
				auto long_opener = create_matcher(*patterns_[1], text);
				auto double_string = create_matcher(*patterns_[2], text);
				auto single_string = create_matcher(*patterns_[3], text);
				auto identifier = create_matcher(*patterns_[4], text);
				auto number = create_matcher(*patterns_[5], text);
				if (!comment_opener)
					return std::unexpected(comment_opener.error());
				if (!long_opener)
					return std::unexpected(long_opener.error());
				if (!double_string)
					return std::unexpected(double_string.error());
				if (!single_string)
					return std::unexpected(single_string.error());
				if (!identifier)
					return std::unexpected(identifier.error());
				if (!number)
					return std::unexpected(number.error());
				icu::RegexMatcher& comment_opener_matcher = **comment_opener;
				icu::RegexMatcher& long_opener_matcher = **long_opener;
				icu::RegexMatcher& double_string_matcher = **double_string;
				icu::RegexMatcher& single_string_matcher = **single_string;
				icu::RegexMatcher& identifier_matcher = **identifier;
				icu::RegexMatcher& number_matcher = **number;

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
						if (match_at(comment_opener_matcher, position, text.length(), match_end, status))
						{
							const icu::UnicodeString equals = comment_opener_matcher.group(1, status);
							if (U_FAILURE(status))
								return std::unexpected(icu_error("Failed to read Lua comment delimiter", status));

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

					if (character == '[' && match_at(long_opener_matcher, position, text.length(), match_end, status))
					{
						const icu::UnicodeString equals = long_opener_matcher.group(1, status);
						if (U_FAILURE(status))
							return std::unexpected(icu_error("Failed to read Lua string delimiter", status));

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
						icu::RegexMatcher& matcher = character == '"' ? double_string_matcher : single_string_matcher;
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
						if (match_at(identifier_matcher, position, text.length(), match_end, status))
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
						&& match_at(number_matcher, position, text.length(), match_end, status))
					{
						append_span(position, match_end, SyntaxHighlightStyle::Number);
						position = match_end;
						continue;
					}

					position += U16_LENGTH(character);
				}

				if (U_FAILURE(status))
					return std::unexpected(icu_error("Failed to highlight Lua line", status));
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
		explicit LuaSyntaxHighlighter(
			std::array<std::unique_ptr<icu::RegexPattern>, 6> patterns)
			: patterns_(std::move(patterns))
		{}

		std::array<std::unique_ptr<icu::RegexPattern>, 6> patterns_;
	};
}

std::expected<std::shared_ptr<const SyntaxHighlighter>, std::string> create_lua_syntax_highlighter()
{
	static const auto highlighter = LuaSyntaxHighlighter::create();
	return highlighter;
}

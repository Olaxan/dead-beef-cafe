#include "editor.h"

#include "term_utils.h"

#include <algorithm>
#include <format>
#include <iterator>
#include <sstream>
#include <utility>
#include <cctype>

#include <iso646.h>


bool EditorState::set_file(FilePath path, std::string_view view)
{
	bool loaded = InputField::set_text(view);
	path_ = std::move(path);
	update_syntax_highlighter();
	viewport_top_ = 0;
	viewport_left_ = 0;
	return loaded;
}

bool EditorState::set_text(std::string_view input)
{
	const bool loaded = InputField::set_text(input);
	refresh_syntax_highlighting();
	return loaded;
}

InputField::EventResponse EditorState::feed(std::string_view input, EventFilterFn filter)
{
	const int32_t previous_dirty = dirty_;
	const EventResponse response = InputField::feed(input, std::move(filter));
	if (dirty_ != previous_dirty && highlighter_)
	{
		refresh_syntax_highlighting();
	}
	return response;
}

void EditorState::set_path(FilePath new_path)
{
	path_ = std::move(new_path);
	update_syntax_highlighter();
}

void EditorState::update_syntax_highlighter()
{
	const std::string_view name = path_ ? path_->get_name() : std::string_view{};
	const std::size_t extension_start = name.rfind('.');
	bool is_lua = extension_start != std::string_view::npos;
	if (is_lua)
	{
		const std::string_view extension = name.substr(extension_start);
		is_lua = extension.size() == 4
			&& std::tolower(static_cast<unsigned char>(extension[1])) == 'l'
			&& std::tolower(static_cast<unsigned char>(extension[2])) == 'u'
			&& std::tolower(static_cast<unsigned char>(extension[3])) == 'a';
	}

	if (is_lua)
	{
		auto highlighter = create_lua_syntax_highlighter();
		
		if (not highlighter)
		{
			highlighter_.reset();
			render_highlight_spans_.clear();
			set_status(std::string("Syntax highlighting failed: ") + highlighter.error());
			return;
		}
		set_syntax_highlighter(std::move(*highlighter));
	}
	else
		set_syntax_highlighter(nullptr);
}

void EditorState::set_syntax_highlighter(std::shared_ptr<const SyntaxHighlighter> highlighter)
{
	highlighter_ = std::move(highlighter);
	refresh_syntax_highlighting();
}

void EditorState::refresh_syntax_highlighting()
{
	render_highlight_spans_.clear();
	if (!highlighter_)
		return;

	std::vector<icu::UnicodeString> lines;
	lines.reserve(rows_.size());
	for (const EditorRow& row : rows_)
		lines.push_back(row.chars);

	auto spans_result = highlighter_->highlight(lines);
	auto fail_highlighting = [this](std::string message)
		{
			highlighter_.reset();
			render_highlight_spans_.clear();
			set_status(std::string("Syntax highlighting failed: ") + std::move(message));
		};

	if (not spans_result)
	{
		fail_highlighting(spans_result.error());
		return;
	}

	auto& spans = *spans_result;
	if (spans.size() != rows_.size())
	{
		fail_highlighting("highlighter returned an unexpected number of lines.");
		return;
	}

	render_highlight_spans_.reserve(rows_.size());
	auto row = rows_.begin();
	for (auto& line_spans : spans)
	{
		int32_t previous_end = 0;
		for (const SyntaxHighlightSpan& span : line_spans)
		{
			if (span.start < previous_end || span.start < 0 || span.end <= span.start || span.end > row->chars.length())
			{
				fail_highlighting("highlighter returned an invalid span.");
				return;
			}
			previous_end = span.end;
		}

		std::vector<SyntaxHighlightSpan> rendered_spans;
		std::size_t span_index = 0;
		int32_t rendered_offset = 0;
		int32_t render_col = 0;
		copy_it_->setText(row->chars);
		int32_t source_start = copy_it_->first();
		int32_t source_end = source_start;

		while ((source_end = copy_it_->next()) != icu::BreakIterator::DONE)
		{
			const int32_t rendered_start = rendered_offset;
			const int32_t step = source_end - source_start;

			if (row->chars.char32At(source_start) == '\t')
			{
				const int32_t spaces = 4 - (render_col % 4);
				rendered_offset += spaces;
				render_col += spaces;
			}
			else
			{
				rendered_offset += step;
				render_col += std::max(step, get_approx_point_width(row->chars.char32At(source_start)));
			}

			while (span_index < line_spans.size() && line_spans[span_index].end <= source_start)
			{
				++span_index;
			}

			if (span_index < line_spans.size())
			{
				const SyntaxHighlightSpan& span = line_spans[span_index];
				if (span.start < source_end && span.end > source_start)
				{
					bool has_no_spans = rendered_spans.empty() && rendered_spans.back().end == rendered_start;
					bool is_continued_span = rendered_spans.back().style == span.style;

					if ((not has_no_spans) && is_continued_span)
					{
						rendered_spans.back().end = rendered_offset;
					}
					else
					{
						rendered_spans.push_back({ rendered_start, rendered_offset, span.style });
					}
				}
			}

			source_start = source_end;
		}

		render_highlight_spans_.push_back(std::move(rendered_spans));
		++row;
	}
}

std::string EditorState::get_printout() const
{
	std::size_t num_rows = rows_.size();
	const int32_t screen_width = std::max(width_, 1);
	const int32_t screen_height = std::max(height_, 1);
	const int32_t content_height = std::max(screen_height - 1, 0);

	// This needs to be UnicodeString later (handle non-english filenames).
	std::string left_msg = std::format("{} - {} line{}{}",
		get_filename(),
		num_rows,
		(num_rows != 1 ? "s" : ""),
		(is_dirty() ? " (modified)" : ""));

	std::string right_msg = std::format("{}/{}[={}] ({}c)", row_ + 1, col_, col_it_->current(), curr_row_bytes_);

	const int32_t cursor_col = get_adjusted_col();
	const int32_t max_top_row = std::max(0, static_cast<int32_t>(num_rows) - content_height);
	viewport_top_ = std::clamp(viewport_top_, 0, max_top_row);

	if (content_height > 0)
	{
		if (row_ < viewport_top_)
		{
			viewport_top_ = row_;
		}
		else if (row_ - viewport_top_ >= content_height)
		{
			viewport_top_ = row_ - content_height + 1;
		}

		viewport_top_ = std::clamp(viewport_top_, 0, max_top_row);
	}

	viewport_left_ = std::max(viewport_left_, 0);
	if (cursor_col < viewport_left_)
	{
		viewport_left_ = cursor_col;
	}
	else if (cursor_col - viewport_left_ >= screen_width)
	{
		viewport_left_ = cursor_col - screen_width + 1;
	}

	auto clip_to_view = [this](
		const icu::UnicodeString& text,
		int32_t start_col,
		int32_t view_width,
		const std::vector<SyntaxHighlightSpan>* highlight_spans = nullptr)
		{
			icu::UnicodeString visible;

			if (view_width <= 0)
				return std::make_pair(std::move(visible), 0);

			const int32_t view_end = start_col + view_width;
			int32_t cell = 0;
			int32_t visible_width = 0;
			copy_it_->setText(text);
			int32_t p1 = copy_it_->first();
			int32_t p2 = p1;
			std::size_t highlight_index = 0;
			icu::UnicodeString cluster;

			while ((p2 = copy_it_->next()) != icu::BreakIterator::DONE)
			{
				const int32_t cell_end = cell + std::max(p2 - p1, get_approx_point_width(text.char32At(p1)));

				if (cell_end > start_col && cell < view_end)
				{
					if (cell < start_col)
					{
						const int32_t blank_width = std::min(cell_end, view_end) - start_col;

						for (int32_t i = 0; i < blank_width; ++i)
						{
							visible.append(static_cast<UChar32>(' '));
						}

						visible_width += blank_width;
					}
					else if (cell_end <= view_end)
					{
						while (highlight_spans && highlight_index < highlight_spans->size() && (*highlight_spans)[highlight_index].end <= p1)
						{
							++highlight_index;
						}

						bool styled = false;
						if (highlight_spans && highlight_index < highlight_spans->size())
						{
							const SyntaxHighlightSpan& span = (*highlight_spans)[highlight_index];
							if (span.start < p2 && span.end > p1)
							{
								const std::string_view sgr = highlighter_->sgr(span.style);

								if (not sgr.empty())
								{
									visible.append(icu::UnicodeString::fromUTF8(sgr));
								}

								text.extractBetween(p1, p2, cluster);
								visible.append(cluster);

								if (not sgr.empty())
								{
									visible.append(icu::UnicodeString::fromUTF8(CSI_RESET));
								}

								styled = true;
							}
						}

						if (not styled)
						{
							text.extractBetween(p1, p2, cluster);
							visible.append(cluster);
						}

						visible_width += cell_end - cell;
					}
					else
					{
						break;
					}
				}

				if (cell_end >= view_end)
					break;

				cell = cell_end;
				p1 = p2;
			}

			return std::make_pair(std::move(visible), visible_width);
		};

	std::stringstream ss;
	ss << HIDE_CURSOR CLEAR_SCREEN CLEAR_CURSOR;

	auto it = rows_.begin();
	std::advance(it, viewport_top_);
	int32_t visible_rows = 0;
	std::size_t line_index = static_cast<std::size_t>(viewport_top_);

	for (; it != rows_.end() && visible_rows < content_height; ++it, ++visible_rows)
	{
		std::string out_str;

		const auto* spans = line_index < render_highlight_spans_.size()
			? &render_highlight_spans_[line_index]
			: nullptr;

		clip_to_view(it->render, viewport_left_, screen_width, spans)
			.first.toUTF8String(out_str);

		ss << MOVE_CURSOR_FORMAT(1, visible_rows + 1) << out_str;

		++line_index;
	}

	if (visible_rows < content_height)
	{
		ss << (TermUtils::line(1, visible_rows + 1, 1, content_height, "~") 
			| TermUtils::foreground(TermColor::Yellow));
	}

	const int32_t status_margin = screen_width >= 2 ? 1 : 0;
	const int32_t status_content_width = screen_width - status_margin * 2;
	const icu::UnicodeString status_text = status_.length() ? status_ : icu::UnicodeString::fromUTF8(left_msg);
	auto clipped_right = clip_to_view(icu::UnicodeString::fromUTF8(right_msg), 0, status_content_width);
	auto clipped_left = clip_to_view(status_text, 0, status_content_width - clipped_right.second);
	const int32_t status_padding = status_content_width - clipped_left.second - clipped_right.second;

	ss << MOVE_CURSOR_FORMAT(1, screen_height) << REVERSE_VIDEO;

	if (status_margin)
	{
		ss << ' ';
	}

	ss << clipped_left.first << std::string(status_padding, ' ') << clipped_right.first;

	if (status_margin)
	{
		ss << ' ';
	}

	ss << CSI_CODE(27);

	if (content_height > 0)
	{
		ss << MOVE_CURSOR_FORMAT(cursor_col - viewport_left_ + 1, row_ - viewport_top_ + 1);
		ss << SHOW_CURSOR;
	}

	return ss.str();
}

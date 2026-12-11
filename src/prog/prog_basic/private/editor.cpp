#include "editor.h"

#include "term_utils.h"

#include <algorithm>
#include <format>
#include <iterator>
#include <sstream>
#include <utility>

bool EditorState::set_file(FilePath path, std::string_view view)
{
	bool loaded = InputField::set_text(view);
	path_ = std::move(path);
	viewport_top_ = 0;
	viewport_left_ = 0;
	return loaded;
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
			viewport_top_ = row_;
		else if (row_ - viewport_top_ >= content_height)
			viewport_top_ = row_ - content_height + 1;
		viewport_top_ = std::clamp(viewport_top_, 0, max_top_row);
	}

	viewport_left_ = std::max(viewport_left_, 0);
	if (cursor_col < viewport_left_)
		viewport_left_ = cursor_col;
	else if (cursor_col - viewport_left_ >= screen_width)
		viewport_left_ = cursor_col - screen_width + 1;

	auto clip_to_view = [this](const icu::UnicodeString& text, int32_t start_col, int32_t view_width)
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
						visible.append(static_cast<UChar32>(' '));
					visible_width += blank_width;
				}
				else if (cell_end <= view_end)
				{
					text.extractBetween(p1, p2, cluster);
					visible.append(cluster);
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
	for (; it != rows_.end() && visible_rows < content_height; ++it, ++visible_rows)
	{
		std::string out_str;
		clip_to_view(it->render, viewport_left_, screen_width).first.toUTF8String(out_str);
		ss << MOVE_CURSOR_FORMAT(1, visible_rows + 1) << out_str;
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
		ss << ' ';
	ss << clipped_left.first << std::string(status_padding, ' ') << clipped_right.first;
	if (status_margin)
		ss << ' ';
	ss << CSI_CODE(27);

	if (content_height > 0)
	{
		ss << MOVE_CURSOR_FORMAT(cursor_col - viewport_left_ + 1, row_ - viewport_top_ + 1);
		ss << SHOW_CURSOR;
	}
	return ss.str();
}

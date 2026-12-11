#include "input_field.h"

#include "term_utils.h"

#include <ranges>
#include <algorithm>
#include <stdexcept>

bool InputField::set_text(std::string_view view)
{
	rows_.clear();
	std::ranges::transform(std::views::split(view, '\n'), std::back_inserter(rows_), [](auto v){ return icu::UnicodeString::fromUTF8(v); });
	init_state();
	
	return true;
}

void InputField::init_state()
{
	if (rows_.empty())
		rows_.emplace_back(); // Guaranteed one row to write in.

	row_it_ = rows_.begin();
	for (; row_it_ != rows_.end(); ++row_it_)
	{
		refresh_row();
	}

	--row_it_; // Move iterator to last line (not end).
	row_ = static_cast<int32_t>((rows_.size() - 1));
	move_end();
	refresh_highlighting();
}

void InputField::refresh_row()
{
	const icu::UnicodeString& text = row_it_->chars;
	col_it_->setText(text);
	col_it_->first();
	if (col_ = col_it_->next(col_); col_ == icu::BreakIterator::DONE)
	{
		col_ = col_it_->last();
	}
	row_ = static_cast<int32_t>(std::distance(rows_.begin(), row_it_));
	curr_row_bytes_ = text.length(); 
	curr_row_symbols_ = text.countChar32();

	refresh_render();
}

void InputField::set_syntax_highlighter(std::shared_ptr<const SyntaxHighlighter> highlighter)
{
	highlighter_ = std::move(highlighter);
	refresh_highlighting();
}

void InputField::refresh_highlighting()
{
	if (!highlighter_)
	{
		for (EditorRow& row : rows_)
			row.highlight_spans.clear();
	}
	else
	{
		std::vector<icu::UnicodeString> lines;
		lines.reserve(rows_.size());
		for (const EditorRow& row : rows_)
			lines.push_back(row.chars);

		auto spans = highlighter_->highlight(lines);
		if (spans.size() != rows_.size())
			throw std::logic_error("Syntax highlighter returned an unexpected number of lines.");

		auto row = rows_.begin();
		for (std::size_t line_index = 0; line_index < spans.size(); ++line_index, ++row)
		{
			int32_t previous_end = 0;
			for (const SyntaxHighlightSpan& span : spans[line_index])
			{
				if (span.start < previous_end || span.start < 0
					|| span.end <= span.start || span.end > row->chars.length())
					throw std::logic_error("Syntax highlighter returned an invalid span.");
				previous_end = span.end;
			}
			row->highlight_spans = std::move(spans[line_index]);
		}
	}

	if (!rows_.empty())
	{
		const auto current = row_it_;
		for (auto row = rows_.begin(); row != rows_.end(); ++row)
		{
			row_it_ = row;
			refresh_render();
		}
		row_it_ = current;
	}
}

void InputField::refresh_render()
{
	constexpr int32_t tab_stop_length = 4;

	const icu::UnicodeString& chars = row_it_->chars;
	icu::UnicodeString& render = row_it_->render;

	render.remove();
	row_it_->render_highlight_spans.clear();

	if (chars.isEmpty())
		return;

	copy_it_->setText(chars);

	icu::UnicodeString temp{};
	int32_t p1 = 0;
	int32_t p2 = copy_it_->first();
	int32_t render_col = 0;
	std::size_t source_span_index = 0;

	while ((p2 = copy_it_->next()) != icu::BreakIterator::DONE)
	{
		const int32_t render_start = render.length();
		int32_t step = p2 - p1;
		if (chars.char32At(p1) == '\t')
		{
			int32_t space_count = tab_stop_length - (render_col % tab_stop_length);
			for (int32_t i = 0; i < space_count; ++i)
				render.append(static_cast<UChar32>(' '));
			render_col += space_count;
		}
		else
		{
			chars.extractBetween(p1, p2, temp);
			render.append(temp);
			render_col += std::max(step, get_approx_point_width(chars.char32At(p1)));
		}

		while (source_span_index < row_it_->highlight_spans.size()
			&& row_it_->highlight_spans[source_span_index].end <= p1)
			++source_span_index;

		if (source_span_index < row_it_->highlight_spans.size())
		{
			const SyntaxHighlightSpan& source_span = row_it_->highlight_spans[source_span_index];
			if (source_span.start < p2 && source_span.end > p1)
			{
				const int32_t render_end = render.length();
				auto& render_spans = row_it_->render_highlight_spans;
				if (!render_spans.empty() && render_spans.back().end == render_start
					&& render_spans.back().style == source_span.style)
					render_spans.back().end = render_end;
				else
					render_spans.push_back({render_start, render_end, source_span.style});
			}
		}

		p1 = p2;
	}
}

int32_t InputField::get_adjusted_col() const
{
	constexpr int32_t tab_stop_length = 4;

	const icu::UnicodeString& chars = row_it_->chars;
	const icu::UnicodeString& render = row_it_->render;

	if (chars.isEmpty())
		return 0;

	copy_it_->setText(chars);

	int32_t adj = 0;
	int32_t p1 = 0;
	int32_t p2 = copy_it_->first();

	while ((p2 = copy_it_->next()) != icu::BreakIterator::DONE)
	{
		if (p2 > col_)
			break;

		if (chars.char32At(p1) == '\t')
		{
			adj += (tab_stop_length - 1) - (adj % tab_stop_length);
		}

		int32_t guess = get_approx_point_width(chars.char32At(p1));
		int32_t step = p2 - p1;

		adj += std::max(step, guess);
		p1 = p2;
	}

	return adj;
}

InputField::Word InputField::get_current_word() const
{
	const icu::UnicodeString& chars = row_it_->chars;
	const auto b = get_current_word_boundary();

	std::string out_str;
	icu::UnicodeString out;
	chars.extractBetween(b.first, b.second, out);
	return std::make_pair(b, out.toUTF8String(out_str));
}

InputField::WordBoundary InputField::get_current_word_boundary() const
{
	const icu::UnicodeString& chars = row_it_->chars;

	int32_t idx = std::clamp(get_adjusted_col() - 1, 0, chars.countChar32());

	int32_t start{0};
	int32_t end{0};
	int32_t curr{0};

	copy_it_->setText(chars);

	/* Find previous word boundary. */
	curr = copy_it_->following(idx);
	while (curr != icu::BreakIterator::DONE)
	{
		if (u_isspace(chars.char32At(curr)))
		{
			start = curr + 1;
			break;
		}

		curr = copy_it_->previous();
	}

	/* Find next word boundary. */
	curr = copy_it_->following(idx);
	while (curr != icu::BreakIterator::DONE)
	{
		end = curr;
		if (u_isspace(chars.char32At(curr)))
		{
			break;
		}
		
		curr = copy_it_->next();
	}

	return std::make_pair(start, end);
}

int32_t InputField::get_approx_point_width(char32_t ch) const
{
	// Combining marks occupy no columns.
    if (u_hasBinaryProperty(ch, UCHAR_GRAPHEME_EXTEND))
        return 0;

    // Control characters.
    if (u_charType(ch) == U_CONTROL_CHAR)
        return 0;

    switch (static_cast<UEastAsianWidth>(u_getIntPropertyValue(ch, UCHAR_EAST_ASIAN_WIDTH)))
    {
        case U_EA_FULLWIDTH:
        case U_EA_WIDE:
            return 2;

        default:
            return 1;
    }
}

void InputField::add_row()
{
	if (!params_.multiline)
		return;

	if (rows_.empty())
	{
		rows_.emplace_front();
		refresh_highlighting();
		return;
	}

	icu::UnicodeString& chars = row_it_->chars;

	icu::UnicodeString rest;
	int32_t curr = col_it_->current();
	int32_t len_rest = curr_row_bytes_ - curr;
	chars.extract(curr, len_rest, rest);
	chars.remove(curr, len_rest);
	row_it_ = rows_.emplace(++row_it_, std::move(rest));
	col_ = 0;
	
	refresh_row();
	refresh_highlighting();
	++dirty_;
}

void InputField::remove_back()
{
	if (col_ == 0)
	{
		if (row_ > 0 && row_it_ != rows_.begin())
		{
			icu::UnicodeString pop = row_it_->chars;
			row_it_ = rows_.erase(row_it_);
			--row_it_;
			int32_t prev_end = row_it_->chars.countChar32();
			row_it_->chars.append(pop);
			refresh_row();
			move_to(prev_end);
			refresh_highlighting();
			++dirty_;
		}
		return;
	}

	int32_t curr = col_it_->current();
	col_ = col_it_->previous();
	row_it_->chars.removeBetween(col_, curr);
	refresh_row();
	refresh_highlighting();
	++dirty_;
}

void InputField::remove_front()
{
	if (int32_t next = col_it_->next(); next != icu::BreakIterator::DONE)
	{
		row_it_->chars.removeBetween(col_, next);
		++dirty_;
	}
	else if (row_ < (static_cast<int32_t>(rows_.size()) - 1))
	{
		icu::UnicodeString copy = row_it_->chars;
		row_it_ = rows_.erase(row_it_);
		row_it_->chars.insert(0, copy);
		++dirty_;
	}

	/* refresh_row resets the iterator to the correct col_ value, 
	so we don't need to worry about the iterator pos. after next(). */
	refresh_row(); 
	refresh_highlighting();
}

void InputField::remove_home()
{
	row_it_->chars.removeBetween(0, col_);
	++dirty_;

	refresh_row();
	refresh_highlighting();
}

void InputField::remove_end()
{
	//TODO: Implement.
}

void InputField::insert_utf8(std::string_view input)
{
	if (input.empty())
		return;

	icu::UnicodeString u_in = icu::UnicodeString::fromUTF8(input);
	int32_t num_points = u_in.countChar32();
	row_it_->chars.insert(col_, u_in);
	col_ += num_points;
	refresh_row();
	refresh_highlighting();
	++dirty_;
}

void InputField::replace_utf8(std::string_view input, WordBoundary bounds)
{
	icu::UnicodeString& chars = row_it_->chars;
	icu::UnicodeString rep = icu::UnicodeString::fromUTF8(input);
	chars.replaceBetween(bounds.first, bounds.second, rep);
	++dirty_;
	refresh_row();
	refresh_highlighting();
}

std::string InputField::as_utf8() const
{
	return rows_ 
	| std::views::transform([](const EditorRow& u) -> std::string
	{
		std::string out{};
		u.chars.toUTF8String(out);
		return out;
	})
	| std::views::join_with('\n')
	| std::ranges::to<std::string>();
}

std::string unescape_string(bool unescape, const icu::UnicodeString& str)
{
	std::string writeback;

	if (unescape)
	{
		icu::UnicodeString unesc = str.unescape();
		return unesc.toUTF8String(writeback);
	}
	else
	{
		return str.toUTF8String(writeback);
	}
}

std::string InputField::render_line_utf8(bool unescape) const
{
	return unescape_string(unescape, row_it_->render);
}

std::string InputField::line_utf8(bool unescape) const
{
	return unescape_string(unescape, row_it_->chars);
}

size_t InputField::render_line_length() const
{
	const icu::UnicodeString& chars = row_it_->chars;
	return chars.countChar32();
}

InputField::HandlerReturn InputField::accept_input(std::string_view input) const
{
	if (input.size() == 0)
		return HandlerReturn::Invalid;

	switch (input[0])
	{
		case '\r': return HandlerReturn::Return;
		case '\t': return HandlerReturn::Tab;
		case '\x7f': return HandlerReturn::EraseBack;
		case CTRL_KEY('s'): return HandlerReturn::WantSave;
		case CTRL_KEY('u'): return HandlerReturn::CutHome;
		case '\x1b':
		{
			if (input.size() == 1)
				return HandlerReturn::WantExit;

			if (input[1] == '\0')
				return HandlerReturn::WantExit;
			
			if (input[1] == '[' && input.size() >= 3)
			{
				switch(input[2])
				{
					case 'A': return HandlerReturn::MoveUp;
					case 'B': return HandlerReturn::MoveDown;
					case 'C': return HandlerReturn::MoveForward;
					case 'D': return HandlerReturn::MoveBackward;
					case 'H': return HandlerReturn::MoveHome;
					case 'F': return HandlerReturn::MoveEnd;
					case '3': return HandlerReturn::EraseFront;
					default: return HandlerReturn::Custom;
				}
			}
			
			return HandlerReturn::Invalid;
		}
		default: break;
	}

	return HandlerReturn::PutChar;
}

InputField::EventResponse InputField::handle_event(std::string_view input, HandlerReturn event)
{
	if (input.size() == 0)
		return EventResponse::Invalid;

	/* Clean erroneous nulls (we should fix this somewhere else). */
	while (input.length() && input.back() == '\0')
	{
		input.remove_suffix(1);
	}

	switch (event)
	{
		case HandlerReturn::Tab:
		case HandlerReturn::PutChar: 
		{
			insert_utf8(input);
			return EventResponse::Handled;
		}
		case HandlerReturn::Return:
		{
			if (params_.multiline)
			{
				add_row();
			}
			return EventResponse::Return;
		}
		case HandlerReturn::EraseBack:
		{
			remove_back();
			return EventResponse::Handled;
		}
		case HandlerReturn::EraseFront:
		{
			remove_front();
			return EventResponse::Handled;
		}
		case HandlerReturn::MoveUp:
		{
			move_up();
			return EventResponse::Handled;
		}
		case HandlerReturn::MoveDown:
		{
			move_down();
			return EventResponse::Handled;
		}
		case HandlerReturn::MoveForward:
		{
			move_right();
			return EventResponse::Handled;
		}
		case HandlerReturn::MoveBackward:
		{
			move_left();
			return EventResponse::Handled;
		}
		case HandlerReturn::MoveHome:
		{
			move_home();
			return EventResponse::Handled;
		}
		case HandlerReturn::MoveEnd:
		{
			move_end();
			return EventResponse::Handled;
		}
		case HandlerReturn::CutHome:
		{
			remove_home();
			return EventResponse::Handled;
		}
		case HandlerReturn::CutEnd:
		{
			remove_end();
			return EventResponse::Handled;
		}
		case HandlerReturn::WantSave: return EventResponse::WantSave;
		case HandlerReturn::WantExit: return EventResponse::WantExit;
		case HandlerReturn::Invalid: return EventResponse::Invalid;
		case HandlerReturn::Custom: return EventResponse::Unhandled;
	}

	return EventResponse::Unhandled;
}

InputField::EventResponse InputField::feed(std::string_view input, EventFilterFn filter)
{
	HandlerReturn event = accept_input(input);

	if (filter && std::invoke(filter, input, event) == EventFilterResponse::Handled)
		return EventResponse::Delegated;

	return handle_event(input, event);
}

int32_t InputField::move_to(int32_t n)
{
	col_it_->first();
	if (col_ = col_it_->next(n); col_ == icu::BreakIterator::DONE)
	{
		col_ = col_it_->last();
	}
	
	return col_;
}

int32_t InputField::move_up()
{
	if (row_ == 0)
		return 0;

	--row_;
	--row_it_;
	refresh_row();
	return 1;
}

int32_t InputField::move_up(int32_t count)
{
	for (int32_t i = 0; i < count; ++i)
	{
		if (!move_up())
			return i;
	}
	return count;
}

int32_t InputField::move_down()
{
	if (row_ == rows_.size() - 1)
		return false;

	++row_;
	++row_it_;
	refresh_row();
	return 1;
}

int32_t InputField::move_down(int32_t count)
{
	for (int32_t i = 0; i < count; ++i)
	{
		if (!move_down())
			return i;
	}
	return count;
}

int32_t InputField::move_left()
{
	if (col_ == 0)
		return 0;

	if (col_ = col_it_->previous(); col_ == icu::BreakIterator::DONE)
	{
		col_ = col_it_->first();
		return 0;
	}

	return 1;
}

int32_t InputField::move_left(int32_t count)
{
	for (int32_t i = 0; i < count; ++i)
	{
		if (!move_left())
			return i;
	}
	return count;
}

int32_t InputField::move_home()
{
	return move_left(curr_row_bytes_);
}

int32_t InputField::move_right()
{
	if (col_ == (curr_row_bytes_))
		return 0;

	if (col_ = col_it_->next(); col_ == icu::BreakIterator::DONE)
	{
		col_ = col_it_->last();
		return 0;
	}
	
	return 1;
}

int32_t InputField::move_right(int32_t count)
{
	for (int32_t i = 0; i < count; ++i)
	{
		if (!move_right())
			return i;
	}
	return count;
}

int32_t InputField::move_end()
{
	return move_right(curr_row_bytes_);
}

void InputField::move_cursor(int32_t x, int32_t y)
{
	if (y > 0)
		move_down(y);
	else if (y < 0)
		move_up(std::abs(y));

	if (x > 0)
		move_right(x);
	else if (x < 0)
		move_left(std::abs(x));
}

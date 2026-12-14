#pragma once

#include <unicode/utypes.h>
#include <unicode/ucol.h>
#include <unicode/ustring.h>
#include <unicode/ustream.h>
#include <unicode/brkiter.h>

#include <string>
#include <format>
#include <functional>
#include <ostream>
#include <string_view>
#include <utility>

#define ESC "\x1b"
#define CSI "\x1b["
#define DEL "\x7f"
#define EOT "\x03"
#define CTRL_KEY(k) ((k) & 0x1f)
#define OSC_BEGIN(code) "\x1b]" #code ";"
#define OSC_END "\x1b\x5c"
#define CSI_CODE(code) "\x1b[" #code "m"
#define CSI_PLACEHOLDER "\x1b[{}m"
#define CSI_RESET CSI_CODE(0)
#define LINE_BEGIN ESC "(0"
#define LINE_END ESC "(B"
#define BEGIN_ALT_SCREEN_BUFFER CSI "?1049h"
#define END_ALT_SCREEN_BUFFER CSI "?1049l"
#define CLEAR_SCREEN CSI "2J"
#define CLEAR_CURSOR CSI "H"
#define CLEAR_LINE CSI "K"
#define MOVE_CURSOR(x, y) CSI #y ";" #x "H"
#define MOVE_CURSOR_FORMAT(x, y) std::format(CSI "{};{}H", y, x)
#define MOVE_CURSOR_PLACEHOLDER CSI "{};{}H"
#define SHOW_CURSOR CSI "?25h"
#define HIDE_CURSOR CSI "?25l"
#define ENABLE_CURSOR_BLINK CSI "?12h"
#define DISABLE_CURSOR_BLINK CSI "?12l"
#define CURSOR_UP CSI "A"
#define CURSOR_DOWN CSI "B"
#define CURSOR_RIGHT CSI "C"
#define CURSOR_LEFT CSI "D"
#define DELETE_CHAR CSI "P"
#define ERASE_CHAR CSI "X"
#define REVERSE_VIDEO CSI_CODE(7)
#define SAVE_CURSOR ESC "7"
#define RESTORE_CURSOR ESC "8"
#define ERASE_FROM CSI "0K"
#define ERASE_UNTIL CSI "1K"
#define BLINK_FAST CSI 5
#define BLINK_SLOW CSI 6 



enum class TermColor
{
	Black,
	Red,
	Green,
	Yellow,
	Blue,
	Magenta,
	Cyan,
	White,
	BrightBlack,
	BrightRed,
	BrightGreen,
	BrightYellow,
	BrightBlue,
	BrightMagenta,
	BrightCyan,
	BrightWhite,
};

//class icu::UnicodeString;

namespace TermUtils
{

	enum class TermJustification
	{
		Left,
		Center,
		Right,
	};

	class Text
	{
	public:
		explicit Text(std::string value) : value_(std::move(value)) {}

		const std::string& str() const noexcept { return value_; }

		friend std::ostream& operator<<(std::ostream& stream, const Text& value)
		{
			return stream << value.value_;
		}

	private:
		std::string value_;
	};

	using Effect = std::function<std::string(std::string_view)>;

	Text text(std::string value);

	template<typename ...Args>
	Text text(std::format_string<Args...> fmt, Args&& ...args)
	{
		return text(std::format(fmt, std::forward<Args>(args)...));
	}

	Text operator|(Text value, const Effect& effect);
	Effect operator|(Effect first, Effect second);

	Effect foreground(TermColor color);
	Effect background(TermColor color);
	Effect color(TermColor foreground, TermColor background);
	Effect bold();
	Effect underline();
	Effect reverse_video();
	Effect line_graphics();
	Effect blink_slow();
	Effect blink_fast();

	std::string strip_ansi(const std::string& in);

	Text horizontal_line(int32_t length, char glyph = '-');
	Text bar_text(int32_t length);
	Text bar_text(std::string label, int32_t length, TermJustification justification = TermJustification::Left);
	Text heading(std::string title, int32_t width);

	Text pixel(int32_t x, int32_t y, std::string c);
	Text line(int32_t length);
	Text msg_line(std::string str, int32_t length);
	Text msg_line(std::string str, int32_t width, TermJustification justification);
	Text bar(int32_t length);
	Text status_line(int32_t line, int32_t width, std::string left, std::string right);
	Text status_line(int32_t line, int32_t width, const icu::UnicodeString& left, std::string right);
	Text status_line(int32_t line, int32_t width, const icu::UnicodeString& left, const icu::UnicodeString& right);
	Text line(int32_t x1, int32_t y1, int32_t x2, int32_t y2, std::string out_char);
	Text frame(int32_t x1, int32_t y1, int32_t x2, int32_t y2);
	Text frame(int32_t x1, int32_t y1, int32_t x2, int32_t y2, std::string msg);
};

template<>
struct std::formatter<TermUtils::Text> : std::formatter<std::string>
{
	auto format(const TermUtils::Text& value, auto& ctx) const
	{
		return std::formatter<std::string>::format(value.str(), ctx);
	}
};
#pragma once

#include <string>

#define DBC_DWORD unsigned long

namespace DbcWin
{

	struct TermInfo
	{
		short width{0};
		short height{0};
	};

	void set_flags(DBC_DWORD& flags, DBC_DWORD flag);
	void unset_flags(DBC_DWORD& flags, DBC_DWORD flag);
	bool try_set_flags(DBC_DWORD handle, DBC_DWORD flags);
	bool try_unset_flags(DBC_DWORD handle, DBC_DWORD flags);

	bool enable_vtt_mode();
	bool disable_vtt_mode();
	bool enable_raw_mode();
	bool disable_raw_mode();
	bool enable_utf8_mode();
	bool disable_sigterm();
	bool consume_ctrl_c();

	TermInfo get_term_info();

	std::string getch();

	/* Read Unicode (UTF-16) input from console */
	std::wstring read_console_input_w();

	/* Wait 100ms and if nothing was given, skip. */
	bool wait_skip();

	std::string utf16_to_utf8(const std::wstring& wstr);

	std::string fetch_terminal_events();

};

#undef DBC_DWORD
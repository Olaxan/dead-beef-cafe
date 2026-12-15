#pragma once

#include "filesystem.h"
#include "input_field.h"

#include <string>
#include <string_view>

class EditorState : public InputField
{
public:

	EditorState() = delete;

	EditorState(int32_t width, int32_t height, bool multiline = true)
		: InputField(InputFieldParams{.multiline = multiline}), width_(width), height_(height)
	{}

	/* Get the filename of the current file, or a default if the file has never been saved. */
	std::string_view get_filename() const { return has_file() ? path_->get_name() : "*new file*"; }

	/* Returns whether the current file has had modifications done since the last save. */
	bool is_dirty() const { return dirty_ > 0; }

	/* Return whether this file has ever been saved (has a file path). */
	bool has_file() const { return path_.has_value(); }

	/* Returns the last-saved-to file path, if the file has been saved, or nullopt otherwise. */
	std::optional<FilePath> get_path() const { return path_; }

	/* Set the new dirtiness state of the file (number of modifications since last save). */
	void set_dirty(int32_t new_dirty) { dirty_ = new_dirty; }

	/* Set the save-to filepath of the file. */
	void set_path(FilePath new_path);

	/* Open a file and load some text from it. */
	bool set_file(FilePath path, std::string_view str);

	void set_size(int32_t width, int32_t height)
	{
		width_ = width;
		height_ = height;
	}

	void set_status(std::string new_status)
	{
		status_ = icu::UnicodeString::fromUTF8(std::move(new_status));
	}

	void set_status(const char* new_status)
	{
		status_ = icu::UnicodeString(new_status);
	}

	void reset_status() { status_.remove(); }

	/* Get a ANSI string to print this to console.
	This should be made replaceable (it is not the editor's job). */
	std::string get_printout() const;

protected:

	void update_syntax_highlighter();

protected:

	int32_t width_{1};
	int32_t height_{1};
	mutable int32_t viewport_top_{0};
	mutable int32_t viewport_left_{0};
	icu::UnicodeString status_{};
	std::optional<FilePath> path_{};

};
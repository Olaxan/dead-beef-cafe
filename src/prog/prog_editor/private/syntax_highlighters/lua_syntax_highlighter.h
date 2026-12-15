#pragma once

#include "syntax_highlighter.h"

std::expected<std::shared_ptr<const SyntaxHighlighter>, std::string> create_lua_syntax_highlighter();

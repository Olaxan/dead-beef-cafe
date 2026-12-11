#--------------------------------------------------------------------------
# Term
# This module contains tools for terminal I/O.
#--------------------------------------------------------------------------

ADD_GAME_MODULE(term common)

FILE(GLOB term_syntax_highlighters CONFIGURE_DEPENDS private/syntax_highlighters/*.cpp)
TARGET_SOURCES(term PRIVATE ${term_syntax_highlighters})

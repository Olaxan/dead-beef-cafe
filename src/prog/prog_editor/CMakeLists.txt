#--------------------------------------------------------------------------
# ProgEdit
# Text editor with syntax highlighting.
#--------------------------------------------------------------------------

FIND_PACKAGE(CLI11 CONFIG REQUIRED)

ADD_GAME_MODULE(ProgEdit common term tech CLI11::CLI11)

FILE(GLOB prog_editor_syntax_highlighters CONFIGURE_DEPENDS private/syntax_highlighters/*.cpp)
TARGET_SOURCES(ProgEdit PRIVATE ${prog_editor_syntax_highlighters})

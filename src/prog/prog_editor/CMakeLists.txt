#--------------------------------------------------------------------------
# ProgEdit
# Text editor with syntax highlighting.
#--------------------------------------------------------------------------

FIND_PACKAGE(CLI11 CONFIG REQUIRED)

ADD_GAME_MODULE(ProgEdit common term tech CLI11::CLI11)

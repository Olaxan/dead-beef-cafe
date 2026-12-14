#--------------------------------------------------------------------------
# ProgShell
# The main DBC shell.
#--------------------------------------------------------------------------

FIND_PACKAGE(CLI11 CONFIG REQUIRED)

ADD_GAME_MODULE(ProgShell common term tech CLI11::CLI11)

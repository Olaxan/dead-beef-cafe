#--------------------------------------------------------------------------
# ProgSys
# OS technical programs.
#--------------------------------------------------------------------------

FIND_PACKAGE(CLI11 CONFIG REQUIRED)

ADD_GAME_MODULE(ProgSys common term tech CLI11::CLI11)

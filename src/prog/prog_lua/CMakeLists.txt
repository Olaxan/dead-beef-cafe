#--------------------------------------------------------------------------
# ProgLua
# Lua embeddings for the game.
#--------------------------------------------------------------------------

FIND_PACKAGE(unofficial-luau CONFIG REQUIRED)
FIND_PACKAGE(CLI11 CONFIG REQUIRED)

ADD_GAME_MODULE(ProgLua common term tech CLI11::CLI11 unofficial::luau::Luau.VM unofficial::luau::Luau.Compiler)

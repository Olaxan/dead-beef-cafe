#--------------------------------------------------------------------------
# ProgLua
# Lua embeddings for the game.
#--------------------------------------------------------------------------

FIND_PATH(SOL2_INCLUDE_DIRS "sol/abort.hpp")

FIND_PACKAGE(CLI11 CONFIG REQUIRED)
FIND_PACKAGE(Lua REQUIRED)

ADD_GAME_MODULE(ProgLua common term tech CLI11::CLI11)
TARGET_INCLUDE_DIRECTORIES(ProgLua PRIVATE ${SOL2_INCLUDE_DIRS} ${LUA_INCLUDE_DIR})
TARGET_LINK_LIBRARIES(ProgLua PUBLIC ${LUA_LIBRARIES})

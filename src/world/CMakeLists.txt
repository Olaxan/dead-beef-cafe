#--------------------------------------------------------------------------
# World
# This module emulates the living world and contains all network simulation,
# that can exist without the player's involvement.
#--------------------------------------------------------------------------

FIND_PACKAGE(Taskflow CONFIG REQUIRED)

ADD_GAME_MODULE(world tech social services utils proto common tags archive Taskflow::Taskflow)

#--------------------------------------------------------------------------
# ProgWorld
# This module emulates the living progworld and contains all network simulation,
# that can exist without the player's involvement.
#--------------------------------------------------------------------------

ADD_GAME_MODULE(progworld world worldgen term progutils JsonWorldgenConfig JsonLocaleConfig flatbuffers_schemas)

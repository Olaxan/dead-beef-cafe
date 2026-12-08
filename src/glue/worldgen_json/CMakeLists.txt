#--------------------------------------------------------------------------
# JsonWorldgenConfig
# Adapter for loading world generation plans without exposing FlatBuffers
# to the world generation module.
#--------------------------------------------------------------------------

ADD_GAME_MODULE(JsonWorldgenConfig worldgen flatbuffers_schemas)

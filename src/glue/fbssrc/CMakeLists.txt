#--------------------------------------------------------------------------
# fbssrc
# fbssrcrams that can run on hosts in the world
#--------------------------------------------------------------------------

FIND_PACKAGE(mio REQUIRED)
ADD_GAME_MODULE(FlatbufDatasource flatbuffers_schemas common utils tech mio::mio)

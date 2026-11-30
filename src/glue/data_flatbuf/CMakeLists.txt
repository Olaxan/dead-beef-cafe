#--------------------------------------------------------------------------
# FlatbufDatasource
# A memory-mapped flatbuffers implementation for a DBC datasource
# (i.e. an asset pack).
#--------------------------------------------------------------------------

FIND_PACKAGE(mio REQUIRED)
ADD_GAME_MODULE(FlatbufDatasource flatbuffers_schemas common utils tech mio::mio)

FUNCTION(ADD_GAME_MODULE module_name)
    PROJECT(${module_name})
    
    FILE(GLOB module_headers CONFIGURE_DEPENDS public/*.h)
    FILE(GLOB module_sources CONFIGURE_DEPENDS private/*.cpp)

    SET(module_files ${module_headers} ${module_sources})

    SOURCE_GROUP("${module_name}" FILES ${module_files})

    ADD_LIBRARY(${module_name} STATIC ${module_files})

    TARGET_LINK_LIBRARIES(${module_name} PUBLIC
        ${ARGN}
    )

    TARGET_INCLUDE_DIRECTORIES(${module_name} PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/public
    )
ENDFUNCTION()

FUNCTION(ADD_GAME_MODULE_STRUCT module_name)
    PROJECT(${module_name})
    
    FILE(GLOB_RECURSE module_headers CONFIGURE_DEPENDS public/*.h)
    FILE(GLOB_RECURSE module_sources CONFIGURE_DEPENDS private/*.cpp)

    SET(module_files ${module_headers} ${module_sources})

    SOURCE_GROUP("${module_name}" FILES ${module_files})

    ADD_LIBRARY(${module_name} STATIC ${module_files})

    TARGET_LINK_LIBRARIES(${module_name} PUBLIC
        ${ARGN}
    )

    TARGET_INCLUDE_DIRECTORIES(${module_name} PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/public
    )
ENDFUNCTION()

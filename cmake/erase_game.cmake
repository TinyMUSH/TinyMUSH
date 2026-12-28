# cmake -DGAME=<directory> -P erase_game.cmake : erase the directory of a personal installation

if(NOT EXISTS "${GAME}")
    return()
endif()

file(GLOB content "${GAME}/*")

if(content AND NOT (EXISTS "${GAME}/netmush" AND EXISTS "${GAME}/configs/netmush.conf"))
    message(FATAL_ERROR "${GAME} is not the directory of a game: nothing is erased")
endif()

file(REMOVE_RECURSE "${GAME}")
message("-- Erased ${GAME}")

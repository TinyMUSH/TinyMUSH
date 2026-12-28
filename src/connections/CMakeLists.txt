# Programs that carry the connections of the players: the game starts them.
# They share the code of the characters with the server, and nothing else.
add_executable(mush-telnet connection.c connection.h connection_terminal.c connection_terminal.h messages.h telnet.c ${CMAKE_SOURCE_DIR}/src/netmush/core_characters.c)
target_include_directories(mush-telnet PRIVATE ${UTF8PROC_INCLUDE_DIR})
target_link_libraries(mush-telnet PRIVATE ${UTF8PROC_LIBRARY})
install(TARGETS mush-telnet DESTINATION ${TINYMUSH_BINARY_DIRECTORY})

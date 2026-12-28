# Programs that carry the connections of the players: the game starts them.
# They share the code of the characters with the server, and nothing else.
add_executable(mush-telnet connection.c connection.h connection_terminal.c connection_terminal.h messages.h telnet.c ${CMAKE_SOURCE_DIR}/src/netmush/core_characters.c)
target_include_directories(mush-telnet PRIVATE ${UTF8PROC_INCLUDE_DIR})
target_link_libraries(mush-telnet PRIVATE ${UTF8PROC_LIBRARY})
install(TARGETS mush-telnet DESTINATION ${TINYMUSH_BINARY_DIRECTORY})

# SSH is optional
option(USE_SSH "Build mush-ssh, for the players who use SSH, if libssh is there" ON)
set(LIBSSH_WANTED 0.10)

if(USE_SSH)
    find_path(LIBSSH_INCLUDE_DIR libssh/libssh_version.h PATHS /opt/homebrew/include /usr/local/include /opt/local/include)
    find_library(LIBSSH_LIBRARY ssh HINTS ${LIBSSH_INCLUDE_DIR}/../lib)
endif()

if(USE_SSH AND LIBSSH_INCLUDE_DIR AND LIBSSH_LIBRARY)
    file(STRINGS ${LIBSSH_INCLUDE_DIR}/libssh/libssh_version.h LIBSSH_VERSION REGEX "^#define LIBSSH_VERSION_(MAJOR|MINOR) ")
    string(REGEX REPLACE "[^0-9]*([0-9]+)[^0-9]*([0-9]+).*" "\\1.\\2" LIBSSH_VERSION "${LIBSSH_VERSION}")
endif()

if(LIBSSH_VERSION AND NOT LIBSSH_VERSION VERSION_LESS LIBSSH_WANTED)
    message(STATUS "SSH: mush-ssh, with libssh ${LIBSSH_VERSION}")
    add_executable(mush-ssh connection.c connection.h connection_terminal.c connection_terminal.h messages.h ssh.c ${CMAKE_SOURCE_DIR}/src/netmush/core_characters.c)
    target_include_directories(mush-ssh PRIVATE ${UTF8PROC_INCLUDE_DIR} ${LIBSSH_INCLUDE_DIR})
    target_link_libraries(mush-ssh PRIVATE ${UTF8PROC_LIBRARY} ${LIBSSH_LIBRARY})
    install(TARGETS mush-ssh DESTINATION ${TINYMUSH_BINARY_DIRECTORY})
elseif(USE_SSH)
    message(STATUS "SSH: no, libssh ${LIBSSH_WANTED} or newer is missing (apt install libssh-dev, or brew install libssh)")
else()
    message(STATUS "SSH: no")
endif()

# Programs that carry the connections of the players: the game starts them.
# They share the code of the characters with the server, and nothing else.
add_executable(netmush-telnet connection.c connection.h connection_terminal.c connection_terminal.h messages.h telnet.c ${CMAKE_SOURCE_DIR}/src/netmush/core_characters.c)
target_include_directories(netmush-telnet PRIVATE ${UTF8PROC_INCLUDE_DIR})
target_link_libraries(netmush-telnet PRIVATE ${UTF8PROC_LIBRARY})
install(TARGETS netmush-telnet DESTINATION ${TINYMUSH_BINARY_DIRECTORY})

# SSH is optional
option(USE_SSH "Build netmush-ssh, for the players who use SSH, if libssh is there" ON)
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
    message(STATUS "SSH: netmush-ssh, with libssh ${LIBSSH_VERSION}")
    add_executable(netmush-ssh connection.c connection.h connection_terminal.c connection_terminal.h messages.h ssh.c ${CMAKE_SOURCE_DIR}/src/netmush/core_characters.c)
    target_include_directories(netmush-ssh PRIVATE ${UTF8PROC_INCLUDE_DIR} ${LIBSSH_INCLUDE_DIR})
    target_link_libraries(netmush-ssh PRIVATE ${UTF8PROC_LIBRARY} ${LIBSSH_LIBRARY})
    install(TARGETS netmush-ssh DESTINATION ${TINYMUSH_BINARY_DIRECTORY})
elseif(USE_SSH)
    message(STATUS "SSH: no, libssh ${LIBSSH_WANTED} or newer is missing (apt install libssh-dev, or brew install libssh)")
else()
    message(STATUS "SSH: no")
endif()

# Until v4.0.0.1275, these programs had other names
install(CODE "file(REMOVE \"\$ENV{DESTDIR}${TINYMUSH_BINARY_DIRECTORY}/mush-telnet\" \"\$ENV{DESTDIR}${TINYMUSH_BINARY_DIRECTORY}/mush-ssh\")")

# Slaves: programs that the game starts, apart from it. Those that carry the connections of the players share
# the code of the characters with the server, and nothing else.
find_package(Threads REQUIRED)
set(CONTROL_SOURCES control.c control.h messages.c messages.h)
set(CONNECTION_SOURCES ${CONTROL_SOURCES} connection.c connection.h connection_terminal.c connection_terminal.h ${CMAKE_SOURCE_DIR}/src/netmush/core_characters.c)
add_executable(netmush-telnet ${CONNECTION_SOURCES} telnet.c)
target_include_directories(netmush-telnet PRIVATE ${UTF8PROC_INCLUDE_DIR})
target_link_libraries(netmush-telnet PRIVATE ${UTF8PROC_LIBRARY} Threads::Threads)
install(TARGETS netmush-telnet DESTINATION ${TINYMUSH_BINARY_DIRECTORY})

# They carry no connection: the game gives them what takes time
add_executable(netmush-dns ${CONTROL_SOURCES} dns.c)
target_link_libraries(netmush-dns PRIVATE Threads::Threads)
add_executable(netmush-password ${CONTROL_SOURCES} password.c)
target_link_libraries(netmush-password PRIVATE ${CRYPT_LIBRARY} Threads::Threads)

if(CRYPT_INCLUDE_DIR)
    target_include_directories(netmush-password BEFORE PRIVATE ${CRYPT_INCLUDE_DIR})
endif()

if(HAVE_CRYPT_H)
    target_compile_definitions(netmush-password PRIVATE HAVE_CRYPT_H)
endif()

install(TARGETS netmush-dns netmush-password DESTINATION ${TINYMUSH_BINARY_DIRECTORY})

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
    add_executable(netmush-ssh ${CONNECTION_SOURCES} ssh.c)
    target_include_directories(netmush-ssh PRIVATE ${UTF8PROC_INCLUDE_DIR} ${LIBSSH_INCLUDE_DIR})
    target_link_libraries(netmush-ssh PRIVATE ${UTF8PROC_LIBRARY} ${LIBSSH_LIBRARY} Threads::Threads)
    install(TARGETS netmush-ssh DESTINATION ${TINYMUSH_BINARY_DIRECTORY})
elseif(USE_SSH)
    message(STATUS "SSH: no, libssh ${LIBSSH_WANTED} or newer is missing (apt install libssh-dev, or brew install libssh)")
else()
    message(STATUS "SSH: no")
endif()

# SQL is optional too: a slave for each engine, with the library that it needs
option(USE_SQLITE "Build netmush-sqlite, for the module sql, if SQLite is there" ON)
set(SQLITE_WANTED 3.37)

if(USE_SQLITE)
    find_package(SQLite3 ${SQLITE_WANTED})
endif()

if(USE_SQLITE AND SQLite3_FOUND)
    message(STATUS "SQL: netmush-sqlite, with SQLite ${SQLite3_VERSION}")
    add_executable(netmush-sqlite ${CONTROL_SOURCES} sql.c sql.h sql_sqlite.c)
    target_include_directories(netmush-sqlite PRIVATE ${SQLite3_INCLUDE_DIRS})
    target_link_libraries(netmush-sqlite PRIVATE ${SQLite3_LIBRARIES} Threads::Threads)

    include(CheckSymbolExists)
    set(CMAKE_REQUIRED_INCLUDES ${SQLite3_INCLUDE_DIRS})
    set(CMAKE_REQUIRED_LIBRARIES ${SQLite3_LIBRARIES})
    check_symbol_exists(sqlite3_hard_heap_limit64 sqlite3.h HAVE_SQLITE_HARD_LIMIT)
    unset(CMAKE_REQUIRED_INCLUDES)
    unset(CMAKE_REQUIRED_LIBRARIES)

    if(HAVE_SQLITE_HARD_LIMIT)
        target_compile_definitions(netmush-sqlite PRIVATE HAVE_SQLITE_HARD_LIMIT)
    endif()

    install(TARGETS netmush-sqlite DESTINATION ${TINYMUSH_BINARY_DIRECTORY})
elseif(USE_SQLITE)
    message(STATUS "SQL: no SQLite, version ${SQLITE_WANTED} or newer is missing (apt install libsqlite3-dev)")
else()
    message(STATUS "SQL: no SQLite")
endif()

# Until v4.0.0.1275, these programs had other names
install(CODE "file(REMOVE \"\$ENV{DESTDIR}${TINYMUSH_BINARY_DIRECTORY}/mush-telnet\" \"\$ENV{DESTDIR}${TINYMUSH_BINARY_DIRECTORY}/mush-ssh\")")

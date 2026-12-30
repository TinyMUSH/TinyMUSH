# Slaves: programs that the game starts, apart from it. Those that carry the connections of the players share
# the code of the characters with the server, and nothing else.
find_package(Threads REQUIRED)
set(CONTROL_SOURCES control.c control.h messages.c messages.h)
set(CONNECTION_SOURCES ${CONTROL_SOURCES} connection.c connection.h connection_terminal.c connection_terminal.h ${CMAKE_SOURCE_DIR}/src/netmush/core_characters.c)
add_executable(netmush-telnet ${CONNECTION_SOURCES} telnet.c)
target_include_directories(netmush-telnet PRIVATE ${UTF8PROC_INCLUDE_DIR})
target_link_libraries(netmush-telnet PRIVATE ${UTF8PROC_LIBRARY} Threads::Threads)
find_package(ZLIB)

if(ZLIB_FOUND)
    message(STATUS "Telnet: compression with zlib ${ZLIB_VERSION_STRING}")
    target_compile_definitions(netmush-telnet PRIVATE HAVE_ZLIB)
    target_link_libraries(netmush-telnet PRIVATE ZLIB::ZLIB)
else()
    message(STATUS "Telnet: no compression, zlib is missing (apt install zlib1g-dev)")
endif()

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

# TLS is optional: the same Telnet, in a program of its own, and the public API
option(USE_TLS "Build netmush-tls and netmush-api, for Telnet with TLS and the public API, if OpenSSL is there" ON)

if(USE_TLS)
    if(APPLE AND NOT OPENSSL_ROOT_DIR)
        find_path(OPENSSL_ROOT_DIR include/openssl/ssl.h PATHS /opt/homebrew/opt/openssl /usr/local/opt/openssl /opt/local NO_DEFAULT_PATH)
    endif()

    find_package(OpenSSL 3.0)
endif()

if(USE_TLS AND OPENSSL_FOUND)
    message(STATUS "TLS: netmush-tls, with OpenSSL ${OPENSSL_VERSION}")
    add_executable(netmush-tls ${CONNECTION_SOURCES} telnet.c tls.c tls.h)
    target_compile_definitions(netmush-tls PRIVATE WITH_TLS)
    target_include_directories(netmush-tls PRIVATE ${UTF8PROC_INCLUDE_DIR})
    target_link_libraries(netmush-tls PRIVATE ${UTF8PROC_LIBRARY} OpenSSL::SSL Threads::Threads)
    install(TARGETS netmush-tls DESTINATION ${TINYMUSH_BINARY_DIRECTORY})

    # The public API. OpenSSL also calculates its answers
    message(STATUS "API: netmush-api, with OpenSSL ${OPENSSL_VERSION}")
    set(CLIENT_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/client)
    set(CLIENT_HEADER ${CMAKE_CURRENT_BINARY_DIR}/api_client.h)
    add_custom_command(OUTPUT ${CLIENT_HEADER}
        COMMAND ${CMAKE_COMMAND} -DOUTPUT=${CLIENT_HEADER} -DDIRECTORY=${CLIENT_DIRECTORY} -P ${CMAKE_CURRENT_SOURCE_DIR}/client.cmake
        DEPENDS client.cmake ${CLIENT_DIRECTORY}/index.html ${CLIENT_DIRECTORY}/client.css ${CLIENT_DIRECTORY}/client.js ${CLIENT_DIRECTORY}/panels.js ${CLIENT_DIRECTORY}/messages.js ${CLIENT_DIRECTORY}/sounds.js
        VERBATIM)
    add_executable(netmush-api ${CONNECTION_SOURCES} api.c ${CLIENT_HEADER} tls.c tls.h)
    target_include_directories(netmush-api PRIVATE ${UTF8PROC_INCLUDE_DIR} ${CMAKE_CURRENT_BINARY_DIR})
    target_link_libraries(netmush-api PRIVATE ${UTF8PROC_LIBRARY} OpenSSL::SSL OpenSSL::Crypto Threads::Threads)
    install(TARGETS netmush-api DESTINATION ${TINYMUSH_BINARY_DIRECTORY})
elseif(USE_TLS)
    message(STATUS "TLS: no, OpenSSL 3 or newer is missing (apt install libssl-dev, or brew install openssl)")
else()
    message(STATUS "TLS: no")
endif()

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

option(USE_PGSQL "Build netmush-pgsql, for the module sql, if the library of PostgreSQL is there" ON)
option(USE_MYSQL "Build netmush-mysql, for the module sql, if the library of MariaDB is there" ON)

# Build the slave of a server: its name, its source, its name for people, and its package
function(add_sql_server program source title package include library)
    if(include AND library)
        message(STATUS "SQL: ${program}, for ${title}")
        add_executable(${program} ${CONTROL_SOURCES} sql.c sql.h ${source})
        target_include_directories(${program} PRIVATE ${include})
        target_link_libraries(${program} PRIVATE ${library} Threads::Threads)
        install(TARGETS ${program} DESTINATION ${TINYMUSH_BINARY_DIRECTORY})
    else()
        message(STATUS "SQL: no ${title}, its library is missing (apt install ${package})")
    endif()
endfunction()

if(USE_PGSQL)
    find_path(PGSQL_INCLUDE_DIR libpq-fe.h PATH_SUFFIXES postgresql PATHS /opt/homebrew/opt/libpq/include /usr/local/opt/libpq/include)
    find_library(PGSQL_LIBRARY pq HINTS ${PGSQL_INCLUDE_DIR}/../lib)
    add_sql_server(netmush-pgsql sql_pgsql.c "PostgreSQL" libpq-dev "${PGSQL_INCLUDE_DIR}" "${PGSQL_LIBRARY}")
endif()

if(USE_MYSQL)
    # The library of MySQL does not have the functions that do not wait
    find_path(MARIADB_INCLUDE_DIR mariadb_version.h PATH_SUFFIXES mariadb PATHS /opt/homebrew/opt/mariadb-connector-c/include /usr/local/opt/mariadb-connector-c/include)
    find_library(MARIADB_LIBRARY mariadb HINTS ${MARIADB_INCLUDE_DIR}/../../lib PATH_SUFFIXES mariadb)
    add_sql_server(netmush-mysql sql_mysql.c "MySQL and MariaDB" libmariadb-dev "${MARIADB_INCLUDE_DIR}" "${MARIADB_LIBRARY}")
endif()

# Until v4.0.0.1275, these programs had other names
install(CODE "file(REMOVE \"\$ENV{DESTDIR}${TINYMUSH_BINARY_DIRECTORY}/mush-telnet\" \"\$ENV{DESTDIR}${TINYMUSH_BINARY_DIRECTORY}/mush-ssh\")")

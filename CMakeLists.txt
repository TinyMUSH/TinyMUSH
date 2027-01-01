cmake_minimum_required(VERSION 3.21.0)

###############################################################################
# TinyMUSH configuration
#

# Maximum length of a delimiter
set(MAX_DELIM_LEN 128)

# Maximum # of iter levels
set(MAX_ITER_NESTING 1024)

# Number of env vars (%0 et al)
set(NUM_ENV_VARS 10)

# Maximum parse depth to prevent stack overflow
set(MAX_BOOLEXP_PARSE_DEPTH 100)

# Memory alignment for MEMTRACK structures (bytes)
# Detect optimal alignment based on architecture if not explicitly set
if(NOT DEFINED MEMTRACK_ALIGNMENT)
    # Detect processor architecture
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64|amd64")
        set(MEMTRACK_ALIGNMENT 16 CACHE STRING "Memory alignment for MEMTRACK structures (16 bytes for x86_64)")
    elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64|ARM64")
        set(MEMTRACK_ALIGNMENT 16 CACHE STRING "Memory alignment for MEMTRACK structures (16 bytes for ARM64)")
    elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "i386|i686|x86")
        set(MEMTRACK_ALIGNMENT 8 CACHE STRING "Memory alignment for MEMTRACK structures (8 bytes for 32-bit x86)")
    elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "arm|armv7")
        set(MEMTRACK_ALIGNMENT 8 CACHE STRING "Memory alignment for MEMTRACK structures (8 bytes for 32-bit ARM)")
    else()
        set(MEMTRACK_ALIGNMENT 16 CACHE STRING "Memory alignment for MEMTRACK structures (16 bytes default)")
    endif()
else()
    set(MEMTRACK_ALIGNMENT ${MEMTRACK_ALIGNMENT} CACHE STRING "Memory alignment for MEMTRACK structures (user override)")
endif()

# PCRE2 configuration
set(PCRE2_CODE_UNIT_WIDTH 8)

###############################################################################
# Project configuration
#

include("${CMAKE_SOURCE_DIR}/cmake/version.cmake")

get_git_tag_version("4.0.0.0" TINYMUSH_GIT_VERSION TINYMUSH_GIT_HASH TINYMUSH_GIT_DIRTY)
get_git_tag_date("2000-01-01 00:00:00 -0000" TINYMUSH_GIT_RELEASE_DATE)
SET(TINYMUSH_AUTHOR "TinyMUSH Development Team")
SET(TINYMUSH_CONTACT "tinymush@googlegroups.com")
SET(TINYMUSH_COPYRIGHT "Copyright (C) TinyMUSH Development Team")
SET(TINYMUSH_LICENSE "Artistic License")
string(TIMESTAMP TINYMUSH_BUILD_DATE "%Y-%m-%d %H:%M:%S")

###############################################################################
# TINYMUSH_RELEASE_STATUS values:
# 0 = ALPHA,
# 1 = BETA,
# 2 = CANDIDATE,
# 3 = STABLE
#
set(TINYMUSH_RELEASE_STATUS 0)

project(TinyMUSH VERSION ${TINYMUSH_GIT_VERSION} DESCRIPTION "TinyMUSH Game Server" HOMEPAGE_URL https://github.com/TinyMUSH/ LANGUAGES C)

# The code is C17. It must also compile as C23: a test build uses -DCMAKE_C_STANDARD=23
set(CMAKE_C_STANDARD 17 CACHE STRING "Version of the C language: 17 or 23")
set_property(CACHE CMAKE_C_STANDARD PROPERTY STRINGS 17 23)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

# Set default build type to Debug if not specified
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Choose the type of build." FORCE)
    set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS "Debug" "Release" "MinSizeRel" "RelWithDebInfo")
endif()

# personal: one game, with its own server, in one directory
# system:   one server for all the games of the computer. tinymush-create makes the directory of a game
set(TINYMUSH_INSTALL "personal" CACHE STRING "Kind of installation: personal or system")
set_property(CACHE TINYMUSH_INSTALL PROPERTY STRINGS personal system)

if(TINYMUSH_INSTALL STREQUAL "personal")
    set(TINYMUSH_DEFAULT_PREFIX "${CMAKE_SOURCE_DIR}/game")
elseif(TINYMUSH_INSTALL STREQUAL "system")
    set(TINYMUSH_DEFAULT_PREFIX "/usr/local")
else()
    message(FATAL_ERROR "TINYMUSH_INSTALL must be personal or system")
endif()

# The other kind of installation, tried before in this build directory, can have left its default prefix
if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT OR CMAKE_INSTALL_PREFIX STREQUAL "${TINYMUSH_LAST_DEFAULT_PREFIX}")
    set(CMAKE_INSTALL_PREFIX "${TINYMUSH_DEFAULT_PREFIX}" CACHE PATH "default install path" FORCE)
endif()

set(TINYMUSH_LAST_DEFAULT_PREFIX "${TINYMUSH_DEFAULT_PREFIX}" CACHE INTERNAL "")

# Build optimizations
option(TINYMUSH_USE_CCACHE "Use ccache for faster rebuilds" ON)
option(TINYMUSH_USE_LTO "Enable link-time optimization for Release builds" ON)


# A program made for this processor may not run on another one
if(TINYMUSH_INSTALL STREQUAL "personal")
    option(TINYMUSH_NATIVE "Use all the instructions of this processor in Release builds" ON)
else()
    option(TINYMUSH_NATIVE "Use all the instructions of this processor in Release builds" OFF)
endif()

if(TINYMUSH_USE_CCACHE)
    find_program(CCACHE_PROGRAM ccache)
    if(CCACHE_PROGRAM)
        set(CMAKE_C_COMPILER_LAUNCHER "${CCACHE_PROGRAM}")
        message("-- Using ccache: ${CCACHE_PROGRAM}")
    endif()
endif()

if(TINYMUSH_USE_LTO AND CMAKE_BUILD_TYPE STREQUAL "Release")
    include(CheckIPOSupported)
    check_ipo_supported(RESULT ipo_supported OUTPUT ipo_error)
    if(ipo_supported)
        set(CMAKE_INTERPROCEDURAL_OPTIMIZATION TRUE)
        message("-- Enabled link-time optimization (LTO)")
    else()
        message(WARNING "LTO not supported: ${ipo_error}")
    endif()
endif()

# Compiler-specific optimizations
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    # Extra arguments are normal: notify() passes a NULL format and a message.
    add_compile_options(
        -Wall
        -Wextra
        # The functions of a table have the same arguments, which not all of them use. The fields left out of a structure are 0.
        -Wno-unused-parameter
        -Wno-missing-field-initializers
        -Wmissing-prototypes
        -Wredundant-decls
        # () means no argument at all in C23: write (void), or the arguments.
        -Wstrict-prototypes
        -Wno-format-extra-args
        # A text from a player must never be a format: use "%s".
        -Werror=format-security
        $<$<CONFIG:Release>:-O3>
        $<$<AND:$<CONFIG:Release>,$<BOOL:${TINYMUSH_NATIVE}>>:-march=native>
        $<$<CONFIG:Debug>:-Og>
        $<$<CONFIG:Debug>:-g3>
    )
endif()

# "%d" for an unsigned number, "%ld" for a size. An old Clang does not have it
include(CheckCCompilerFlag)
check_c_compiler_flag(-Wformat-signedness HAVE_FORMAT_SIGNEDNESS)
if(HAVE_FORMAT_SIGNEDNESS)
    add_compile_options(-Wformat-signedness)
endif()

if(TINYMUSH_GIT_DIRTY)
    message("-- Building ${PROJECT_NAME} ${TINYMUSH_GIT_VERSION}-${TINYMUSH_GIT_HASH}-dirty [${TINYMUSH_GIT_RELEASE_DATE}]")
else()
    message("-- Building ${PROJECT_NAME} ${TINYMUSH_GIT_VERSION}-${TINYMUSH_GIT_HASH} [${TINYMUSH_GIT_RELEASE_DATE}]")
endif()

message("-- CMAKE_INSTALL_PREFIX: ${CMAKE_INSTALL_PREFIX}")

if(TINYMUSH_INSTALL STREQUAL "system")
    include(GNUInstallDirs)
    set(TINYMUSH_GAME_DIRECTORY ".")
    set(TINYMUSH_GAME_PREFIX "")
    set(TINYMUSH_SHARE_DIRECTORY "${CMAKE_INSTALL_FULL_DATADIR}/tinymush")
    set(TINYMUSH_BINARY_DIRECTORY "${CMAKE_INSTALL_FULL_BINDIR}")
    set(TINYMUSH_MODULES_DIRECTORY "${CMAKE_INSTALL_FULL_LIBDIR}/tinymush/modules")
    set(TINYMUSH_SCRIPTS_DIRECTORY "${TINYMUSH_SHARE_DIRECTORY}/scripts")
    set(TINYMUSH_COMMON_TEXT_DIRECTORY "${TINYMUSH_SHARE_DIRECTORY}/docs")
else()
    set(TINYMUSH_GAME_DIRECTORY "${CMAKE_INSTALL_PREFIX}")
    set(TINYMUSH_GAME_PREFIX "${CMAKE_INSTALL_PREFIX}/")
    set(TINYMUSH_BINARY_DIRECTORY "${CMAKE_INSTALL_PREFIX}")
    set(TINYMUSH_MODULES_DIRECTORY "${CMAKE_INSTALL_PREFIX}/modules")
    set(TINYMUSH_SCRIPTS_DIRECTORY "${CMAKE_INSTALL_PREFIX}/scripts")
    set(TINYMUSH_COMMON_TEXT_DIRECTORY "")
endif()

set(CMAKE_ENABLE_EXPORTS ON)

include(CTest)
enable_testing()

find_program(TAR_BINARY tar)

# What a module must have in common with the server that loads it: see cmake/module_versions.cmake. Outside of git, the
# version is always the same: the headers, which have the structures, then make the difference
if(TINYMUSH_GIT_HASH)
    set(TINYMUSH_MODULE_BUILD "TinyMUSH ${TINYMUSH_GIT_VERSION}-${TINYMUSH_GIT_HASH}")
else()
    file(GLOB headers ${CMAKE_SOURCE_DIR}/src/netmush/*.h)
    set(contents "")

    foreach(header ${headers})
        file(SHA256 ${header} content)
        string(APPEND contents ${content})
    endforeach()

    string(SHA256 contents "${contents}")
    string(SUBSTRING ${contents} 0 8 contents)
    set(TINYMUSH_MODULE_BUILD "TinyMUSH ${TINYMUSH_GIT_VERSION}-headers-${contents}")
endif()

configure_file(${CMAKE_SOURCE_DIR}/src/netmush/config.h.in ${CMAKE_CURRENT_BINARY_DIR}/include/config.h)

include_directories(${CMAKE_SOURCE_DIR}/src/netmush)
include_directories(${CMAKE_CURRENT_BINARY_DIR}/include)
if(APPLE)
    include_directories(/usr/local/include /opt/homebrew/include)
endif(APPLE)

if(TINYMUSH_INSTALL STREQUAL "system")
    include("${CMAKE_SOURCE_DIR}/cmake/system_directories.cmake")
endif()

add_subdirectory(src/netmush)
add_subdirectory(src/netmush/slaves)
# The help of a module: help.txt becomes help_<module>.txt, next to the texts of the game. The server adds it to
# "help" when the module is loaded. It is the same for wizhelp.txt and qhelp.txt.
function(install_module_help module)
    if(TINYMUSH_COMMON_TEXT_DIRECTORY)
        set(directory "${TINYMUSH_COMMON_TEXT_DIRECTORY}")
    else()
        set(directory docs)
    endif()

    foreach(name help wizhelp qhelp)
        # OPTIONAL is decided at each installation: a file that is added later needs no new configuration
        install(FILES ${name}.txt DESTINATION "${directory}" RENAME "${name}_${module}.txt" OPTIONAL)
    endforeach()
endfunction()

include("${CMAKE_SOURCE_DIR}/modules.cmake")
include("${CMAKE_SOURCE_DIR}/cmake/module_versions.cmake")
include("${CMAKE_SOURCE_DIR}/cmake/install_${TINYMUSH_INSTALL}.cmake")

add_custom_target(install-upgrade
    COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target install
    COMMENT "Install, and keep the configuration of the games"
)

set(CPACK_PROJECT_NAME ${PROJECT_NAME})
set(CPACK_PROJECT_VERSION ${PROJECT_VERSION})
include(CPack)

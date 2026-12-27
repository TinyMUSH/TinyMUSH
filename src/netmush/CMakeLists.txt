# Database backend selection: USE_LMDB (default) or USE_GDBM
option(USE_LMDB "Use LMDB database backend" ON)
option(USE_GDBM "Use GDBM database backend" OFF)

# Ensure at least one backend is selected
if(NOT USE_LMDB AND NOT USE_GDBM)
    message(FATAL_ERROR "At least one database backend must be enabled (USE_LMDB or USE_GDBM)")
endif()

# Ensure only one backend is selected
if(USE_LMDB AND USE_GDBM)
    message(FATAL_ERROR "Only one database backend can be enabled at a time. Choose either USE_LMDB or USE_GDBM.")
endif()

# Base source files
set(NETMUSH_SOURCES
    alloc.c ansi.c ansi_color.c ansi_mushcode.c ansi_parse.c ansi_sequence.c ansi.h api.c 
    boolexp.c boolexp_parse.c
    bsd_connection.c bsd_dns.c bsd_io.c bsd.c bsd_signals.c bsd_socket.c 
    command_core.c command_access.c command_hooks.c command_admin.c command_conf.c command_list.c command_stats.c 
    conf_core.c conf_data.c conf.c conf_modules.c constants.h 
    cque.c cque_entry.c cque_halt.c cque_notify.c cque_wait.c cque_exec.c cque_queue.c 
    create.c create_destroy.c create_object.c db_attributes.c db_attr_list.c db_attr_names.c db_filehelpers.c db_flatfile.c db_flatfile4.c db_boolexp.c db_module.c db_records.c db_upgrade.c db_fwdlist.c 
    db_objects.c db_admin.c db_restart.c db_values.c db_zone.c db_propdir.c db_serialization.c eval.c eval_gender.c eval_parse.c eval_regs.c eval_subst.c eval_tcache.c externs.h file_c.c flags.c fnhelper.c 
    functions.c funext.c funiter.c funiter_apply.c funiter_compose.c funlist.c funlist_edit.c funlist_utils.c funlist_filter.c funlist_sort.c funlist_sets.c funlist_tables.c funlist_advanced.c funmath.c funmath_arith.c funmath_bitwise.c funmath_compare.c funmath_trig.c funmath_vector.c funmath_logic.c funmisc.c funmisc_action.c funmisc_time.c funobj.c funobj_locks.c funobj_flags.c funobj_attrs.c funobj_search.c funobj_speak.c 
    funstring.c funstring_ansi.c funstring_crypto.c funstring_format.c funstring_border.c funstring_align.c funstring_search.c funstring_check.c funvars.c funvars_registers.c funvars_xvars.c funvars_struct_core.c funvars_struct_ops.c funvars_stacks.c funvars_regex.c funvars_grids.c game.c attr_match.c backup.c dbconvert.c dump.c notify.c help.c htab.c log.c login_thread.c look.c look_pretty.c look_scan.c look_content.c look_sweep.c look_decomp.c macros.h match.c 
    mguests.c move.c nametabs.c netcommon.c net_login.c net_output.c net_site.c net_who.c object.c object_check.c object_utils.c olist.c player.c player_c.c 
    powers.c predicates.c predicates_commands.c predicates_eval.c predicates_locate.c predicates_prog.c prototypes.h quota.c rob.c session.c set.c set_attr.c set_lock.c set_name.c set_owner.c speech.c 
    string_util.c timer.c typedefs.h 
    unparse.c vattr.c version.c walkdb.c walkdb_mark.c walkdb_search.c wild.c wiz.c
    db_storage.c db_storage.h
)

# Add backend-specific source files
if(USE_LMDB)
    list(APPEND NETMUSH_SOURCES db_backend_lmdb.c)
    add_compile_definitions(USE_LMDB)
    message(STATUS "Database backend: LMDB")
endif()

if(USE_GDBM)
    list(APPEND NETMUSH_SOURCES db_backend_gdbm.c)
    add_compile_definitions(USE_GDBM)
    message(STATUS "Database backend: GDBM")
endif()

add_executable(netmush ${NETMUSH_SOURCES})

find_library(C_LIBRARY c REQUIRED)
find_library(MATH_LIBRARY m REQUIRED)

# macOS has an older pcre2 without its header: use the library that comes with the header
if(APPLE)
    find_path(PCRE_INCLUDE_DIR pcre2.h PATHS /opt/homebrew/include /usr/local/include /opt/local/include)

    if(NOT PCRE_INCLUDE_DIR)
        message(FATAL_ERROR "pcre2 is missing: brew install pcre2")
    endif()

    target_include_directories(netmush PRIVATE ${PCRE_INCLUDE_DIR})
    find_library(PCRE_LIBRARY pcre2-8 HINTS ${PCRE_INCLUDE_DIR}/../lib REQUIRED)
else()
    find_library(PCRE_LIBRARY pcre2-8 REQUIRED)
endif()

find_library(DL_LIBRARY dl REQUIRED)

# Backend-specific libraries
if(USE_LMDB)
    find_library(LMDB_LIBRARY lmdb REQUIRED)
endif()

if(USE_GDBM)
    find_library(GDBM_LIBRARY gdbm REQUIRED)
endif()

# The crypt() of macOS only knows DES: use libxcrypt, the library of Linux. Homebrew and
# MacPorts keep it apart from the one of the system.
if(APPLE)
    set(CRYPT_PREFIXES /opt/homebrew/opt/libxcrypt /usr/local/opt/libxcrypt /opt/local)
    find_library(CRYPT_LIBRARY crypt PATHS ${CRYPT_PREFIXES} PATH_SUFFIXES lib NO_DEFAULT_PATH)
    find_path(CRYPT_INCLUDE_DIR crypt.h PATHS ${CRYPT_PREFIXES} PATH_SUFFIXES include NO_DEFAULT_PATH)

    if(NOT CRYPT_LIBRARY OR NOT CRYPT_INCLUDE_DIR)
        message(FATAL_ERROR "libxcrypt is missing: brew install libxcrypt")
    endif()

    target_include_directories(netmush BEFORE PRIVATE ${CRYPT_INCLUDE_DIR})
else()
    find_library(CRYPT_LIBRARY crypt REQUIRED)
endif()

include(CheckIncludeFile)
include(CheckSymbolExists)
set(CMAKE_REQUIRED_INCLUDES ${CRYPT_INCLUDE_DIR})
set(CMAKE_REQUIRED_LIBRARIES ${CRYPT_LIBRARY})
set(CMAKE_REQUIRED_DEFINITIONS -D_GNU_SOURCE)
check_include_file(crypt.h HAVE_CRYPT_H)

if(HAVE_CRYPT_H)
    target_compile_definitions(netmush PRIVATE HAVE_CRYPT_H)
    check_symbol_exists(crypt_r crypt.h HAVE_CRYPT_R)
else()
    check_symbol_exists(crypt_r unistd.h HAVE_CRYPT_R)
endif()

if(HAVE_CRYPT_R)
    target_compile_definitions(netmush PRIVATE HAVE_CRYPT_R)
endif()

unset(CMAKE_REQUIRED_INCLUDES)
unset(CMAKE_REQUIRED_LIBRARIES)
unset(CMAKE_REQUIRED_DEFINITIONS)

# Link libraries based on backend
set(NETMUSH_LIBRARIES ${CRYPT_LIBRARY} ${C_LIBRARY} ${MATH_LIBRARY} ${NSL_LIBRARY} ${PCRE_LIBRARY} ${RESOLV_LIBRARY} ${DL_LIBRARY})

if(USE_LMDB)
    list(APPEND NETMUSH_LIBRARIES ${LMDB_LIBRARY})
endif()

if(USE_GDBM)
    list(APPEND NETMUSH_LIBRARIES ${GDBM_LIBRARY})
endif()

target_link_libraries(netmush PRIVATE ${NETMUSH_LIBRARIES})

# Without it, an optimized build has no longer the functions that only the modules use
if(APPLE)
    target_link_options(netmush PRIVATE -Wl,-export_dynamic)
endif()
install(TARGETS netmush DESTINATION ${CMAKE_INSTALL_PREFIX}/)

# Database converter utility (requires both backends); disabled when builds are mutually exclusive.
message(STATUS "dbconvert skipped (LMDB/GDBM builds are mutually exclusive)")

## Removed temporary vt100 test and benchmark executables

# Database backend selection: USE_LMDB (default), USE_MEMORY or USE_GDBM
option(USE_LMDB "Use LMDB database backend" ON)
option(USE_GDBM "Use GDBM database backend" OFF)
option(USE_MEMORY "Keep the whole database in memory, without a library" OFF)

# Ensure exactly one backend is selected
set(BACKENDS)
foreach(BACKEND USE_LMDB USE_GDBM USE_MEMORY)
    if(${BACKEND})
        list(APPEND BACKENDS ${BACKEND})
    endif()
endforeach()
list(LENGTH BACKENDS BACKEND_COUNT)
if(NOT BACKEND_COUNT EQUAL 1)
    message(FATAL_ERROR "Exactly one database backend must be enabled: USE_LMDB, USE_GDBM or USE_MEMORY. To use another one than LMDB, also give -DUSE_LMDB=OFF.")
endif()

# Base source files
set(NETMUSH_SOURCES
    ansi.h constants.h db_storage.h externs.h macros.h module.h prototypes.h typedefs.h
    core_prototypes.h conf_prototypes.h net_prototypes.h ansi_prototypes.h
    db_prototypes.h object_prototypes.h player_prototypes.h eval_prototypes.h
    functions_prototypes.h queue_prototypes.h command_prototypes.h cmd_prototypes.h
    core_alloc.c core_backup.c core_characters.c core_digest.c core_dump.c core_events.c core_hashtable.c core_log.c core_main.c core_module_api.c
    core_object_lists.c core_random.c core_signals.c core_strings.c core_suggest.c core_text_cache.c core_timer.c core_version.c
    core_wildcard.c
    conf_core.c conf_directives.c conf_file.c conf_modules.c conf_nametabs.c
    net_api.c net_api_json.c net_api_json.h net_api_requests.c net_api_requests.h
    net_connection.c net_descriptors.c net_dns.c net_guests.c net_history.c net_io.c net_links.c net_login.c net_login_limit.c net_passwords.c net_site_list.c
    net_loop.c net_output.c net_slaves.c net_session.c net_address.c net_site.c net_socket.c net_who.c
    ansi_color.c ansi_mushcode.c ansi_parse.c ansi_sequence.c ansi_terminal.c
    db_admin.c db_attr_list.c db_attr_names.c db_attributes.c db_boolexp.c db_check.c db_convert.c db_files.c
    db_flatfile.c db_flatfile_v3.c db_flatfile_v4.c db_fwdlist.c db_module.c db_objects.c db_propdir.c db_records.c db_restart.c
    db_serialization.c db_storage.c db_user_attributes.c db_values.c db_zone.c
    object_attr_match.c object_copies.c object_costs.c object_flags.c object_lifecycle.c object_locate.c object_locks.c
    object_locks_parse.c object_locks_unparse.c object_match.c object_messages.c object_module_flags.c object_names.c object_notify.c
    object_powers.c object_utils.c
    player_cache.c player_main.c player_sshkeys.c
    eval_gender.c eval_main.c eval_parse.c eval_regs.c eval_subst.c eval_tcache.c
    functions_external.c functions_helpers.c functions_iter.c functions_iter_apply.c functions_iter_compose.c functions_json.c
    functions_list.c functions_list_advanced.c functions_list_edit.c functions_list_filter.c
    functions_list_sets.c functions_list_sort.c functions_list_tables.c functions_list_utils.c functions_math.c
    functions_math_arith.c functions_math_bitwise.c functions_math_compare.c functions_math_logic.c
    functions_math_numbers.c functions_math_trig.c functions_math_vector.c functions_misc.c functions_misc_action.c
    functions_misc_time.c functions_misc_zone.c functions_object.c functions_object_attrs.c functions_object_contents.c functions_object_route.c
    functions_object_flags.c functions_object_locks.c functions_object_search.c functions_object_speak.c
    functions_string.c functions_string_align.c functions_string_ansi.c functions_string_border.c
    functions_string_change.c functions_string_letters.c functions_string_chars.c functions_string_encode.c
    functions_string_check.c functions_string_crypto.c functions_string_format.c functions_string_links.c
    functions_string_search.c
    functions_table.c functions_vars.c functions_vars_grids.c functions_vars_regex.c functions_vars_registers.c
    functions_vars_stacks.c functions_vars_struct_core.c functions_vars_struct_ops.c functions_vars_xvars.c
    queue_entry.c queue_exec.c queue_halt.c queue_list.c queue_main.c queue_notify.c queue_wait.c
    command_access.c command_conf.c command_core.c command_hooks.c command_list_names.c command_list_server.c
    command_list_settings.c
    cmd_addcommand.c cmd_create.c cmd_create_object.c cmd_decompile.c cmd_destroy.c cmd_examine.c cmd_flow.c cmd_follow.c
    cmd_grep.c cmd_help.c cmd_hook.c cmd_look.c cmd_look_content.c cmd_look_pretty.c cmd_mark.c cmd_message.c cmd_money.c cmd_move.c
    cmd_program.c cmd_quota.c cmd_redirect.c cmd_search.c cmd_set.c cmd_set_attr.c cmd_set_lock.c
    cmd_scan.c cmd_set_name.c cmd_set_owner.c cmd_speech.c cmd_stats.c cmd_sweep.c cmd_verb.c cmd_walk.c cmd_warnings.c cmd_wizard.c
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

if(USE_MEMORY)
    list(APPEND NETMUSH_SOURCES db_backend_memory.c)
    add_compile_definitions(USE_MEMORY)
    message(STATUS "Database backend: memory")
endif()

add_executable(netmush ${NETMUSH_SOURCES} ${CMAKE_SOURCE_DIR}/src/netmush/slaves/messages.c)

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

# Limits, widths and case of the characters
find_path(UTF8PROC_INCLUDE_DIR utf8proc.h PATHS /opt/homebrew/include /usr/local/include /opt/local/include)
find_library(UTF8PROC_LIBRARY utf8proc HINTS ${UTF8PROC_INCLUDE_DIR}/../lib)

if(NOT UTF8PROC_INCLUDE_DIR OR NOT UTF8PROC_LIBRARY)
    message(FATAL_ERROR "utf8proc is missing: apt install libutf8proc-dev, or brew install utf8proc")
endif()

file(STRINGS ${UTF8PROC_INCLUDE_DIR}/utf8proc.h UTF8PROC_VERSION REGEX "^#define UTF8PROC_VERSION_(MAJOR|MINOR) ")
string(REGEX REPLACE "^[^0-9]*8[^0-9]*([0-9]+);[^0-9]*8[^0-9]*([0-9]+)$" "\\1.\\2" UTF8PROC_VERSION "${UTF8PROC_VERSION}")

if(UTF8PROC_VERSION VERSION_LESS 2.9)
    message(FATAL_ERROR "utf8proc ${UTF8PROC_VERSION} is too old: 2.9 or newer is needed")
endif()

target_include_directories(netmush PRIVATE ${UTF8PROC_INCLUDE_DIR})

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
set(NETMUSH_LIBRARIES ${CRYPT_LIBRARY} ${C_LIBRARY} ${MATH_LIBRARY} ${NSL_LIBRARY} ${PCRE_LIBRARY} ${UTF8PROC_LIBRARY} ${RESOLV_LIBRARY} ${DL_LIBRARY})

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
install(TARGETS netmush DESTINATION ${TINYMUSH_BINARY_DIRECTORY})


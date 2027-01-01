/**
 * @file module.h
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief The only header of the server that a module needs: all its definitions, and the functions that it calls
 * @ingroup headers
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#pragma once

#include "config.h"

#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"

/**
 * @brief What the server looks for in a module, by its name
 *
 * A module starts with MODULE_FUNCTIONS(<name>). It can have any of them, and the compiler checks their types: they are
 * those with which the server calls them. See docs/Code/MODULES.md
 */
#define MODULE_FUNCTIONS(name)                               \
	MODULE_ACTION mod_##name##_init;                         \
	MODULE_ACTION mod_##name##_make_minimal;                 \
	MODULE_ACTION mod_##name##_cleanup_startup;              \
	MODULE_ACTION mod_##name##_do_second;                    \
	MODULE_ACTION mod_##name##_shutdown;                     \
	MODULE_OBJECT mod_##name##_create_obj;                   \
	MODULE_OBJECT mod_##name##_destroy_obj;                  \
	MODULE_CREATE_PLAYER mod_##name##_create_player;         \
	MODULE_OBJECT mod_##name##_destroy_player;               \
	MODULE_ANNOUNCE mod_##name##_announce_connect;           \
	MODULE_ANNOUNCE mod_##name##_announce_disconnect;        \
	MODULE_EXAMINE mod_##name##_examine;                     \
	MODULE_PROCESS_COMMAND mod_##name##_process_command;     \
	MODULE_PROCESS_NO_MATCH mod_##name##_process_no_match;   \
	MODULE_DID_IT mod_##name##_did_it;                       \
	MODULE_FILE mod_##name##_load_database;                  \
	MODULE_FILE mod_##name##_dump_database;                  \
	MODULE_BACKUP mod_##name##_backup;                       \
	MODULE_ACTION mod_##name##_db_read;                      \
	MODULE_ACTION mod_##name##_db_write;                     \
	MODULE_GROW mod_##name##_db_grow;                        \
	MODULE_FILE mod_##name##_db_write_flatfile;              \
	MODULE_CACHE mod_##name##_cache_put_notify;              \
	MODULE_CACHE mod_##name##_cache_del_notify;              \
	extern MODVER mod_##name##_version;                      \
	extern CONF mod_##name##_conftable[]

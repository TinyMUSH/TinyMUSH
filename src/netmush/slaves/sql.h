/**
 * @file sql.h
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Common part of the slaves of SQL, and what each engine gives to it
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2026 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>

#define ERROR_SIZE 512

/** @brief One connection to the database, in its thread. It does one query at a time */
typedef struct lane LANE;

/* sql.c, for the engine */
extern bool query_is_over(const LANE *lane);
extern void add_row(LANE *lane);
extern bool add_field(LANE *lane, const char *text);

/* The engine: sql_sqlite.c. The errors have ERROR_SIZE bytes */
extern bool engine_start(void);
extern void *engine_open(LANE *lane, const char *database, char *error);
extern bool engine_query(LANE *lane, void *connection, const char *query, long *touched, char *error);
extern bool engine_is_lost(void *connection);
extern void engine_close(void *connection);
extern bool engine_copy(const char *database, const char *copy);

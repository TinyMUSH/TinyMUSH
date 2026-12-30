/**
 * @file sql.h
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Common part of the slaves of SQL, and what each engine gives to it
 * @ingroup slaves
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>

#define ERROR_SIZE 512 /*!< Longest error */
#define TRANSACTION_ERROR "A transaction cannot stay open: each SQL query is one by itself." /*!< Error for a transaction */

/** @brief One connection to the database, in its thread. It does one query at a time */
typedef struct lane LANE;

/* sql.c, for the engine */
extern const char *setting(const char *name);
extern bool lane_is_quick(const LANE *lane);
extern int time_left(const LANE *lane, int most);
extern bool query_is_over(const LANE *lane);
extern void add_row(LANE *lane);
extern bool add_field(LANE *lane, const char *text);

/* The engine: sql_sqlite.c, sql_pgsql.c or sql_mysql.c. The errors have ERROR_SIZE bytes */
extern const char *const engine_settings[]; /*!< Values that it asks to the game. Ends with NULL */
extern bool engine_start(void);
extern void *engine_open(LANE *lane, char *error);
extern bool engine_query(LANE *lane, void *connection, const char *query, long *touched, char *error);
extern bool engine_is_lost(void *connection);
extern void engine_close(void *connection);
extern bool engine_copy(const char *database, const char *copy);

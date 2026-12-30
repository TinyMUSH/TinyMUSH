/**
 * @file sql_sqlite.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief SQLite, for netmush-sqlite. A query can only touch the database of the game, and no other file
 * @ingroup slaves
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#include "sql.h"
#include "control.h"
#include "messages.h"

#include <sqlite3.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#define MOST_MEMORY (64 * 1024 * 1024)			/*!< Bytes for all that SQLite does */
#define MOST_DATABASE (1024LL * 1024 * 1024)	/*!< Bytes of the file */
#define MOST_LOG (16 * 1024 * 1024)				/*!< Bytes of the file of the last changes, once it was used */
#define MOST_TEXT (1024 * 1024)					/*!< Bytes of a text or of a row */
#define MOST_PATTERN 1000						/*!< Bytes of a pattern of LIKE: a long one can take hours */
#define STEPS 100								/*!< Instructions of SQLite between two looks at the clock */
#define COPY_WAIT 10000							/*!< Milliseconds to wait for a locked database before a copy */
#define LOCK_PAUSE 5							/*!< Milliseconds between two tries when the database is locked */

typedef struct
{
	sqlite3 *db;
	bool runs;	/*!< The query is not only read, but done */
	bool lost;	/*!< Open it again */
} CONNECTION;

const char *const engine_settings[] = {VALUE_SQL_DATABASE, NULL};

/** @brief Prepare the library */
bool engine_start(void)
{
#ifdef HAVE_SQLITE_HARD_LIMIT
	sqlite3_hard_heap_limit64(MOST_MEMORY);
#else
	/* The SQLite of macOS only has this one: it keeps less in memory, but refuses nothing */
	sqlite3_soft_heap_limit64(MOST_MEMORY);
#endif
	return true;
}

/** @brief SQLite looks at it during a query. Returns another value than 0 to cancel it */
static int is_over(void *data)
{
	return query_is_over(data);
}

/**
 * @brief The database is locked: by the other thread, or by another program. Returns 0 to give up
 *
 * @param data  Thread, a LANE
 * @param count How many times it was called for this lock
 */
static int wait_lock(void *data, int count __attribute__((unused)))
{
	if (query_is_over(data))
	{
		return 0;
	}

	sqlite3_sleep(LOCK_PAUSE);
	return 1;
}

/**
 * @brief Tell if a query can do an action. Those that open a file, or that change the connection, are refused
 *
 * @param data   Connection
 * @param action SQLITE_*
 * @param first  Depends on the action
 * @param second Depends on the action
 * @param third  Name of the database
 * @param fourth Trigger or view that does it
 */
static int allow(void *data, int action, const char *first, const char *second, const char *third __attribute__((unused)), const char *fourth __attribute__((unused)))
{
	/* They only tell something, but the last one */
	static const char *const pragmas[] = {"table_info", "table_xinfo", "table_list", "index_list", "index_info", "index_xinfo",
										  "foreign_key_list", "foreign_key_check", "integrity_check", "quick_check", "user_version"};
	const CONNECTION *c = data;

	if (action == SQLITE_ATTACH)
	{
		/* VACUUM does it by itself, with an empty name, while it runs. VACUUM INTO has a name */
		return (c->runs && first && !*first) ? SQLITE_OK : SQLITE_DENY;
	}

	if (action == SQLITE_FUNCTION)
	{
		return (second && !strcasecmp(second, "load_extension")) ? SQLITE_DENY : SQLITE_OK;
	}

	if (action != SQLITE_PRAGMA)
	{
		return SQLITE_OK;
	}

	/* Also as a table, such as pragma_table_info: SQLite then asks while the query runs */
	for (size_t i = 0; i < sizeof(pragmas) / sizeof(pragmas[0]); i++)
	{
		if (!strcasecmp(first, pragmas[i]))
		{
			return SQLITE_OK;
		}
	}

	return SQLITE_DENY;
}

/**
 * @brief Read a number that a PRAGMA gives, or -1
 *
 * @param db    Database
 * @param query Query
 */
static long long ask_number(sqlite3 *db, const char *query)
{
	sqlite3_stmt *statement = NULL;
	long long number = -1;

	if (sqlite3_prepare_v2(db, query, -1, &statement, NULL) == SQLITE_OK && sqlite3_step(statement) == SQLITE_ROW)
	{
		number = sqlite3_column_int64(statement, 0);
	}

	sqlite3_finalize(statement);
	return number;
}

/**
 * @brief Use the mode WAL. Returns false if it failed
 *
 * @param db   Database
 * @param lane Thread, with its connection
 */
static bool use_wal(sqlite3 *db, LANE *lane)
{
	int result = sqlite3_exec(db, "PRAGMA journal_mode=WAL", NULL, NULL, NULL);

	while (result == SQLITE_BUSY && wait_lock(lane, 0))
	{
		result = sqlite3_exec(db, "PRAGMA journal_mode=WAL", NULL, NULL, NULL);
	}

	return result == SQLITE_OK;
}

/**
 * @brief Open the database, and create it if there is none. Returns NULL if it failed
 *
 * @param lane  Thread, with its connection
 * @param error Buffer for an error
 */
void *engine_open(LANE *lane, char *error)
{
	const char *database = setting(VALUE_SQL_DATABASE);
	CONNECTION *c = allocate(sizeof(CONNECTION));
	char query[ERROR_SIZE];
	long long page = 0;

	if (!*database)
	{
		snprintf(error, ERROR_SIZE, "The parameter sql_database is not a valid name.");
		free(c);
		return NULL;
	}

	/* The mode WAL lets one connection write while the other reads. A new file goes to this mode only once: if both
	 * connections ask for it at the same time, SQLite refuses one of them without a call to wait_lock() */
	if (sqlite3_open_v2(database, &c->db, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_NOMUTEX, NULL) != SQLITE_OK || sqlite3_busy_handler(c->db, wait_lock, lane) != SQLITE_OK ||
		!use_wal(c->db, lane) || (page = ask_number(c->db, "PRAGMA page_size")) <= 0)
	{
		snprintf(error, ERROR_SIZE, "Cannot open the SQL database: %s", c->db ? sqlite3_errmsg(c->db) : "no memory");
		log_text(error);
		sqlite3_close(c->db);
		free(c);
		return NULL;
	}

	snprintf(query, sizeof(query), "PRAGMA max_page_count=%lld; PRAGMA journal_size_limit=%d; PRAGMA synchronous=NORMAL", MOST_DATABASE / page, MOST_LOG);
	sqlite3_exec(c->db, query, NULL, NULL, NULL);
	sqlite3_limit(c->db, SQLITE_LIMIT_LENGTH, MOST_TEXT);
	sqlite3_limit(c->db, SQLITE_LIMIT_LIKE_PATTERN_LENGTH, MOST_PATTERN);
	sqlite3_db_config(c->db, SQLITE_DBCONFIG_DEFENSIVE, 1, NULL);
	sqlite3_db_config(c->db, SQLITE_DBCONFIG_TRUSTED_SCHEMA, 0, NULL);
	sqlite3_set_authorizer(c->db, allow, c);
	sqlite3_progress_handler(c->db, STEPS, is_over, lane);
	return c;
}

/**
 * @brief Tell if there is another query after the first one: a comment is not one
 *
 * @param db   Database
 * @param rest Text after the first query
 */
static bool has_more(sqlite3 *db, const char *rest)
{
	sqlite3_stmt *statement = NULL;
	bool more = false;

	while (rest && *rest && !more)
	{
		const char *next = NULL;

		more = sqlite3_prepare_v2(db, rest, -1, &statement, &next) != SQLITE_OK || statement;
		sqlite3_finalize(statement);
		rest = (next == rest) ? NULL : next;
	}

	return more;
}

/**
 * @brief Do a query, and give its rows to the lane
 *
 * @param lane    Lane
 * @param data    Connection
 * @param query   Text of one query
 * @param touched Receives the number of rows that it changed
 * @param error   Receives the error
 * @return bool false if it failed: nothing of it stays in the database
 */
bool engine_query(LANE *lane, void *data, const char *query, long *touched, char *error)
{
	CONNECTION *c = data;
	sqlite3_stmt *statement = NULL;
	const char *rest = NULL;
	int changes = sqlite3_total_changes(c->db);

	c->runs = false;

	int result = sqlite3_prepare_v2(c->db, query, -1, &statement, &rest);

	if (result == SQLITE_OK && has_more(c->db, rest))
	{
		snprintf(error, ERROR_SIZE, "Only one SQL query at a time.");
		sqlite3_finalize(statement);
		return false;
	}

	c->runs = true;

	while (result == SQLITE_OK && statement)
	{
		bool full = false;

		if ((result = sqlite3_step(statement)) != SQLITE_ROW)
		{
			break;
		}

		result = SQLITE_OK;
		add_row(lane);

		for (int i = 0; i < sqlite3_column_count(statement) && !full; i++)
		{
			full = !add_field(lane, (const char *)sqlite3_column_text(statement, i));
		}

		/* The changes of a query are all done before its first row */
		if (full)
		{
			break;
		}
	}

	bool done = result == SQLITE_OK || result == SQLITE_DONE;

	if (!done)
	{
		snprintf(error, ERROR_SIZE, "%s", sqlite3_errmsg(c->db));
		c->lost = result == SQLITE_CORRUPT || result == SQLITE_NOTADB || result == SQLITE_IOERR || result == SQLITE_CANTOPEN;
	}

	/* Without a row to read, this ends its transaction: it can fail too */
	if (sqlite3_finalize(statement) != SQLITE_OK && done)
	{
		snprintf(error, ERROR_SIZE, "%s", sqlite3_errmsg(c->db));
		done = false;
	}

	/* An open transaction would lock the database for the others */
	if (!sqlite3_get_autocommit(c->db))
	{
		sqlite3_exec(c->db, "ROLLBACK", NULL, NULL, NULL);
		snprintf(error, ERROR_SIZE, TRANSACTION_ERROR);
		done = false;
	}

	*touched = (done && sqlite3_total_changes(c->db) != changes) ? sqlite3_changes(c->db) : 0;
	return done;
}

/** @brief Tell if the database must be opened again */
bool engine_is_lost(void *connection)
{
	return ((CONNECTION *)connection)->lost;
}

/** @brief Close the database */
void engine_close(void *connection)
{
	CONNECTION *c = connection;

	sqlite3_close(c->db);
	free(c);
}

/**
 * @brief Make a coherent copy of a database, also while others use it. Writes the errors on its output
 *
 * @param database File
 * @param copy     Its copy
 */
bool engine_copy(const char *database, const char *copy)
{
	sqlite3 *from = NULL, *to = NULL;
	sqlite3_backup *backup = NULL;
	int result = SQLITE_CANTOPEN;

	/* Only for the owner of the game */
	umask(S_IRWXG | S_IRWXO);
	unlink(copy);

	if (sqlite3_open_v2(database, &from, SQLITE_OPEN_READWRITE, NULL) == SQLITE_OK && sqlite3_open(copy, &to) == SQLITE_OK)
	{
		sqlite3_busy_timeout(from, COPY_WAIT);
		backup = sqlite3_backup_init(to, "main", from, "main");
	}

	if (backup)
	{
		/* All at once: a change in the middle would start the copy again */
		result = sqlite3_backup_step(backup, -1);

		int end = sqlite3_backup_finish(backup);

		result = (result == SQLITE_DONE) ? end : result;
	}

	if (result == SQLITE_OK)
	{
		result = sqlite3_close(to);
		to = NULL;
	}

	if (result != SQLITE_OK)
	{
		printf("Cannot copy %s: %s\n", database, sqlite3_errstr(result));
		unlink(copy);
	}

	sqlite3_close(to);
	sqlite3_close(from);
	return result == SQLITE_OK;
}

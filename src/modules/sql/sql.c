/**
 * @file sql.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Module for SQL: a slave talks to the database, so that a long query never stops the game
 * @ingroup modules
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#include "config.h"

#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"
#include "slaves/messages.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

MODULE_FUNCTIONS(sql);

#define SQL_MAX_REQUESTS 1000 /*!< Queries of \@sql that can wait */
#define SQL_MAX_WAIT 5000	  /*!< Largest sql_wait: the game does nothing else meanwhile */
#define SQL_MAX_TIMEOUT 3600  /*!< Largest sql_timeout */
#define SQL_GRACE 50		  /*!< Milliseconds that the slave has to say that it canceled a query */
#define SQL_NO_DATABASE "No SQL database connection."

MODVER mod_sql_version;

static struct
{
	char *engine;
	char *database;
	char *host;
	char *username;
	char *password;
	int port;
	int socket; /*!< Not used: old configurations have it */
	int reconnect;
	int wait;
	int timeout;
} mod_sql_config;

CONF mod_sql_conftable[] = {
	{(char *)"sql_database", cf_string, CA_STATIC, CA_GOD, (int *)&mod_sql_config.database, MBUF_SIZE},
	{(char *)"sql_engine", cf_string, CA_STATIC, CA_GOD, (int *)&mod_sql_config.engine, SBUF_SIZE},
	{(char *)"sql_host", cf_string, CA_STATIC, CA_GOD, (int *)&mod_sql_config.host, MBUF_SIZE},
	{(char *)"sql_password", cf_string, CA_STATIC, CA_GOD, (int *)&mod_sql_config.password, MBUF_SIZE},
	{(char *)"sql_port", cf_int, CA_STATIC, CA_GOD, &mod_sql_config.port, 65535},
	{(char *)"sql_reconnect", cf_bool, CA_GOD, CA_WIZARD, &mod_sql_config.reconnect, (long)"SQL queries open the connection again"},
	{(char *)"sql_socket", cf_int, CA_STATIC, CA_GOD, &mod_sql_config.socket, 0},
	{(char *)"sql_timeout", cf_int, CA_GOD, CA_WIZARD, &mod_sql_config.timeout, SQL_MAX_TIMEOUT},
	{(char *)"sql_username", cf_string, CA_STATIC, CA_GOD, (int *)&mod_sql_config.username, MBUF_SIZE},
	{(char *)"sql_wait", cf_int, CA_GOD, CA_WIZARD, &mod_sql_config.wait, SQL_MAX_WAIT},
	{NULL, NULL, 0, 0, NULL, 0}};

/** @brief The engines, each with its slave */
/* Powers of this module. The server checks it, for the permission sql_ok */
static MODULE_POWER mod_sql_powers[] = {{"use_sql", CA_GOD, CA_PUBLIC, 0}, {NULL, 0, 0, 0}};

typedef struct
{
	const char *name;
	const char *slave;
	bool file;		/*!< Its database is a file of the game */
	bool backslash; /*!< It reads \\ in a text */
} SQL_ENGINE;

static const SQL_ENGINE engines[] = {{"sqlite", "netmush-sqlite", true, false}, {"pgsql", "netmush-pgsql", false, false}, {"mysql", "netmush-mysql", false, true}, {"mariadb", "netmush-mysql", false, true}};

static const SQL_ENGINE *engine = &engines[0];

/** @brief An object that can be destroyed before the result comes: its number can then go to another one */
typedef struct
{
	dbref thing;
	time_t created;
} SQL_OBJECT;

/** @brief What to do with a result */
enum
{
	SQL_SHOW,	  /*!< \@sql: show it to the player */
	SQL_TRIGGER,  /*!< Trigger an attribute with it */
	SQL_SEMAPHORE /*!< Write it in an attribute, and notify a semaphore */
};

/** @brief A query that the game does not wait for */
typedef struct sql_request
{
	struct sql_request *next;
	long number; /*!< 0 until the slave has it */
	int action;
	SQL_OBJECT player;
	SQL_OBJECT object; /*!< With the attribute */
	int attribute;
	SQL_OBJECT semaphore;
	int counter; /*!< Attribute of the semaphore */
	Delim rows;
	Delim fields;
	char *query;
} SQL_REQUEST;

/** @brief What the slave answered. Its texts are those of the message */
typedef struct
{
	long number;
	char status;
	long touched;
	const char *text;
} SQL_RESULT;

static int slave = -1;
static bool disconnected = false; /*!< By \@sqldisconnect, or never connected */
static SQL_REQUEST *requests = NULL;
static long last_number = 0;
static long quick = 0;		 /*!< Query of sql() that the slave did not answer, or 0. The game can have stopped waiting for it */
static char *quick_answer = NULL; /*!< The answer that sql() waits for */

/* --------------------------------------------------------------------------
 * Results
 */

/** @brief Read the start of an answer. Returns false if it is not one */
static bool read_result(const char *value, SQL_RESULT *result)
{
	char *next = NULL;

	result->number = strtol(value, &next, 10);

	if (next == value || *next != ' ' || !next[1] || !strchr("DCLE", next[1]))
	{
		return false;
	}

	result->status = next[1];
	value = next + 2;
	result->touched = strtol(value, &next, 10);

	if (next == value || *next != ' ')
	{
		return false;
	}

	result->text = next + 1;
	return true;
}

/**
 * @brief Copy a text of the database, without what a player cannot type, and with the line ends of the game
 *
 * @param text Text
 * @param size Its size
 */
static char *clean_text(const char *text, size_t size)
{
	char *copy = XMALLOC(size + 1, "copy"), *clean = NULL, *end = NULL;

	XMEMCPY(copy, text, size);
	copy[size] = '\0';
	clean = XMALLOC(size * 3 + 1, "clean");
	end = clean;

	for (const char *p = copy; *p; p++)
	{
		unsigned char c = (unsigned char)*p;

		if (c == '\n')
		{
			*end++ = '\r';
			*end++ = '\n';
		}
		else if (c >= 0x80 && mushconf.charset != CHARSET_UTF8)
		{
			/* One for each character */
			if ((c & 0xC0) != 0x80)
			{
				*end++ = '?';
			}
		}
		else if (c == '\t' || (c == '\033' && p[1] == '[') || (c >= ' ' && c != 0x7F))
		{
			*end++ = (char)c;
		}
	}

	*end = '\0';
	utf8_clean(clean, size * 3 + 1, false);
	XFREE(copy);
	return clean;
}

/**
 * @brief Read the next item of the rows
 *
 * @param next Place in the text, moved after the item
 * @param text Receives a copy of the text of a field, or NULL
 * @return char SQL_ROW, SQL_FIELD, SQL_NULL, or 0 at the end
 */
static char read_item(const char **next, char **text)
{
	char kind = **next, *start = NULL;
	unsigned long size = 0;

	*text = NULL;

	if (kind == SQL_ROW || kind == SQL_NULL)
	{
		(*next)++;
		return kind;
	}

	if (kind != SQL_FIELD || !isdigit((unsigned char)(*next)[1]))
	{
		return 0;
	}

	size = strtoul(*next + 1, &start, 10);

	if (*start != ':' || strnlen(start + 1, size) < size)
	{
		return 0;
	}

	*text = clean_text(start + 1, size);
	*next = start + 1 + size;
	return kind;
}

/** @brief Tell if a query failed */
static bool has_failed(const SQL_RESULT *result)
{
	return result->status == SQL_LATE || result->status == SQL_ERROR;
}

/** @brief Text of the error of a query that failed, for XFREE() */
static char *error_text(const SQL_RESULT *result)
{
	if (result->status == SQL_LATE || !*result->text)
	{
		return XSTRDUP((result->status == SQL_LATE) ? "SQL query canceled: it takes too much time." : "SQL query failed.", "text");
	}

	return clean_text(result->text, strlen(result->text));
}

/** @brief Tell a player that something failed */
static void tell_error(dbref player, const SQL_RESULT *result)
{
	char *text = error_text(result);

	notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "%s", text);
	XFREE(text);
}

/**
 * @brief Write the rows in a buffer, with separators. Returns their number
 *
 * @param result Answer of the database
 * @param rows   Separator of the rows
 * @param fields Separator of the fields
 * @param buff   Buffer of the result
 * @param bufc   Where to write next in it
 */
static int write_rows(const SQL_RESULT *result, const Delim *rows, const Delim *fields, char *buff, char **bufc)
{
	const char *next = result->text;
	char *text = NULL, kind = 0;
	int row = 0, field = 0;

	while ((kind = read_item(&next, &text)) != 0)
	{
		if (kind == SQL_ROW)
		{
			if (row++)
			{
				print_separator(rows, buff, bufc);
			}

			field = 0;
			continue;
		}

		if (field++)
		{
			print_separator(fields, buff, bufc);
		}

		if (text)
		{
			XSAFELBSTR(text, buff, bufc);
			XFREE(text);
		}
	}

	return row;
}

/** @brief Tell a player how many rows changed */
static void tell_touched(dbref player, long touched)
{
	notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "SQL query touched %ld %s.", touched, (touched == 1) ? "row" : "rows");
}

/** @brief Show the result of \@sql */
static void show_result(dbref player, const SQL_RESULT *result)
{
	const char *next = result->text;
	char *text = NULL, kind = 0;
	int row = 0, field = 0;

	if (has_failed(result))
	{
		tell_error(player, result);
		return;
	}

	while ((kind = read_item(&next, &text)) != 0)
	{
		if (kind == SQL_ROW)
		{
			row++;
			field = 0;
			continue;
		}

		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Row %d, Field %d: %s", row, ++field, text ? text : "NULL");
		XFREE(text);
	}

	if (result->status == SQL_CUT)
	{
		notify_quiet(player, "The result is too long: its end is not shown.");
	}

	/* The answer can come long after the command: always say something */
	if (!row)
	{
		tell_touched(player, result->touched);
	}
}

/* --------------------------------------------------------------------------
 * Slave
 */

/** @brief Tell if the slave can take a query. Opens the connection again if the configuration says so */
static bool is_connected(void)
{
	if (slave >= 0 && disconnected && mod_sql_config.reconnect)
	{
		disconnected = false;
		slave_restart(slave);
	}

	return slave >= 0 && slave_runs(slave);
}

/**
 * @brief Send a query. Returns its number, or 0 if the slave stopped
 *
 * @param name         Kind of query, VALUE_SQL_*
 * @param milliseconds Longest time
 * @param query        Query
 */
static long send_query(const char *name, long milliseconds, const char *query)
{
	long number = ++last_number;
	char *text = XASPRINTF("text", "%ld %ld %s", number, milliseconds, query);

	if (!strcmp(name, VALUE_SQL_QUICK))
	{
		quick = number; /* Before: if the slave stops, sql_stopped() changes it */
	}

	bool sent = slave_send(slave, name, text);

	XFREE(text);
	return sent ? number : 0;
}

/** @brief Send the first query of \@sql, if the slave does none */
static void send_next(void)
{
	if (requests && !requests->number && slave >= 0 && slave_runs(slave))
	{
		SQL_REQUEST *request = requests;

		request->number = last_number + 1; /* Before: see sql_stopped() */
		send_query(VALUE_SQL_LONG, mod_sql_config.timeout * 1000L, request->query);
	}
}

/** @brief Remember an object for the time of the result */
static SQL_OBJECT keep_object(dbref thing)
{
	return (SQL_OBJECT){.thing = thing, .created = CreateTime(thing)};
}

/** @brief Tell if this object is still there */
static bool is_there(const SQL_OBJECT *object)
{
	return Good_obj(object->thing) && !Going(object->thing) && CreateTime(object->thing) == object->created;
}

/** @brief Trigger an attribute: %0 is the result, or #-1, %1 the number of rows, %2 the error */
static void trigger_result(const SQL_REQUEST *request, const SQL_RESULT *result)
{
	char *rows = XMALLOC(LBUF_SIZE, "rows"), *end = rows, *error = NULL, number[SBUF_SIZE];
	char *args[3] = {rows, number, NULL};
	int count = 0;

	if (has_failed(result))
	{
		XSAFELBSTR("#-1", rows, &end);
		error = error_text(result);
	}
	else
	{
		count = write_rows(result, &request->rows, &request->fields, rows, &end);
		error = XSTRDUP((result->status == SQL_CUT || end - rows >= LBUF_SIZE - 1) ? "The result is too long: its end is missing." : "", "error");
	}

	*end = '\0';
	args[2] = error;
	XSNPRINTF(number, sizeof(number), "%ld", count ? (long)count : result->touched);
	did_it(request->player.thing, request->object.thing, A_NULL, NULL, A_NULL, NULL, request->attribute, 0, args, 3, 0);
	XFREE(error);
	XFREE(rows);
}

/** @brief Write a result in an attribute, or #-1 and the error, and notify the semaphore: nobody must wait forever */
static void save_result(const SQL_REQUEST *request, const SQL_RESULT *result)
{
	dbref player = request->player.thing, semaphore = request->semaphore.thing, owner = NOTHING;
	int flags = 0;

	if (is_there(&request->object))
	{
		char *rows = XMALLOC(LBUF_SIZE, "rows"), *end = rows;

		if (has_failed(result))
		{
			char *error = error_text(result);

			XSAFESPRINTF(rows, &end, "#-1 %s", error);
			XFREE(error);
		}
		else
		{
			write_rows(result, &request->rows, &request->fields, rows, &end);
		}

		*end = '\0';
		set_attr_internal(player, request->object.thing, request->attribute, rows, SET_QUIET, NULL, NULL);
		XFREE(rows);
	}

	if (is_there(&request->semaphore) && (controls(player, semaphore) || Link_ok(semaphore)))
	{
		atr_pget_info(semaphore, request->counter, &owner, &flags);

		if (Set_attr(player, semaphore, atr_num(request->counter), flags))
		{
			cque_nfy_que(player, semaphore, request->counter, NFY_NFY, 1);
		}
	}
}

/** @brief Give its result to a query, and forget it */
static void give_result(SQL_REQUEST *request, const SQL_RESULT *result)
{
	GDATA *registers = mushstate.rdata;

	/* They are those of another command, which can wait for sql() at this moment */
	mushstate.rdata = NULL;

	if (is_there(&request->player))
	{
		if (request->action == SQL_SHOW)
		{
			show_result(request->player.thing, result);
		}
		else if (request->action == SQL_SEMAPHORE)
		{
			save_result(request, result);
		}
		else if (is_there(&request->object) && controls(request->player.thing, request->object.thing))
		{
			trigger_result(request, result);
		}
	}

	mushstate.rdata = registers;
	XFREE(request->query);
	XFREE(request);
}

/** @brief The slave did the first query, or will not */
static void end_request(const SQL_RESULT *result)
{
	SQL_REQUEST *request = requests;

	requests = request->next;
	give_result(request, result);
}

/** @brief The slave answered */
static void sql_answer(const char *name, const char *value)
{
	SQL_RESULT result;

	if (strcmp(name, VALUE_SQL_RESULT) || !read_result(value, &result))
	{
		return;
	}

	if (quick && result.number == quick)
	{
		quick = 0;
		XFREE(quick_answer);
		quick_answer = XSTRDUP(value, "quick_answer");
	}
	else if (requests && requests->number && result.number == requests->number)
	{
		end_request(&result);
		send_next();
	}
}

/** @brief The slave stopped. The query that it did can be what stopped it: do not send it again */
static void sql_stopped(void)
{
	static const SQL_RESULT result = {.status = SQL_ERROR, .text = "The SQL connection was lost: this query can be done, or not."};

	quick = 0;

	if (requests && requests->number)
	{
		end_request(&result);
	}
}

/** @brief Number of queries that wait */
static int sql_work(void)
{
	int count = quick ? 1 : 0;

	for (const SQL_REQUEST *request = requests; request; request = request->next)
	{
		count++;
	}

	return count;
}

/** @brief Give a setting to the slave. The database of SQLite is a path, empty if its name is not a simple one: it must stay in this directory */
static char *sql_setting(const char *name)
{
	const char *database = mod_sql_config.database;
	const struct
	{
		const char *name;
		const char *text;
	} others[] = {{VALUE_SQL_DATABASE, database}, {VALUE_SQL_HOST, mod_sql_config.host}, {VALUE_SQL_USERNAME, mod_sql_config.username}, {VALUE_SQL_PASSWORD, mod_sql_config.password}};

	if (!engine->file)
	{
		for (size_t i = 0; i < sizeof(others) / sizeof(others[0]); i++)
		{
			if (!strcmp(name, others[i].name))
			{
				return XSTRDUP(others[i].text, "setting");
			}
		}

		return strcmp(name, VALUE_SQL_PORT) ? NULL : XASPRINTF("setting", "%d", mod_sql_config.port);
	}

	if (strcmp(name, VALUE_SQL_DATABASE))
	{
		return NULL;
	}

	for (const char *p = database; *p; p++)
	{
		if (!isalnum((unsigned char)*p) && !strchr("_-.", *p))
		{
			database = "";
			break;
		}
	}

	return (*database && *database != '.') ? XASPRINTF("setting", "%s/%s.sqlite", mushconf.dbhome, database) : XSTRDUP("", "setting");
}

/**
 * @brief Copy the database for a backup. The slave cannot do it: the process of the backup can be another one
 *
 * @param directory Where to write the copy
 * @param failed    Set to true if it cannot be copied
 * @return char* Path of the copy, for XFREE(), or NULL if there is none
 */
char *mod_sql_backup(const char *directory, bool *failed)
{
	char *database = sql_setting(VALUE_SQL_DATABASE), *copy = NULL;

	/* A server has its own backups */
	if (engine->file && *database && access(database, F_OK) == 0)
	{
		char *program = slave_file(engine->slave), *command = NULL;

		copy = XASPRINTF("copy", "%s/%s.sqlite", directory, mod_sql_config.database);
		command = XASPRINTF("command", "'%s' copy '%s' '%s' 2>&1", program, database, copy);

		/* Nothing of the configuration must leave its quotes */
		if (strchr(program, '\'') || strchr(database, '\'') || strchr(copy, '\'') || backup_run(command) != 0)
		{
			*failed = true;
			XFREE(copy);
			copy = NULL;
		}

		XFREE(command);
		XFREE(program);
	}

	XFREE(database);
	return copy;
}

/* --------------------------------------------------------------------------
 * Queries
 */

/** @brief Tell why a query cannot be sent, or NULL */
static const char *refuse_query(const char *query)
{
	if (!is_connected())
	{
		return SQL_NO_DATABASE;
	}

	/* The database only has UTF-8 */
	return utf8_is_valid(query) ? NULL : "This SQL query has characters that are not valid.";
}

/**
 * @brief Send a query, and wait for its answer. Returns it, for XFREE(), or NULL with the reason
 *
 * @param query Query
 * @param error Gets the error, or NULL
 */
static char *ask(const char *query, const char **error)
{
	long left = mod_sql_config.wait - mushstate.slave_waited / 1000;
	char *answer = NULL;

	*error = "SQL query canceled: this command already waited too much for sql().";

	/* The query before can still be there, if it did not stop in time */
	while (quick && left > 0 && slave_wait(slave, (int)left))
	{
		left = mod_sql_config.wait - mushstate.slave_waited / 1000;
	}

	if (quick || left <= 0)
	{
		return NULL;
	}

	XFREE(quick_answer);
	quick_answer = NULL;

	if (!send_query(VALUE_SQL_QUICK, left, query))
	{
		*error = SQL_NO_DATABASE;
		return NULL;
	}

	left += SQL_GRACE + mushstate.slave_waited / 1000;

	while (quick && left > mushstate.slave_waited / 1000 && slave_wait(slave, (int)(left - mushstate.slave_waited / 1000)))
	{
		continue;
	}

	*error = quick ? "SQL query canceled: no answer in time." : "The SQL connection was lost: this query can be done, or not.";
	answer = quick_answer;
	quick_answer = NULL;
	return answer;
}

/**
 * @brief Read the separators of the rows and of the fields: the arguments first and first + 1 of a function
 *
 * @param first  Number of the first argument
 * @param rows   Gets the separator of the rows
 * @param fields Gets the separator of the fields
 */
static bool read_delims(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs, int first, Delim *rows, Delim *fields)
{
	const int flags = DELIM_STRING | DELIM_NULL | DELIM_CRLF;

	return delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, first, rows, flags) &&
		   delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, (nfargs > first) ? first + 1 : first, fields, flags);
}

/** @brief sql(\<query>[, \<delim>][, \<field delim>]) */
static void fun_sql(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	Delim row_delim, field_delim;
	const char *error = NULL;
	SQL_RESULT result;
	char *answer = NULL;

	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 1, 3, buff, bufc) ||
		!read_delims(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 2, &row_delim, &field_delim))
	{
		return;
	}

	if (!*fargs[0])
	{
		return;
	}

	if (mod_sql_config.wait <= 0)
	{
		error = "sql() is disabled in this game: use @sql.";
	}
	else if ((error = refuse_query(fargs[0])) == NULL)
	{
		answer = ask(fargs[0], &error);
	}

	if (!answer || !read_result(answer, &result))
	{
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "%s", error);
		XSAFELBSTR("#-1", buff, bufc);
		XFREE(answer);
		return;
	}

	if (has_failed(&result))
	{
		tell_error(player, &result);
		XSAFELBSTR("#-1", buff, bufc);
		XFREE(answer);
		return;
	}

	int row = write_rows(&result, &row_delim, &field_delim, buff, bufc);

	if (!row && result.touched > 0)
	{
		tell_touched(player, result.touched);
	}

	XFREE(answer);
}

/**
 * @brief Add a query that the game does not wait for
 *
 * @param player  Player
 * @param request What to do with its result. This function copies it
 * @param query   Query
 */
static void add_request(dbref player, const SQL_REQUEST *request, const char *query)
{
	const char *error = refuse_query(query);
	SQL_REQUEST **last = &requests, *copy = XMALLOC(sizeof(SQL_REQUEST), "request");
	int count = 0;

	*copy = *request;
	copy->player = keep_object(player);
	copy->query = XSTRDUP(query, "query");

	while (*last)
	{
		last = &(*last)->next;
		count++;
	}

	if (!error && count >= SQL_MAX_REQUESTS)
	{
		error = "Too many SQL queries wait.";
	}

	if (error)
	{
		/* The same way as a query that fails later */
		give_result(copy, &(SQL_RESULT){.status = SQL_ERROR, .text = error});
		return;
	}

	*last = copy;
	send_next();
}

/** @brief Find the attribute to trigger, with the rights of \@trigger. Tells the player if it cannot be used */
static bool find_trigger(dbref player, char *name, SQL_REQUEST *request)
{
	char *mine = XASPRINTF("mine", "me/%s", name);
	dbref thing = NOTHING;
	bool found = (parse_attrib(player, name, &thing, &request->attribute, 0) && request->attribute != NOTHING) ||
				 (parse_attrib(player, mine, &thing, &request->attribute, 0) && request->attribute != NOTHING);

	XFREE(mine);

	if (!found || !controls(player, thing))
	{
		notify_quiet(player, found ? NOPERM_MESSAGE : "No match.");
		return false;
	}

	request->action = SQL_TRIGGER;
	request->object = keep_object(thing);
	return true;
}

/**
 * @brief Find an attribute that the player can set, and create its name. Tells the player if it cannot be used
 *
 * @param player Who does it
 * @param thing  Object
 * @param name   Name
 * @param number Gets the attribute
 */
static bool find_attribute(dbref player, dbref thing, const char *name, int *number)
{
	dbref owner = NOTHING;
	int flags = 0;
	char *copy = XSTRDUP(name, "copy");
	ATTR *attr = NULL;

	*number = *copy ? mkattr(copy) : 0;
	XFREE(copy);
	attr = (*number > 0) ? atr_num(*number) : NULL;

	if (!attr)
	{
		notify_quiet(player, "Invalid attribute.");
		return false;
	}

	atr_pget_info(thing, *number, &owner, &flags);

	if (!Set_attr(player, thing, attr, flags))
	{
		notify_quiet(player, NOPERM_MESSAGE);
		return false;
	}

	return true;
}

/**
 * @brief Find the attribute for the result, with the rights of \@set, and the semaphore, with those of \@notify
 *
 * @param player    Who does it
 * @param name      `<object>/<attribute>`
 * @param semaphore Semaphore, or nothing
 * @param request   Request
 */
static bool find_semaphore(dbref player, char *name, char *semaphore, SQL_REQUEST *request)
{
	char *attribute = NULL, *object = NULL;
	dbref thing = NOTHING;

	if (!parse_thing_slash(player, name, &attribute, &thing))
	{
		notify_quiet(player, "No match.");
		return false;
	}

	if (!find_attribute(player, thing, attribute, &request->attribute))
	{
		return false;
	}

	request->object = keep_object(thing);
	object = parse_to(&semaphore, '/', 0);
	init_match(player, object, NOTYPE);
	match_everything(0);
	thing = noisy_match_result();

	if (!Good_obj(thing))
	{
		return false;
	}

	if (!controls(player, thing) && !Link_ok(thing))
	{
		notify_quiet(player, NOPERM_MESSAGE);
		return false;
	}

	request->counter = A_SEMAPHORE;

	if (semaphore && *semaphore && !find_attribute(player, thing, semaphore, &request->counter))
	{
		return false;
	}

	request->action = SQL_SEMAPHORE;
	request->semaphore = keep_object(thing);
	return true;
}

/**
 * @brief \@sql \<query>, \@sql/trigger \<object>/\<attribute>=\<query>, or \@sql/semaphore \<object>/\<attribute>,\<semaphore>=\<query>
 */
static void do_sql(dbref player, dbref cause __attribute__((unused)), int key, char *query)
{
	SQL_REQUEST request = {.action = SQL_SHOW};

	if (key != SQL_SHOW)
	{
		/* Not CS_TWO_ARG: a query can have a = too */
		char *target = query, *semaphore = NULL;
		bool found = false;

		query = target ? strchr(target, '=') : NULL;

		if (query)
		{
			*query++ = '\0';
			semaphore = (key == SQL_SEMAPHORE) ? strrchr(target, ',') : NULL;
		}

		if (!query || (key == SQL_SEMAPHORE && !semaphore))
		{
			notify_quiet(player, (key == SQL_SEMAPHORE) ? "Usage: @sql/semaphore <object>/<attribute>,<semaphore>=<query>" : "Usage: @sql/trigger <object>/<attribute>=<query>");
			return;
		}

		if (semaphore)
		{
			*semaphore++ = '\0';
			semaphore = trim_spaces(semaphore);
		}

		target = trim_spaces(target);
		request.rows = SPACE_DELIM;
		request.fields = SPACE_DELIM;
		found = semaphore ? find_semaphore(player, target, semaphore, &request) : find_trigger(player, target, &request);
		XFREE(target);
		XFREE(semaphore);

		if (!found)
		{
			return;
		}
	}

	if (query && *query)
	{
		add_request(player, &request, query);
	}
}

/** @brief sqltrigger(\<object>/\<attribute>, \<query>[, \<delim>][, \<field delim>]) */
static void fun_sqltrigger(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	SQL_REQUEST request = {0};

	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 2, 4, buff, bufc) ||
		!read_delims(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 3, &request.rows, &request.fields) ||
		!check_command(player, "@trigger", buff, bufc, cargs, ncargs))
	{
		return;
	}

	if (!find_trigger(player, fargs[0], &request))
	{
		XSAFELBSTR("#-1", buff, bufc);
		return;
	}

	add_request(player, &request, fargs[1]);
}

/** @brief sqlsemaphore(\<object>/\<attribute>, \<query>, \<semaphore>[, \<delim>][, \<field delim>]) */
static void fun_sqlsemaphore(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	SQL_REQUEST request = {0};

	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 3, 5, buff, bufc) ||
		!read_delims(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 4, &request.rows, &request.fields) ||
		!check_command(player, "@set", buff, bufc, cargs, ncargs) || !check_command(player, "@notify", buff, bufc, cargs, ncargs))
	{
		return;
	}

	if (!find_semaphore(player, fargs[0], fargs[2], &request))
	{
		XSAFELBSTR("#-1", buff, bufc);
		return;
	}

	add_request(player, &request, fargs[1]);
}

/** @brief sqlescape(\<text>): the text can go between two ' of a query */
static void fun_sqlescape(char *buff, char **bufc, dbref player __attribute__((unused)), dbref caller __attribute__((unused)), dbref cause __attribute__((unused)), char *fargs[], int nfargs __attribute__((unused)), char *cargs[] __attribute__((unused)), int ncargs __attribute__((unused)))
{
	/* Cut in the middle of two ', the text would end the one of the query */
	size_t room = (size_t)(LBUF_SIZE - 1 - (*bufc - buff)), size = 0;

	for (const char *p = fargs[0]; *p; p++)
	{
		size += (*p == '\'' || (*p == '\\' && engine->backslash)) ? 2 : 1;
	}

	if (size > room)
	{
		XSAFELBSTR("#-1 STRING TOO LONG", buff, bufc);
		return;
	}

	for (const char *p = fargs[0]; *p; p++)
	{
		if (*p == '\'' || (*p == '\\' && engine->backslash))
		{
			XSAFELBCHR(*p, buff, bufc);
		}

		XSAFELBCHR(*p, buff, bufc);
	}
}

/** @brief Open the connection again. Returns false if there is no slave for it */
static bool connect_again(void)
{
	if (slave >= 0)
	{
		disconnected = false;
		slave_restart(slave);
	}

	return slave >= 0 && slave_runs(slave);
}

/** @brief Stop the slave, and end the queries that wait with an error */
static void disconnect(void)
{
	static const SQL_RESULT result = {.status = SQL_ERROR, .text = SQL_NO_DATABASE};

	if (slave >= 0)
	{
		disconnected = true;
		slave_stop(slave);
	}

	while (requests)
	{
		end_request(&result);
	}
}

/** @brief The command \@sqlconnect */
static void do_sqlconnect(dbref player, dbref cause __attribute__((unused)), int key __attribute__((unused)))
{
	if (!connect_again())
	{
		notify_quiet(player, SQL_NO_DATABASE);
	}
}

/** @brief The command \@sqldisconnect */
static void do_sqldisconnect(dbref player __attribute__((unused)), dbref cause __attribute__((unused)), int key __attribute__((unused)))
{
	disconnect();
}

/** @brief sqlconnect(): start the slave again */
static void fun_sqlconnect(char *buff, char **bufc, dbref player, dbref caller __attribute__((unused)), dbref cause __attribute__((unused)), char *fargs[] __attribute__((unused)), int nfargs __attribute__((unused)), char *cargs[] __attribute__((unused)), int ncargs __attribute__((unused)))
{
	if (!connect_again())
	{
		notify_quiet(player, SQL_NO_DATABASE);
		XSAFELBSTR("#-1", buff, bufc);
	}
}

/** @brief sqldisconnect(): stop the slave */
static void fun_sqldisconnect(char *buff __attribute__((unused)), char **bufc __attribute__((unused)), dbref player __attribute__((unused)), dbref caller __attribute__((unused)), dbref cause __attribute__((unused)), char *fargs[] __attribute__((unused)), int nfargs __attribute__((unused)), char *cargs[] __attribute__((unused)), int ncargs __attribute__((unused)))
{
	disconnect();
}

static NAMETAB sql_switches[] = {
	{(char *)"semaphore", 1, CA_PUBLIC, SQL_SEMAPHORE},
	{(char *)"trigger", 1, CA_PUBLIC, SQL_TRIGGER},
	{NULL, 0, 0, 0}};

static CMDENT mod_sql_cmdtable[] = {
	{(char *)"@sql", sql_switches, CA_MODULE_OK, 0, CS_ONE_ARG, NULL, NULL, NULL, {.one_arg = do_sql}},
	{(char *)"@sqlinit", NULL, CA_WIZARD, 0, CS_NO_ARGS, NULL, NULL, NULL, {.no_args = do_sqlconnect}},
	{(char *)"@sqlconnect", NULL, CA_WIZARD, 0, CS_NO_ARGS, NULL, NULL, NULL, {.no_args = do_sqlconnect}},
	{(char *)"@sqldisconnect", NULL, CA_WIZARD, 0, CS_NO_ARGS, NULL, NULL, NULL, {.no_args = do_sqldisconnect}},
	{(char *)NULL, NULL, 0, 0, 0, NULL, NULL, NULL, {NULL}}};

static FUN mod_sql_functable[] = {
	{"SQL", fun_sql, 0, FN_VARARGS | FN_DBFX, CA_MODULE_OK, NULL},
	{"SQLESCAPE", fun_sqlescape, 1, 0, CA_PUBLIC, NULL},
	{"SQLSEMAPHORE", fun_sqlsemaphore, 0, FN_VARARGS | FN_DBFX | FN_QFX, CA_MODULE_OK, NULL},
	{"SQLTRIGGER", fun_sqltrigger, 0, FN_VARARGS | FN_DBFX | FN_QFX, CA_MODULE_OK, NULL},
	{"SQLINIT", fun_sqlconnect, 0, FN_DBFX, CA_WIZARD | CA_GOD, NULL},
	{"SQLCONNECT", fun_sqlconnect, 0, FN_DBFX, CA_WIZARD | CA_GOD, NULL},
	{"SQLDISCONNECT", fun_sqldisconnect, 0, FN_DBFX | FN_QFX, CA_WIZARD | CA_GOD, NULL},
	{NULL, NULL, 0, 0, 0, NULL}};

/** @brief Start of the module: settings, powers, commands and functions */
void mod_sql_init(void)
{
	use_server_version(&mod_sql_version, "SQL databases for the softcode");
	mod_sql_config.engine = XSTRDUP("sqlite", "mod_sql_config.engine");
	mod_sql_config.database = XSTRDUP("netmush", "mod_sql_config.database");
	mod_sql_config.host = XSTRDUP("127.0.0.1", "mod_sql_config.host");
	mod_sql_config.username = XSTRDUP("netmush", "mod_sql_config.username");
	mod_sql_config.password = XSTRDUP("netmush", "mod_sql_config.password");
	mod_sql_config.port = 0; /* The usual one of the engine */
	mod_sql_config.socket = -1;
	mod_sql_config.reconnect = 1;
	mod_sql_config.wait = 200;
	mod_sql_config.timeout = 60;
	register_powers("sql", mod_sql_powers);
	register_commands(mod_sql_cmdtable);
	register_functions(mod_sql_functable);
}

/** @brief The configuration is read: add the slave of the engine */
void mod_sql_cleanup_startup(void)
{
	static MODULE_SLAVE description = {.unit = "queries", .work = sql_work, .setting = sql_setting, .answer = sql_answer, .ready = send_next, .stopped = sql_stopped};

	for (size_t i = 0; i < sizeof(engines) / sizeof(engines[0]); i++)
	{
		if (!strcasecmp(mod_sql_config.engine, engines[i].name))
		{
			engine = &engines[i];
			description.name = engine->slave;
			slave = slave_add(&description);
		}
	}

	if (slave < 0)
	{
		log_write(LOG_ALWAYS, "SQL", "CONN", "No SQL: the parameter sql_engine cannot be %s", mod_sql_config.engine);
	}
	else if (!mod_sql_config.reconnect)
	{
		/* As before: only @sqlconnect opens the connection */
		disconnected = true;
		slave_stop(slave);
	}
}

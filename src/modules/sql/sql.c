/**
 * @file sql.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Module for SQL: a slave talks to the database, so that a long query never stops the game
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2026 TinyMUSH development team.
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

#define SQL_MAX_REQUESTS 1000 /*!< Queries of @sql that can wait */
#define SQL_MAX_WAIT 5000	  /*!< Largest sql_wait: the game does nothing else meanwhile */
#define SQL_MAX_TIMEOUT 3600  /*!< Largest sql_timeout */
#define SQL_GRACE 50		  /*!< Milliseconds that the slave has to say that it canceled a query */
#define SQL_NO_DATABASE "No SQL database connection."

MODVER mod_sql_version = {
	.version = "1.0.0.0",
	.author = "TinyMUSH development team",
	.email = "tinymush@googlegroups.com",
	.url = "https://github.com/TinyMUSH/",
	.description = "SQL databases for the softcode",
	.copyright = "Copyright (C) 1989-2026 TinyMUSH development team",
};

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
static const struct
{
	const char *name;
	const char *slave;
} engines[] = {{"sqlite", "netmush-sqlite"}};

/** @brief A query of @sql */
typedef struct sql_request
{
	struct sql_request *next;
	long number; /*!< 0 until the slave has it */
	dbref player;
	time_t created; /*!< Of the player: its number can go to another object */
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
static bool disconnected = false; /*!< By @sqldisconnect, or never connected */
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

/** @brief Copy a text of the database, without what a player cannot type, and with the line ends of the game */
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

	if (*start != ':' || size > strlen(start + 1))
	{
		return 0;
	}

	*text = clean_text(start + 1, size);
	*next = start + 1 + size;
	return kind;
}

/** @brief Tell a player that something failed */
static void tell_error(dbref player, const SQL_RESULT *result)
{
	char *text = clean_text(result->text, strlen(result->text));

	if (result->status == SQL_LATE)
	{
		notify_quiet(player, "SQL query canceled: it takes too much time.");
	}
	else
	{
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "%s", *text ? text : "SQL query failed.");
	}

	XFREE(text);
}

/** @brief Tell a player how many rows changed */
static void tell_touched(dbref player, long touched)
{
	notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "SQL query touched %ld %s.", touched, (touched == 1) ? "row" : "rows");
}

/** @brief Show the result of @sql */
static void show_result(dbref player, const SQL_RESULT *result)
{
	const char *next = result->text;
	char *text = NULL, kind = 0;
	int row = 0, field = 0;

	if (result->status == SQL_LATE || result->status == SQL_ERROR)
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

/** @brief Send a query. Returns its number, or 0 if the slave stopped */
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

/** @brief Send the first query of @sql, if the slave does none */
static void send_next(void)
{
	if (requests && !requests->number && slave >= 0 && slave_runs(slave))
	{
		SQL_REQUEST *request = requests;

		request->number = last_number + 1; /* Before: see sql_stopped() */
		send_query(VALUE_SQL_LONG, mod_sql_config.timeout * 1000L, request->query);
	}
}

/** @brief Give its result to the first query of @sql, and forget it */
static void end_request(const SQL_RESULT *result)
{
	SQL_REQUEST *request = requests;

	requests = request->next;

	if (Good_obj(request->player) && !Going(request->player) && CreateTime(request->player) == request->created)
	{
		show_result(request->player, result);
	}

	XFREE(request->query);
	XFREE(request);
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

/** @brief Path of the database for SQLite. Empty if its name is not a simple one: it must stay in this directory */
static char *sql_setting(const char *name)
{
	const char *database = mod_sql_config.database;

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

/** @brief Send a query, and wait for its answer. Returns it, for XFREE(), or NULL with the reason */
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

/** @brief sql(<query>[, <delim>][, <field delim>]) */
static void fun_sql(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	const int flags = DELIM_STRING | DELIM_NULL | DELIM_CRLF;
	Delim row_delim, field_delim;
	const char *error = NULL;
	SQL_RESULT result;
	char *answer = NULL;

	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 1, 3, buff, bufc) ||
		!delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 2, &row_delim, flags) ||
		!delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, (nfargs < 3) ? 2 : 3, &field_delim, flags))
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

	if (result.status == SQL_LATE || result.status == SQL_ERROR)
	{
		tell_error(player, &result);
		XSAFELBSTR("#-1", buff, bufc);
		XFREE(answer);
		return;
	}

	const char *next = result.text;
	char *text = NULL, kind = 0;
	int row = 0, field = 0;

	while ((kind = read_item(&next, &text)) != 0)
	{
		if (kind == SQL_ROW)
		{
			if (row++)
			{
				print_separator(&row_delim, buff, bufc);
			}

			field = 0;
			continue;
		}

		if (field++)
		{
			print_separator(&field_delim, buff, bufc);
		}

		if (text)
		{
			XSAFELBSTR(text, buff, bufc);
			XFREE(text);
		}
	}

	if (!row && result.touched > 0)
	{
		tell_touched(player, result.touched);
	}

	XFREE(answer);
}

/** @brief @sql <query> */
static void do_sql(dbref player, dbref cause __attribute__((unused)), int key __attribute__((unused)), char *query)
{
	const char *error = NULL;
	SQL_REQUEST **last = &requests;
	int count = 0;

	if (!query || !*query)
	{
		return;
	}

	if ((error = refuse_query(query)) != NULL)
	{
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "%s", error);
		return;
	}

	while (*last)
	{
		last = &(*last)->next;
		count++;
	}

	if (count >= SQL_MAX_REQUESTS)
	{
		notify_quiet(player, "Too many SQL queries wait.");
		return;
	}

	*last = XMALLOC(sizeof(SQL_REQUEST), "request");
	(*last)->player = player;
	(*last)->created = CreateTime(player);
	(*last)->query = XSTRDUP(query, "query");
	send_next();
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

static void do_sqlconnect(dbref player, dbref cause __attribute__((unused)), int key __attribute__((unused)))
{
	if (!connect_again())
	{
		notify_quiet(player, SQL_NO_DATABASE);
	}
}

static void do_sqldisconnect(dbref player __attribute__((unused)), dbref cause __attribute__((unused)), int key __attribute__((unused)))
{
	disconnect();
}

static void fun_sqlconnect(char *buff, char **bufc, dbref player, dbref caller __attribute__((unused)), dbref cause __attribute__((unused)), char *fargs[] __attribute__((unused)), int nfargs __attribute__((unused)), char *cargs[] __attribute__((unused)), int ncargs __attribute__((unused)))
{
	if (!connect_again())
	{
		notify_quiet(player, SQL_NO_DATABASE);
		XSAFELBSTR("#-1", buff, bufc);
	}
}

static void fun_sqldisconnect(char *buff __attribute__((unused)), char **bufc __attribute__((unused)), dbref player __attribute__((unused)), dbref caller __attribute__((unused)), dbref cause __attribute__((unused)), char *fargs[] __attribute__((unused)), int nfargs __attribute__((unused)), char *cargs[] __attribute__((unused)), int ncargs __attribute__((unused)))
{
	disconnect();
}

static CMDENT mod_sql_cmdtable[] = {
	{(char *)"@sql", NULL, CA_MODULE_OK, 0, CS_ONE_ARG, NULL, NULL, NULL, {do_sql}},
	{(char *)"@sqlinit", NULL, CA_WIZARD, 0, CS_NO_ARGS, NULL, NULL, NULL, {do_sqlconnect}},
	{(char *)"@sqlconnect", NULL, CA_WIZARD, 0, CS_NO_ARGS, NULL, NULL, NULL, {do_sqlconnect}},
	{(char *)"@sqldisconnect", NULL, CA_WIZARD, 0, CS_NO_ARGS, NULL, NULL, NULL, {do_sqldisconnect}},
	{(char *)NULL, NULL, 0, 0, 0, NULL, NULL, NULL, {NULL}}};

static FUN mod_sql_functable[] = {
	{"SQL", fun_sql, 0, FN_VARARGS, CA_MODULE_OK, NULL},
	{"SQLINIT", fun_sqlconnect, 0, 0, CA_WIZARD | CA_GOD, NULL},
	{"SQLCONNECT", fun_sqlconnect, 0, 0, CA_WIZARD | CA_GOD, NULL},
	{"SQLDISCONNECT", fun_sqldisconnect, 0, 0, CA_WIZARD | CA_GOD, NULL},
	{NULL, NULL, 0, 0, 0, NULL}};

/* --------------------------------------------------------------------------
 * Start
 */

void mod_sql_init(void)
{
	mod_sql_config.engine = XSTRDUP("sqlite", "mod_sql_config.engine");
	mod_sql_config.database = XSTRDUP("netmush", "mod_sql_config.database");
	mod_sql_config.host = XSTRDUP("127.0.0.1", "mod_sql_config.host");
	mod_sql_config.username = XSTRDUP("netmush", "mod_sql_config.username");
	mod_sql_config.password = XSTRDUP("netmush", "mod_sql_config.password");
	mod_sql_config.port = 3306;
	mod_sql_config.socket = -1;
	mod_sql_config.reconnect = 1;
	mod_sql_config.wait = 200;
	mod_sql_config.timeout = 60;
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
			description.name = engines[i].slave;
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

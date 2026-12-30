/**
 * @file sql_pgsql.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief PostgreSQL, for netmush-pgsql. What a query can do depends on the rights of the account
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

#include <libpq-fe.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LOOK_TIME 100	 /*!< Milliseconds between two looks if this program must stop */
#define CANCEL_TIME 1000 /*!< Milliseconds that the server has to say that it canceled a query */
#define LOST_TIME "5000" /*!< Milliseconds without an answer of its computer: PQcancel() has no other limit */

typedef struct
{
	PGconn *link;
	bool lost; /*!< Open it again */
} CONNECTION;

const char *const engine_settings[] = {VALUE_SQL_DATABASE, VALUE_SQL_HOST, VALUE_SQL_PORT, VALUE_SQL_USERNAME, VALUE_SQL_PASSWORD, NULL};

/** @brief Can this library be used by two threads? */
bool engine_start(void)
{
	return PQisthreadsafe();
}

/**
 * @brief The server says something that nobody asked
 *
 * @param data    Not used
 * @param message Text
 */
static void ignore_notice(void *data __attribute__((unused)), const char *message __attribute__((unused)))
{
}

/**
 * @brief Copy an error, without its line end
 *
 * @param error Buffer for an error
 * @param text  Text
 */
static void copy_error(char *error, const char *text)
{
	snprintf(error, ERROR_SIZE, "%s", (text && *text) ? text : "The SQL server does not answer.");
	error[strcspn(error, "\r\n")] = '\0';
}

/**
 * @brief Wait for the server. Returns false if nothing came in this time
 *
 * @param link         Connection
 * @param writes       Also wait until we can write
 * @param milliseconds Longest time
 */
static bool wait_server(PGconn *link, bool writes, int milliseconds)
{
	struct pollfd server = {.fd = PQsocket(link), .events = (short)(POLLIN | (writes ? POLLOUT : 0))};

	return server.fd >= 0 && poll(&server, 1, milliseconds) > 0;
}

/**
 * @brief Change a parameter of the connection. An older server can refuse it: the queries work without it
 *
 * @param lane  Thread, with its connection
 * @param c     Connection
 * @param query Query
 */
static void set_parameter(LANE *lane, CONNECTION *c, const char *query)
{
	PGresult *result = NULL;

	if (!PQsendQuery(c->link, query))
	{
		return;
	}

	while (!query_is_over(lane) && PQflush(c->link) >= 0)
	{
		if (PQisBusy(c->link))
		{
			if (wait_server(c->link, false, time_left(lane, LOOK_TIME)) && !PQconsumeInput(c->link))
			{
				return;
			}

			continue;
		}

		if ((result = PQgetResult(c->link)) == NULL)
		{
			return;
		}

		PQclear(result);
	}
}

/**
 * @brief Connect to the server. Returns NULL if it failed
 *
 * @param lane  Thread, with its connection
 * @param error Buffer for an error
 */
void *engine_open(LANE *lane, char *error)
{
	const char *port = setting(VALUE_SQL_PORT);
	const char *const names[] = {"dbname", "host", "port", "user", "password", "client_encoding", "application_name", "tcp_user_timeout", NULL};
	const char *const values[] = {setting(VALUE_SQL_DATABASE), setting(VALUE_SQL_HOST), strcmp(port, "0") ? port : "", setting(VALUE_SQL_USERNAME), setting(VALUE_SQL_PASSWORD), "UTF8", "TinyMUSH", LOST_TIME, NULL};
	CONNECTION *c = allocate(sizeof(CONNECTION));
	PostgresPollingStatusType status = PGRES_POLLING_WRITING;

	c->link = PQconnectStartParams(names, values, 0);

	while (c->link && PQstatus(c->link) != CONNECTION_BAD && status != PGRES_POLLING_OK && status != PGRES_POLLING_FAILED && !query_is_over(lane))
	{
		struct pollfd server = {.fd = PQsocket(c->link), .events = (status == PGRES_POLLING_READING) ? POLLIN : POLLOUT};

		if (poll(&server, 1, time_left(lane, LOOK_TIME)) > 0)
		{
			status = PQconnectPoll(c->link);
		}
	}

	if (!c->link || PQstatus(c->link) != CONNECTION_OK)
	{
		char text[ERROR_SIZE / 2];

		snprintf(text, sizeof(text), "%s", c->link ? PQerrorMessage(c->link) : "no memory");
		text[strcspn(text, "\r\n")] = '\0';
		snprintf(error, ERROR_SIZE, "Cannot open the SQL database: %s", *text ? text : "the server does not answer");
		log_text(error);
		engine_close(c);
		return NULL;
	}

	PQsetNoticeProcessor(c->link, ignore_notice, NULL);
	PQsetnonblocking(c->link, 1);

	/* If this program is killed, the server stops its query. A server before PostgreSQL 14 does not have it */
	set_parameter(lane, c, "SET client_connection_check_interval = '1s'");

	/* The server can take longer to compile a query for sql() than to do it */
	if (lane_is_quick(lane))
	{
		set_parameter(lane, c, "SET jit = off");
	}

	return c;
}

/** @brief Ask the server to cancel the query */
static void cancel_query(PGconn *link)
{
	char error[ERROR_SIZE];
	PGcancel *cancel = PQgetCancel(link);

	if (cancel)
	{
		PQcancel(cancel, error, sizeof(error));
		PQfreeCancel(cancel);
	}
}

/**
 * @brief Read the next result of a query. At the end of its time, cancel it
 *
 * @param lane     Lane
 * @param c        Connection
 * @param canceled Set to true when the query was canceled
 * @return PGresult* The result, or NULL at the end. The connection is lost if the server does not answer
 */
static PGresult *next_result(LANE *lane, CONNECTION *c, bool *canceled)
{
	int flushed = 0;

	while ((flushed = PQflush(c->link)) > 0 || PQisBusy(c->link))
	{
		int left = *canceled ? CANCEL_TIME : time_left(lane, LOOK_TIME);

		if (flushed < 0)
		{
			break;
		}

		if (left <= 0)
		{
			*canceled = true;
			cancel_query(c->link);
			continue;
		}

		if (!wait_server(c->link, flushed > 0, left))
		{
			if (*canceled)
			{
				c->lost = true;
				return NULL;
			}

			continue;
		}

		if (!PQconsumeInput(c->link))
		{
			break;
		}
	}

	return PQgetResult(c->link);
}

/**
 * @brief Add the rows of a result. Those that are too many are read and forgotten: to cancel the query would undo its changes
 *
 * @param lane   Thread, with its connection
 * @param result Answer of the server
 * @param full   Becomes true if there are too many rows
 */
static void add_rows(LANE *lane, const PGresult *result, bool *full)
{
	for (int row = 0; row < PQntuples(result) && !*full; row++)
	{
		add_row(lane);

		for (int i = 0; i < PQnfields(result) && !*full; i++)
		{
			*full = !add_field(lane, PQgetisnull(result, row, i) ? NULL : PQgetvalue(result, row, i));
		}
	}
}

/**
 * @brief Tell if a query changed something for the next ones of this connection: a parameter, a transaction, a lock
 *
 * @param link Connection
 * @param tag  What the server says that it did
 */
static bool has_changed(PGconn *link, const char *tag)
{
	static const char *const tags[] = {"SET", "RESET", "DISCARD", "LISTEN", "PREPARE", "DECLARE", "LOAD", "DO", "CALL"};
	const char *encoding = PQparameterStatus(link, "client_encoding"), *strings = PQparameterStatus(link, "standard_conforming_strings");

	for (size_t i = 0; i < sizeof(tags) / sizeof(tags[0]); i++)
	{
		if (!strncmp(tag, tags[i], strlen(tags[i])))
		{
			return true;
		}
	}

	return !encoding || strcmp(encoding, "UTF8") || !strings || strcmp(strings, "on");
}

/**
 * @brief Do a query, and give its rows to the lane
 *
 * @param lane    Lane
 * @param data    Connection
 * @param query   Text of one query
 * @param touched Receives the number of rows that it changed
 * @param error   Receives the error
 * @return bool false if it failed
 */
bool engine_query(LANE *lane, void *data, const char *query, long *touched, char *error)
{
	CONNECTION *c = data;
	PGresult *result = NULL;
	char tag[ERROR_SIZE] = "";
	bool done = false, full = false, canceled = false;

	/* With parameters, even none, the server refuses more than one query */
	if (!PQsendQueryParams(c->link, query, 0, NULL, NULL, NULL, NULL, 0))
	{
		copy_error(error, PQerrorMessage(c->link));
		c->lost = true;
		return false;
	}

	/* Do not keep a large result in memory */
	PQsetSingleRowMode(c->link);

	while ((result = next_result(lane, c, &canceled)) != NULL)
	{
		ExecStatusType status = PQresultStatus(result);

		if (status == PGRES_SINGLE_TUPLE || status == PGRES_TUPLES_OK)
		{
			add_rows(lane, result, &full);
			done = status == PGRES_TUPLES_OK;
		}
		else if (status == PGRES_COMMAND_OK || status == PGRES_EMPTY_QUERY)
		{
			*touched = atol(PQcmdTuples(result));
			done = true;
		}
		else
		{
			const char *text = PQresultErrorField(result, PG_DIAG_MESSAGE_PRIMARY);
			bool copies = status == PGRES_COPY_IN || status == PGRES_COPY_OUT || status == PGRES_COPY_BOTH;

			copy_error(error, copies ? "This SQL query is not possible: the game cannot send nor receive a file." : text ? text : PQresultErrorMessage(result));
			done = false;

			if (copies)
			{
				/* It would never end */
				c->lost = true;
				PQclear(result);
				return false;
			}
		}

		snprintf(tag, sizeof(tag), "%s", PQcmdStatus(result));
		PQclear(result);
	}

	if (!done && !*error)
	{
		copy_error(error, PQerrorMessage(c->link));
	}

	if (c->lost || PQstatus(c->link) != CONNECTION_OK)
	{
		c->lost = true;
		return done;
	}

	/* Closing the connection ends its transaction, without any change */
	if (PQtransactionStatus(c->link) != PQTRANS_IDLE)
	{
		c->lost = true;
		snprintf(error, ERROR_SIZE, TRANSACTION_ERROR);
		return false;
	}

	c->lost = has_changed(c->link, tag);
	return done;
}

/** @brief Tell if the connection must be opened again. The server can have closed it since the last query */
bool engine_is_lost(void *connection)
{
	CONNECTION *c = connection;

	if (!c->lost && wait_server(c->link, false, 0))
	{
		c->lost = !PQconsumeInput(c->link);
	}

	return c->lost || PQstatus(c->link) != CONNECTION_OK;
}

/** @brief Close a connection to the database */
void engine_close(void *connection)
{
	CONNECTION *c = connection;

	PQfinish(c->link);
	free(c);
}

/**
 * @brief \@backup does not have the databases of a server: their own tools do it
 *
 * @param database Not used
 * @param copy     Not used
 */
bool engine_copy(const char *database __attribute__((unused)), const char *copy __attribute__((unused)))
{
	return false;
}

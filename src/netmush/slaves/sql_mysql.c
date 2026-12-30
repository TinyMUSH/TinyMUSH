/**
 * @file sql_mysql.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief MySQL and MariaDB, for netmush-mysql. What a query can do depends on the rights of the account
 * @ingroup slaves
 * @version 4.0
 *
 * It uses the functions of the library of MariaDB that do not wait: each one starts, then goes on when the
 * server sent something.
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#include "sql.h"
#include "control.h"
#include "messages.h"

#include <errmsg.h>
#include <mysql.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define LOOK_TIME 100					   /*!< Milliseconds between two looks if this program must stop */
#define CANCEL_TIME 1000				   /*!< Milliseconds that the server has to say that it canceled a query */
#define MOST_PACKET (16UL * 1024 * 1024) /*!< Bytes of a row */

typedef struct
{
	MYSQL *link;
	bool lost;	   /*!< Open it again */
	bool canceled; /*!< The query was canceled: the server has CANCEL_TIME to say it */
	bool gave_up;  /*!< It did not. The library still waits for it: only close the connection */
} CONNECTION;

const char *const engine_settings[] = {VALUE_SQL_DATABASE, VALUE_SQL_HOST, VALUE_SQL_PORT, VALUE_SQL_USERNAME, VALUE_SQL_PASSWORD, NULL};

/**
 * @brief Prepare the library
 *
 * @return false after an error
 */
bool engine_start(void)
{
	return mysql_library_init(0, NULL, NULL) == 0;
}

/** @brief Prepare a connection, for the queries or to cancel one */
static MYSQL *prepare_link(bool waits)
{
	MYSQL *link = mysql_init(NULL);
	unsigned int seconds = 1, no_file = 0;
	unsigned long packet = MOST_PACKET;
	my_bool no = 0;

	if (!link)
	{
		return NULL;
	}

	/* A server must not read the files of this computer */
	mysql_options(link, MYSQL_OPT_LOCAL_INFILE, &no_file);
	mysql_options(link, MYSQL_SET_CHARSET_NAME, "utf8mb4");
	mysql_options(link, MYSQL_OPT_MAX_ALLOWED_PACKET, &packet);

	/* TLS if the server has it, also without a known certificate */
	mysql_options(link, MYSQL_OPT_SSL_VERIFY_SERVER_CERT, &no);

	if (waits)
	{
		mysql_options(link, MYSQL_OPT_CONNECT_TIMEOUT, &seconds);
		mysql_options(link, MYSQL_OPT_READ_TIMEOUT, &seconds);
		mysql_options(link, MYSQL_OPT_WRITE_TIMEOUT, &seconds);
	}
	else
	{
		mysql_options(link, MYSQL_OPT_NONBLOCK, NULL);
	}

	return link;
}

/** @brief Server, port, name and password, for mysql_real_connect(). localhost is the socket of the system */
#define SERVER setting(VALUE_SQL_HOST), setting(VALUE_SQL_USERNAME), setting(VALUE_SQL_PASSWORD)
#define SERVER_PORT (unsigned int)strtoul(setting(VALUE_SQL_PORT), NULL, 10), NULL, 0

/** @brief Ask the server to cancel the query of a connection: this needs another one */
static void cancel_query(MYSQL *link)
{
	MYSQL *other = prepare_link(true);
	char query[ERROR_SIZE];

	snprintf(query, sizeof(query), "KILL QUERY %lu", mysql_thread_id(link));

	if (other && mysql_real_connect(other, SERVER, NULL, SERVER_PORT))
	{
		mysql_query(other, query);
	}

	if (other)
	{
		mysql_close(other);
	}
}

/**
 * @brief Wait for what the library waits for. At the end of the time of the query, cancel it
 *
 * @param lane    Lane
 * @param c       Connection
 * @param status  What the library waits for: MYSQL_WAIT_ values
 * @param cancels false for a connection that is not open yet
 * @return int What came, for the function _cont() of the library, or 0 to give up
 */
static int wait_server(LANE *lane, CONNECTION *c, int status, bool cancels)
{
	struct pollfd server = {.fd = mysql_get_socket(c->link), .events = (short)(((status & MYSQL_WAIT_READ) ? POLLIN : 0) | ((status & MYSQL_WAIT_WRITE) ? POLLOUT : 0) | ((status & MYSQL_WAIT_EXCEPT) ? POLLPRI : 0))};
	int found = 0;

	while (found <= 0)
	{
		int left = c->canceled ? CANCEL_TIME : time_left(lane, LOOK_TIME);

		if (left <= 0)
		{
			if (!cancels)
			{
				break;
			}

			c->canceled = true;
			cancel_query(c->link);
			continue;
		}

		found = poll(&server, 1, left);

		if (found == 0 && c->canceled)
		{
			break;
		}
	}

	if (found <= 0)
	{
		c->lost = true;
		c->gave_up = true;
		return 0;
	}

	return ((server.revents & (POLLIN | POLLHUP | POLLERR)) ? MYSQL_WAIT_READ : 0) | ((server.revents & POLLOUT) ? MYSQL_WAIT_WRITE : 0) | ((server.revents & POLLPRI) ? MYSQL_WAIT_EXCEPT : 0);
}

/**
 * @brief Connect to the server. Returns NULL if it failed
 *
 * @param lane  Thread, with its connection
 * @param error Buffer for an error
 */
void *engine_open(LANE *lane, char *error)
{
	CONNECTION *c = allocate(sizeof(CONNECTION));
	MYSQL *done = NULL;

	c->link = prepare_link(false);

	if (c->link)
	{
		int status = mysql_real_connect_start(&done, c->link, SERVER, setting(VALUE_SQL_DATABASE), SERVER_PORT);

		while (status && (status = wait_server(lane, c, status, false)) != 0)
		{
			status = mysql_real_connect_cont(&done, c->link, status);
		}
	}

	if (!done || c->lost)
	{
		snprintf(error, ERROR_SIZE, "Cannot open the SQL database: %s", !c->link ? "no memory" : c->lost ? "the server does not answer" : mysql_error(c->link));
		log_text(error);
		engine_close(c);
		return NULL;
	}

	return c;
}

/**
 * @brief Send a query, and wait for the start of its answer. Returns false if it failed
 *
 * @param lane  Thread, with its connection
 * @param c     Connection
 * @param query Query
 */
static bool send_query(LANE *lane, CONNECTION *c, const char *query)
{
	int failed = 1, status = mysql_real_query_start(&failed, c->link, query, strlen(query));

	while (status && (status = wait_server(lane, c, status, true)) != 0)
	{
		status = mysql_real_query_cont(&failed, c->link, status);
	}

	return !c->lost && !failed;
}

/**
 * @brief Read the next row. Returns NULL at the end, or if it failed
 *
 * @param lane   Thread, with its connection
 * @param c      Connection
 * @param result Answer in progress
 */
static MYSQL_ROW next_row(LANE *lane, CONNECTION *c, MYSQL_RES *result)
{
	MYSQL_ROW row = NULL;
	int status = mysql_fetch_row_start(&row, result);

	while (status && (status = wait_server(lane, c, status, true)) != 0)
	{
		status = mysql_fetch_row_cont(&row, result, status);
	}

	return c->lost ? NULL : row;
}

/** @brief Tell if a query only reads or changes rows: the others can change something for the next ones of this connection */
static bool is_simple(const char *query)
{
	static const char *const words[] = {"SELECT", "INSERT", "UPDATE", "DELETE", "REPLACE", "WITH", "SHOW"};
	size_t size = 0;

	query += strspn(query, " \t\r\n(");
	size = strcspn(query, " \t\r\n(");

	for (size_t i = 0; i < sizeof(words) / sizeof(words[0]); i++)
	{
		if (size == strlen(words[i]) && !strncasecmp(query, words[i], size))
		{
			return true;
		}
	}

	return false;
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
	MYSQL_RES *result = NULL;
	bool done = false, full = false;

	c->canceled = false;
	done = send_query(lane, c, query);

	/* Only what the server already sent: the library does not wait here */
	if (done && (result = mysql_use_result(c->link)) != NULL)
	{
		unsigned int fields = mysql_num_fields(result);
		MYSQL_ROW row = NULL;

		/* Read all the rows, also those that are too many: to cancel the query would undo its changes */
		while ((row = next_row(lane, c, result)) != NULL)
		{
			if (!full)
			{
				add_row(lane);
			}

			for (unsigned int i = 0; i < fields && !full; i++)
			{
				full = !add_field(lane, row[i]);
			}
		}

		done = !c->lost && !mysql_errno(c->link);
	}
	else if (done && mysql_field_count(c->link))
	{
		done = false;
	}
	else if (done)
	{
		*touched = (long)mysql_affected_rows(c->link);
	}

	if (!done)
	{
		snprintf(error, ERROR_SIZE, "%s", (!c->gave_up && mysql_errno(c->link)) ? mysql_error(c->link) : "The SQL server does not answer.");
	}

	if (c->gave_up)
	{
		/* The memory of this result goes with the connection */
		return false;
	}

	c->lost = c->lost || mysql_errno(c->link) == CR_SERVER_GONE_ERROR || mysql_errno(c->link) == CR_SERVER_LOST || mysql_errno(c->link) == CR_COMMANDS_OUT_OF_SYNC || !is_simple(query);

	/* A procedure can have other results. Closing the connection forgets them, and ends a transaction */
	unsigned int state = 0;

	mariadb_get_infov(c->link, MARIADB_CONNECTION_SERVER_STATUS, &state);

	if (state & SERVER_STATUS_IN_TRANS)
	{
		snprintf(error, ERROR_SIZE, TRANSACTION_ERROR);
		c->lost = true;
		done = false;
	}

	if (mysql_more_results(c->link))
	{
		c->lost = true;
	}

	/* Its last row was read: this does not wait for the server, even if another result follows */
	if (result && mysql_eof(result))
	{
		mysql_free_result(result);
	}

	return done;
}

/** @brief Tell if the connection must be opened again. The server can have closed it since the last query */
bool engine_is_lost(void *connection)
{
	CONNECTION *c = connection;
	struct pollfd server = {.fd = c->lost ? -1 : mysql_get_socket(c->link), .events = POLLIN};

	/* Between two queries, the server only speaks to close the connection */
	return c->lost || poll(&server, 1, 0) != 0;
}

/** @brief Close a connection to the database */
void engine_close(void *connection)
{
	CONNECTION *c = connection;

	if (c->link)
	{
		mysql_close(c->link);
	}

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

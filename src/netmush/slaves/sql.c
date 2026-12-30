/**
 * @file sql.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Send queries to a SQL database: they can take a long time, and the game goes on meanwhile
 * @ingroup slaves
 * @version 4.0
 *
 * The main thread only reads the game. Two others have a connection to the database each: one for sql(),
 * which the game waits for, and one for \@sql. A long \@sql does not delay sql().
 *
 * With the arguments "copy \<database> \<copy>", this program only makes a copy of the database, for \@backup.
 *
 * Each request says how long it can take. This slave cancels it by itself after that, and always answers.
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#include "sql.h"
#include "control.h"
#include "messages.h"

#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define RESULT_SIZE 60000		 /*!< Longest result: with its start, it must fit in MAX_VALUE */
#define FIELD_START 16			 /*!< Room for the length of a field */
#define LANE_STACK (4096 * 1024) /*!< The default of macOS is too small for a complex query */
#define OPEN_TIME 10000			 /*!< Milliseconds to open the database when this program starts */
#define MOST_SETTINGS 8
#define CLOSE_TIME 2			 /*!< Seconds to close the database when the game stops */

struct lane
{
	const char *name; /*!< VALUE_SQL_QUICK or VALUE_SQL_LONG */
	pthread_t thread;
	char *request;	   /*!< "number milliseconds query", or NULL */
	long long arrived; /*!< Milliseconds, when the request came */

	/* Only for its thread */
	long long end;
	void *connection;
	char result[RESULT_SIZE + 1]; /*!< See VALUE_SQL_RESULT */
	size_t size;
	bool cut;
};

static LANE lanes[] = {{.name = VALUE_SQL_QUICK}, {.name = VALUE_SQL_LONG}};

#define LANES (sizeof(lanes) / sizeof(lanes[0]))

static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER; /*!< For the requests and the settings */
static pthread_cond_t changed = PTHREAD_COND_INITIALIZER;
static char *settings[MOST_SETTINGS]; /*!< In the order of engine_settings. The requests wait until the game gave them all */
static atomic_bool stopping = false;

/** @brief Clock in milliseconds, which nobody can change */
static long long clock_now(void)
{
	struct timespec now;

	clock_gettime(CLOCK_MONOTONIC, &now);
	return (long long)now.tv_sec * 1000 + now.tv_nsec / 1000000;
}

/** @brief Tell if the query must stop: the game does not wait for it any more */
bool query_is_over(const LANE *lane)
{
	return atomic_load(&stopping) || clock_now() >= lane->end;
}

/** @brief Tell if the queries of this lane are those of sql(): the game waits for them */
bool lane_is_quick(const LANE *lane)
{
	return lane == &lanes[0];
}

/**
 * @brief Milliseconds that the query still has, or most if it is less: to look again if this program must stop
 *
 * @param lane Thread, with its connection
 * @param most Longest time to wait
 */
int time_left(const LANE *lane, int most)
{
	long long left = lane->end - clock_now();

	return query_is_over(lane) ? 0 : (left < most) ? (int)left : most;
}

/** @brief Tell if the game gave all the settings */
static bool has_settings(void)
{
	for (int i = 0; engine_settings[i]; i++)
	{
		if (!settings[i])
		{
			return false;
		}
	}

	return true;
}

/** @brief A setting, empty if the game does not have it. They do not change any more when the threads need them */
const char *setting(const char *name)
{
	for (int i = 0; engine_settings[i]; i++)
	{
		if (!strcmp(name, engine_settings[i]))
		{
			return settings[i];
		}
	}

	return "";
}

/** @brief Start a row of the result */
void add_row(LANE *lane)
{
	if (lane->size < RESULT_SIZE)
	{
		lane->result[lane->size++] = SQL_ROW;
	}
	else
	{
		lane->cut = true;
	}
}

/**
 * @brief Add a field to the result
 *
 * @param lane Lane
 * @param text Text of the field, or NULL
 * @return bool false if the result is full: the rest of it is not needed
 */
bool add_field(LANE *lane, const char *text)
{
	size_t size = text ? strlen(text) : 0;

	if (lane->cut || lane->size + FIELD_START > RESULT_SIZE)
	{
		lane->cut = true;
		return false;
	}

	if (!text)
	{
		lane->result[lane->size++] = SQL_NULL;
		return true;
	}

	if (size > RESULT_SIZE - lane->size - FIELD_START)
	{
		size = RESULT_SIZE - lane->size - FIELD_START;
		lane->cut = true;

		/* Not in the middle of a character */
		while (size && ((unsigned char)text[size] & 0xC0) == 0x80)
		{
			size--;
		}
	}

	lane->size += (size_t)snprintf(lane->result + lane->size, FIELD_START, "%c%zu:", SQL_FIELD, size);
	memcpy(lane->result + lane->size, text, size);
	lane->size += size;
	return !lane->cut;
}

/** @brief Do a request, and send its result */
static void answer(LANE *lane, char *request)
{
	char error[ERROR_SIZE] = "", *query = NULL;
	long number = strtol(request, &query, 10), touched = 0;
	bool done = false;

	lane->end = lane->arrived + strtol(query, &query, 10);
	lane->size = 0;
	lane->cut = false;

	/* A server can have stopped since the last query */
	if (lane->connection && engine_is_lost(lane->connection))
	{
		engine_close(lane->connection);
		lane->connection = NULL;
	}

	if (!lane->connection)
	{
		lane->connection = engine_open(lane, error);
	}

	if (lane->connection)
	{
		done = engine_query(lane, lane->connection, *query ? query + 1 : query, &touched, error);
	}

	/* Text of the answer: its start, then the result or the error */
	char *text = allocate(RESULT_SIZE + ERROR_SIZE);
	int start = snprintf(text, ERROR_SIZE, "%ld %c %ld ", number, !done ? (query_is_over(lane) ? SQL_LATE : SQL_ERROR) : lane->cut ? SQL_CUT : SQL_DONE, touched);

	if (done)
	{
		memcpy(text + start, lane->result, lane->size);
	}
	else
	{
		strcpy(text + start, error);
	}

	control_send(VALUE_SQL_RESULT, text);
	free(text);

	/* The next query opens it again */
	if (lane->connection && engine_is_lost(lane->connection))
	{
		engine_close(lane->connection);
		lane->connection = NULL;
	}
}

/** @brief Thread of a lane */
static void *run_lane(void *data)
{
	LANE *lane = data;
	char error[ERROR_SIZE] = "";

	pthread_mutex_lock(&mutex);

	while (!has_settings() && !atomic_load(&stopping))
	{
		pthread_cond_wait(&changed, &mutex);
	}

	pthread_mutex_unlock(&mutex);

	/* Now, so that the first query does not lose this time. If this fails, each query tries again */
	if (!atomic_load(&stopping))
	{
		lane->end = clock_now() + OPEN_TIME;
		lane->connection = engine_open(lane, error);
	}

	pthread_mutex_lock(&mutex);

	while (!atomic_load(&stopping))
	{
		char *request = lane->request;

		if (!request)
		{
			pthread_cond_wait(&changed, &mutex);
			continue;
		}

		lane->request = NULL;
		pthread_mutex_unlock(&mutex);
		answer(lane, request);
		free(request);
		pthread_mutex_lock(&mutex);
	}

	pthread_mutex_unlock(&mutex);

	if (lane->connection)
	{
		engine_close(lane->connection);
	}

	return NULL;
}

/** @brief Keep what the game sent for the threads */
static void receive(const char *name, char *value)
{
	char **kept = NULL, *copy = NULL;

	pthread_mutex_lock(&mutex);

	for (int i = 0; engine_settings[i]; i++)
	{
		if (!strcmp(name, engine_settings[i]))
		{
			kept = &settings[i];
		}
	}

	for (size_t i = 0; i < LANES && value; i++)
	{
		if (!strcmp(name, lanes[i].name))
		{
			kept = &lanes[i].request;
			lanes[i].arrived = clock_now();
		}
	}

	/* The game sends a request to a lane after the answer to the one before */
	if (kept && !*kept)
	{
		copy = allocate(value ? strlen(value) + 1 : 1);
		strcpy(copy, value ? value : "");
		*kept = copy;
		pthread_cond_broadcast(&changed);
	}

	pthread_mutex_unlock(&mutex);
}

/** @brief Start of a slave of SQL, or of a copy of the database for a backup */
int main(int argc, char *argv[])
{
	pthread_attr_t attributes;

	/* For a backup. The game waits for this process, which is not its slave */
	if (argc == 4 && !strcmp(argv[1], "copy"))
	{
		return engine_copy(argv[2], argv[3]) ? EXIT_SUCCESS : EXIT_FAILURE;
	}

	if (!control_start(argc, argv) || !engine_start())
	{
		return EXIT_FAILURE;
	}

	pthread_attr_init(&attributes);
	pthread_attr_setstacksize(&attributes, LANE_STACK);

	for (size_t i = 0; i < LANES; i++)
	{
		if (pthread_create(&lanes[i].thread, &attributes, run_lane, &lanes[i]))
		{
			log_text("Cannot start a thread.");
			_exit(EXIT_FAILURE);
		}
	}

	for (int i = 0; engine_settings[i]; i++)
	{
		control_ask(engine_settings[i]);
	}

	while (control_read(receive))
	{
		continue;
	}

	/* Cancel the queries, and close the database. If this takes too long, SIGALRM ends this program */
	alarm(CLOSE_TIME);
	atomic_store(&stopping, true);
	pthread_mutex_lock(&mutex);
	pthread_cond_broadcast(&changed);
	pthread_mutex_unlock(&mutex);

	for (size_t i = 0; i < LANES; i++)
	{
		pthread_join(lanes[i].thread, NULL);
	}

	return EXIT_SUCCESS;
}

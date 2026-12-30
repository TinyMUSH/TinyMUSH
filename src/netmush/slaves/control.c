/**
 * @file control.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Control connection, on the side of the slaves
 * @ingroup slaves
 * @version 4.0
 *
 * A slave never reads the configuration nor the files of the game: it asks the game for what it needs.
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#include "control.h"
#include "messages.h"

#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

/** @brief Memory filled with zeros. Without memory, the game starts this slave again */
void *allocate(size_t size)
{
	void *memory = calloc(1, size ? size : 1);

	if (!memory)
	{
		exit(EXIT_FAILURE);
	}

	return memory;
}

/** @brief The threads of a slave share the connection: the messages of a value must follow each other */
static pthread_mutex_t sending = PTHREAD_MUTEX_INITIALIZER;

/**
 * @brief Send a message to the game
 *
 * @return false after an error
 */
static bool send_control(const char message[CONTROL_SIZE])
{
	ssize_t sent = 0;

	while ((sent = write(CONTROL_DESCRIPTOR, message, CONTROL_SIZE)) < 0 && errno == EINTR)
	{
		continue;
	}

	return sent == CONTROL_SIZE;
}

/** @brief Write a text in the log of the game */
void log_text(const char *text)
{
	char message[CONTROL_SIZE] = {CONTROL_LOG};

	snprintf(message + 1, sizeof(message) - 1, "%s", text);
	pthread_mutex_lock(&sending);
	send_control(message);
	pthread_mutex_unlock(&sending);
}

/** @brief Check that the game started this slave, and prepare it. Returns false if it must stop */
bool control_start(int argc, char *argv[])
{
	/* The game decides when to stop: a signal for the whole group must not cut its last texts */
	static const int ignored[] = {SIGPIPE, SIGINT, SIGTERM, SIGHUP, SIGQUIT};
	int type = 0;
	socklen_t size = sizeof(type);

	if (argc < 2 || getsockopt(CONTROL_DESCRIPTOR, SOL_SOCKET, SO_TYPE, &type, &size) < 0)
	{
		fprintf(stderr, "The game starts this program: it does nothing by itself.\n");
		return false;
	}

	for (size_t i = 0; i < sizeof(ignored) / sizeof(ignored[0]); i++)
	{
		signal(ignored[i], SIG_IGN);
	}

	if (strcmp(argv[1], MESSAGES_VERSION))
	{
		log_text("This program is not of the same version as the game: restart the game.");
		return false;
	}

	return true;
}

/** @brief Ask the game for a value. control_read() gives the answer later */
bool control_ask(const char *name)
{
	char message[CONTROL_SIZE] = {CONTROL_ASK};

	snprintf(message + 1, sizeof(message) - 1, "%s", name);
	pthread_mutex_lock(&sending);

	bool sent = send_control(message);

	pthread_mutex_unlock(&sending);
	return sent;
}

/** @brief Send a value to the game */
bool control_send(const char *name, const char *value)
{
	char message[CONTROL_SIZE];
	bool sent = true;

	pthread_mutex_lock(&sending);

	while (sent && value)
	{
		value = write_value(message, name, value);
		sent = send_control(message);
	}

	pthread_mutex_unlock(&sending);
	erase_secret(message, sizeof(message));
	return sent;
}

/** @brief Read what the game sent, once. Returns false when it closed the connection */
bool control_read(RECEIVED received)
{
	static char message[CONTROL_SIZE + 1];
	static size_t size = 0;
	static VALUE value;
	const char *name = NULL;
	ssize_t got = read(CONTROL_DESCRIPTOR, message + size, CONTROL_SIZE - size);

	if (got <= 0)
	{
		return got < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR);
	}

	size += (size_t)got;

	if (size < CONTROL_SIZE)
	{
		return true;
	}

	size = 0;

	if ((*message == CONTROL_PART || *message == CONTROL_VALUE) && (name = read_value(&value, message)) != NULL)
	{
		if (!strcmp(name, VALUE_PING))
		{
			control_send(VALUE_PONG, value.text);
		}
		else
		{
			received(name, value.text);
		}

		forget_value(&value);
	}
	else if (*message == CONTROL_UNKNOWN)
	{
		received(message + 1, NULL);
	}

	erase_secret(message, sizeof(message));
	return true;
}

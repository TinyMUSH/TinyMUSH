/**
 * @file connection.h
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Common part of the connection programs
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
#include <time.h>

/** @brief Bytes that wait to be sent */
typedef struct buffer
{
	char *data;
	size_t start; /*!< First byte that waits */
	size_t end;	  /*!< After the last one */
	size_t room;  /*!< Size of data */
} BUFFER;

/** @brief A client, and its connection to the game */
typedef struct client
{
	int client;			   /*!< Descriptor of the client, -1 once it is gone */
	int game;			   /*!< Descriptor of the connection to the game, -1 once it is closed */
	int copy;			   /*!< Copy of the end of the game, until the game received it. Then -1 */
	bool client_ended;	   /*!< The client sends nothing more */
	bool game_ended;	   /*!< The game sends nothing more */
	BUFFER to_client;	   /*!< Bytes for the client */
	BUFFER to_game;		   /*!< Lines for the game */
	char *text;			   /*!< Text of the game that is not complete, or NULL */
	size_t text_size;	   /*!< Its length */
	unsigned int received; /*!< Bytes received since the last line */
	unsigned int lost;	   /*!< Bytes lost since the last line */
	time_t deadline;	   /*!< Closed at this time, or 0 */
	void *state;		   /*!< State of the protocol */
	struct client *next;
} CLIENT;

/** @brief A protocol */
typedef struct protocol
{
	size_t state_size;												 /*!< Size of the state of a client, which starts with zeros */
	void (*input)(CLIENT *c, const char *data, size_t size);		 /*!< Bytes from the client, CLIENT_READ at most */
	void (*text)(CLIENT *c, const char *text);						 /*!< Text from the game */
	void (*message)(CLIENT *c, char type, const char *content);		 /*!< Message from the game */
	void (*closed)(CLIENT *c);										 /*!< Frees what the state holds, not the state */
} PROTOCOL;

#define CLIENT_READ 16384

extern const PROTOCOL protocol; /*!< The one of this program */
extern bool utf8_mode;			/*!< The texts of the game are in UTF-8 */

extern void *allocate(size_t size);
extern void send_client(CLIENT *c, const char *data, size_t size);
extern void send_game(CLIENT *c, char type, const char *format, ...) __attribute__((format(printf, 3, 4)));
extern void send_line(CLIENT *c, const char *line);

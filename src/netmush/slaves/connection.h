/**
 * @file connection.h
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Common part of the connection slaves
 * @ingroup slaves
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#pragma once

#include "control.h"

#include <stdbool.h>
#include <netinet/in.h>
#include <stddef.h>
#include <time.h>

/** @brief Bytes that wait to be sent */
typedef struct buffer
{
	char *data; /*!< Bytes */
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
	bool game_closed;	   /*!< The game closed its end: there can still be text to read, before game_ended */
	BUFFER to_client;	   /*!< Bytes for the client */
	BUFFER to_game;		   /*!< Lines for the game */
	char *text;			   /*!< Text of the game that is not complete, or NULL */
	size_t text_size;	   /*!< Its length */
	long held;			   /*!< This text is only a part of a line: do not keep it after this time, in milliseconds. 0 if it is not */
	unsigned int received; /*!< Bytes received since the last line */
	unsigned int lost;	   /*!< Bytes lost since the last line */
	time_t deadline;	   /*!< Closed at this time, or 0 */
	bool writing;		   /*!< exchange() has bytes that the network did not take yet */
	bool again;			   /*!< exchange() did not read everything: call it again, even if nothing comes */
	void *state;		   /*!< State of the protocol */
	void *secure;		   /*!< Its session of OpenSSL, if there is one */
	char address[INET6_ADDRSTRLEN]; /*!< Its address, with opens_later */
	int port;			   /*!< Its port */
	bool leaving;		   /*!< We send nothing more: only wait for the client to close the connection. Set by finish() */
	bool opening;		   /*!< The game must still get the end of its connection */
	struct client *next; /*!< Next client, or NULL */
} CLIENT;

/** @brief A protocol */
typedef struct protocol
{
	size_t state_size;												 /*!< Size of the state of a client, which starts with zeros */
	bool opens_later;												 /*!< The game does not know a new client before open_game(). Until then, it has little time */
	bool whole_lines;												 /*!< It shows what a client types: a text must not come in the middle of a line, unless the game waits there */
	void (*start)(void);											 /*!< Prepares the slave, and asks the game for the values that it needs. Can be NULL */
	bool (*value)(const char *name, const char *value);				 /*!< Uses such a value, NULL if the game does not have it. Returns true once the slave can accept clients. NULL if there is no start() */
	bool (*opened)(CLIENT *c);										 /*!< New client. Can be NULL */
	void (*input)(CLIENT *c, const char *data, size_t size);		 /*!< Bytes from the client, CLIENT_READ at most. NULL if there is an exchange() */
	bool (*exchange)(CLIENT *c);									 /*!< Reads and writes on the network itself. Returns false if the client is gone. NULL for a protocol without a library */
	void (*pack)(CLIENT *c, const char *data, size_t size, bool now);	 /*!< Changes the bytes for the client, and gives them to add_client_bytes(). now: also those that it kept, because they leave now. Can be NULL */
	void (*text)(CLIENT *c, const char *text);						 /*!< Text from the game */
	void (*message)(CLIENT *c, char type, const char *content);		 /*!< Message from the game */
	bool (*finish)(CLIENT *c, bool now);							 /*!< The game closed the connection, and its last text is sent. Returns false to wait for the client a moment, unless now. Can be NULL */
	void (*closed)(CLIENT *c);										 /*!< Frees what the state holds, not the state */
} PROTOCOL;

#define CLIENT_READ 16384 /*!< Bytes read at once from a client */

extern const PROTOCOL protocol; /*!< The one of this slave */
extern bool utf8_mode;			/*!< The texts of the game are in UTF-8 */

extern void send_client(CLIENT *c, const char *data, size_t size);
extern void add_client_bytes(CLIENT *c, const char *data, size_t size);
extern void for_each_client(void (*use)(CLIENT *c, const char *value), const char *value);
extern void send_game(CLIENT *c, char type, const char *format, ...) __attribute__((format(printf, 3, 4)));
extern void send_line(CLIENT *c, const char *line);
extern void send_text_line(CLIENT *c, char type, const char *text);
extern bool is_utf8(const char *text);
extern void open_game(CLIENT *c);
extern void end_client(CLIENT *c);
extern void give_time(CLIENT *c);
extern size_t client_waiting(CLIENT *c, const char **data);
extern void client_sent(CLIENT *c, size_t size);

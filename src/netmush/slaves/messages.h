/**
 * @file messages.h
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief What the game and its slaves say to each other
 * @ingroup slaves
 * @version 4.0
 *
 * The game starts one slave for each protocol of the players. Two kinds of local connections join them:
 *
 * - The control connection, which the slave inherits. When it closes, the slave stops.
 *   Its messages have CONTROL_SIZE bytes: a type, then a text, then zeros.
 *   A slave reads no file of the game: it asks for the values that it needs. A value can take
 *   several messages, which follow each other.
 * - One connection for each player. The slave creates it, and gives one end to the game.
 *
 * On the connection of a player, the slave sends lines: a type, a text, and a line end.
 *
 * The game sends its text as it is. It never has the byte 0, which starts a message: 0, a type, a
 * text, and a line end. So a text cut anywhere, by a restart for example, never hides what follows.
 *
 * netmush-dns and netmush-password only have the control connection. The game sends them one request at
 * a time, and waits for the answer. They keep nothing: after a restart, new ones start.
 *
 * To add something, add the name of a value or the letter of a message. Both sides ignore those that they
 * do not know, and the game answers CONTROL_UNKNOWN to a question that it does not know: nothing else
 * has to change. The settings that a slave can read are in a table of net_slaves.c.
 *
 * All texts are in UTF-8, or without a known character set when the game is in the legacy mode.
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#pragma once

#include <stddef.h>

/** Change it only when an old slave would misunderstand a message. The game gives it to the slave, which stops if it has another one */
#define MESSAGES_VERSION "5"

/* Descriptors that a slave inherits */
#define CONTROL_DESCRIPTOR 3 /*!< Its connection with the game */
#define LISTENER_DESCRIPTOR 4 /*!< Socket of the port: the game keeps it while a slave starts again */

#define CONTROL_SIZE 256 /*!< Size of a message */

/* Control connection, both ways */
#define CONTROL_PART '+'  /*!< "name text": a value that goes on in the next message */
#define CONTROL_VALUE '=' /*!< "name text": a value, or its last part */

/* Control connection, to the slave */
#define CONTROL_UNKNOWN '!' /*!< Name of a value that this game does not have, or not for this slave: answer to CONTROL_ASK */

/* Control connection, to the game */
#define CONTROL_OPEN 'O' /*!< "address port" of a new client, with the end of its connection */
#define CONTROL_LOG 'G'	 /*!< Text for the log */
#define CONTROL_ASK '?'	 /*!< Name of a value that the slave needs. The answer is this value */

/* Values for all the slaves: control.c answers for them */
#define VALUE_PING "ping" /*!< To the slave: a number. The game stops a slave that does not answer */
#define VALUE_PONG "pong" /*!< To the game: the same number */

/* Values for the slaves of the players */
#define VALUE_CHARSET "charset"		 /*!< "utf-8" or "legacy". The game sends it again when it can have changed */
#define VALUE_SSH_KEY "ssh_host_key" /*!< Private key of the server for SSH, as in its file. Empty: there is none, the slave makes one, sends it, and asks again */

#define VALUE_CERTIFICATE "certificate" /*!< Certificate of the server for TLS, those that signed it, and its private key: PEM. Empty: the game cannot read them. It sends them again when they change */
#define VALUE_STATUS "status"		 /*!< Public description of the game, as MSSP writes it: for each value, the byte 1, its name, the byte 2, its text */

/* Values for netmush-api. Its clients send a request in JSON in the place of a line: see net_api.c */
#define VALUE_ENCRYPTED "encrypted" /*!< "1": wait for VALUE_CERTIFICATE, and only accept TLS */
#define VALUE_PROXY "proxy"			/*!< Address of a web server that gives the ones of its clients, or empty */
#define VALUE_SOUNDS "sounds"		/*!< Directory of the sounds that anybody can read, or empty */

/* Values for netmush-dns */
#define VALUE_ADDRESS "address" /*!< To the slave: find the name of this address */
#define VALUE_HOST "host"		/*!< To the game: the name, empty if there is none */

/* Values for netmush-password. VALUE_PASSWORD and VALUE_NEW_PASSWORD can come alone or together, with their settings */
#define VALUE_PASSWORD "password"		  /*!< Password that was typed */
#define VALUE_OLD_PASSWORD "old_password" /*!< The same as an old game kept it. Only hashed if the first one is wrong */
#define VALUE_SETTING "setting"			  /*!< Hash of the player, which has the settings of crypt() */
#define VALUE_NEW_PASSWORD "new_password" /*!< New password. Only hashed if the other one is right */
#define VALUE_NEW_SETTING "new_setting"	  /*!< Settings of crypt() for it */
#define VALUE_GO "go"					  /*!< The request is complete */
#define VALUE_HASH "hash"				  /*!< To the game: hash of VALUE_PASSWORD, empty if it failed */
#define VALUE_OLD_HASH "old_hash" /*!< Answer: hash of the old password */
#define VALUE_NEW_HASH "new_hash" /*!< Answer: hash of the new password */
#define VALUE_DONE "done" /*!< The answer is complete */

/* Values for the slaves of SQL. The two kinds of requests have their connection to the database: a long one does not delay the others */
#define VALUE_SQL_DATABASE "sql_database" /*!< To the slave: name of the database. For SQLite, the path of its file */
#define VALUE_SQL_HOST "sql_host"		  /*!< The same for the engines that have a server. */
#define VALUE_SQL_PORT "sql_port"		  /*!< 0: the usual one */
#define VALUE_SQL_USERNAME "sql_username" /*!< User of the database */
#define VALUE_SQL_PASSWORD "sql_password" /*!< Password of this user */
#define VALUE_SQL_QUICK "sql_quick"		  /*!< "number milliseconds query": the game waits for this one. Canceled after this time */
#define VALUE_SQL_LONG "sql_long"		  /*!< The same, for a query that can take time */
#define VALUE_SQL_RESULT "sql_result"	  /*!< To the game: "number status touched rows", the number of the request, a status below, the rows that it changed, and the result, or the text of the error */

/* Status of a result */
#define SQL_DONE 'D' /*!< It worked */
#define SQL_CUT 'C'	  /*!< Done, but its result is too long: its end is missing */
#define SQL_LATE 'L'  /*!< Canceled after its time */
#define SQL_ERROR 'E' /*!< The database refused it */

/* A result has SQL_ROW before each row, and for each of its fields SQL_NULL, or SQL_FIELD with "length:text" */
#define SQL_ROW 'R' /*!< A new row */
#define SQL_FIELD 'F' /*!< A field, then its text */
#define SQL_NULL 'N' /*!< A field without a value */

#define MAX_VALUE 65536 /*!< A longer value is dropped */

/* Connection of a player, to the game */
#define LINE_TYPED 'L'	 /*!< "received lost text": bytes received and lost since the last one, then a line typed */
#define LINE_CHARSET 'C' /*!< Number of the character set of the client: a CLIENT_CHARSET */
#define LINE_SCREEN 'S'	 /*!< "width height" of the screen of the client, 0 if it does not know one */
#define LINE_TERMINAL 'T' /*!< "colors name": sum of the TERMINAL_ values, and name of the client, in TERMINAL_NAME_CHARACTERS */
#define LINE_LOGIN 'N'	  /*!< Name of the player that this client wants, before LINE_PASSWORD. For a slave that has its own login */
#define LINE_PASSWORD 'P' /*!< Its password. The game answers with MESSAGE_LOGIN */
#define LINE_KEY 'K'	  /*!< "0key" to know if this public key in base64 is one of the player, or "1key" to log in: the client has its private key. Also after LINE_LOGIN, with the same answer */
#define LINE_WELCOME 'W'  /*!< This client wants the login screen: such a slave does not get it before */
#define LINE_DATA_WANTED 'O' /*!< "1" if the client accepts the data of the game (GMCP), "0" if it no longer does */
#define LINE_DATA 'D'	  /*!< Data of the client: a name, then a space and a JSON text, or nothing. In UTF-8, the slave did not check it */
#define LINE_LOG 'G'	 /*!< Text for the log */

/* Connection of a player, to the slave */
#define MESSAGE_RECEIVED 'R' /*!< The game has its end of this connection. First message: until then, the slave keeps a copy */
#define MESSAGE_CHARSET 'C' /*!< Number of the character set that the player chose */
#define MESSAGE_PROMPT 'P'	/*!< The text before waits for an answer on the same line */
#define MESSAGE_HIDE 'H'	/*!< "1": do not show the next line typed, a password, and send it even if it is empty. "0": show what is typed again */
#define MESSAGE_LOGIN 'A'	/*!< Answer to LINE_PASSWORD or LINE_KEY: "1" or "0" */

#define MESSAGE_DATA 'D'	/*!< Data for the client, as LINE_DATA: "length start", the length of all of it, then its start */
#define MESSAGE_DATA_PART 'd' /*!< What follows. Without all its parts, it is not sent: the game loses its oldest text when a client is too slow */

/* What a client can do: the values of the Mud Terminal Type Standard (MTTS) */
#define TERMINAL_ANSI 1 /*!< Can show colors */
#define TERMINAL_256 8 /*!< Can show 256 colors */
#define TERMINAL_SCREEN_READER 64 /*!< Somebody listens to the text */
#define TERMINAL_TRUECOLOR 256 /*!< Can show all the colors */
#define TERMINAL_LINKS 4096 /*!< Not in MTTS: the client types the command of an OSC 8 link, with send: and prompt: */

#define MAX_CLIENT_DATA 8192 /*!< Longest LINE_DATA */

/** Characters of the name of a data (GMCP) */
#define DATA_NAME_CHARACTERS "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-._"

#define TERMINAL_NAME_SIZE 41 /*!< Room for the name of a client, with its end */

/** Characters of the name of a client. The softcode reads it: nothing that it could evaluate */
#define TERMINAL_NAME_CHARACTERS "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-._/+"

/** @brief A value that comes in several messages. It starts with zeros */
typedef struct
{
	char *text; /*!< Text, or NULL */
	size_t size; /*!< Its size */
} VALUE;

/* messages.c */
extern void erase_secret(void *secret, size_t size);
extern const char *write_value(char message[CONTROL_SIZE], const char *name, const char *value);
extern const char *read_value(VALUE *v, char *message);
extern void forget_value(VALUE *v);

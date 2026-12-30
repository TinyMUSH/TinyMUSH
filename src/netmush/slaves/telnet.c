/**
 * @file telnet.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief netmush-telnet: lines, options and character sets of the Telnet clients
 * @ingroup slaves
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#include "config.h"

#include "connection_terminal.h"
#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"
#include "messages.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#ifdef WITH_TLS
#include "tls.h"
#endif

/* Never with TLS: the size of a compressed text can tell what is in it */
#ifdef HAVE_ZLIB
#include <zlib.h>
#endif

#define MAX_NEGOTIATIONS 64 /*!< Telnet options answered for each connection */
#define MAX_SUBNEGOTIATION 1024 /*!< Bytes read in a Telnet subnegotiation: without an end, the rest is text */

/* Telnet commands */
#define SE 0xF0
#define SB 0xFA
#define WILL 0xFB
#define WONT 0xFC
#define DO 0xFD
#define DONT 0xFE
#define IAC 0xFF
#define EOR 0xEF /*!< End of a prompt, for the clients that accept TELNET_END_OF_RECORD */
#define GO_AHEAD 0xF9 /*!< The same, for the others */

/* Telnet options */
#define TELNET_BINARY 0
#define TELNET_ECHO 1
#define TELNET_SUPPRESS_GO_AHEAD 3
#define TELNET_LINEMODE 34

#define TELNET_END_OF_RECORD 25 /* RFC 885 */
#define TELNET_WINDOW_SIZE 31	/* RFC 1073 */

/* Telnet option TERMINAL-TYPE, RFC 1091. Many clients of games give up to three answers: name, terminal, MTTS */
#define TELNET_TERMINAL_TYPE 24
#define TERMINAL_IS 0
#define TERMINAL_SEND 1
#define MAX_TERMINALS 3

/* Telnet option NEW-ENVIRON, RFC 1572. Only two values are asked: some systems have the name of the user in the others */
#define TELNET_ENVIRONMENT 39
#define ENVIRONMENT_IS 0
#define ENVIRONMENT_SEND 1
#define ENVIRONMENT_INFO 2
#define ENVIRONMENT_NAME 0
#define ENVIRONMENT_VALUE 1
#define ENVIRONMENT_ESCAPE 2
#define ENVIRONMENT_USER_NAME 3

/* Telnet option CHARSET, RFC 2066 */
#define TELNET_CHARSET 42
#define CHARSET_REQUEST 1
#define CHARSET_ACCEPTED 2
#define CHARSET_REJECTED 3

/* Mud Server Status Protocol: https://tintin.mudhalla.net/protocols/mssp/ */
#define TELNET_STATUS 70

/* Mud Client Compression Protocol, version 2: https://tintin.mudhalla.net/protocols/mccp/ */
#define TELNET_COMPRESS 86
#define COMPRESS_WINDOW 13 /*!< With COMPRESS_MEMORY, 64 KB for each client instead of 256 */
#define COMPRESS_MEMORY 6

/* Generic Mud Communication Protocol: https://www.gammon.com.au/gmcp */
#define TELNET_DATA 201
#define LONGEST_DATA 65536 /*!< Bytes ignored after MAX_CLIENT_DATA. Without an end, the rest is text */

/**
 * @brief State of a Telnet connection
 */
typedef struct telnet
{
	TERMINAL terminal;	   /*!< What is common to all the protocols */
	bool offered;		   /*!< The options are offered before the first text */
	bool size_asked;	   /*!< So the client gives the size of its screen without another answer */
	bool terminal_asked;   /*!< The same for its name */
	bool environment_asked; /*!< The same for its settings */
	bool sends_links;	   /*!< It types the command of a link */
	bool shows_links;	   /*!< It writes this command in the line of the player */
	bool record_offered;   /*!< The same for the end of a prompt */
	bool record_accepted;  /*!< Send EOR after a prompt */
	bool status_offered;   /*!< The game describes itself to those who ask */
	bool status_wanted;	   /*!< This client waits for this description */
	bool compress_offered; /*!< The text can be compressed */
#ifdef HAVE_ZLIB
	z_stream *compressed;  /*!< The text is compressed, or NULL */
	bool kept;			   /*!< zlib has bytes that did not leave yet */
#endif
	bool echo_accepted;	   /*!< The client does not show what is typed: it does not show the end of the line either */
	int echo_offers;	   /*!< Answers to ECHO that the client did not send yet */
	int terminals;		   /*!< Answers to TERMINAL-TYPE */
	int colors;			   /*!< Sum of the TERMINAL_ values */
	char name[TERMINAL_NAME_SIZE]; /*!< Name of the client: its first answer */
	char last_name[TERMINAL_NAME_SIZE]; /*!< Its last answer */
	bool after_cr;		   /*!< The last byte was a carriage return: a line feed after it, even much later, is the same end of line */
	int negotiations;	   /*!< Options that the client asked for */
	int subnegotiation;	   /*!< Bytes read in a subnegotiation, 0 outside of one */
	int command_size;	   /*!< Bytes of a command that is not complete yet */
	char command[2];	   /*!< Its first bytes */
	bool data_offered;	   /*!< The game can exchange data with the client */
	char *client_data;	   /*!< Data that the client is sending, or NULL */
	char *game_data;	   /*!< Data that the game is sending, or NULL */
	size_t game_data_size; /*!< Its bytes that came */
	size_t game_data_length; /*!< And all of them */
	char option_data[MAX_SUBNEGOTIATION]; /*!< Start of the content of the subnegotiation */
} TELNET;

#ifdef HAVE_ZLIB
/**
 * @brief Compress bytes for a client. mode: Z_NO_FLUSH, Z_SYNC_FLUSH so that the client can read them all, or Z_FINISH for the last ones
 *
 * @param c    Client
 * @param data Data
 * @param size Its size
 * @param mode Z_NO_FLUSH, Z_SYNC_FLUSH or Z_FINISH
 */
static void compress_bytes(CLIENT *c, const char *data, size_t size, int mode)
{
	static char packed[CLIENT_READ];
	TELNET *t = (TELNET *)c->state;
	z_stream *z = t->compressed;

	z->next_in = (Bytef *)(uintptr_t)data;
	z->avail_in = (uInt)size;

	do
	{
		z->next_out = (Bytef *)packed;
		z->avail_out = sizeof(packed);
		deflate(z, mode);
		add_client_bytes(c, packed, sizeof(packed) - z->avail_out);
	} while (z->avail_out == 0);

	t->kept = mode == Z_NO_FLUSH;

	if (mode == Z_FINISH)
	{
		deflateEnd(z);
		free(z);
		t->compressed = NULL;
	}
}

/** @brief What follows is compressed */
static void start_compression(CLIENT *c)
{
	static const char start[] = {(char)IAC, (char)SB, TELNET_COMPRESS, (char)IAC, (char)SE};
	TELNET *t = (TELNET *)c->state;
	z_stream *z = NULL;

	if (t->compressed)
	{
		return;
	}

	z = allocate(sizeof(*z));

	if (deflateInit2(z, Z_DEFAULT_COMPRESSION, Z_DEFLATED, COMPRESS_WINDOW, COMPRESS_MEMORY, Z_DEFAULT_STRATEGY) != Z_OK)
	{
		free(z);
		return;
	}

	send_client(c, start, sizeof(start));
	t->compressed = z;
}

/**
 * @brief Compress what goes to a client that wants it
 *
 * @param c    Client
 * @param data Data
 * @param size Its size
 * @param now  Send all, even what zlib keeps for later
 */
static void telnet_pack(CLIENT *c, const char *data, size_t size, bool now)
{
	TELNET *t = (TELNET *)c->state;

	if (!t->compressed)
	{
		add_client_bytes(c, data, size);
	}
	else if (now && c->game_ended)
	{
		compress_bytes(c, data, size, Z_FINISH);
	}
	else if (size || (now && t->kept))
	{
		compress_bytes(c, data, size, now ? Z_SYNC_FLUSH : Z_NO_FLUSH);
	}
}
#endif

/** @brief Forget the line that is not finished */
/** @brief Forget the data that the client is sending */
static void forget_client_data(TELNET *t)
{
	free(t->client_data);
	t->client_data = NULL;
}

/** @brief Free what Telnet kept for a client */
static void telnet_closed(CLIENT *c)
{
	TELNET *t = (TELNET *)c->state;

#ifdef WITH_TLS
	tls_closed(c);
#endif

	forget_line(&t->terminal);
	forget_client_data(t);
	free(t->game_data);

#ifdef HAVE_ZLIB
	if (t->compressed)
	{
		deflateEnd(t->compressed);
		free(t->compressed);
	}
#endif
}

/**
 * @brief Send Telnet commands to a client
 *
 * @param c       Client
 * @param command Bytes
 * @param size    How many
 */
static void send_command(CLIENT *c, const char *command, int size)
{
	send_client(c, command, (size_t)size);
}

/**
 * @brief Keep a byte of a subnegotiation
 *
 * @param t    Telnet of a client
 * @param byte Byte
 */
static void add_option_byte(TELNET *t, char byte)
{
	int longest = t->client_data ? LONGEST_DATA : MAX_SUBNEGOTIATION;

	if (t->subnegotiation == 1 && (unsigned char)byte == TELNET_DATA && t->data_offered)
	{
		/* With room for its end */
		t->client_data = allocate(MAX_CLIENT_DATA + 1);
		longest = LONGEST_DATA;
	}
	else if (t->client_data && t->subnegotiation - 2 < MAX_CLIENT_DATA)
	{
		t->client_data[t->subnegotiation - 2] = byte;
	}
	else if (!t->client_data && (size_t)t->subnegotiation <= sizeof(t->option_data))
	{
		t->option_data[t->subnegotiation - 1] = byte;
	}

	t->subnegotiation = (t->subnegotiation < longest) ? t->subnegotiation + 1 : 0;

	if (!t->subnegotiation)
	{
		forget_client_data(t);
	}
}

/** @brief Ask for the name of the client, then for its next names */
static void ask_terminal(CLIENT *c)
{
	const char request[] = {(char)IAC, (char)SB, TELNET_TERMINAL_TYPE, TERMINAL_SEND, (char)IAC, (char)SE};

	send_command(c, request, sizeof(request));
}

/** @brief Tell the game the name of the client and what it can do */
static void send_terminal(CLIENT *c)
{
	TELNET *t = (TELNET *)c->state;

	send_game(c, LINE_TERMINAL, "%d %s", t->colors | (t->sends_links && t->shows_links ? TERMINAL_LINKS : 0), t->name);
}

/** @brief Ask if the client has links that type commands */
static void ask_environment(CLIENT *c)
{
	static const char request[] = "\377\372\047\001\003OSC_HYPERLINKS_SEND\003OSC_HYPERLINKS_PROMPT\377\360";

	send_command(c, request, sizeof(request) - 1);
}

/**
 * @brief Read the settings of the client: for each one a type, its name, ENVIRONMENT_VALUE, and its value
 *
 * @param c    Client
 * @param data Data
 * @param size Its size
 */
static void read_environment(CLIENT *c, const char *data, size_t size)
{
	TELNET *t = (TELNET *)c->state;
	const char *end = data + size;
	bool sends = t->sends_links, shows = t->shows_links;

	while (data < end)
	{
		char text[2][32] = {"", ""};
		size_t length[2] = {0, 0};
		int part = 0;

		/* The type of the setting, then its text until the next type */
		for (data++; data < end && *data != ENVIRONMENT_NAME && *data != ENVIRONMENT_USER_NAME; data++)
		{
			if (*data == ENVIRONMENT_VALUE)
			{
				part = 1;
				continue;
			}

			if (*data == ENVIRONMENT_ESCAPE && data + 1 < end)
			{
				data++;
			}

			if (length[part] < sizeof(text[part]) - 1)
			{
				text[part][length[part]++] = *data;
			}
		}

		if (!strcmp(text[0], "OSC_HYPERLINKS_SEND"))
		{
			t->sends_links = !strcmp(text[1], "1");
		}
		else if (!strcmp(text[0], "OSC_HYPERLINKS_PROMPT"))
		{
			t->shows_links = !strcmp(text[1], "1");
		}
	}

	if ((sends && shows) != (t->sends_links && t->shows_links))
	{
		send_terminal(c);
	}
}

/**
 * @brief Read a name of the client, and ask for the next one
 *
 * @param c    Client
 * @param data Data
 * @param size Its size
 */
static void read_terminal(CLIENT *c, const char *data, size_t size)
{
	TELNET *t = (TELNET *)c->state;
	char name[TERMINAL_NAME_SIZE] = "";

	/* No answer without a question, and an empty one is the last */
	if (!t->terminal_asked || t->terminals >= MAX_TERMINALS || size == 0)
	{
		return;
	}

	t->terminals++;

	if (size > 5 && !strncasecmp(data, "MTTS ", 5))
	{
		int number = 0;

		for (size_t i = 5; i < size && data[i] >= '0' && data[i] <= '9' && number < 100000; i++)
		{
			number = number * 10 + data[i] - '0';
		}

		t->colors |= number & (TERMINAL_ANSI | TERMINAL_256 | TERMINAL_SCREEN_READER | TERMINAL_TRUECOLOR);
	}
	else
	{
		terminal_name(name, data, size);

		/* The same one again: there is no other */
		if (!strcmp(name, t->last_name))
		{
			t->terminals = MAX_TERMINALS;
			return;
		}

		strcpy(t->last_name, name);
		t->colors |= terminal_colors(name);

		if (!*t->name)
		{
			strcpy(t->name, name);
		}
	}

	send_terminal(c);

	if (t->terminals < MAX_TERMINALS)
	{
		ask_terminal(c);
	}
}

/** @brief Send to the game the data of the client. A line cannot have their ends of lines: JSON only has them between two parts */
static void take_client_data(CLIENT *c)
{
	TELNET *t = (TELNET *)c->state;
	size_t size = (size_t)t->subnegotiation - 2;

	for (char *at = t->client_data; at < t->client_data + size && size <= MAX_CLIENT_DATA; at++)
	{
		if (*at == '\n' || *at == '\r' || *at == '\0')
		{
			*at = ' ';
		}
	}

	if (size <= MAX_CLIENT_DATA)
	{
		send_text_line(c, LINE_DATA, t->client_data);
	}
}

/**
 * @brief Read data that the game sends, in one or several messages. A new start forgets the data that lost a part
 *
 * @param c       Client
 * @param first   It is the first message
 * @param content Data, after its size in the first message
 */
static void read_game_data(CLIENT *c, bool first, const char *content)
{
	static const char start[] = {(char)IAC, (char)SB, (char)TELNET_DATA}, end[] = {(char)IAC, (char)SE};
	TELNET *t = (TELNET *)c->state;
	size_t size = 0;

	if (first)
	{
		char *after = NULL;

		t->game_data_length = strtoul(content, &after, 10);
		t->game_data_size = 0;
		free(t->game_data);
		t->game_data = (t->game_data_length && t->game_data_length <= LONGEST_DATA && *after == ' ') ? allocate(t->game_data_length + 1) : NULL;
		content = after + (*after == ' ');
	}

	size = strlen(content);

	if (!t->game_data || size > t->game_data_length - t->game_data_size)
	{
		return;
	}

	memcpy(t->game_data + t->game_data_size, content, size);
	t->game_data_size += size;

	if (t->game_data_size < t->game_data_length)
	{
		return;
	}

	/* In UTF-8, which never has the byte 255, whatever the characters of the client */
	if (t->data_offered)
	{
		send_command(c, start, sizeof(start));
		send_command(c, t->game_data, (int)t->game_data_size);
		send_command(c, end, sizeof(end));
	}

	free(t->game_data);
	t->game_data = NULL;
}

/**
 * @brief Read a Telnet subnegotiation, once it is complete
 */
static void read_subnegotiation(CLIENT *c)
{
	TELNET *t = (TELNET *)c->state;
	size_t size = (size_t)t->subnegotiation - 1;
	const char *data = t->option_data, *end = data + ((size < sizeof(t->option_data)) ? size : sizeof(t->option_data));

	if (end - data == 5 && data[0] == TELNET_WINDOW_SIZE)
	{
		const unsigned char *number = (const unsigned char *)data + 1;

		set_screen(c, &t->terminal, number[0] << 8 | number[1], number[2] << 8 | number[3]);
		return;
	}

	if (end - data >= 2 && data[0] == TELNET_TERMINAL_TYPE && data[1] == TERMINAL_IS)
	{
		read_terminal(c, data + 2, (size_t)(end - data) - 2);
		return;
	}

	if (end - data >= 2 && data[0] == TELNET_ENVIRONMENT && (data[1] == ENVIRONMENT_IS || data[1] == ENVIRONMENT_INFO) && t->environment_asked)
	{
		read_environment(c, data + 2, (size_t)(end - data) - 2);
		return;
	}

	if (!utf8_mode || end - data < 2 || data[0] != TELNET_CHARSET)
	{
		return;
	}

	if (data[1] == CHARSET_ACCEPTED)
	{
		choose_charset(c, &t->terminal, data + 2, (size_t)(end - data) - 2);
	}
	else if (data[1] == CHARSET_REQUEST && end - data > 2)
	{
		static const char table[] = "[TTABLE]";
		const char *list = data + 2;
		char reply[64];

		/* The client can also offer a table of translation, with its version: no */
		if ((size_t)(end - list) > sizeof(table) && !memcmp(list, table, sizeof(table) - 1))
		{
			list += sizeof(table);
		}

		const char separator = *list;

		/* Take the first one that the server knows */
		for (const char *name = list + 1; name < end;)
		{
			const char *next = memchr(name, separator, (size_t)(end - name));
			size_t length = (size_t)((next ? next : end) - name);

			if (choose_charset(c, &t->terminal, name, length))
			{
				send_command(c, reply, snprintf(reply, sizeof(reply), "\377\372%c%c%.*s\377\360", TELNET_CHARSET, CHARSET_ACCEPTED, (int)length, name));
				return;
			}

			name += length + 1;
		}

		send_command(c, reply, snprintf(reply, sizeof(reply), "\377\372%c%c\377\360", TELNET_CHARSET, CHARSET_REJECTED));
	}
}

/** @brief Name of a negotiation */
static const char *negotiation_name(unsigned char command)
{
	return (command == DO) ? "DO" : (command == DONT) ? "DONT" : (command == WILL) ? "WILL" : "WONT";
}

/**
 * @brief Send a Telnet command of three bytes
 *
 * @param c       Client
 * @param command WILL, WONT, DO or DONT
 * @param option  Option
 */
static void send_option(CLIENT *c, unsigned char command, unsigned char option)
{
	const char bytes[3] = {(char)IAC, (char)command, (char)option};

	send_command(c, bytes, sizeof(bytes));
}

/**
 * @brief Answer a negotiation, and write it in the log
 *
 * @param c       Client
 * @param command WILL, WONT, DO or DONT
 * @param option  Option
 */
static void answer(CLIENT *c, unsigned char command, unsigned char option)
{
	send_game(c, LINE_LOG, "Server sent %s %d (0x%02X)", negotiation_name(command), option, option);
	send_option(c, command, option);
}

/**
 * @brief A client accepts one of our options, or asks for it before our offer: this one needs an answer
 *
 * @param c       Client
 * @param offered Did we offer it?
 * @param option  Option
 */
static void accept_option(CLIENT *c, bool *offered, unsigned char option)
{
	if (!*offered)
	{
		*offered = true;
		answer(c, WILL, option);
	}
}

/**
 * @brief Send the description of the game to a client that waits for it
 *
 * @param c      Client
 * @param status Description, as the game sends it
 */
static void send_status(CLIENT *c, const char *status)
{
	static const char start[] = {(char)IAC, (char)SB, TELNET_STATUS}, end[] = {(char)IAC, (char)SE};
	TELNET *t = (TELNET *)c->state;

	if (!t->status_wanted)
	{
		return;
	}

	t->status_wanted = false;
	send_command(c, start, sizeof(start));
	send_command(c, status, (int)strlen(status));
#ifdef HAVE_ZLIB
	send_command(c, "\001MCCP\0021", 7);
#endif
	send_command(c, end, sizeof(end));
}

/** @brief The game answers for all the clients that wait */
static bool telnet_value(const char *name, const char *value)
{
#ifdef WITH_TLS
	if (tls_value(name, value))
	{
		return true;
	}
#endif

	if (value && !strcmp(name, VALUE_STATUS))
	{
		for_each_client(send_status, value);
	}

	return false;
}

/**
 * @brief Answer a client that offers or asks for an option: without an answer, some wait forever
 *
 * WONT and DONT need no answer.
 *
 * @param c       Client
 * @param command WILL, WONT, DO or DONT
 * @param option  Option
 */
static void negotiate(CLIENT *c, unsigned char command, unsigned char option)
{
	TELNET *t = (TELNET *)c->state;
	bool charset = option == TELNET_CHARSET && utf8_mode;

	send_game(c, LINE_LOG, "Client sent %s %d (0x%02X)", negotiation_name(command), option, option);

	if (command == DO && charset)
	{
		/* The client accepts the offer: ask which ones it reads */
		static const char request[] = "\377\372\052\001;UTF-8;ISO-8859-1;US-ASCII\377\360";

		send_command(c, request, (int)sizeof(request) - 1);
	}
	else if (command == DO && option == TELNET_END_OF_RECORD)
	{
		accept_option(c, &t->record_offered, option);
		t->record_accepted = true;
	}
	else if (option == TELNET_DATA && (command == DO || command == DONT))
	{
		if (command == DO)
		{
			accept_option(c, &t->data_offered, option);
		}

		send_game(c, LINE_DATA_WANTED, "%d", command == DO);
	}
	else if (command == DO && option == TELNET_STATUS)
	{
		accept_option(c, &t->status_offered, option);
		t->status_wanted = true;
		control_ask(VALUE_STATUS);
	}
#ifdef HAVE_ZLIB
	else if (command == DO && option == TELNET_COMPRESS)
	{
		accept_option(c, &t->compress_offered, option);
		start_compression(c);
	}
	else if (command == DONT && option == TELNET_COMPRESS && t->compressed)
	{
		compress_bytes(c, "", 0, Z_FINISH);
		t->compress_offered = false;
	}
#endif
	else if (command == DONT && option == TELNET_END_OF_RECORD)
	{
		t->record_accepted = false;
	}
	else if (command == DO && option == TELNET_ECHO && (t->terminal.hidden || t->echo_offers))
	{
		/* The answer to MESSAGE_HIDE. It can come after the end of the password */
		t->echo_offers -= (t->echo_offers > 0);
		t->echo_accepted = t->terminal.hidden;
	}
	else if (command == DO && option != TELNET_BINARY && option != TELNET_SUPPRESS_GO_AHEAD)
	{
		answer(c, (option == TELNET_LINEMODE) ? WILL : WONT, option);
	}
	else if (command == WILL && option == TELNET_WINDOW_SIZE)
	{
		if (!t->size_asked)
		{
			t->size_asked = true;
			answer(c, DO, option);
		}
	}
	else if (command == WILL && option == TELNET_TERMINAL_TYPE)
	{
		if (!t->terminal_asked)
		{
			t->terminal_asked = true;
			answer(c, DO, option);
		}

		if (t->terminals == 0)
		{
			ask_terminal(c);
		}
	}
	else if (command == WILL && option == TELNET_ENVIRONMENT)
	{
		if (!t->environment_asked)
		{
			t->environment_asked = true;
			answer(c, DO, option);
		}

		ask_environment(c);
	}
	else if (command == WILL)
	{
		answer(c, (option == TELNET_ECHO || charset) ? DO : DONT, option);
	}
}

/**
 * @brief Read the bytes of a client
 *
 * One pass answers and removes the Telnet commands, drops the control characters, erases,
 * and sends each line to the game.
 *
 * - IAC IAC: the byte 255
 * - IAC DO, DONT, WILL, WONT: written in the log, and answered
 * - IAC SB ... IAC SE: removed with its content
 * - Other commands: removed
 *
 * Empty lines are ignored, unless the game waits for a password. The bytes over 127 are only text in the UTF-8 mode.
 *
 * @param c    Client
 * @param data Data
 * @param size Its size
 */
static void telnet_input(CLIENT *c, const char *data, size_t size)
{
	static char bytes[sizeof(((TELNET *)NULL)->command) + CLIENT_READ];
	TELNET *t = (TELNET *)c->state;
	const char *end = bytes + t->command_size + size;
	bool after_cr = t->after_cr;

	/* The start of a Telnet command came with the previous bytes */
	memcpy(bytes, t->command, (size_t)t->command_size);
	memcpy(bytes + t->command_size, data, size);
	t->command_size = 0;
	t->after_cr = false;

	for (const char *at = bytes; at < end; at++)
	{
		unsigned char ch = (unsigned char)*at;

		if (after_cr && ch == '\n')
		{
			after_cr = false;
			continue;
		}

		after_cr = false;

		/* The content of a subnegotiation is not text */
		if (t->subnegotiation && ch != IAC)
		{
			add_option_byte(t, (char)ch);
			continue;
		}

		if (ch == IAC)
		{
			unsigned char command = (at + 1 < end) ? (unsigned char)at[1] : 0;
			bool negotiation = command >= WILL && command <= DONT;

			/* A command that is not complete: wait for the next bytes */
			if (at + 1 == end || (negotiation && at + 2 == end))
			{
				t->command_size = (int)(end - at);
				memcpy(t->command, at, (size_t)t->command_size);
				break;
			}

			at++;

			/* A 255 in a subnegotiation. Any other command ends it */
			if (t->subnegotiation && command == IAC)
			{
				add_option_byte(t, (char)IAC);
				continue;
			}

			if (t->subnegotiation && command == SE)
			{
				if (t->client_data)
				{
					take_client_data(c);
				}
				else
				{
					read_subnegotiation(c);
				}
			}

			forget_client_data(t);

			t->subnegotiation = (command == SB) ? 1 : 0;

			if (negotiation)
			{
				at++;

				/* A client only needs a few: do not answer nor log the others */
				if (t->negotiations < MAX_NEGOTIATIONS)
				{
					t->negotiations++;
					negotiate(c, command, (unsigned char)*at);
				}
			}

			if (command != IAC)
			{
				continue;
			}
		}

		if (ch == '\n' || ch == '\r')
		{
			after_cr = ch == '\r';
			t->after_cr = after_cr && at + 1 == end;
			finish_line(c, &t->terminal);
		}
		else if (ch == '\b' || ch == 0x7F)
		{
			int width = erase_character(&t->terminal);

			for (int i = 0; i < width && !t->terminal.hidden; i++)
			{
				const char *echo = (ch == 0x7F) ? "\b \b" : " \b";

				send_client(c, echo, strlen(echo));
			}
		}
		else if (is_text(ch))
		{
			type_character(c, &t->terminal, (char)ch);
		}
	}
}

/** @brief Offer our options, and ask for those of the client that did not come first */
static void offer_options(CLIENT *c)
{
	TELNET *t = (TELNET *)c->state;

	if (utf8_mode)
	{
		send_option(c, WILL, TELNET_CHARSET);
	}

	if (!t->record_offered)
	{
		send_option(c, WILL, TELNET_END_OF_RECORD);
	}

	if (!t->status_offered)
	{
		send_option(c, WILL, TELNET_STATUS);
	}

	if (!t->data_offered)
	{
		send_option(c, WILL, TELNET_DATA);
	}

#ifdef HAVE_ZLIB
	if (!t->compress_offered)
	{
		send_option(c, WILL, TELNET_COMPRESS);
	}
#endif

	if (!t->size_asked)
	{
		send_option(c, DO, TELNET_WINDOW_SIZE);
	}

	if (!t->terminal_asked)
	{
		send_option(c, DO, TELNET_TERMINAL_TYPE);
	}

	if (!t->environment_asked)
	{
		send_option(c, DO, TELNET_ENVIRONMENT);
	}

	t->record_offered = t->status_offered = t->data_offered = t->compress_offered = t->size_asked = t->terminal_asked = t->environment_asked = true;
}

/**
 * @brief Hide what is typed, or show it again
 *
 * The client does not show what is typed when the server says that it does it. A client without Telnet still shows it.
 *
 * @param c      Client
 * @param hidden Hide it, or show it
 */
static void hide_line(CLIENT *c, bool hidden)
{
	TELNET *t = (TELNET *)c->state;

	t->terminal.line_wanted = hidden;

	if (hidden == t->terminal.hidden)
	{
		return;
	}

	t->terminal.hidden = hidden;
	send_option(c, hidden ? WILL : WONT, TELNET_ECHO);

	if (hidden)
	{
		t->echo_offers++;
	}
	else if (t->echo_accepted)
	{
		send_client(c, "\r\n", 2);
	}

	t->echo_accepted = false;
}

/**
 * @brief Send a text of the game to a client, in its character set
 *
 * @param c    Client
 * @param text Text
 */
static void telnet_text(CLIENT *c, const char *text)
{
	TELNET *t = (TELNET *)c->state;

	/* Not before: without an answer of the game, a client must not think that it is in */
	if (!t->offered)
	{
		t->offered = true;
		offer_options(c);
	}

	send_text(c, &t->terminal, text);
}

/**
 * @brief Message of the game for the terminal of the client
 *
 * @param c       Client
 * @param type    MESSAGE_*
 * @param content Rest of the message
 */
static void telnet_message(CLIENT *c, char type, const char *content)
{
	TELNET *t = (TELNET *)c->state;

	if (type == MESSAGE_CHARSET)
	{
		read_charset(&t->terminal, content);
	}
	else if (type == MESSAGE_PROMPT)
	{
		/* Some clients only show a line without end after it */
		const char end[] = {(char)IAC, (char)(t->record_accepted ? EOR : GO_AHEAD)};

		send_command(c, end, sizeof(end));
	}
	else if (type == MESSAGE_DATA || type == MESSAGE_DATA_PART)
	{
		read_game_data(c, type == MESSAGE_DATA, content);
	}
	else if (type == MESSAGE_HIDE)
	{
		hide_line(c, *content == '1');
	}
}

const PROTOCOL protocol = {
	.state_size = sizeof(TELNET),
	.value = telnet_value,
	.input = telnet_input,
#ifdef WITH_TLS
	.start = tls_start,
	.opened = tls_opened,
	.exchange = tls_exchange,
	.finish = tls_finish,
#endif
#ifdef HAVE_ZLIB
	.pack = telnet_pack,
#endif
	.text = telnet_text,
	.message = telnet_message,
	.closed = telnet_closed,
};

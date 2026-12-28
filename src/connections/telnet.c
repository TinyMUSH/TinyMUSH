/**
 * @file telnet.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief mush-telnet: lines, options and character sets of the Telnet clients
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2026 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#include "config.h"

#include "connection.h"
#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"
#include "messages.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define MAX_NEGOTIATIONS 64 /*!< Telnet options answered for each connection */
#define MAX_SUBNEGOTIATION 1024 /*!< Bytes read in a Telnet subnegotiation: without an end, the rest is text */

#define LINE_ROOM (LBUF_SIZE - sizeof(CBLKHDR)) /*!< Longest line that the game takes, with its end */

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

/* Telnet option CHARSET, RFC 2066 */
#define TELNET_CHARSET 42
#define CHARSET_REQUEST 1
#define CHARSET_ACCEPTED 2
#define CHARSET_REJECTED 3

/**
 * @brief State of a Telnet connection
 */
typedef struct telnet
{
	CLIENT_CHARSET charset; /*!< Characters that the client reads */
	bool offered;		   /*!< The options are offered before the first text */
	bool size_asked;	   /*!< So the client gives the size of its screen without another answer */
	bool terminal_asked;   /*!< The same for its name */
	bool record_offered;   /*!< The same for the end of a prompt */
	bool record_accepted;  /*!< Send EOR after a prompt */
	bool hidden;		   /*!< Do not show what is typed */
	bool line_wanted;	   /*!< Send the next line even if it is empty */
	bool echo_accepted;	   /*!< The client does not show what is typed: it does not show the end of the line either */
	int echo_offers;	   /*!< Answers to ECHO that the client did not send yet */
	int width;			   /*!< Size of the screen that the game knows */
	int height;
	int terminals;		   /*!< Answers to TERMINAL-TYPE */
	int colors;			   /*!< Sum of the TERMINAL_ values */
	char name[TERMINAL_NAME_SIZE]; /*!< Name of the client: its first answer */
	char terminal[TERMINAL_NAME_SIZE]; /*!< Its last answer */
	bool charset_chosen;   /*!< The client or the player chose them: do not guess */
	int negotiations;	   /*!< Options that the client asked for */
	int subnegotiation;	   /*!< Bytes read in a subnegotiation, 0 outside of one */
	int command_size;	   /*!< Bytes of a command that is not complete yet */
	char command[2];	   /*!< Its first bytes */
	char option_data[256]; /*!< Start of the content of the subnegotiation */
	char *line;			   /*!< Line that is not finished, in LBUF_SIZE bytes, or NULL */
	char *line_end;		   /*!< Its end */
} TELNET;

/** @brief Tell if a byte can be in a line. The bytes over 127 are checked at the end of the line */
static bool is_text(unsigned char ch)
{
	return (ch >= ' ' && ch <= '~') || ch == '\a' || ch == '\t' || ch == 0x1B || (ch >= 0x80 && utf8_mode);
}

/** @brief Forget the line that is not finished */
static void telnet_closed(CLIENT *c)
{
	TELNET *t = (TELNET *)c->state;

	free(t->line);
	t->line = t->line_end = NULL;
}

/** @brief Send Telnet commands to a client */
static void send_command(CLIENT *c, const char *command, int size)
{
	send_client(c, command, (size_t)size);
}

/** @brief Change the character set of a client, and tell it to the game */
static void set_charset(CLIENT *c, CLIENT_CHARSET charset)
{
	TELNET *t = (TELNET *)c->state;

	if (t->charset != charset)
	{
		t->charset = charset;
		send_game(c, LINE_CHARSET, "%d", (int)charset);
	}
}

/** @brief Take the character set that a client names. Returns false if we do not know it */
static bool choose_charset(CLIENT *c, const char *name, size_t size)
{
	int charset = utf8_find_charset(name, size);

	if (charset < 0)
	{
		return false;
	}

	((TELNET *)c->state)->charset_chosen = true;
	set_charset(c, (CLIENT_CHARSET)charset);
	return true;
}

/** @brief Keep a byte of a subnegotiation */
static void add_option_byte(TELNET *t, char byte)
{
	if ((size_t)t->subnegotiation <= sizeof(t->option_data))
	{
		t->option_data[t->subnegotiation - 1] = byte;
	}

	t->subnegotiation = (t->subnegotiation < MAX_SUBNEGOTIATION) ? t->subnegotiation + 1 : 0;
}

/** @brief Read the size of the screen: two numbers of two bytes */
static void read_size(CLIENT *c, const unsigned char *data)
{
	TELNET *t = (TELNET *)c->state;
	int width = data[0] << 8 | data[1], height = data[2] << 8 | data[3];

	if (width != t->width || height != t->height)
	{
		t->width = width;
		t->height = height;
		send_game(c, LINE_SCREEN, "%d %d", width, height);
	}
}

/** @brief Ask for the name of the client, then for its next names */
static void ask_terminal(CLIENT *c)
{
	const char request[] = {(char)IAC, (char)SB, TELNET_TERMINAL_TYPE, TERMINAL_SEND, (char)IAC, (char)SE};

	send_command(c, request, sizeof(request));
}

/** @brief Colors that the name of a terminal promises */
static int terminal_colors(const char *name)
{
	static const struct
	{
		const char *text;
		int colors;
	} known[] = {{"TRUECOLOR", TERMINAL_ANSI | TERMINAL_256 | TERMINAL_TRUECOLOR}, {"256COLOR", TERMINAL_ANSI | TERMINAL_256}, {"ANSI", TERMINAL_ANSI}, {"XTERM", TERMINAL_ANSI}};
	int colors = 0;

	for (; *name; name++)
	{
		for (size_t i = 0; i < sizeof(known) / sizeof(known[0]); i++)
		{
			if (!strncasecmp(name, known[i].text, strlen(known[i].text)))
			{
				colors |= known[i].colors;
			}
		}
	}

	return colors;
}

/** @brief Read a name of the client, and ask for the next one */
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
		for (size_t i = 0; i < size && i < sizeof(name) - 1; i++)
		{
			name[i] = (data[i] && strchr(TERMINAL_NAME_CHARACTERS, data[i])) ? data[i] : '_';
		}

		/* The same one again: there is no other */
		if (!strcmp(name, t->terminal))
		{
			t->terminals = MAX_TERMINALS;
			return;
		}

		strcpy(t->terminal, name);
		t->colors |= terminal_colors(name);

		if (!*t->name)
		{
			strcpy(t->name, name);
		}
	}

	send_game(c, LINE_TERMINAL, "%d %s", t->colors, t->name);

	if (t->terminals < MAX_TERMINALS)
	{
		ask_terminal(c);
	}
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
		read_size(c, (const unsigned char *)data + 1);
		return;
	}

	if (end - data >= 2 && data[0] == TELNET_TERMINAL_TYPE && data[1] == TERMINAL_IS)
	{
		read_terminal(c, data + 2, (size_t)(end - data) - 2);
		return;
	}

	if (!utf8_mode || end - data < 2 || data[0] != TELNET_CHARSET)
	{
		return;
	}

	if (data[1] == CHARSET_ACCEPTED)
	{
		choose_charset(c, data + 2, (size_t)(end - data) - 2);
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

			if (choose_charset(c, name, length))
			{
				send_command(c, reply, snprintf(reply, sizeof(reply), "\377\372%c%c%.*s\377\360", TELNET_CHARSET, CHARSET_ACCEPTED, (int)length, name));
				return;
			}

			name += length + 1;
		}

		send_command(c, reply, snprintf(reply, sizeof(reply), "\377\372%c%c\377\360", TELNET_CHARSET, CHARSET_REJECTED));
	}
}

/**
 * @brief Make a line typed by a player valid UTF-8
 *
 * A client that does not say its character set is taken for a UTF-8 one, until it sends something else.
 *
 * @param c    Client
 * @param line Line, in a buffer of LBUF_SIZE bytes
 * @param full true if the end of the line was lost
 */
static void clean_line(CLIENT *c, char *line, bool full)
{
	TELNET *t = (TELNET *)c->state;

	if (utf8_is_ascii(line))
	{
		return;
	}

	if (full)
	{
		size_t len = strlen(line);

		line[len - utf8_unfinished(line, line + len)] = '\0';
	}

	if (!t->charset_chosen)
	{
		if (!utf8_is_valid(line))
		{
			set_charset(c, CLIENT_LATIN1);
		}
		else if (t->charset == CLIENT_LATIN1)
		{
			set_charset(c, CLIENT_UTF8);
		}
	}

	utf8_clean(line, LINE_ROOM, t->charset_chosen && t->charset == CLIENT_LATIN1);
}

/**
 * @brief Remove the last character of a line that is not finished
 *
 * @param start Start of the line
 * @param end   Its end, where a byte can be written
 * @param width Set to the number of columns of this character
 * @return char* New end
 */
static char *remove_character(char *start, char *end, int *width)
{
	char *last = start;

	*width = 1;

	if (end == start || !(end[-1] & 0x80))
	{
		return (end > start) ? end - 1 : start;
	}

	*end = '\0';

	for (size_t size; last + (size = utf8_size(last)) < end; last += size)
		;

	*width = utf8_width(last, (size_t)(end - last));
	return last;
}

/** @brief Name of a negotiation */
static const char *negotiation_name(unsigned char command)
{
	return (command == DO) ? "DO" : (command == DONT) ? "DONT" : (command == WILL) ? "WILL" : "WONT";
}

static void send_option(CLIENT *c, unsigned char command, unsigned char option)
{
	const char bytes[3] = {(char)IAC, (char)command, (char)option};

	send_command(c, bytes, sizeof(bytes));
}

/** @brief Answer a negotiation, and write it in the log */
static void answer(CLIENT *c, unsigned char command, unsigned char option)
{
	send_game(c, LINE_LOG, "Server sent %s %d (0x%02X)", negotiation_name(command), option, option);
	send_option(c, command, option);
}

/**
 * @brief Answer a client that offers or asks for an option: without an answer, some wait forever
 *
 * WONT and DONT need no answer.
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
		if (!t->record_offered)
		{
			t->record_offered = true;
			answer(c, WILL, option);
		}

		t->record_accepted = true;
	}
	else if (command == DONT && option == TELNET_END_OF_RECORD)
	{
		t->record_accepted = false;
	}
	else if (command == DO && option == TELNET_ECHO && (t->hidden || t->echo_offers))
	{
		/* The answer to MESSAGE_HIDE. It can come after the end of the password */
		t->echo_offers -= (t->echo_offers > 0);
		t->echo_accepted = t->hidden;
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
 */
static void telnet_input(CLIENT *c, const char *data, size_t size)
{
	static char bytes[sizeof(((TELNET *)NULL)->command) + CLIENT_READ];
	TELNET *t = (TELNET *)c->state;
	const char *end = bytes + t->command_size + size;
	bool after_cr = false;

	/* The start of a Telnet command came with the previous bytes */
	memcpy(bytes, t->command, (size_t)t->command_size);
	memcpy(bytes + t->command_size, data, size);
	t->command_size = 0;

	if (!t->line)
	{
		t->line = t->line_end = allocate(LBUF_SIZE);
	}

	const char *last = t->line + LINE_ROOM - 1;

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
				read_subnegotiation(c);
			}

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
			*t->line_end = '\0';
			clean_line(c, t->line, t->line_end == last);

			if (*t->line || t->line_wanted)
			{
				t->line_wanted = false;
				send_line(c, t->line);
			}

			t->line_end = t->line;
		}
		else if (ch == '\b' || ch == 0x7F)
		{
			int width = 1;

			t->line_end = remove_character(t->line, t->line_end, &width);

			for (int i = 0; i < width && !t->hidden; i++)
			{
				const char *echo = (ch == 0x7F) ? "\b \b" : " \b";

				send_client(c, echo, strlen(echo));
			}
		}
		else if (!is_text(ch))
		{
			continue;
		}
		else if (t->line_end < last)
		{
			*t->line_end++ = (char)ch;
		}
		else
		{
			c->lost++;
		}
	}

	/* Most clients send whole lines: keep no memory for them */
	if (t->line_end == t->line)
	{
		telnet_closed(c);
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

	if (!t->size_asked)
	{
		send_option(c, DO, TELNET_WINDOW_SIZE);
	}

	if (!t->terminal_asked)
	{
		send_option(c, DO, TELNET_TERMINAL_TYPE);
	}

	t->record_offered = t->size_asked = t->terminal_asked = true;
}

/**
 * @brief Hide what is typed, or show it again
 *
 * The client does not show what is typed when the server says that it does it. A client without Telnet still shows it.
 */
static void hide_line(CLIENT *c, bool hidden)
{
	TELNET *t = (TELNET *)c->state;

	t->line_wanted = hidden;

	if (hidden == t->hidden)
	{
		return;
	}

	t->hidden = hidden;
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

/** @brief Send a text of the game to a client, in its character set */
static void telnet_text(CLIENT *c, const char *text)
{
	TELNET *t = (TELNET *)c->state;

	/* Not before: without an answer of the game, a client must not think that it is in */
	if (!t->offered)
	{
		t->offered = true;
		offer_options(c);
	}

	/* In the legacy mode, the bytes go as they are */
	if (!utf8_mode || utf8_is_ascii(text))
	{
		send_client(c, text, strlen(text));
		return;
	}

	char *converted = allocate(strlen(text) * 3 + 1);

	send_client(c, converted, utf8_to_client(text, t->charset, converted));
	free(converted);
}

static void telnet_message(CLIENT *c, char type, const char *content)
{
	TELNET *t = (TELNET *)c->state;

	if (type == MESSAGE_CHARSET && *content >= '0' + CLIENT_UTF8 && *content <= '0' + CLIENT_ASCII)
	{
		t->charset = (CLIENT_CHARSET)(*content - '0');
		t->charset_chosen = true;
	}
	else if (type == MESSAGE_PROMPT)
	{
		/* Some clients only show a line without end after it */
		const char end[] = {(char)IAC, (char)(t->record_accepted ? EOR : GO_AHEAD)};

		send_command(c, end, sizeof(end));
	}
	else if (type == MESSAGE_HIDE)
	{
		hide_line(c, *content == '1');
	}
}

const PROTOCOL protocol = {
	.state_size = sizeof(TELNET),
	.input = telnet_input,
	.text = telnet_text,
	.message = telnet_message,
	.closed = telnet_closed,
};

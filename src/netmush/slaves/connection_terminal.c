/**
 * @file connection_terminal.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief The person behind a client, whatever the protocol: the line typed, the characters, the screen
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
#include "macros.h"
#include "externs.h"
#include "prototypes.h"
#include "messages.h"

#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define LINE_ROOM (LBUF_SIZE - sizeof(CBLKHDR)) /*!< Longest line that the game takes, with its end */

/** @brief Tell if a byte can be in a line. The bytes over 127 are checked at the end of the line */
bool is_text(unsigned char ch)
{
	return (ch >= ' ' && ch <= '~') || ch == '\a' || ch == '\t' || ch == 0x1B || (ch >= 0x80 && utf8_mode);
}

/** @brief Forget the line that is not finished */
void forget_line(TERMINAL *t)
{
	free(t->line);
	t->line = t->line_end = NULL;
}

/**
 * @brief Add a byte to the line
 *
 * @param c  Client
 * @param t  Terminal
 * @param ch Byte
 */
void type_character(CLIENT *c, TERMINAL *t, char ch)
{
	if (!t->line)
	{
		t->line = t->line_end = allocate(LBUF_SIZE);
	}

	if (t->line_end < t->line + LINE_ROOM - 1)
	{
		*t->line_end++ = ch;
	}
	else
	{
		c->lost++;
	}
}

/**
 * @brief Change the character set of a client, and tell it to the game
 *
 * @param c       Client
 * @param t       Terminal
 * @param charset Character set
 */
static void set_charset(CLIENT *c, TERMINAL *t, CLIENT_CHARSET charset)
{
	if (t->charset != charset)
	{
		t->charset = charset;
		send_game(c, LINE_CHARSET, "%d", (int)charset);
	}
}

/**
 * @brief Take the character set that a client names. Returns false if we do not know it
 *
 * @param c    Client
 * @param t    Terminal
 * @param name Name, without an end
 * @param size Its length
 */
bool choose_charset(CLIENT *c, TERMINAL *t, const char *name, size_t size)
{
	int charset = utf8_find_charset(name, size);

	if (charset < 0)
	{
		return false;
	}

	t->charset_chosen = true;
	set_charset(c, t, (CLIENT_CHARSET)charset);
	return true;
}

/**
 * @brief Take the character set that the player chose, from a MESSAGE_CHARSET
 *
 * @param t       Terminal
 * @param content Text of the message
 */
void read_charset(TERMINAL *t, const char *content)
{
	if (*content >= '0' + CLIENT_UTF8 && *content <= '0' + CLIENT_ASCII)
	{
		t->charset = (CLIENT_CHARSET)(*content - '0');
		t->charset_chosen = true;
	}
}

/**
 * @brief Make the line typed by a player valid UTF-8
 *
 * A client that does not say its character set is taken for a UTF-8 one, until it sends something else.
 *
 * @param c    Client
 * @param t    Its terminal, with a line
 * @param full true if the end of the line was lost
 */
static void clean_line(CLIENT *c, TERMINAL *t, bool full)
{
	char *line = t->line;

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
			set_charset(c, t, CLIENT_LATIN1);
		}
		else if (t->charset == CLIENT_LATIN1)
		{
			set_charset(c, t, CLIENT_UTF8);
		}
	}

	utf8_clean(line, LINE_ROOM, t->charset_chosen && t->charset == CLIENT_LATIN1);
}

/**
 * @brief Send the line to the game, unless it is empty and nobody waits for it. Most clients send whole lines: keep no memory
 *
 * @param c Client
 * @param t Terminal
 */
void finish_line(CLIENT *c, TERMINAL *t)
{
	if (t->line)
	{
		*t->line_end = '\0';
		clean_line(c, t, t->line_end == t->line + LINE_ROOM - 1);
	}

	if (t->line_wanted || (t->line && *t->line))
	{
		t->line_wanted = false;
		send_line(c, t->line ? t->line : "");
	}

	forget_line(t);
}

/**
 * @brief Remove the last character of the line
 *
 * @return int Its columns, 1 if the line is empty
 */
int erase_character(TERMINAL *t)
{
	char *last = t->line;

	if (t->line_end == t->line || !(t->line_end[-1] & 0x80))
	{
		t->line_end -= (t->line_end > t->line);
		return 1;
	}

	*t->line_end = '\0';

	for (size_t size; last + (size = utf8_size(last)) < t->line_end; last += size)
		;

	int width = utf8_width(last, (size_t)(t->line_end - last));

	t->line_end = last;
	return width;
}

/**
 * @brief Send a text of the game to a client, in its character set
 *
 * @param c    Client
 * @param t    Terminal
 * @param text Text
 */
void send_text(CLIENT *c, const TERMINAL *t, const char *text)
{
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

/**
 * @brief Tell the size of the screen to the game, if it changed
 *
 * @param c      Client
 * @param t      Terminal
 * @param width  Columns
 * @param height Lines
 */
void set_screen(CLIENT *c, TERMINAL *t, int width, int height)
{
	if (width != t->width || height != t->height)
	{
		t->width = width;
		t->height = height;
		send_game(c, LINE_SCREEN, "%d %d", width, height);
	}
}

/**
 * @brief Name of a client with only the characters that the game takes, in TERMINAL_NAME_SIZE bytes
 *
 * @param name Gets the name
 * @param data Name that the client gave
 * @param size Its size
 */
void terminal_name(char *name, const char *data, size_t size)
{
	size_t length = 0;

	for (; length < size && length < TERMINAL_NAME_SIZE - 1; length++)
	{
		name[length] = (data[length] && strchr(TERMINAL_NAME_CHARACTERS, data[length])) ? data[length] : '_';
	}

	name[length] = '\0';
}

/** @brief Colors that the name of a terminal promises */
int terminal_colors(const char *name)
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

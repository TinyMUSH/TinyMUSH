/**
 * @file functions_string_chars.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Characters and their numbers, texts with a format, distance between two texts
 * @ingroup functions
 * @version 4.0
 *
 * The names and the results are those of TinyMUX.
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#include "config.h"

#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"
#include "ansi.h"

#include <ctype.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* The time of strdistance() grows with the square of this */
#define MAX_DISTANCE_LENGTH 1000

/**
 * @brief chr(&lt;number&gt;[ &lt;number&gt;...]): the character with these numbers in Unicode
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player DBref of player
 * @param caller DBref of caller
 * @param cause DBref of cause
 * @param fargs Function's arguments
 * @param nfargs Number of function's arguments
 * @param cargs Command's arguments
 * @param ncargs Number of command's arguments
 */
void fun_chr(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	char *text = XMALLOC(LBUF_SIZE, "text"), *next = fargs[0];
	const char *error = NULL;
	size_t length = 0;

	next += strspn(next, " ");

	if (!*next)
	{
		error = "#-1 ARGUMENT MUST BE A NUMBER";
	}

	while (*next && !error && length < LBUF_SIZE - 5)
	{
		char *end = NULL;
		long code = strtol(next, &end, 10);

		if (end == next || (*end && *end != ' '))
		{
			error = "#-1 ARGUMENT MUST BE A NUMBER";
		}
		else if (code < 0 || code > ((mushconf.charset == CHARSET_UTF8) ? 0x10FFFF : 0x7F) || (code >= 0xD800 && code <= 0xDFFF))
		{
			error = "#-1 ARGUMENT OUT OF RANGE";
		}
		else
		{
			length += utf8_write_code(code, text + length);
			text[length] = '\0';
			next = end + strspn(end, " ");

			if (code < ' ' || code == 0x7F)
			{
				error = "#-1 UNPRINTABLE CHARACTER";
			}
		}
	}

	/* What a player cannot type is refused, and there is only one way to write each character */
	if (!error && !utf8_is_ascii(text))
	{
		if (utf8_is_allowed(text))
		{
			utf8_clean(text, LBUF_SIZE, false);
		}
		else
		{
			error = "#-1 UNPRINTABLE CHARACTER";
		}
	}

	XSAFELBSTR(error ? error : text, buff, bufc);
	XFREE(text);
}

/**
 * @brief ord(&lt;character&gt;): the numbers of a character in Unicode
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player DBref of player
 * @param caller DBref of caller
 * @param cause DBref of cause
 * @param fargs Function's arguments
 * @param nfargs Number of function's arguments
 * @param cargs Command's arguments
 * @param ncargs Number of command's arguments
 */
void fun_ord(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	char *text = ansi_strip_ansi(fargs[0]);

	if (!*text || text[utf8_size(text)])
	{
		XSAFELBSTR("#-1 FUNCTION EXPECTS ONE CHARACTER", buff, bufc);
	}
	else
	{
		for (size_t i = 0, size = 0; text[i]; i += size)
		{
			long code = utf8_read_code(text + i, &size);

			if (i > 0)
			{
				XSAFELBCHR(' ', buff, bufc);
			}

			XSAFELTOS(buff, bufc, code, LBUF_SIZE);
		}
	}

	XFREE(text);
}

/**
 * @brief Write the first bytes of a text without its colors, with the colors that they had
 *
 * @param buff   Buffer of the result
 * @param bufc   Where to write next in it
 * @param text   Text
 * @param states Color of each byte
 * @param size   How many bytes
 */
static void write_start(char *buff, char **bufc, const char *text, const ColorState *states, size_t size)
{
	emit_colored_range(text, states, 0, (int)size, color_normal, color_normal, ColorTypeTrueColor, buff, bufc);
}

/** @brief Read a number of a format. One that is longer than any text stays the same */
static int read_format_number(const char **format)
{
	int number = 0;

	for (; isdigit((unsigned char)**format); (*format)++)
	{
		number = (number < LBUF_SIZE) ? number * 10 + (**format - '0') : number;
	}

	return (number < LBUF_SIZE) ? number : LBUF_SIZE - 1;
}

/**
 * @brief printf(&lt;format&gt;[, &lt;value&gt;...]): values written as the format says
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player DBref of player
 * @param caller DBref of caller
 * @param cause DBref of cause
 * @param fargs Function's arguments
 * @param nfargs Number of function's arguments
 * @param cargs Command's arguments
 * @param ncargs Number of command's arguments
 */
void fun_printf(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	const char *format = NULL;
	int next = 1;

	if (nfargs == 0)
	{
		return;
	}

	for (format = fargs[0]; *format;)
	{
		bool left = false, center = false, zeros = false;
		int width = 0, precision = -1;

		if (*format != '%')
		{
			XSAFELBCHR(*format++, buff, bufc);
			continue;
		}

		for (format++; *format && strchr("-^0", *format); format++)
		{
			left |= *format == '-';
			center |= *format == '^';
			zeros |= *format == '0';
		}

		width = read_format_number(&format);

		if (*format == '.')
		{
			format++;
			precision = read_format_number(&format);
		}

		const char kind = *format;

		if (!kind)
		{
			break;
		}

		format++;

		if (kind == '%')
		{
			XSAFELBCHR('%', buff, bufc);
			continue;
		}

		const char *value = (next < nfargs) ? fargs[next] : "";
		char number[LBUF_SIZE];
		char *item = NULL, *end = NULL;

		next++;

		switch (kind)
		{
		case 'd':
		case 'i':
			XSNPRINTF(number, sizeof(number), "%lld", strtoll(value, NULL, 10));
			value = number;
			break;

		case 'f':
			end = number;
			/* Long double, as in the other functions */
			XSNPRINTF(number, sizeof(number), "%.*Lf", (precision < 0) ? 6 : (precision > 20) ? 20 : precision, strtold(value, NULL));
			value = number;
			break;

		case 's':
		case 'c':
			/* The answer goes there first, as emit_colored_range() writes at the end of a buffer */
			if (kind == 'c' || precision >= 0)
			{
				ColorState *states = NULL;
				char *plain = NULL;

				ansi_map_states_colorstate(value, &states, &plain);
				item = end = XMALLOC(LBUF_SIZE, "item");
				write_start(item, &end, plain, states, (kind == 'c') ? (*plain ? utf8_size(plain) : 0) : utf8_fit(plain, precision));
				*end = '\0';
				value = item;
				XFREE(states);
				XFREE(plain);
			}

			zeros = false;
			break;

		default:
			/* Not a format */
			XSAFELBCHR('%', buff, bufc);
			XSAFELBCHR(kind, buff, bufc);
			continue;
		}

		int spaces = width - ansi_strip_ansi_columns(value), before = left ? 0 : center ? spaces / 2 : spaces;

		if (spaces > 0 && zeros && !left && !center)
		{
			if (*value == '-')
			{
				XSAFELBCHR(*value++, buff, bufc);
			}

			fill_columns(buff, bufc, "0", spaces, spaces);
			spaces = 0;
		}

		if (spaces > 0)
		{
			fill_columns(buff, bufc, NULL, before, before);
		}

		XSAFELBSTR(value, buff, bufc);

		if (spaces > 0)
		{
			fill_columns(buff, bufc, NULL, spaces - before, spaces - before);
		}

		XFREE(item);
	}
}

/**
 * @brief Cut a text in characters. Returns their number, or -1 if there are too many
 *
 * @param text   Text
 * @param starts Gets the start of each character, and the end of the text
 */
static int split_characters(const char *text, const char *starts[])
{
	int count = 0;

	for (; *text; text += utf8_size(text))
	{
		if (count == MAX_DISTANCE_LENGTH)
		{
			return -1;
		}

		starts[count++] = text;
	}

	starts[count] = text;
	return count;
}

/**
 * @brief strdistance(&lt;string&gt;, &lt;string&gt;): changes of one character to go from a text to the other (Levenshtein)
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player DBref of player
 * @param caller DBref of caller
 * @param cause DBref of cause
 * @param fargs Function's arguments
 * @param nfargs Number of function's arguments
 * @param cargs Command's arguments
 * @param ncargs Number of command's arguments
 */
void fun_strdistance(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	const char *first[MAX_DISTANCE_LENGTH + 1], *second[MAX_DISTANCE_LENGTH + 1];
	int row[MAX_DISTANCE_LENGTH + 1];
	char *text1 = ansi_strip_ansi(fargs[0]), *text2 = ansi_strip_ansi(fargs[1]);
	int count1 = split_characters(text1, first), count2 = split_characters(text2, second);

	if (count1 < 0 || count2 < 0)
	{
		XSAFELBSTR("#-1 STRINGS TOO LONG", buff, bufc);
	}
	else
	{
		/* Distance between the start of the first text, and each start of the second */
		for (int j = 0; j <= count2; j++)
		{
			row[j] = j;
		}

		for (int i = 1; i <= count1; i++)
		{
			const size_t size = (size_t)(first[i] - first[i - 1]);
			int corner = row[0];

			row[0] = i;

			for (int j = 1; j <= count2; j++)
			{
				bool same = (size_t)(second[j] - second[j - 1]) == size && !memcmp(first[i - 1], second[j - 1], size);
				int best = corner + !same;

				best = (row[j] + 1 < best) ? row[j] + 1 : best;
				best = (row[j - 1] + 1 < best) ? row[j - 1] + 1 : best;
				corner = row[j];
				row[j] = best;
			}
		}

		XSAFELTOS(buff, bufc, row[count2], LBUF_SIZE);
	}

	XFREE(text1);
	XFREE(text2);
}

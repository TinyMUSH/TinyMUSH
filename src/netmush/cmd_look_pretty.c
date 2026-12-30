/**
 * @file cmd_look_pretty.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Pretty-print and paren-colorisation helpers for look output
 * @ingroup cmd
 * @version 4.0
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

#include <ctype.h>
#include <string.h>

/* ColorState constants */
static const ColorState color_magenta = {.foreground = {.is_set = ColorStatusSet, .ansi_index = 5, .xterm_index = 201, .truecolor = {255, 0, 255}}};
static const ColorState color_green = {.foreground = {.is_set = ColorStatusSet, .ansi_index = 2, .xterm_index = 46, .truecolor = {0, 255, 0}}};
static const ColorState color_yellow = {.foreground = {.is_set = ColorStatusSet, .ansi_index = 3, .xterm_index = 226, .truecolor = {255, 255, 0}}};
static const ColorState color_cyan = {.foreground = {.is_set = ColorStatusSet, .ansi_index = 6, .xterm_index = 51, .truecolor = {0, 255, 255}}};
static const ColorState color_blue = {.foreground = {.is_set = ColorStatusSet, .ansi_index = 4, .xterm_index = 21, .truecolor = {0, 0, 255}}};

static ColorState pair_color_states[5] = {
	color_magenta,
	color_green,
	color_yellow,
	color_cyan,
	color_blue};

/* A parenthesis without its other half */
static const ColorState pair_error_state = {.highlight = ColorStatusSet, .foreground = {.is_set = ColorStatusSet, .ansi_index = 1, .xterm_index = 196, .truecolor = {255, 0, 0}}};

/**
 * @brief Show the parentheses, brackets and braces of a text in colors, by depth
 *
 * The first one that has no other half is in red. When it is never closed, it
 * is found from the end of the text, and what precedes it has no colors.
 *
 * @param player	Who sees the text
 * @param atext		Text
 * @param buff		Output buffer
 * @param bufc		Output buffer tracker
 */
void pairs_print(dbref player, char *atext, char *buff, char **bufc)
{
	const ColorState *color[LBUF_SIZE] = {NULL}; /* Color of each character, NULL for none */
	char open[LBUF_SIZE];						 /* What is open, or closed when we go back */
	int depth = 0, wrong = -1, pos = 0;

	if (!atext || !buff || !bufc)
	{
		return;
	}

	char *str = ansi_strip_ansi(atext);
	int len = (int)strlen(str);

	if (len > LBUF_SIZE - 1)
	{
		len = LBUF_SIZE - 1;
	}

	for (pos = 0; (pos < len) && (wrong < 0); pos++)
	{
		if (!strchr("([{)]}", str[pos]) || ((pos > 0) && (str[pos - 1] == '\\')))
		{
			continue;
		}

		if (strchr("([{", str[pos]))
		{
			open[++depth] = str[pos];
			color[pos] = &pair_color_states[depth % 5];
		}
		/* ASCII hack: the two halves of a pair have the same bits here */
		else if ((depth > 0) && ((open[depth] & 96) == (str[pos] & 96)))
		{
			color[pos] = &pair_color_states[depth-- % 5];
		}
		else
		{
			wrong = pos;
			color[pos] = &pair_error_state;
		}
	}

	if ((wrong < 0) && (depth > 0))
	{
		/* Something is never closed: find it from the end */
		memset(color, 0, sizeof(color));
		depth = 0;

		for (pos = len - 1; (pos >= 0) && (wrong < 0); pos--)
		{
			if (!strchr("([{)]}", str[pos]) || ((pos > 0) && (str[pos - 1] == '\\')))
			{
				continue;
			}

			if (strchr(")]}", str[pos]))
			{
				open[++depth] = str[pos];
				color[pos] = &pair_color_states[depth % 5];
			}
			else if ((depth > 0) && ((open[depth] & 96) == (str[pos] & 96)))
			{
				color[pos] = &pair_color_states[depth-- % 5];
			}
			else
			{
				wrong = pos;
				color[pos] = &pair_error_state;
			}
		}
	}

	for (pos = 0; pos < len; pos++)
	{
		if (color[pos])
		{
			append_color_transition(&color_normal, color[pos], ColorTypeTrueColor, buff, bufc);
		}

		XSAFELBCHR(str[pos], buff, bufc);

		if (color[pos])
		{
			append_color_transition(color[pos], &color_normal, ColorTypeTrueColor, buff, bufc);
		}
	}

	XFREE(str);
}

/**
 * @brief Write softcode with one command on each line, and with an indentation
 *
 * @param dest Buffer of the result
 * @param cp   Where to write next in it
 * @param p    Softcode
 */
static void pretty_format(char *dest, char **cp, char *p)
{
	/*
	 * Pretty-print an attribute into a buffer (assumed to be an lbuf).
	 */
	int indent_lev, i;
	indent_lev = 0;
	XSAFECRLF(dest, cp);

	/* The indentation of a full buffer costs much and shows nothing */
	while (*p && (*cp - dest < LBUF_SIZE - 3))
	{
		switch (*p)
		{
		case '\\':
			/*
			 * Skip escaped chars
			 */
			XSAFELBCHR(*p, dest, cp);
			p++;
			if (!*p)
			{
				return; /* we're done */
			}
			XSAFELBCHR(*p, dest, cp);

			break;

		case '{':
			XSAFECRLF(dest, cp);

			for (i = 0; i < indent_lev; i++)
			{
				XSAFELBSTR((char *)INDENT_STR, dest, cp);
			}

			XSAFELBCHR(*p, dest, cp);
			XSAFECRLF(dest, cp);
			indent_lev++;

			for (i = 0; i < indent_lev; i++)
			{
				XSAFELBSTR((char *)INDENT_STR, dest, cp);
			}

			while (p[1] == ' ')
			{
				p++;
			}

			break;

		case '}':
			if (indent_lev > 0)
			{
				indent_lev--;
			}

			XSAFECRLF(dest, cp);

			for (i = 0; i < indent_lev; i++)
			{
				XSAFELBSTR((char *)INDENT_STR, dest, cp);
			}

			XSAFELBCHR(*p, dest, cp);
			XSAFECRLF(dest, cp);

			for (i = 0; i < indent_lev; i++)
			{
				XSAFELBSTR((char *)INDENT_STR, dest, cp);
			}

			while (p[1] == ' ')
			{
				p++;
			}

			break;

		case ';':
			XSAFELBCHR(*p, dest, cp);
			XSAFECRLF(dest, cp);

			for (i = 0; i < indent_lev; i++)
			{
				XSAFELBSTR((char *)INDENT_STR, dest, cp);
			}

			while (p[1] == ' ')
			{
				p++;
			}

			break;

		default:
			XSAFELBCHR(*p, dest, cp);
			break;
		}

		p++;
	}

	if (cp && *cp && dest && (*cp > dest) && (*(*cp - 1) != '\n'))
	{
		XSAFECRLF(dest, cp);
	}
}

/**
 * @brief Write an attribute in the way of \@examine/pretty
 *
 * @param dest Buffer of the result
 * @param name Name of the attribute, written first
 * @param text Its text
 */
void pretty_print(char *dest, char *name, char *text)
{
	char *cp, *p, *word;
	cp = dest;
	p = text;
	XSAFELBSTR(name, dest, &cp);

	/*
	 * Pretty-print contents of text into dest.
	 */

	switch (*text)
	{
	case '$':
	case '^':
		/*
		 * Do:  $command:<text to format>
		 * * Nibble up the first bit then fall through to format the rest.
		 */
		while (*p && (*p != ':'))
		{
			XSAFELBCHR(*p, dest, &cp);
			p++;
		}

		/*
		 * Do the ':'
		 */
		if (*p == ':')
		{
			XSAFELBCHR(':', dest, &cp);

			do
			{
				p++;
			} while (isspace(*p));
		}
		else
		{
			return;
		}
		/* [[fallthrough]] */
		__attribute__((fallthrough));
	case '@':
	case '&':
		/*
		 * Normal formatting
		 */
		pretty_format(dest, &cp, p);
		break;

	case '#':
		/*
		 * Special case: If the first word starts with #, there is a
		 * * second word, and it does NOT start with a #, this is a
		 * * @force command.
		 */
		word = p;

		while (word && *word && !isspace(*word))
		{
			word++;
		}

		if (!word)
		{
			XSAFELBSTR(p, dest, &cp);
			return;
		}

		word = (char *) skip_whitespace(word);

		if (!*word || (*word == '#'))
		{
			/*
			 * This is a list of dbrefs, probably. Bail.
			 */
			XSAFELBSTR(p, dest, &cp);
			return;
		}

		pretty_format(dest, &cp, p);
		break;

	default:
		/*
		 * Ordinary text
		 */
		XSAFELBSTR(p, dest, &cp);
	}

	if (cp && dest && (cp > dest) && (*(cp - 1) != '\n'))
	{
		XSAFECRLF(dest, &cp);
	}

	XSAFELBCHR('-', dest, &cp);
}


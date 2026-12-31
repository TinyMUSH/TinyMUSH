/**
 * @file functions_string_format.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Text padding and justification functions (SPACE, LJUST, RJUST, CENTER, LEFT, RIGHT, REPEAT)
 * @ingroup functions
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
#include "ansi.h"

#include <ctype.h>
#include <string.h>


/**
 * @brief Make spaces.
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player Not used
 * @param caller Not used
 * @param cause Not used
 * @param fargs Function's arguments
 * @param nfargs Number of function's arguments
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_space(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	int num = 0, max = 0;

	if (!fargs[0] || !(*fargs[0]))
	{
		num = 1;
	}
	else
	{
		num = (int)strtol(fargs[0], (char **)NULL, 10);
	}

	if (num < 1)
	{
		/**
		 * If negative or zero spaces return a single space, -except-
		 * allow 'space(0)' to return "" for calculated padding
		 *
		 */
		if (!is_integer(fargs[0]) || (num != 0))
		{
			num = 1;
		}
	}

	max = LBUF_SIZE - 1 - (*bufc - buff);
	num = (num > max) ? max : num;
	XMEMSET(*bufc, ' ', num);
	*bufc += num;
	**bufc = '\0';
}

/*
 * ---------------------------------------------------------------------------
 * rjust, ljust, center: Justify or center text, specifying fill character
 */

/**
 * @brief Left justify string, specifying fill character
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player Not used
 * @param caller Not used
 * @param cause Not used
 * @param fargs Function's arguments
 * @param nfargs Number of function's arguments
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_ljust(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	int spaces = 0;
	char *fillchars = NULL;

	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 2, 3, buff, bufc))
	{
		return;
	}

	spaces = (int)strtol(fargs[1], (char **)NULL, 10);
	spaces = (spaces > 0) ? spaces - ansi_strip_ansi_columns(fargs[0]) : 0;
	XSAFELBSTR(fargs[0], buff, bufc);
	fillchars = fargs[2] ? ansi_strip_ansi(fargs[2]) : NULL;
	fill_columns(buff, bufc, fillchars, spaces, spaces);
	XFREE(fillchars);
}

/**
 * @brief Right justify string, specifying fill character
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player Not used
 * @param caller Not used
 * @param cause Not used
 * @param fargs Function's arguments
 * @param nfargs Number of function's arguments
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_rjust(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	int spaces = 0;
	char *fillchars = NULL;

	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 2, 3, buff, bufc))
	{
		return;
	}

	spaces = (int)strtol(fargs[1], (char **)NULL, 10);
	spaces = (spaces > 0) ? spaces - ansi_strip_ansi_columns(fargs[0]) : 0;
	fillchars = fargs[2] ? ansi_strip_ansi(fargs[2]) : NULL;
	fill_columns(buff, bufc, fillchars, spaces, spaces);
	XFREE(fillchars);
	XSAFELBSTR(fargs[0], buff, bufc);
}

/**
 * @brief Center string, specifying fill character
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player Not used
 * @param caller Not used
 * @param cause Not used
 * @param fargs Function's arguments
 * @param nfargs Number of function's arguments
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_center(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	char *fillchars = NULL;
	int len = 0, lead_chrs = 0, width = 0, room = 0;

	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 2, 3, buff, bufc))
	{
		return;
	}

	width = (int)strtol(fargs[1], (char **)NULL, 10);
	len = ansi_strip_ansi_columns(fargs[0]);
	width = (width > LBUF_SIZE - 1) ? LBUF_SIZE - 1 : width;

	if (len >= width)
	{
		XSAFELBSTR(fargs[0], buff, bufc);
		return;
	}

	lead_chrs = (int)((width / 2) - (len / 2) + .5);
	room = LBUF_SIZE - 1 - (*bufc - buff);
	lead_chrs = (lead_chrs > room) ? room : lead_chrs;
	fillchars = fargs[2] ? ansi_strip_ansi(fargs[2]) : NULL;

	/* The right side repeats the same characters as the left side */
	fill_columns(buff, bufc, fillchars, lead_chrs, lead_chrs);
	XSAFELBSTR(fargs[0], buff, bufc);
	fill_columns(buff, bufc, fillchars, lead_chrs, width - lead_chrs - len);
	XFREE(fillchars);
}

/**
 * @brief safebuff(\<list>[, \<delim>[, \<length>]]): a list without its last element, if the server cut it
 *
 * A text that fills the whole buffer was probably too long. With a length, nothing is cut if the list is not longer.
 */
void fun_safebuff(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	Delim isep;

	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 1, 3, buff, bufc) || !delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 2, &isep, DELIM_STRING))
	{
		return;
	}

	size_t longest = LBUF_SIZE - 2;

	if (nfargs == 3)
	{
		const long wanted = is_integer(fargs[2]) ? strtol(fargs[2], NULL, 10) : -1;

		if (wanted < 0)
		{
			XSAFELBSTR("#-1 ARGUMENT MUST BE POSITIVE INTEGER", buff, bufc);
			return;
		}

		longest = ((size_t)wanted < longest) ? (size_t)wanted : longest;
	}

	if (strlen(fargs[0]) <= longest)
	{
		XSAFELBSTR(fargs[0], buff, bufc);
		return;
	}

	/* Colors would be open at the end */
	char *text = ansi_strip_ansi(fargs[0]);

	if (strlen(text) > longest || nfargs < 3)
	{
		char *end = NULL;

		/* The last separator with all the elements before it in the limit */
		for (char *found = strstr(text, isep.str); found && (size_t)(found - text) <= longest; found = strstr(found + isep.len, isep.str))
		{
			end = found;
		}

		*(end ? end : text) = '\0';
	}

	XSAFELBSTR(text, buff, bufc);
	XFREE(text);
}

/**
 * @brief Returns first n characters in a string
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player Not used
 * @param caller Not used
 * @param cause Not used
 * @param fargs Function's arguments
 * @param nfargs Not used
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_left(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	ColorState *states = NULL;
	char *stripped = NULL;
	ColorState normal = color_normal;
	ColorType color_type = ColorTypeTrueColor;
	int nchars = (int)strtol(fargs[1], (char **)NULL, 10);

	if (nchars <= 0)
	{
		return;
	}

	int len = ansi_map_states_colorstate(fargs[0], &states, &stripped);

	nchars = (nchars > len) ? len : (int)utf8_offset(stripped, nchars);
	emit_colored_range(stripped, states, 0, nchars, normal, normal, color_type, buff, bufc);

	if (states)
	{
		XFREE(states);
	}

	if (stripped)
	{
		XFREE(stripped);
	}
}

/**
 * @brief fun_right: Returns last n characters in a string
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player Not used
 * @param caller Not used
 * @param cause Not used
 * @param fargs Function's arguments
 * @param nfargs Not used
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_right(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	ColorState *states = NULL;
	char *stripped = NULL;
	ColorState normal = color_normal;
	ColorType color_type = ColorTypeTrueColor;
	int nchars = (int)strtol(fargs[1], (char **)NULL, 10);

	if (nchars <= 0)
	{
		return;
	}

	int len = ansi_map_states_colorstate(fargs[0], &states, &stripped);
	int count = (int)utf8_count(stripped);
	int start = (nchars < count) ? (int)utf8_offset(stripped, count - nchars) : 0;

	emit_colored_range(stripped, states, start, len, normal, states ? states[len] : normal, color_type, buff, bufc);

	if (states)
	{
		XFREE(states);
	}

	if (stripped)
	{
		XFREE(stripped);
	}
}

/** @brief Repeats a string */
void fun_repeat(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	int times, len, i, maxtimes;
	times = (int)strtol(fargs[1], (char **)NULL, 10);

	if ((times < 1) || (fargs[0] == NULL) || (!*fargs[0]))
	{
		return;
	}
	else if (times == 1)
	{
		XSAFELBSTR(fargs[0], buff, bufc);
	}
	else
	{
		len = strlen(fargs[0]);
		maxtimes = (LBUF_SIZE - 1 - (*bufc - buff)) / len;
		maxtimes = (times > maxtimes) ? maxtimes : times;

		for (i = 0; i < maxtimes; i++)
		{
			XMEMCPY(*bufc, fargs[0], len);
			*bufc += len;
		}

		if (times > maxtimes)
		{
			XSAFESTRNCAT(buff, bufc, fargs[0], len, LBUF_SIZE);
		}
	}
}


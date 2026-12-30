/**
 * @file functions_string_border.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Text border-formatting functions (BORDER, CBORDER, RBORDER, WRAP)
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

/** @brief How to put a text in lines */
typedef struct
{
	int just;			   /*!< JUST_LEFT, JUST_RIGHT or JUST_CENTER */
	int width;			   /*!< Columns of a line, without its margins */
	int first_width;	   /*!< The same for the first line */
	int hanging;		   /*!< Spaces before all the lines but the first */
	const char *left;	   /*!< Left margin */
	const char *right;	   /*!< Right margin */
	const char *separator; /*!< Between two lines, or NULL for an end of line */
} LINES;

/**
 * @brief Cut a text in lines, between its words. The text is changed
 *
 * @param text  Text
 * @param lines How to write them
 * @param buff  Buffer of the result
 * @param bufc  Where to write next in it
 */
static void write_lines(char *text, const LINES *lines, char *buff, char **bufc)
{
	char *sl = NULL, *el = NULL, *sw = NULL, *ew = NULL, *buf = NULL;
	ColorState sl_ansi_state = color_normal, el_ansi_state = color_normal, sw_ansi_state = color_normal, ew_ansi_state = color_normal;
	int sl_pos = 0;
	int el_pos = 0, sw_pos = 0, ew_pos = 0, width = lines->first_width, nleft = 0, lead_chrs = 0, columns = 0;
	const int just = lines->just;
	size_t size = 0;
	bool first = true;

	sl = el = sw = NULL;
	ew = text;
	sl_ansi_state = el_ansi_state = color_normal;
	sw_ansi_state = ew_ansi_state = color_normal;
	sl_pos = el_pos = sw_pos = ew_pos = 0;
	ColorType color_type = ColorTypeTrueColor;

	/* Nothing more can be written once the buffer is full */
	while (*bufc - buff < LBUF_SIZE - 1)
	{
		/*
		 * Locate the next start-of-word (SW)
		 */
		for (sw = ew, sw_ansi_state = ew_ansi_state, sw_pos = ew_pos; *sw; ++sw)
		{
			switch (utf8_size(sw) > 1 ? 'x' : *sw)
			{
			case C_ANSI_ESC:
			{
				consume_ansi_sequence_state(&sw, &sw_ansi_state);
				--sw;
				continue;
			}

			case '\t':
			case '\r':
				*sw = ' ';
				++sw_pos;
				continue;
			case ' ':
				++sw_pos;
				continue;
			case BEEP_CHAR:
				continue;
			default:
				break;
			}

			break;
		}

		/*
		 * Three ways out of that loop: end-of-string (ES),
		 * end-of-line (EL), and start-of-word (SW)
		 */
		if (!*sw && sl == NULL)
		{ /* ES, and nothing left to output */
			break;
		}

		/*
		 * Decide where start-of-line (SL) was
		 */
		if (sl == NULL)
		{
			if (ew == text || ew[-1] == '\n')
			{
				/*
				 * Preserve indentation at SS or after
				 * explicit EL
				 */
				sl = ew;
				sl_ansi_state = ew_ansi_state;
				sl_pos = ew_pos;
			}
			else
			{
				/*
				 * Discard whitespace if previous line
				 * wrapped
				 */
				sl = sw;
				sl_ansi_state = sw_ansi_state;
				sl_pos = sw_pos;
			}
		}

		if (*sw == '\n')
		{ /* EL, so we have to output */
			ew = sw;
			ew_ansi_state = sw_ansi_state;
			ew_pos = sw_pos;
		}
		else
		{
			/*
			 * Locate the next end-of-word (EW)
			 */
			for (ew = sw, ew_ansi_state = sw_ansi_state, ew_pos = sw_pos; *ew; ew += size)
			{
				size = utf8_size(ew);

				switch (size > 1 ? 'x' : *ew)
				{
				case C_ANSI_ESC:
				{
					consume_ansi_sequence_state(&ew, &ew_ansi_state);
					size = 0;
					continue;
				}

				case '\r':
				case '\t':
					*ew = ' ';
					break;
				case ' ':
				case '\n':
					break;

				case BEEP_CHAR:
					continue;

				default:

					/*
					 * Break up long words
					 */
					columns = utf8_width_in(ew, size, width);

					if (ew_pos - sw_pos + columns > width)
					{
						break;
					}

					ew_pos += columns;
					continue;
				}

				break;
			}

			/*
			 * Three ways out of that loop: ES, EL, EW
			 */

			/*
			 * If it fits on the line, add it
			 */
			if (ew_pos - sl_pos <= width)
			{
				el = ew;
				el_ansi_state = ew_ansi_state;
				el_pos = ew_pos;
			}

			/*
			 * If it's just EW, not ES or EL, and the line isn't
			 * too long, keep adding words to the line
			 */
			if (*ew && *ew != '\n' && (ew_pos - sl_pos <= width))
			{
				continue;
			}

			/*
			 * So now we definitely need to output a line
			 */
		}

		/*
		 * Could be a blank line, no words fit
		 */
		if (el == NULL)
		{
			el = sw;
			el_ansi_state = sw_ansi_state;
			el_pos = sw_pos;
		}

		/*
		 * Newline if this isn't the first line
		 */
		if (!first && lines->separator)
		{
			XSAFELBSTR(lines->separator, buff, bufc);
		}
		else if (!first)
		{
			XSAFECRLF(buff, bufc);
		}

		if (!first && lines->hanging > 0)
		{
			fill_columns(buff, bufc, NULL, 0, lines->hanging);
		}

		/*
		 * Left border text
		 */
		XSAFELBSTR(lines->left, buff, bufc);

		/*
		 * Left space padding if needed
		 */
		if (just == JUST_RIGHT)
		{
			nleft = width - el_pos + sl_pos;

			if (nleft > 0)
			{
				fill_columns(buff, bufc, NULL, 0, nleft);
			}
		}
		else if (just == JUST_CENTER)
		{
			lead_chrs = (int)((width / 2) - ((el_pos - sl_pos) / 2) + .5);

			if (lead_chrs > 0)
			{
				fill_columns(buff, bufc, NULL, 0, lead_chrs);
			}
		}

		/*
		 * Restore previous ansi state
		 */
		buf = ansi_transition_colorstate(color_normal, sl_ansi_state, color_type, false);
		XSAFELBSTR(buf, buff, bufc);
		XFREE(buf);
		/*
		 * Print the words
		 */
		XSAFESTRNCAT(buff, bufc, sl, el - sl, LBUF_SIZE);
		/*
		 * Back to ansi normal
		 */
		buf = ansi_transition_colorstate(el_ansi_state, color_normal, color_type, false);
		XSAFELBSTR(buf, buff, bufc);
		XFREE(buf);

		/*
		 * Right space padding if needed
		 */
		if (just == JUST_LEFT)
		{
			nleft = width - el_pos + sl_pos;

			if (nleft > 0)
			{
				fill_columns(buff, bufc, NULL, 0, nleft);
			}
		}
		else if (just == JUST_CENTER)
		{
			nleft = width - lead_chrs - el_pos + sl_pos;

			if (nleft > 0)
			{
				fill_columns(buff, bufc, NULL, 0, nleft);
			}
		}

		/*
		 * Right border text
		 */
		XSAFELBSTR(lines->right, buff, bufc);

		/*
		 * Update pointers for the next line
		 */
		if (!*el)
		{
			/*
			 * ES, and nothing left to output
			 */
			break;
		}
		else if (*ew == '\n' && sw == ew)
		{
			/*
			 * EL already handled on this line, and no new word
			 * yet
			 */
			++ew;
			sl = el = NULL;
		}
		else if (sl == sw)
		{
			/*
			 * No new word yet
			 */
			sl = el = NULL;
		}
		else
		{
			/*
			 * ES with more to output, EL for next line, or just
			 * a full line
			 */
			sl = sw;
			sl_ansi_state = sw_ansi_state;
			sl_pos = sw_pos;
			el = ew;
			el_ansi_state = ew_ansi_state;
			el_pos = ew_pos;

			if (width != lines->width)
			{
				/* Measure this word again, for the width of the other lines */
				ew = sw;
				ew_ansi_state = sw_ansi_state;
				ew_pos = sw_pos;
				el = NULL;
			}
		}

		width = lines->width;
		first = false;
	}
}

/**
 * @brief Turn a string of words into a bordered paragraph
 *
 * BORDER, CBORDER, RBORDER border(\<words>,\<width without margins>[,\<L margin fill>[,\<R margin fill>]])
 */
void perform_border(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	LINES lines = {0};

	lines.just = Func_Mask(JUST_TYPE);

	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 2, 4, buff, bufc))
	{
		return;
	}

	if (!fargs[0] || !*fargs[0])
	{
		return;
	}

	lines.width = (int)strtol(fargs[1], (char **)NULL, 10);

	if (lines.width < 1)
	{
		lines.width = 1;
	}

	lines.first_width = lines.width;
	lines.left = (nfargs > 2) ? fargs[2] : NULL;
	lines.right = (nfargs > 3) ? fargs[3] : NULL;
	write_lines(fargs[0], &lines, buff, bufc);
}

/**
 * @brief Read a width of wrap(). Returns the one by default if there is none, or 0 if it is not valid
 *
 * @param fargs      Arguments
 * @param nfargs     How many
 * @param number     Number of the argument, from 0
 * @param by_default Value without it
 */
static int read_width(char *fargs[], int nfargs, int number, int by_default)
{
	if (nfargs <= number || !*fargs[number])
	{
		return by_default;
	}

	const long width = strtol(fargs[number], NULL, 10);

	return (width < 1 || width >= LBUF_SIZE) ? 0 : (int)width;
}

/**
 * @brief wrap(&lt;text&gt;[, &lt;width&gt;[, &lt;just&gt;[, &lt;left&gt;[, &lt;right&gt;[, &lt;hanging&gt;[, &lt;separator&gt;[, &lt;first width&gt;]]]]]]]): put a text in lines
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
void fun_wrap(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	LINES lines = {0};

	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 1, 8, buff, bufc))
	{
		return;
	}

	lines.width = read_width(fargs, nfargs, 1, 78);
	lines.first_width = read_width(fargs, nfargs, 7, lines.width);

	if (!lines.width || !lines.first_width)
	{
		XSAFELBSTR("#-1 OUT OF RANGE", buff, bufc);
		return;
	}

	switch (nfargs > 2 ? tolower((unsigned char)*fargs[2]) : 0)
	{
	case 0:
	case 'l':
		lines.just = JUST_LEFT;
		break;

	case 'r':
		lines.just = JUST_RIGHT;
		break;

	case 'c':
		lines.just = JUST_CENTER;
		break;

	default:
		XSAFELBSTR("#-1 INVALID JUSTIFICATION SPECIFIED", buff, bufc);
		return;
	}

	lines.left = (nfargs > 3) ? fargs[3] : NULL;
	lines.right = (nfargs > 4) ? fargs[4] : NULL;

	if (nfargs > 5)
	{
		const long hanging = strtol(fargs[5], NULL, 10);

		lines.hanging = (hanging < 0) ? 0 : (hanging >= LBUF_SIZE) ? LBUF_SIZE - 1 : (int)hanging;
	}

	if (nfargs > 6 && *fargs[6])
	{
		lines.separator = strcmp(fargs[6], "@@") ? fargs[6] : "";
	}

	write_lines(fargs[0], &lines, buff, bufc);
}

/**
 * @brief Read an optional argument that is a number, between two limits
 *
 * @param fargs  Arguments
 * @param nfargs How many
 * @param number Number of the argument, from 0
 * @param low    Smallest value, and the one by default
 * @param high   Largest value
 */
static int read_limited(char *fargs[], int nfargs, int number, int low, int high)
{
	const long value = (nfargs > number) ? strtol(fargs[number], NULL, 10) : low;

	return (value < low) ? low : (value > high) ? high : (int)value;
}

/**
 * @brief wrapcolumns(&lt;text&gt;, &lt;width&gt;, &lt;columns&gt;[, &lt;just&gt;[, &lt;left&gt;[, &lt;middle&gt;[, &lt;right&gt;[, &lt;order&gt;]]]]]): put a text in columns, as a newspaper
 */
void fun_wrapcolumns(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 3, 8, buff, bufc))
	{
		return;
	}

	LINES lines = {.width = read_limited(fargs, nfargs, 1, 1, LBUF_SIZE - 1), .separator = "\n"};
	const int columns = read_limited(fargs, nfargs, 2, 1, LBUF_SIZE / 2), just = (nfargs > 3) ? tolower((unsigned char)*fargs[3]) : 'l';
	const char *left = (nfargs > 4) ? fargs[4] : "", *middle = (nfargs > 5) ? fargs[5] : "", *right = (nfargs > 6) ? fargs[6] : "";
	const bool across = nfargs > 7 && strtol(fargs[7], NULL, 10);
	char *text = XMALLOC(LBUF_SIZE, "text"), *end = text, **cells = XMALLOC(LBUF_SIZE * sizeof(char *), "cells");
	int count = 0;

	lines.first_width = lines.width;
	lines.just = (just == 'r') ? JUST_RIGHT : (just == 'c') ? JUST_CENTER : JUST_LEFT;
	*text = '\0';

	if (*fargs[0])
	{
		write_lines(fargs[0], &lines, text, &end);
	}

	for (char *line = *text ? text : NULL, *next = NULL; line; line = next)
	{
		next = strchr(line, '\n');

		if (next)
		{
			*next++ = '\0';
		}

		cells[count++] = line;
	}

	const int rows = (count + columns - 1) / columns;

	for (int row = 0; row < rows; row++)
	{
		if (row)
		{
			XSAFECRLF(buff, bufc);
		}

		XSAFELBSTR(left, buff, bufc);

		/* Nothing more can be written once the buffer is full */
		for (int column = 0; column < columns && *bufc - buff < LBUF_SIZE - 1; column++)
		{
			const long cell = across ? (long)row * columns + column : (long)column * rows + row;

			if (column)
			{
				XSAFELBSTR(middle, buff, bufc);
			}

			if (cell < count)
			{
				XSAFELBSTR(cells[cell], buff, bufc);
			}
			else
			{
				fill_columns(buff, bufc, NULL, 0, lines.width);
			}
		}

		XSAFELBSTR(right, buff, bufc);
	}

	XFREE(cells);
	XFREE(text);
}

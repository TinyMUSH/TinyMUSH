/**
 * @file functions_string_align.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Column-alignment functions (ALIGN, LALIGN)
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
 * @brief A place in the text of a column
 */
typedef struct
{
	char *text;		  /*!< Pointer in the text, or NULL */
	ColorState color; /*!< Color of the text there */
	int width;		  /*!< Number of columns before it */
} ALIGN_MARK;

/**
 * @brief A column, and how much of its text is already written
 */
typedef struct
{
	int width;			   /*!< Width, or 0 once merged with another column */
	int just;			   /*!< JUST_* flags */
	bool done;			   /*!< All the text was written at least once */
	char *data;			   /*!< Whole text */
	ALIGN_MARK line_start; /*!< Start of the current line */
	ALIGN_MARK line_end;   /*!< End of the words that fit on this line */
	ALIGN_MARK word_start; /*!< Start of the last word read */
	ALIGN_MARK word_end;   /*!< End of the last word read */
} ALIGN_COLUMN;

/**
 * @brief The columns of a call to align() or lalign()
 */
typedef struct
{
	ALIGN_COLUMN *columns;
	int count;		   /*!< Number of columns */
	int done;		   /*!< Number of columns whose text was all written */
	int merge_right;   /*!< Width that the next column takes over from the previous one */
	int separator_len; /*!< Width of the separator between columns */
	const char *fill;  /*!< Character that fills the columns */
} ALIGN_LAYOUT;

/**
 * @brief Go back to the start of the text of a column
 */
static void align_rewind(ALIGN_COLUMN *column)
{
	const ALIGN_MARK nowhere = {NULL, color_normal, 0};

	column->line_start = column->line_end = column->word_start = column->word_end = nowhere;
	column->word_end.text = column->data;
}

/**
 * @brief Simplify the spaces of a text: a newline is only a line feed, tabs and lone carriage returns are spaces
 *
 * @param text Text to change. It never becomes longer.
 */
static void align_clean_text(char *text)
{
	char *out = text;

	for (; *text; text++)
	{
		if (*text == '\r' && text[1] == '\n')
		{
			continue;
		}

		*out++ = (*text == '\r' || *text == '\t') ? ' ' : *text;
	}

	*out = '\0';
}

/**
 * @brief Read the width, justification and runout of a column, such as ">10."
 *
 * @param spec Text to read
 * @param column Column to set up
 * @return NULL, or the error message
 */
static const char *align_parse_column(const char *spec, ALIGN_COLUMN *column)
{
	column->just = JUST_LEFT;

	switch (*spec)
	{
	case '>':
		column->just = JUST_RIGHT;
		spec++;
		break;

	case '-':
		column->just = JUST_CENTER;
		spec++;
		break;

	case '<':
		spec++;
		break;
	}

	for (column->width = 0; isdigit((unsigned char)*spec) && column->width < LBUF_SIZE; spec++)
	{
		column->width = column->width * 10 + (*spec - '0');
	}

	if (column->width < 1 || column->width >= LBUF_SIZE)
	{
		return "#-1 INVALID COLUMN WIDTH";
	}

	switch (*spec)
	{
	case '.':
		column->just |= JUST_REPEAT;
		spec++;
		break;

	case '`':
		column->just |= JUST_COALEFT;
		spec++;
		break;

	case '\'':
		column->just |= JUST_COARIGHT;
		spec++;
		break;
	}

	return *spec ? "#-1 INVALID ALIGN STRING" : NULL;
}

/**
 * @brief Write the fill character, within the limits of the buffer
 *
 * @param count How many columns. Nothing is written if it is negative.
 * @param layout Columns
 * @param buff   Buffer of the result
 * @param bufc   Where to write next in it
 */
static void align_fill(const ALIGN_LAYOUT *layout, int count, char *buff, char **bufc)
{
	fill_columns(buff, bufc, layout->fill, count, count);
}

/**
 * @brief The text of a column is finished: merge it with another one if it asks for it
 *
 * @param layout All the columns
 * @param i Number of the column
 */
static void align_finish_column(ALIGN_LAYOUT *layout, int i)
{
	ALIGN_COLUMN *column = &layout->columns[i];

	/* A column that repeats comes here each time it starts again */
	if (!column->done)
	{
		layout->done++;
		column->done = true;
	}

	if ((column->just & JUST_COALEFT) && i > 0)
	{
		/* The column on the left may be merged too: find the next one */
		int left = i - 1;

		while (left > 0 && layout->columns[left].width == 0)
		{
			left--;
		}

		if (layout->columns[left].width > 0)
		{
			layout->columns[left].width += layout->separator_len;
		}

		layout->columns[left].width += column->width;
		column->width = 0;
	}
	else if ((column->just & JUST_COARIGHT) && i + 1 < layout->count)
	{
		/* The next column still has its own width on this line */
		layout->merge_right = column->width;
		column->width = 0;
	}
}

/** @brief First byte of a character, or 'x' if it has several ones: a space with an accent is not a space */
static inline char first_byte(const char *text)
{
	return (text[1] & 0x80) && utf8_size(text) > 1 ? 'x' : *text;
}

/**
 * @brief Move word_start to the first word after word_end, to a newline, or to the end of the text
 */
static void align_find_word_start(ALIGN_COLUMN *column)
{
	ALIGN_MARK *mark = &column->word_start;

	for (*mark = column->word_end; *mark->text; ++mark->text)
	{
		switch (first_byte(mark->text))
		{
		case C_ANSI_ESC:
			consume_ansi_sequence_state(&mark->text, &mark->color);
			--mark->text;
			continue;

		case ' ':
			++mark->width;
			continue;

		case BEEP_CHAR:
			continue;
		}

		return;
	}
}

/**
 * @brief Move word_end to the end of the word at word_start. A word longer than the column is cut.
 *
 * @param width Width of the column on this line
 * @param column Column
 */
static void align_find_word_end(ALIGN_COLUMN *column, int width)
{
	ALIGN_MARK *mark = &column->word_end;
	size_t size;

	for (*mark = column->word_start; *mark->text; mark->text += size)
	{
		size = utf8_size(mark->text);

		switch (first_byte(mark->text))
		{
		case C_ANSI_ESC:
			consume_ansi_sequence_state(&mark->text, &mark->color);
			size = 0;
			continue;

		case ' ':
		case '\n':
			return;

		case BEEP_CHAR:
			continue;
		}

		int columns = utf8_width_in(mark->text, size, width);

		if (mark->width - column->word_start.width + columns > width)
		{
			return;
		}

		mark->width += columns;
	}
}

/**
 * @brief Find which words of a column fit on the next line, from line_start to line_end
 *
 * @param column Column to read
 * @param width Width of the column on this line
 */
static void align_find_line(ALIGN_COLUMN *column, int width)
{
	do
	{
		align_find_word_start(column);

		if (!*column->word_start.text && column->line_start.text == NULL)
		{
			/* Nothing left to write: a blank line */
			column->line_start = column->word_start;
			break;
		}

		if (column->line_start.text == NULL)
		{
			/* Keep the spaces that start the text or follow a newline, not those where a line was cut */
			bool indented = column->word_end.text == column->data || column->word_end.text[-1] == '\n';
			column->line_start = indented ? column->word_end : column->word_start;
		}

		if (*column->word_start.text == '\n')
		{
			column->word_end = column->word_start;
			break;
		}

		align_find_word_end(column, width);

		if (column->word_end.width - column->line_start.width > width)
		{
			break;
		}

		/* It fits: look for another word */
		column->line_end = column->word_end;
	} while (*column->word_end.text);

	if (column->line_end.text == NULL)
	{
		/* A blank line, or no word fits: write the spaces that fit */
		ALIGN_MARK *mark = &column->line_end;
		*mark = column->line_start;

		while (mark->text < column->word_start.text && mark->width - column->line_start.width < width)
		{
			if (*mark->text == C_ANSI_ESC)
			{
				consume_ansi_sequence_state(&mark->text, &mark->color);
				continue;
			}

			if (*mark->text != BEEP_CHAR)
			{
				++mark->width;
			}

			++mark->text;
		}
	}
}

/**
 * @brief Write the current line of a column, with its colors and justification
 *
 * @param layout All the columns
 * @param i Number of the column
 * @param width Width of the column on this line
 * @param buff Buffer of the result
 * @param bufc Where to write next in it
 */
static void align_print_line(const ALIGN_LAYOUT *layout, int i, int width, char *buff, char **bufc)
{
	const ALIGN_COLUMN *column = &layout->columns[i];
	const ALIGN_MARK *start = &column->line_start, *end = &column->line_end;
	int length = end->width - start->width;
	int before = 0;

	if (column->just & JUST_RIGHT)
	{
		before = width - length;
	}
	else if (column->just & JUST_CENTER)
	{
		before = (int)((width / 2) - (length / 2) + .5);
	}

	align_fill(layout, before, buff, bufc);

	char *color = ansi_transition_colorstate(color_normal, start->color, ColorTypeTrueColor, false);
	XSAFELBSTR(color, buff, bufc);
	XFREE(color);
	XSAFESTRNCAT(buff, bufc, start->text, end->text - start->text, LBUF_SIZE);
	color = ansi_transition_colorstate(end->color, color_normal, ColorTypeTrueColor, false);
	XSAFELBSTR(color, buff, bufc);
	XFREE(color);

	if (!(column->just & JUST_RIGHT))
	{
		align_fill(layout, width - before - length, buff, bufc);
	}
}

/**
 * @brief Prepare the line that follows the one just written
 *
 * @param layout All the columns
 * @param i Number of the column
 */
static void align_next_line(ALIGN_LAYOUT *layout, int i)
{
	ALIGN_COLUMN *column = &layout->columns[i];

	if (!*column->line_end.text || !*column->word_start.text)
	{
		/* Nothing is left, or only spaces */
		align_finish_column(layout, i);

		if (column->just & JUST_REPEAT)
		{
			align_rewind(column);
		}
	}
	else if (*column->word_end.text == '\n' && column->word_start.text == column->word_end.text)
	{
		/* This newline is done, and there is no new word yet */
		++column->word_end.text;
		column->line_start.text = column->line_end.text = NULL;
	}
	else if (column->line_start.text == column->word_start.text)
	{
		/* No new word yet */
		column->line_start.text = column->line_end.text = NULL;
	}
	else
	{
		/* The last word did not fit: it starts the next line */
		column->line_start = column->word_start;
		column->line_end = column->word_end;
	}
}

/**
 * @brief Write one line of a column
 *
 * @param layout All the columns
 * @param i Number of the column, which must not be merged
 * @param buff Buffer of the result
 * @param bufc Where to write next in it
 */
static void align_write_column(ALIGN_LAYOUT *layout, int i, char *buff, char **bufc)
{
	ALIGN_COLUMN *column = &layout->columns[i];
	int width = column->width; /* On this line, even if a column is merged with it now */

	if (layout->merge_right)
	{
		/* At the first column, there is nothing on its left: the last column of the previous row was the one merged */
		if (i > 0)
		{
			column->width += layout->merge_right + layout->separator_len;
		}

		layout->merge_right = 0;
	}

	if (column->done && !(column->just & JUST_REPEAT))
	{
		align_fill(layout, width, buff, bufc);
		return;
	}

	align_find_line(column, width);
	align_print_line(layout, i, width, buff, bufc);
	align_next_line(layout, i);
}

/**
 * @brief Write columns of text side by side, each one wrapped in its own width
 *
 * @param n_cols Number of columns
 * @param raw_colstrs Width, justification and runout of each column
 * @param data Text of each column, changed by align_clean_text()
 * @param fillc Character that fills the columns
 * @param col_sep Separator between columns
 * @param row_sep Separator between rows
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player Object that runs it
 * @param cause  Object that started everything
 */
static void perform_align(int n_cols, char **raw_colstrs, char **data, const char *fillc, Delim col_sep, Delim row_sep, char *buff, char **bufc, dbref player, dbref cause)
{
	ALIGN_LAYOUT layout = {NULL, n_cols, 0, 0, utf8_is_ascii(col_sep.str) ? (int)col_sep.len : ansi_strip_ansi_columns(col_sep.str), fillc};
	char *start = *bufc;

	layout.columns = (ALIGN_COLUMN *)XCALLOC(n_cols, sizeof(ALIGN_COLUMN), "layout.columns");

	for (int i = 0; i < n_cols; i++)
	{
		const char *error = align_parse_column(raw_colstrs[i], &layout.columns[i]);

		if (error)
		{
			XSAFELBSTR(error, buff, bufc);
			XFREE(layout.columns);
			return;
		}

		align_clean_text(data[i]);
		layout.columns[i].data = data[i];
		align_rewind(&layout.columns[i]);
	}

	/* Nothing more can be shown when the buffer is full */
	while (layout.done < n_cols && *bufc - buff < LBUF_SIZE - 1)
	{
		if (*bufc != start)
		{
			print_separator(&row_sep, buff, bufc);
		}

		char *row = *bufc;

		for (int i = 0; i < n_cols; i++)
		{
			if (layout.columns[i].width == 0)
			{
				continue;
			}

			if (*bufc != row)
			{
				print_separator(&col_sep, buff, bufc);
			}

			align_write_column(&layout, i, buff, bufc);
		}
	}

	XFREE(layout.columns);
}

/** @brief align(\<widths>,\<text>[,...][,\<filler>[,\<column separator>[,\<row separator>]]]): texts in columns */
void fun_align(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	char **raw_colstrs;
	int n_cols;
	Delim filler, col_sep, row_sep;

	if (nfargs < 2)
	{
		XSAFELBSTR("#-1 FUNCTION (ALIGN) EXPECTS AT LEAST 2 ARGUMENTS", buff, bufc);
		return;
	}

	/*
	 * We need to know how many columns we have, so we know where the
	 * column arguments stop and where the optional arguments start.
	 */
	n_cols = list2arr(&raw_colstrs, LBUF_SIZE / 2, fargs[0], &SPACE_DELIM);

	if (nfargs < n_cols + 1)
	{
		XSAFELBSTR("#-1 NOT ENOUGH COLUMNS FOR ALIGN", buff, bufc);
		XFREE(raw_colstrs);
		return;
	}

	if (nfargs > n_cols + 4)
	{
		XSAFELBSTR("#-1 TOO MANY COLUMNS FOR ALIGN", buff, bufc);
		XFREE(raw_colstrs);
		return;
	}

	if (!delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, n_cols + 2, &filler, DELIM_CHARACTER))
	{
		XFREE(raw_colstrs);
		return;
	}

	if (!delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, n_cols + 3, &(col_sep), DELIM_STRING | DELIM_NULL | DELIM_CRLF))
	{
		XFREE(raw_colstrs);
		return;
	}

	if (!delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, n_cols + 4, &(row_sep), DELIM_STRING | DELIM_NULL | DELIM_CRLF))
	{
		XFREE(raw_colstrs);
		return;
	}

	if (nfargs < n_cols + 4)
	{
		row_sep.str[0] = '\r';
	}

	perform_align(n_cols, raw_colstrs, fargs + 1, filler.str, col_sep, row_sep, buff, bufc, player, cause);
	XFREE(raw_colstrs);
}

/**
 * @brief lalign(\<widths>,\<texts>[,\<separator>[,\<filler>[,\<column separator>[,\<row separator>]]]]): as align(),
 * with the texts in a list
 */
void fun_lalign(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	char **raw_colstrs, **data;
	int n_cols, n_data;
	Delim isep, filler, col_sep, row_sep;

	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 2, 6, buff, bufc))
	{
		return;
	}

	n_cols = list2arr(&raw_colstrs, LBUF_SIZE / 2, fargs[0], &SPACE_DELIM);

	if (!delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 3, &isep, DELIM_STRING))
	{
		XFREE(raw_colstrs);
		return;
	}

	n_data = list2arr(&data, LBUF_SIZE / 2, fargs[1], &isep);

	if (n_cols > n_data)
	{
		XSAFELBSTR("#-1 NOT ENOUGH COLUMNS FOR LALIGN", buff, bufc);
		XFREE(raw_colstrs);
		XFREE(data);
		return;
	}

	if (n_cols < n_data)
	{
		XSAFELBSTR("#-1 TOO MANY COLUMNS FOR LALIGN", buff, bufc);
		XFREE(raw_colstrs);
		XFREE(data);
		return;
	}

	if (!delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 4, &filler, DELIM_CHARACTER))
	{
		XFREE(raw_colstrs);
		XFREE(data);
		return;
	}

	if (!delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 5, &(col_sep), DELIM_STRING | DELIM_NULL | DELIM_CRLF))
	{
		XFREE(raw_colstrs);
		XFREE(data);
		return;
	}

	if (!delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 6, &(row_sep), DELIM_STRING | DELIM_NULL | DELIM_CRLF))
	{
		XFREE(raw_colstrs);
		XFREE(data);
		return;
	}

	if (nfargs < 6)
	{
		row_sep.str[0] = '\r';
	}

	perform_align(n_cols, raw_colstrs, data, filler.str, col_sep, row_sep, buff, bufc, player, cause);
	XFREE(raw_colstrs);
	XFREE(data);
}

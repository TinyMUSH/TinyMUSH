
/**
 * @file functions_string.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief String manipulation built-ins: core string operations, case handling, comparison, and utility functions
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

static const ColorState color_none = {0};

/**
 * @brief Just eat the contents of the string. Handy for those times when
 *        you've output a bunch of junk in a function call and just want to
 *        dispose of the output (like if you've done an iter() that just did
 *        a bunch of side-effects, and now you have bunches of spaces you need
 *        to get rid of.
 *
 * @param buff Not used
 * @param bufc Not used
 * @param player Not used
 * @param caller Not used
 * @param cause Not used
 * @param fargs Not used
 * @param nfargs Not used
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_null(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
}

/**
 * @brief Squash occurrences of a given character down to 1. We do this
 *        both on leading and trailing chars, as well as internal ones; if the
 *        player wants to trim off the leading and trailing as well, they can
 *        always call trim().
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player DBref of player
 * @param caller DBref of caller
 * @param cause DBref of cause
 * @param fargs Function's arguments
 * @param nfargs Number of function's arguments
 * @param cargs Command's arguments
 * @param ncargs Nomber of command's arguments
 */
void fun_squish(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	char *tp = NULL, *bp = NULL;
	Delim isep;

	if (nfargs == 0)
	{
		return;
	}

	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 1, 2, buff, bufc))
	{
		return;
	}

	if (!delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 2, &isep, DELIM_CHARACTER))
	{
		return;
	}

	bp = tp = fargs[0];

	while (*tp)
	{
		/**
		 * Move over and copy the non-sep characters
		 *
		 */
		while (*tp && strncmp(tp, isep.str, isep.len))
		{
			if (*tp == C_ANSI_ESC)
			{
				char *esc_start = tp;
				skip_esccode(&tp);
				size_t esc_len = (size_t)(tp - esc_start);
				memmove(bp, esc_start, esc_len);
				bp += esc_len;
			}
			else
			{
				*bp++ = *tp++;
			}
		}

		/**
		 * If we've reached the end of the string, leave the loop.
		 *
		 */
		if (!*tp)
		{
			break;
		}

		/**
		 * Otherwise, we've hit a sep char. Move over it, and then
		 * move on to the next non-separator. Note that we're
		 * overwriting our own string as we do this. However, the
		 * other pointer will always be ahead of our current copy
		 * pointer.
		 *
		 */
		XMEMMOVE(bp, tp, isep.len);
		bp += isep.len;
		tp += isep.len;

		while (*tp && !strncmp(tp, isep.str, isep.len))
		{
			tp += isep.len;
		}
	}

	/**
	 * Must terminate the string
	 *
	 */
	*bp = '\0';
	XSAFELBSTR(fargs[0], buff, bufc);
}

/**
 * @brief Trim off unwanted white space.
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player DBref of player
 * @param caller DBref of caller
 * @param cause DBref of cause
 * @param fargs Function's arguments
 * @param nfargs Number of function's arguments
 * @param cargs Command's arguments
 * @param ncargs Nomber of command's arguments
 */
void fun_trim(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	char *p = NULL, *q = NULL, *endchar = NULL, *ep = NULL;
	int trim = 0;
	COLORED_TEXT colored;
	Delim isep;

	if (nfargs == 0)
	{
		return;
	}

	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 1, 3, buff, bufc))
	{
		return;
	}

	if (!delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 3, &isep, DELIM_STRING))
	{
		return;
	}

	if (nfargs >= 2)
	{
		switch (tolower(*fargs[1]))
		{
		case 'l':
			trim = TRIM_L;
			break;

		case 'r':
			trim = TRIM_R;
			break;

		default:
			trim = TRIM_L | TRIM_R;
			break;
		}
	}
	else
	{
		trim = TRIM_L | TRIM_R;
	}

	read_colored_text(&colored, fargs[0]);
	p = colored.text;

	/**
	 * Single-character delimiters are easy.
	 *
	 */
	if (isep.len == 1)
	{
		if (trim & TRIM_L)
		{
			while (*p == isep.str[0])
			{
				p++;
			}
		}

		if (trim & TRIM_R)
		{
			q = endchar = p;

			while (*q != '\0')
			{
				if (*q++ != isep.str[0])
				{
					endchar = q;
				}
			}

			*endchar = '\0';
		}

		print_colored_part(&colored, p, strlen(p), buff, bufc);
		free_colored_text(&colored);
		return;
	}

	/**
	 * Multi-character delimiters take more work.
	 *
	 */
	ep = p + strlen(p) - 1; /*!< last char in string */

	if (trim & TRIM_L)
	{
		while (!strncmp(p, isep.str, isep.len) && (p <= ep))
		{
			p = p + isep.len;
		}

		if (p > ep)
		{
			free_colored_text(&colored);
			return;
		}
	}

	if (trim & TRIM_R)
	{
		q = endchar = p;

		while (q <= ep)
		{
			if (!strncmp(q, isep.str, isep.len))
			{
				q = q + isep.len;
			}
			else
			{
				q++;
				endchar = q;
			}
		}

		*endchar = '\0';
	}

	print_colored_part(&colored, p, strlen(p), buff, bufc);
	free_colored_text(&colored);
}

/*
 * ---------------------------------------------------------------------------
 * fun_lcstr, fun_ucstr, fun_capstr: Lowercase, uppercase, or capitalize str.
 */

/**
 * @brief Copy a text in another case, with its colors
 *
 * @param buff  Output buffer
 * @param bufc  Output buffer tracker
 * @param text  Text
 * @param upper true for upper case, false for lower case
 */
static void change_case(char *buff, char **bufc, char *text, bool upper)
{
	char *ap = *bufc;

	if (utf8_is_ascii(text))
	{
		XSAFELBSTR(text, buff, bufc);

		while (*ap)
		{
			if (*ap == C_ANSI_ESC)
			{
				skip_esccode(&ap);
			}
			else
			{
				*ap = upper ? toupper(*ap) : tolower(*ap);
				ap++;
			}
		}

		return;
	}

	/* A letter can be longer in the other case */
	while (*text)
	{
		const char *next = text;
		char out[5] = "";

		if (*text == C_ANSI_ESC)
		{
			char *end = text;

			skip_esccode(&end);
			XSAFESTRNCAT(buff, bufc, text, end - text, LBUF_SIZE);
			text = end;
			continue;
		}

		utf8_change_case(&next, upper, out);
		XSAFELBSTR(out, buff, bufc);
		text = (char *)next;
	}
}

/**
 * @brief Lowercase string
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
void fun_lcstr(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	change_case(buff, bufc, fargs[0], false);
}

/**
 * @brief Uppercase string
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
void fun_ucstr(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	change_case(buff, bufc, fargs[0], true);
}

/**
 * @brief Capitalize string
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
void fun_capstr(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	char *ap = *bufc;

	XSAFELBSTR(fargs[0], buff, bufc);

	while (*ap == C_ANSI_ESC)
	{
		skip_esccode(&ap);
	}

	utf8_capitalize(ap, bufc, LBUF_SIZE - 1 - (*bufc - buff));
}

/**
 * @brief If the line ends with CRLF, CR, or LF, chop it off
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
void fun_chomp(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	char *bb_p = *bufc;

	XSAFELBSTR(fargs[0], buff, bufc);

	if (*bufc != bb_p && (*bufc)[-1] == '\n')
	{
		(*bufc)--;
	}

	if (*bufc != bb_p && (*bufc)[-1] == '\r')
	{
		(*bufc)--;
	}
}

/**
 * @brief Exact-string compare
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
void fun_comp(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	int x = utf8_order(fargs[0], fargs[1], false);

	if (x > 0)
	{
		XSAFELBCHR('1', buff, bufc);
	}
	else if (x < 0)
	{
		XSAFELBSTR("-1", buff, bufc);
	}
	else
	{
		XSAFELBCHR('0', buff, bufc);
	}
}

/**
 * @brief non-case-sensitive string compare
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
void fun_streq(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	XSAFEBOOL(buff, bufc, !string_compare(fargs[0], fargs[1]));
}

/**
 * @brief wildcard string compare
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
void fun_strmatch(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	/**
	 * Check if we match the whole string.  If so, return 1
	 *
	 */
	XSAFEBOOL(buff, bufc, quick_wild(fargs[1], fargs[0]));
}

/**
 * @brief Edit text.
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
void fun_edit(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	char *tstr = NULL;

	edit_string(fargs[0], &tstr, fargs[1], fargs[2], player, cause);
	XSAFELBSTR(tstr, buff, bufc);
	XFREE(tstr);
}

/**
 * @brief Given two strings and a character, merge the two strings by
 *        replacing characters in string1 that are the same as the given
 *        character by the corresponding character in string2 (by position).
 *        The strings must be of the same length.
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
void fun_merge(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	char *str = NULL, *rep = NULL, *wanted = NULL;
	size_t str_size = 0, rep_size = 0;

	/**
	 * do length checks first
	 *
	 */
	if (utf8_count(fargs[0]) != utf8_count(fargs[1]))
	{
		XSAFELBSTR("#-1 STRING LENGTHS MUST BE EQUAL", buff, bufc);
		return;
	}

	if (utf8_count(fargs[2]) > 1)
	{
		XSAFELBSTR("#-1 TOO MANY CHARACTERS", buff, bufc);
		return;
	}

	/**
	 * find the character to look for. null character is considered a space
	 *
	 */
	wanted = *fargs[2] ? fargs[2] : " ";

	/**
	 * walk strings, copy from the appropriate string
	 *
	 */
	for (str = fargs[0], rep = fargs[1]; *str && *rep; str += str_size, rep += rep_size)
	{
		str_size = utf8_size(str);
		rep_size = utf8_size(rep);

		if (str_size == strlen(wanted) && !strncmp(str, wanted, str_size))
		{
			XSAFESTRNCAT(buff, bufc, rep, rep_size, LBUF_SIZE);
		}
		else
		{
			XSAFESTRNCAT(buff, bufc, str, str_size, LBUF_SIZE);
		}
	}
}

/**
 * @brief Reverse the bytes of a part of a text, each one with its color
 *
 * @param text   Text, without colors
 * @param states Color of each byte
 * @param start  First byte
 * @param end    After the last byte
 */
static void reverse_bytes(char *text, ColorState *states, int start, int end)
{
	for (int i = start, j = end - 1; i < j; i++, j--)
	{
		ColorState state = states[i];
		char c = text[i];

		states[i] = states[j];
		text[i] = text[j];
		states[j] = state;
		text[j] = c;
	}
}

/** @brief Reverse a string */
void fun_reverse(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	ColorState *states = NULL;
	char *stripped = NULL;

	if (!fargs[0] || !*fargs[0])
	{
		return;
	}

	int len = ansi_map_states_colorstate(fargs[0], &states, &stripped);

	/* The bytes of a character are reversed twice: they stay in order */
	for (int i = 0, size; i < len; i += size)
	{
		size = (int)utf8_size(stripped + i);
		reverse_bytes(stripped, states, i, i + size);
	}

	reverse_bytes(stripped, states, 0, len);

	emit_colored_range(stripped, states, 0, len, color_normal, color_normal, ColorTypeTrueColor, buff, bufc);
	XFREE(states);
	XFREE(stripped);
}

/** @brief mid(\<text>,\<start>,\<length>): a part of a text. mid(foobar,2,3) returns oba */
void fun_mid(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	ColorState *states = NULL;
	char *stripped = NULL;
	ColorState normal = color_normal;
	ColorType color_type = ColorTypeTrueColor;
	int start = (int)strtol(fargs[1], (char **)NULL, 10);
	int nchars = (int)strtol(fargs[2], (char **)NULL, 10);

	if (nchars <= 0)
	{
		return;
	}

	int len = ansi_map_states_colorstate(fargs[0], &states, &stripped);

	if (start < 0)
	{
		nchars += start;
		start = 0;
	}

	if (nchars <= 0 || start >= len)
	{
		goto cleanup_mid;
	}

	start = (int)utf8_offset(stripped, start);
	int end = start + (int)utf8_offset(stripped + start, nchars);

	emit_colored_range(stripped, states, start, end, normal, normal, color_type, buff, bufc);

cleanup_mid:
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
 * @brief Takes a string and a second argument
 *
 * If the second argument is 0 or s, control characters are converted to spaces. If it's 1 or p, they're converted to
 * percent substitutions.
 */
void fun_translate(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{

	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 1, 2, buff, bufc))
	{
		return;
	}

	/*
	 * Strictly speaking, we're just checking the first char
	 */

	if (nfargs > 1 && (fargs[1][0] == 's' || fargs[1][0] == '0'))
	{
		char *s = translate_string_ansi(fargs[0], 0);
		XSAFELBSTR(s, buff, bufc);
		XFREE(s);
	}
	else if (nfargs > 1 && fargs[1][0] == 'p')
	{
		char *s = translate_string_ansi(fargs[0], 1);
		XSAFELBSTR(s, buff, bufc);
		XFREE(s);
	}
	else
	{
		char *s = translate_string_ansi(fargs[0], 1);
		XSAFELBSTR(s, buff, bufc);
		XFREE(s);
	}
}

/** @brief cat(\<text>[,...]): the texts with a space between them */
void fun_cat(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	int i;
	XSAFELBSTR(fargs[0], buff, bufc);

	for (i = 1; i < nfargs; i++)
	{
		XSAFELBCHR(' ', buff, bufc);
		XSAFELBSTR(fargs[i], buff, bufc);
	}
}

/** @brief strcat(\<text>[,...]): the texts one after the other */
void fun_strcat(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	int i;
	XSAFELBSTR(fargs[0], buff, bufc);

	for (i = 1; i < nfargs; i++)
	{
		XSAFELBSTR(fargs[i], buff, bufc);
	}
}

/** @brief join(\<separator>,\<text>[,...]): the texts that are not empty, with a separator between them */
void fun_join(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	Delim osep;
	char *bb_p;
	int i;

	if (nfargs < 1)
	{
		return;
	}

	if (!delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 1, &osep, DELIM_STRING | DELIM_NULL | DELIM_CRLF))
	{
		return;
	}

	bb_p = *bufc;

	for (i = 1; i < nfargs; i++)
	{
		if (*fargs[i])
		{
			if (*bufc != bb_p)
			{
				print_separator(&osep, buff, bufc);
			}

			XSAFELBSTR(fargs[i], buff, bufc);
		}
	}
}

/** @brief strlen(\<text>): number of characters, without the colors */
void fun_strlen(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	XSAFELTOS(buff, bufc, ansi_strip_ansi_len(fargs[0]), LBUF_SIZE);
}

/** @brief delete(\<text>,\<first>,\<count>): the text without some of its characters */
void fun_delete(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	ColorState *states = NULL;
	char *stripped = NULL;
	ColorState normal = color_normal;
	ColorType color_type = ColorTypeTrueColor;
	int start = (int)strtol(fargs[1], (char **)NULL, 10);
	int nchars = (int)strtol(fargs[2], (char **)NULL, 10);

	if ((nchars <= 0) || ((long)start + nchars <= 0))
	{
		XSAFELBSTR(fargs[0], buff, bufc);
		return;
	}

	int len = ansi_map_states_colorstate(fargs[0], &states, &stripped);

	int start_idx = (start < 0) ? 0 : start;
	if (start_idx > len)
	{
		start_idx = len;
	}

	int delete_len = (start < 0) ? start + nchars : nchars;
	if (delete_len < 0)
	{
		delete_len = 0;
	}

	start_idx = (int)utf8_offset(stripped, start_idx);
	int end_idx = start_idx + (int)utf8_offset(stripped + start_idx, delete_len);

	emit_colored_range(stripped, states, 0, start_idx, normal, states ? states[start_idx] : normal, color_type, buff, bufc);
	emit_colored_range(stripped, states, end_idx, len, states ? states[start_idx] : normal, normal, color_type, buff, bufc);

	if (states)
	{
		XFREE(states);
	}

	if (stripped)
	{
		XFREE(stripped);
	}
}

/** @brief lit(\<text>): the text, not evaluated */
void fun_lit(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	/*
	 * Just returns the argument, literally
	 */
	XSAFELBSTR(fargs[0], buff, bufc);
}

/** @brief art(\<word>): the article of an English word, `a` or `an` */
void fun_art(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	/*
	 * checks a word and returns the appropriate article, "a" or "an"
	 */
	char *s = fargs[0];
	char c;

	while (*s && (isspace(*s) || iscntrl(*s)))
	{
		if (*s == C_ANSI_ESC)
		{
			skip_esccode(&s);
		}
		else
		{
			++s;
		}
	}

	c = utf8_base_letter(s);

	if (c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u')
	{
		XSAFESTRNCAT(buff, bufc, "an", 2, LBUF_SIZE);
	}
	else
	{
		XSAFELBCHR('a', buff, bufc);
	}
}

/** @brief alphamax(\<text>[,...]): the last text in alphabetical order */
void fun_alphamax(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	char *amax, *plain;
	int i = 1;

	if (!fargs[0])
	{
		XSAFELBSTR("#-1 TOO FEW ARGUMENTS", buff, bufc);
		return;
	}
	else
	{
		amax = fargs[0];
		plain = ansi_strip_ansi(amax);
	}

	while ((i < nfargs) && fargs[i])
	{
		char *other = ansi_strip_ansi(fargs[i]);

		if (utf8_order(plain, other, false) > 0)
		{
			XFREE(other);
		}
		else
		{
			XFREE(plain);
			plain = other;
			amax = fargs[i];
		}

		i++;
	}

	XSAFELBSTR(amax, buff, bufc);
	XFREE(plain);
}

/** @brief alphamin(\<text>[,...]): the first text in alphabetical order */
void fun_alphamin(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	char *amin, *plain;
	int i = 1;

	if (!fargs[0])
	{
		XSAFELBSTR("#-1 TOO FEW ARGUMENTS", buff, bufc);
		return;
	}
	else
	{
		amin = fargs[0];
		plain = ansi_strip_ansi(amin);
	}

	while ((i < nfargs) && fargs[i])
	{
		char *other = ansi_strip_ansi(fargs[i]);

		if (utf8_order(plain, other, false) < 0)
		{
			XFREE(other);
		}
		else
		{
			XFREE(plain);
			plain = other;
			amin = fargs[i];
		}

		i++;
	}

	XSAFELBSTR(amin, buff, bufc);
	XFREE(plain);
}

/** @brief valid(\<type>,\<text>): can this text be the name of an object, an attribute, a player...? */
void fun_valid(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	/*
	 * Checks to see if a given <something> is valid as a parameter of a
	 * given type (such as an object name).
	 */
	if (!fargs[0] || !*fargs[0] || !fargs[1] || !*fargs[1])
	{
		XSAFELBCHR('0', buff, bufc);
	}
	else if (!strcasecmp(fargs[0], "name"))
	{
		XSAFEBOOL(buff, bufc, ok_name(fargs[1]));
	}
	else if (!strcasecmp(fargs[0], "attrname"))
	{
		XSAFEBOOL(buff, bufc, ok_attr_name(fargs[1]));
	}
	else if (!strcasecmp(fargs[0], "playername"))
	{
		XSAFEBOOL(buff, bufc, (ok_player_name(fargs[1]) && badname_check(fargs[1])));
	}
	else if (!strcasecmp(fargs[0], "timezone"))
	{
		XSAFEBOOL(buff, bufc, zone_is_valid(fargs[1]));
	}
	else
	{
		XSAFENOTHING(buff, bufc);
	}
}

/** @brief beep(): the character that makes a terminal ring */
void fun_beep(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	XSAFELBCHR(BEEP_CHAR, buff, bufc);
}

/** @brief Text of the attribute that \<object>/\<attribute> names, if the player can read it. To release with XFREE() */
static char *named_attribute(dbref player, char *name)
{
	dbref thing = NOTHING, aowner = NOTHING;
	int atr = NOTHING, aflags = 0, alen = 0;
	char *text = NULL;

	if (strchr(name, '/') && parse_attrib(player, name, &thing, &atr, 0) && atr != NOTHING)
	{
		ATTR *ap = atr_num(atr);

		text = atr_pget(thing, atr, &aowner, &aflags, &alen);

		if (!ap || !See_attr(player, thing, ap, aowner, aflags))
		{
			XFREE(text);
			text = NULL;
		}
	}

	return text;
}

/**
 * @brief parenmatch(\<text>): give a color to each pair of brackets, by depth. Those that are alone are red
 *
 * The text is not evaluated. Without brackets, it can be the name of an attribute.
 */
void fun_parenmatch(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	static const char *const colors[] = {"\033[32m", "\033[33m", "\033[34m", "\033[35m", "\033[36m", "\033[37m"};
	const char *const openers = "([{", *const closers = ")]}";
	char *attribute = strpbrk(fargs[0], "([{)]}") ? NULL : named_attribute(player, fargs[0]);
	const char *const text = attribute ? attribute : fargs[0];
	const size_t length = strlen(text);
	int *depths = (int *)XCALLOC(length + 1, sizeof(int), "depths"); /* From 1. 0 is no bracket, or one that is alone */
	size_t *open = (size_t *)XCALLOC(length + 1, sizeof(size_t), "open");
	int count = 0;

	for (size_t i = 0; i < length; i++)
	{
		const char *closer = strchr(closers, text[i]);

		if (strchr(openers, text[i]))
		{
			open[count++] = i;
		}
		else if (closer)
		{
			int match = count - 1;

			while (match >= 0 && text[open[match]] != openers[closer - closers])
			{
				match--;
			}

			/* Those that were opened after it are alone */
			if (match >= 0)
			{
				count = match;
				depths[open[match]] = depths[i] = match + 1;
			}
		}
	}

	for (size_t i = 0; i < length; i++)
	{
		const bool bracket = strchr(openers, text[i]) || strchr(closers, text[i]);

		/* No color rather than half of its code, when the answer is almost full */
		if (bracket && *bufc - buff < LBUF_SIZE - 16)
		{
			XSAFELBSTR(depths[i] ? colors[(depths[i] - 1) % 6] : "\033[31m", buff, bufc);
			XSAFELBCHR(text[i], buff, bufc);
			XSAFELBSTR(C_ANSI_NORMAL_SEQ, buff, bufc);
		}
		else
		{
			XSAFELBCHR(text[i], buff, bufc);
		}
	}

	XFREE(open);
	XFREE(depths);
	XFREE(attribute);
}

/** @brief brackets(\<text>): how many [ ] ( ) { } */
void fun_brackets(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	static const char kinds[] = "[](){}";
	int counts[sizeof(kinds)] = {0};

	(void)player;
	(void)caller;
	(void)cause;
	(void)nfargs;
	(void)cargs;
	(void)ncargs;

	for (const char *text = fargs[0]; *text; text++)
	{
		const char *kind = strchr(kinds, *text);

		if (kind)
		{
			counts[kind - kinds]++;
		}
	}

	XSAFESPRINTF(buff, bufc, "%d %d %d %d %d %d", counts[0], counts[1], counts[2], counts[3], counts[4], counts[5]);
}

/** @brief decompose(\<text>): the softcode that gives this text once it is evaluated */
void fun_decompose(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	char *code = translate_string_ansi(fargs[0], 1);
	size_t length = strlen(code);

	(void)player;
	(void)caller;
	(void)cause;
	(void)nfargs;
	(void)cargs;
	(void)ncargs;

	/* The evaluator removes a space at the start, and one at the end */
	const bool first = *code == ' ', last = length > 1 && code[length - 1] == ' ';

	if (last)
	{
		code[length - 1] = '\0';
	}

	XSAFELBSTR(first ? "%b" : "", buff, bufc);
	XSAFELBSTR(code + first, buff, bufc);
	XSAFELBSTR(last ? "%b" : "", buff, bufc);
	XFREE(code);
}

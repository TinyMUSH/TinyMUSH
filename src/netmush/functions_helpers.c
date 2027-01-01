/**
 * @file functions_helpers.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Shared utilities for built-in functions: delimiter handling, coercion, and validation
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

#include <stdbool.h>
#include <string.h>
#include <time.h>

/*
 * ---------------------------------------------------------------------------
 * Trim off leading and trailing spaces if the separator char is a space
 */

/**
 * @brief Trim off leading and trailing spaces if the separator char is a space
 *
 * @param str String to trim
 * @param sep Separator char
 * @return char* Trimmed string
 */
char *trim_space_sep(char *str, const Delim *sep)
{
	char *p;

	if ((sep->len > 1) || (sep->str[0] != ' ') || !*str)
	{
		return str;
	}

	while (*str == ' ')
	{
		str++;
	}

	for (p = str; *p; p++)
	{
		// Skip to end of string
	}

	for (p--; *p == ' ' && p > str; p--)
	{
		// Back up over spaces
	}

	p++;
	*p = '\0';
	return str;
}

/**
 * @brief Point at start of next token in string.
 *
 * @param str String with tokens
 * @param sep Token separators
 * @return char* Pointer to next token
 */
char *next_token(char *str, const Delim *sep)
{
	char *p;

	if (sep->len == 1)
	{
		while (*str == C_ANSI_ESC)
		{
			skip_esccode(&str);
		}

		while (*str && (*str != sep->str[0]))
		{
			++str;

			while (*str == C_ANSI_ESC)
			{
				skip_esccode(&str);
			}
		}

		if (!*str)
		{
			return NULL;
		}

		++str;

		if (sep->str[0] == ' ')
		{
			while (*str == ' ')
			{
				++str;
			}
		}
	}
	else
	{
		if ((p = strstr(str, sep->str)) == NULL)
		{
			return NULL;
		}

		str = p + sep->len;
	}

	return str;
}

/**
 * @brief Get next token from string as null-term string.
 *        String is destructively modified.
 *
 * @param sp String with tokens
 * @param sep Token separators
 * @return char* Token
 */
char *split_token(char **sp, const Delim *sep)
{
	char *str, *save, *p;
	save = str = *sp;

	if (!str)
	{
		*sp = NULL;
		return NULL;
	}

	if (sep->len == 1)
	{
		while (*str == C_ANSI_ESC)
		{
			skip_esccode(&str);
		}

		while (*str && (*str != sep->str[0]))
		{
			++str;

			while (*str == C_ANSI_ESC)
			{
				skip_esccode(&str);
			}
		}

		if (*str)
		{
			*str++ = '\0';

			if (sep->str[0] == ' ')
			{
				while (*str == ' ')
				{
					++str;
				}
			}
		}
		else
		{
			str = NULL;
		}
	}
	else
	{
		if ((p = strstr(str, sep->str)) != NULL)
		{
			*p = '\0';
			str = p + sep->len;
		}
		else
		{
			str = NULL;
		}
	}

	*sp = str;
	return save;
}

/**
 * @brief Point at start of next token, tracking full ColorState (TrueColor/XTerm/ANSI).
 *
 * Mirrors next_token_ansi but preserves the complete ColorState instead of packing it
 * down to 16-color ANSI. This allows callers to retain XTerm and TrueColor fidelity.
 *
 * @param str String with token
 * @param sep Token separator
 * @param state_ptr Current color state (updated on return)
 * @return char* Pointer to start of next token or NULL if none
 */
char *next_token_colorstate(char *str, const Delim *sep, ColorState *state_ptr)
{
	ColorState state = *state_ptr;

	if (sep->len == 1)
	{
		while (*str == C_ANSI_ESC)
		{
			const char *cursor = str;
			if (ansi_apply_sequence(&cursor, &state))
			{
				str = (char *)cursor;
			}
			else
			{
				++str;
			}
		}

		while (*str && (*str != sep->str[0]))
		{
			++str;

			while (*str == C_ANSI_ESC)
			{
				const char *cursor = str;
				if (ansi_apply_sequence(&cursor, &state))
				{
					str = (char *)cursor;
				}
				else
				{
					++str;
				}
			}
		}

		if (!*str)
		{
			*state_ptr = state;
			return NULL;
		}

		++str;

		if (sep->str[0] == ' ')
		{
			while (*str == ' ')
			{
				++str;
			}
		}
	}
	else
	{
		/*
		 * Multi-character delimiter: walk the string updating ColorState until a
		 * delimiter match is found.
		 */
		while (*str)
		{
			if (*str == C_ANSI_ESC)
			{
				const char *cursor = str;
				if (ansi_apply_sequence(&cursor, &state))
				{
					str = (char *)cursor;
					continue;
				}
			}

			if (!strncmp(str, sep->str, sep->len))
			{
				str += sep->len;
				*state_ptr = state;
				return str;
			}

			++str;
		}

		*state_ptr = state;
		return NULL;
	}

	*state_ptr = state;
	return str;
}

/**
 * @brief Count the words in a delimiter-separated list.
 *
 * @param str String to count words
 * @param sep Word separators
 * @return int Number of words
 */
int countwords(char *str, const Delim *sep)
{
	int n;
	str = trim_space_sep(str, sep);

	if (!*str)
	{
		return 0;
	}

	for (n = 0; str; str = next_token(str, sep), n++)
		;

	return n;
}

/**
 * @brief Convert lists to arrays
 *
 * @param arr Pointer to Array
 * @param maxtok Maximum number of token
 * @param list List to convert
 * @param sep List separator
 * @return int Number of token in array.
 */
int list2arr(char ***arr, int maxtok, char *list, const Delim *sep)
{
	/* Bitstring marking token starts across the LBUF window */
	size_t bitbuf_len = (LBUF_SIZE >> 3) + 1; /* one bit per byte of list */
	unsigned char *tok_starts = XMALLOC(bitbuf_len, "tok_starts");
	char *tok, *liststart;
	int ntok, tokpos, i, bits;

	/**
	 * Mark token starting points in a 1k bitstring, then go back
	 * and collect them into an array of just the right number of
	 * pointers.
	 *
	 */

	/* Clear the entire bit buffer, not just the pointer size */
	XMEMSET(tok_starts, 0, bitbuf_len);

	liststart = list = trim_space_sep(list, sep);
	tok = split_token(&list, sep);

	for (ntok = 0, tokpos = 0; tok && ntok < maxtok; ++ntok, tok = split_token(&list, sep))
	{
		tokpos = tok - liststart;
		tok_starts[tokpos >> 3] |= (1 << (tokpos & 0x7));
	}

	if (ntok == 0)
	{
		++ntok; /*!< So we don't try to XMALLOC(0). */
	}

	/**
	 * Caller must free this array of pointers later. Validity of the
	 * pointers is dependent upon the original list string having not
	 * been freed yet.
	 *
	 */
	/* Allocate pointer array sized for tokens (+1 for sentinel) */
	*(arr) = (char **)XMALLOC((ntok + 1) * sizeof(char *), "arr");
	tokpos >>= 3;
	ntok = 0;

	for (i = 0; i <= tokpos; ++i)
	{
		if (tok_starts[i])
		{
			/**
			 * There's at least one token starting in this byte
			 * of the bitstring, so we scan the bits.
			 *
			 */
			bits = tok_starts[i];
			tok_starts[i] = 0;
			tok = liststart + (i << 3);

			do
			{
				if (bits & 0x1)
				{
					(*arr)[ntok] = tok;
					++ntok;
				}

				bits >>= 1;
				++tok;
			} while (bits);
		}
	}

	XFREE(tok_starts);
	return ntok;
}

/**
 * @brief wild() on the text without its colors. What the wildcards found keeps its colors, when this is possible
 *
 * @param pattern Pattern
 * @param text    Text
 * @param found   What each wildcard found, to free with XFREE()
 * @param count   Size of found
 * @return true if the text fits the pattern
 */
bool wild_colored(char *pattern, char *text, char *found[], int count)
{
	char *plain = NULL, *codes[NUM_ENV_VARS] = {NULL};
	bool fits = false;

	remove_color_codes(pattern);

	if (!strchr(text, C_ANSI_ESC) || count > NUM_ENV_VARS)
	{
		return wild(pattern, text, found, count);
	}

	plain = ansi_strip_ansi(text);
	fits = wild(pattern, plain, found, count);

	/* The same search in the text with its codes: a part is only good if it is the same without them */
	if (fits && wild(pattern, text, codes, count))
	{
		for (int i = 0; i < count; i++)
		{
			char *other = codes[i] ? ansi_strip_ansi(codes[i]) : NULL;

			if (other && found[i] && !strcmp(other, found[i]))
			{
				XFREE(found[i]);
				found[i] = codes[i];
				codes[i] = NULL;
			}

			XFREE(other);
			XFREE(codes[i]);
		}
	}

	XFREE(plain);
	return fits;
}

/**
 * @brief Write the elements of a list with their own colors
 *
 * @param colored Text that list2arr() cut
 * @param arr     Its elements, in any order
 * @param alen    Number of elements
 * @param list    Output buffer
 * @param bufc    Output buffer tracker
 * @param sep     Delimiter
 */
void print_colored_list(const COLORED_TEXT *colored, char **arr, int alen, char *list, char **bufc, const Delim *sep)
{
	for (int i = 0; i < alen; i++)
	{
		if (i > 0)
		{
			print_separator(sep, list, bufc);
		}

		print_colored_part(colored, arr[i], strlen(arr[i]), list, bufc);
	}
}

/**
 * @brief Print separator for arr2list
 *
 * @param sep Separator
 * @param list List
 * @param bufc Buffer where to write
 */
void print_separator(const Delim *sep, char *list, char **bufc)
{
	if (sep->len == 1)
	{
		if (sep->str[0] == '\r')
		{
			XSAFECRLF(list, bufc);
		}
		else if (sep->str[0] != '\0')
		{
			XSAFELBCHR(sep->str[0], list, bufc);
		}
	}
	else
	{
		XSAFESTRNCAT(list, bufc, sep->str, sep->len, LBUF_SIZE);
	}
}

/**
 * @brief Convert arrays to lists
 *
 * @param arr  Array to convert
 * @param alen Array length
 * @param list List buffer
 * @param bufc Buffer
 * @param sep Separator
 */
void arr2list(char **arr, int alen, char *list, char **bufc, const Delim *sep)
{
	int i;

	if (alen)
	{
		XSAFELBSTR(arr[0], list, bufc);
	}

	for (i = 1; i < alen; i++)
	{
		print_separator(sep, list, bufc);

		XSAFELBSTR(arr[i], list, bufc);
	}
}

/**
 * @brief Find the ColorState at the beginning and end of each word of a list.
 *
 * @note Needs one more array slot than list2arr (think fenceposts) but still
 *       takes the same maxlen and returns the same number of words.
 *
 * @param arr Array of ColorState fenceposts (one extra for the trailing state)
 * @param prior_state Prior ColorState
 * @param maxlen Maximum length of array
 * @param list List to parse
 * @param sep Separator
 * @return int Ansi state
 */
int list2ansi(ColorState *arr, ColorState *prior_state, int maxlen, char *list, const Delim *sep)
{
	int i;
	ColorState state;

	if (maxlen <= 0)
	{
		return 0;
	}

	state = arr[0] = *prior_state;
	list = trim_space_sep(list, sep);

	for (i = 1; list && i < maxlen; list = next_token_colorstate(list, sep, &state), ++i)
	{
		arr[i - 1] = state;
	}

	/* The state after the last word */
	arr[i - 1] = state;
	return i - 1;
}

/**
 * @brief Quick-matching for function purposes.
 *
 * @param player DBref of player
 * @param name Name for match
 * @return dbref Match
 */
dbref match_thing(dbref player, char *name)
{
	init_match(player, name, NOTYPE);
	match_everything(MAT_EXIT_PARENTS);
	return (noisy_match_result());
}

/**
 * @brief Check # of args to a function with an optional argument for validity.
 *
 * @param fname Function name
 * @param nfargs Number of arguments
 * @param minargs Minimum number of arguments
 * @param maxargs Maximum number of arguments
 * @param result Result message if error
 * @param bufc Buffer
 * @return bool
 */
bool fn_range_check(const char *fname, int nfargs, int minargs, int maxargs, char *result, char **bufc)
{
	if ((nfargs >= minargs) && (nfargs <= maxargs))
	{
		return true;
	}

	if (maxargs == (minargs + 1))
	{
		XSAFESPRINTF(result, bufc, "#-1 FUNCTION (%s) EXPECTS %d OR %d ARGUMENTS BUT GOT %d", fname, minargs, maxargs, nfargs);
	}
	else
	{
		XSAFESPRINTF(result, bufc, "#-1 FUNCTION (%s) EXPECTS BETWEEN %d AND %d ARGUMENTS BUT GOT %d", fname, minargs, maxargs, nfargs);
	}

	return false;
}

/**
 * @brief Obtain delimiter
 *
 * @param buff Buffer
 * @param bufc Buffer tracker
 * @param player DBref of player
 * @param caller DBref of caller
 * @param cause DBref oc cause
 * @param fargs Arguments for functions
 * @param nfargs Number of arguments for functions
 * @param cargs Arguments for commands
 * @param ncargs Number of arguments for commands
 * @param sep_arg Argument Separator
 * @param sep Separator
 * @param dflags Delimiter flags
 * @return int
 */
int delim_check(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs, int sep_arg, Delim *sep, int dflags)
{
	char *tstr, *bp, *str;
	int tlen;

	if (nfargs < sep_arg)
	{
		sep->str[0] = ' ';
		sep->str[1] = '\0';
		sep->len = 1;
		return 1;
	}

	tlen = strlen(fargs[sep_arg - 1]);

	if (tlen <= 1)
	{
		dflags &= ~DELIM_EVAL;
	}

	if (dflags & DELIM_EVAL)
	{
		tstr = bp = XMALLOC(LBUF_SIZE, "tstr");
		str = fargs[sep_arg - 1];
		eval_expression_string(tstr, &bp, player, caller, cause, EV_EVAL | EV_FCHECK, &str, cargs, ncargs);
		tlen = strlen(tstr);
	}
	else
	{
		tstr = fargs[sep_arg - 1];
	}

	// One character, unless there are more below. Functions compare separators as strings.
	sep->len = 1;
	sep->str[1] = '\0';

	if (tlen == 0)
	{
		sep->str[0] = ' ';
	}
	else if (tlen == 1)
	{
		sep->str[0] = *tstr;
	}
	else
	{
		if ((dflags & DELIM_NULL) && !strcmp(tstr, (char *)NULL_DELIM_VAR))
		{
			sep->str[0] = '\0';
		}
		else if ((dflags & DELIM_CRLF) && !strcmp(tstr, (char *)"\r\n"))
		{
			sep->str[0] = '\r';
		}
		else if ((dflags & DELIM_STRING) || ((dflags & DELIM_CHARACTER) && (int)utf8_size(tstr) == tlen))
		{
			if (tlen >= MAX_DELIM_LEN)
			{
				XSAFELBSTR("#-1 SEPARATOR TOO LONG", buff, bufc);
				sep->len = 0;
			}
			else
			{
				XSTRCPY(sep->str, tstr);
				sep->len = tlen;
			}
		}
		else
		{
			XSAFELBSTR("#-1 SEPARATOR MUST BE ONE CHARACTER", buff, bufc);
			sep->len = 0;
		}
	}

	if (dflags & DELIM_EVAL)
	{
		XFREE(tstr);
	}

	return (sep->len);
}

/**
 * @brief Copy a separator
 *
 * @param dest Destination
 * @param src  Separator
 */
void copy_delim(Delim *dest, const Delim *src)
{
	XMEMCPY(dest, src, sizeof(Delim) - MAX_DELIM_LEN + 1 + src->len);
}

/**
 * @brief Read the separator of the result of a function: without it, the one of its list
 *
 * @param buff    Output buffer
 * @param bufc    Output buffer tracker
 * @param player  DBref of player
 * @param caller  DBref of caller
 * @param cause   DBref of cause
 * @param fargs   Function's arguments
 * @param nfargs  Number of function's arguments
 * @param cargs   Command's arguments
 * @param ncargs  Number of command's arguments
 * @param sep_arg Which argument it is
 * @param isep    Separator of the list
 * @param osep    Gets the separator
 * @return false after an error, which is in the output buffer
 */
bool output_delim(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs, int sep_arg, const Delim *isep, Delim *osep)
{
	if (nfargs < sep_arg)
	{
		copy_delim(osep, isep);
		return true;
	}

	return delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, sep_arg, osep, DELIM_STRING | DELIM_NULL | DELIM_CRLF);
}

/**
 * @brief The work of xlate(), on a text without colors
 *
 * @param arg Text to test
 * @return true if it is true
 */
static bool _xlate_plain(char *arg)
{
	char *temp2;

	if (arg[0] == '#')
	{
		arg++;

		if (is_integer(arg))
		{
			if (mushconf.bools_oldstyle)
			{
				return strtoll(arg, (char **)NULL, 10) > 0 ? true : false;
			}
			else
			{
				return strtoll(arg, (char **)NULL, 10) >= 0 ? true : false;
			}
		}

		if (mushconf.bools_oldstyle)
		{
			return false;
		}
		else
		{
			/**
			 * Case of '#-1 &lt;string&gt;'
			 *
			 */
			return !((arg[0] == '-') && (arg[1] == '1') && (arg[2] == ' ')) ? true : false;
		}
	}

	temp2 = Eat_Spaces(arg);

	if (!*temp2)
	{
		return false;
	}

	if (is_integer(temp2))
	{
		long long val = strtoll(temp2, (char **)NULL, 10);
		if (mushconf.bools_oldstyle)
		{
			return val >= 1 ? true : false;
		}
		else
		{
			return val != 0 ? true : false;
		}
	}

	return true;
}

/**
 * @brief Translate a boolean-like argument (numeric or string) into a boolean value

 * @param arg Boolean true/false check.
 * @return true when the argument resolves to logical true
 * @return false when the argument resolves to logical false
 *
 * @note The colors do not count, and stay in the text: the caller can still need them. The text can
 *       keep a part of a code, when a buffer was too small for the whole of it.
 */
bool xlate(char *arg)
{
	if (strchr(arg, C_ANSI_ESC))
	{
		char *plain = ansi_strip_ansi(arg);
		const bool answer = _xlate_plain(plain);

		XFREE(plain);
		return answer;
	}

	return _xlate_plain(arg);
}

/**
 * @brief Fill a space with characters
 *
 * @param buff      Output buffer
 * @param bufc      Output buffer tracker
 * @param fillchars Characters to repeat, without colors. Spaces if it is NULL or empty
 * @param limit     Only use the characters that fit in this number of columns. Spaces if it is 0
 * @param count     Number of columns to fill. A character too wide for the last one is replaced by a space
 */
void fill_columns(char *buff, char **bufc, const char *fillchars, int limit, int count)
{
	int room = LBUF_SIZE - 1 - (*bufc - buff);
	size_t size = (fillchars && limit > 0) ? utf8_fit(fillchars, limit) : 0;

	count = (count > room) ? room : count;

	if (count <= 0)
	{
		return;
	}

	/* An accent alone has no width */
	if (size > 1 && utf8_fit(fillchars, 0) >= size)
	{
		size = 0;
	}

	for (size_t start = 0, next; size > 1 && count > 0; start = (start + next) % size)
	{
		next = utf8_size(fillchars + start);

		int width = utf8_width(fillchars + start, next);

		if (width > count)
		{
			size = 0;
			break;
		}

		if (next > LBUF_SIZE - 1 - (size_t)(*bufc - buff))
		{
			return;
		}

		XSAFESTRNCAT(buff, bufc, fillchars + start, next, LBUF_SIZE);
		count -= width;
	}

	room = LBUF_SIZE - 1 - (*bufc - buff);
	count = (count > room) ? room : count;

	if (count > 0)
	{
		XMEMSET(*bufc, size ? *fillchars : ' ', count);
		*bufc += count;
		**bufc = '\0';
	}
}

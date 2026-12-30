/**
 * @file core_wildcard.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Wildcard/globbing utilities for pattern matching in strings and commands
 * @ingroup core
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 * @copyright Copyright (c) 1993 by T. Alexander Popiel
 *            This code is hereby placed under GNU copyleft,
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

static char **arglist; /* argument return space */

static int numargs; /* argument return size */

/**
 * @brief All literals in a wildcard pattern must appear in the data string, or no match is possible
 *
 * @param tstr Pattern
 * @param dstr Text
 */
static int check_literals(char *tstr, char *dstr)
{
	char pattern[LBUF_SIZE * 2], data[LBUF_SIZE * 2], *dp, *ep; /* Some letters are longer in lower case */
	char literal[LBUF_SIZE];
	size_t len, tsize, dsize;

	/*
	 * Fast match the beginning of the string.
	 */

	while ((*tstr != '*') && (*tstr != '?'))
	{
		if (*tstr == '\\')
		{
			tstr++;
			if (!*tstr)
			{
				return 0; /* Escape at pattern end */
			}
		}

		if (!utf8_same_letter(dstr, tstr, &dsize, &tsize))
		{
			return 0;
		}

		if (!*dstr)
		{
			return 1;
		}

		tstr += tsize;
		dstr += dsize;
	}

	/*
	 * Make a lower-case copy of the data.
	 */
	ep = data + utf8_fold(dstr, data, sizeof(data));

	/*
	 * Walk the pattern string. Use the wildcard characters as delimiters,
	 * to extract the literal strings that we need to match sequentially.
	 * The data may be empty here: a '*' matches nothing as well.
	 */
	dp = data;

	while (*tstr)
	{
		while ((*tstr == '*') || (*tstr == '?'))
		{
			tstr++;
		}

		len = 0;

		while (*tstr && (*tstr != '*') && (*tstr != '?'))
		{
			if (*tstr == '\\')
			{
				tstr++;

				if (!*tstr)
				{
					return 0; /* Escape at pattern end */
				}
			}

			if (len >= LBUF_SIZE - 1)
			{
				return 0; /* Pattern literal too long */
			}

			literal[len++] = *tstr++;
		}

		literal[len] = '\0';
		len = utf8_fold(literal, pattern, sizeof(pattern));

		if (!*tstr)
		{
			/*
			 * The last literal has to be at the end of the data.
			 */
			return ((size_t)(ep - dp) >= len) && !strcmp(ep - len, pattern);
		}

		if ((dp = strstr(dp, pattern)) == NULL)
		{
			return 0;
		}

		dp += len;
	}

	return 1;
}

/**
 * @brief The work of quick_wild(), which calls itself
 *
 * @param tstr Pattern
 * @param dstr Text
 * @return 1 if it fits, 0 if not, -1 if it takes too long
 */
static int real_quick_wild(char *tstr, char *dstr)
{
	int st;
	size_t tsize, dsize;

	if (!tstr || !dstr)
	{
		return 0;
	}

	if (mushstate.wild_times_lev > mushconf.wild_times_lim)
	{
		return -1;
	}

	mushstate.wild_times_lev++;

	while (*tstr != '*')
	{
		switch (*tstr)
		{
		case '?':

			/*
			 * Single character match.  Return false if at end
			 * * of data.
			 */
			if (!*dstr)
			{
				return 0;
			}

			tsize = 1;
			dsize = utf8_size(dstr);
			break;

		case '\\':
			/*
			 * Escape character.  Move up, and force literal
			 * * match of next character.
			 */
			tstr++;
			/* Check for end of pattern after escape */
			if (!*tstr)
			{
				return 0; /* Invalid escape at end */
			}
			__attribute__((fallthrough));
		default:

			/*
			 * Literal character.  Check for a match. If
			 * * matching end of data, return true.
			 */
			if (!utf8_same_letter(dstr, tstr, &dsize, &tsize))
			{
				return 0;
			}

			if (!*dstr)
			{
				return 1;
			}
		}

		tstr += tsize;
		dstr += dsize;
	}

	/*
	 * Skip over '*'.
	 */
	tstr++;

	/*
	 * Return true on trailing '*'.
	 */

	if (!*tstr)
	{
		return 1;
	}

	/*
	 * Skip over wildcards.
	 */

	while ((*tstr == '?') || (*tstr == '*'))
	{
		if (*tstr == '?')
		{
			if (!*dstr)
			{
				return 0;
			}

			dstr += utf8_size(dstr);
		}

		tstr++;
	}

	/*
	 * Skip over a backslash in the pattern string if it is there.
	 */

	if (*tstr == '\\')
	{
		tstr++;

		if (!*tstr)
		{
			return 0; /* Escape at pattern end is invalid */
		}
	}

	/*
	 * Return true on trailing '*'.
	 */

	if (!*tstr)
	{
		return 1;
	}

	/*
	 * Scan for possible matches.
	 */

	while (*dstr)
	{
		if (utf8_same_letter(dstr, tstr, &dsize, &tsize))
		{
			if ((st = real_quick_wild(tstr + tsize, dstr + dsize)) != 0)
			{
				return st;
			}
		}

		dstr++;
	}

	return 0;
}

/**
 * @brief Does a text fit a pattern with `*` and `?`? Upper and lower case are the same
 *
 * @param tstr Pattern
 * @param dstr Text
 * @return 1 or 0
 */
int quick_wild(char *tstr, char *dstr)
{
	int st;

	if (!check_literals(tstr, dstr))
	{
		return 0;
	}

	mushstate.wild_times_lev = 0;
	st = real_quick_wild(tstr, dstr);

	if ((st < 0) && (mushstate.wild_times_lev > mushconf.wild_times_lim))
	{
		return 0;
	}

	return st;
}

/**
 * @brief Keep the character matched by a '?', and return its number of bytes
 *
 * @param arg  Buffer of the argument
 * @param data Text, at this character
 */
static size_t keep_character(char *arg, const char *data)
{
	size_t size = utf8_size(data);

	XMEMCPY(arg, data, size);
	arg[size] = '\0';
	return size;
}

/**
 * @brief The work of wild1(), which calls itself. Do not call it directly
 *
 * @param tstr Pattern
 * @param dstr Text
 * @param arg  First place to fill in the global list of arguments
 * @return 1 if it fits, 0 if not, -1 if it takes too long
 */
static int real_wild1(char *tstr, char *dstr, int arg)
{
	char *datapos;
	int argpos, numextra, st;
	size_t tsize, dsize;

	if (!tstr || !dstr)
	{
		return 0;
	}

	if (mushstate.wild_times_lev > mushconf.wild_times_lim)
	{
		return -1;
	}

	mushstate.wild_times_lev++;

	while (*tstr != '*')
	{
		switch (*tstr)
		{
		case '?':

			/*
			 * Single character match.  Return false if at end
			 * * of data.
			 */
			if (!*dstr)
			{
				return 0;
			}

			tsize = 1;
			dsize = keep_character(arglist[arg], dstr);
			arg++;

			/*
			 * Jump to the fast routine if we can.
			 */

			if (arg >= numargs)
			{
				return real_quick_wild(tstr + tsize, dstr + dsize);
			}

			break;

		case '\\':
			/*
			 * Escape character.  Move up, and force literal
			 * * match of next character.
			 */
			tstr++;
			/* Check for end of pattern after escape */
			if (!*tstr)
			{
				return 0; /* Invalid escape at end */
			}
			__attribute__((fallthrough));
			/*
			 * FALL THROUGH
			 */
		default:

			/*
			 * Literal character.  Check for a match. If
			 * * matching end of data, return true.
			 */
			if (!utf8_same_letter(dstr, tstr, &dsize, &tsize))
			{
				return 0;
			}

			if (!*dstr)
			{
				return 1;
			}
		}

		tstr += tsize;
		dstr += dsize;
	}

	/*
	 * If at end of pattern, slurp the rest, and leave.
	 */

	if (!tstr[1])
	{
		/* Bounds check: ensure arg is within valid range */
		if (arg >= numargs)
		{
			return 1; /* Can't store more args, but match succeeds */
		}
		/* Verify arglist and allocation before use */
		if (!arglist || !arglist[arg])
		{
			return 0; /* Allocation failed */
		}
		XSTRNCPY(arglist[arg], dstr, LBUF_SIZE - 1);
		arglist[arg][LBUF_SIZE - 1] = '\0';
		return 1;
	}

	/*
	 * Remember current position for filling in the '*' return.
	 */
	datapos = dstr;
	argpos = arg;

	/*
	 * Scan forward until we find a non-wildcard.
	 */

	do
	{
		if (argpos < arg)
		{
			/*
			 * Fill in arguments if someone put another '*'
			 * * before a fixed string.
			 */
			if (argpos >= numargs)
			{
				return 1; /* No more room, but match succeeds */
			}
			/* Verify arglist[argpos] is allocated before use */
			if (!arglist || !arglist[argpos])
			{
				return 0; /* Allocation failed */
			}
			arglist[argpos][0] = '\0';
			argpos++;

			/*
			 * Jump to the fast routine if we can.
			 */

			if (argpos >= numargs)
			{
				return real_quick_wild(tstr, dstr);
			}

			/*
			 * Fill in any intervening '?'s
			 */

			while (argpos < arg)
			{
				if (argpos >= numargs)
				{
					return 1; /* No more room */
				}
				/* Verify arglist[argpos] is allocated before use */
				if (!arglist || !arglist[argpos])
				{
					return 0; /* Allocation failed */
				}
				datapos += keep_character(arglist[argpos], datapos);
				argpos++;

				/*
				 * Jump to the fast routine if we can.
				 */

				if (argpos >= numargs)
				{
					return real_quick_wild(tstr, dstr);
				}
			}
		}

		/*
		 * Skip over the '*' for now...
		 */
		tstr++;
		arg++;
		/*
		 * Skip over '?'s for now...
		 */
		numextra = 0;

		while (*tstr == '?')
		{
			if (!*dstr)
			{
				return 0;
			}

			tstr++;
			dstr += utf8_size(dstr);
			arg++;
			numextra++;
		}
	} while (*tstr == '*');

	/*
	 * Skip over a backslash in the pattern string if it is there.
	 */

	if (*tstr == '\\')
	{
		tstr++;

		if (!*tstr)
		{
			return 0; /* Escape at pattern end is invalid */
		}
	}

	/*
	 * Check for possible matches.  This loop terminates either at end
	 * * of data (resulting in failure), or at a successful match.
	 */
	while (1)
	{
		/*
		 * Scan forward until first character matches.
		 */
		if (*tstr)
			while (!utf8_same_letter(dstr, tstr, &dsize, &tsize))
			{
				if (!*dstr)
				{
					return 0;
				}

				dstr++;
			}
		else
			while (*dstr)
			{
				dstr++;
			}

		/*
		 * The first character matches, now.  Check if the rest
		 * * does, using the fastest method, as usual.
		 */

		if (*dstr)
		{
			st = (arg < numargs) ? real_wild1(tstr + tsize, dstr + dsize, arg) : real_quick_wild(tstr + tsize, dstr + dsize);

			if (st < 0)
			{
				return st;
			}
		}
		else
		{
			st = 0;
		}

		if (!*dstr || st)
		{
			/*
			 * Found a match!  Fill in all remaining arguments.
			 * * First do the '*'...
			 */
			/* Validate pointer arithmetic and bounds */
			if (argpos >= numargs)
			{
				return 1; /* No more room for args */
			}
			if (dstr < datapos)
			{
				return 0; /* Invalid pointer relationship */
			}
			/* The last characters before this match are for the '?' that follow the '*' */
			size_t copy_len = dstr - datapos;

			if (numextra > 0)
			{
				int characters = 0;

				for (char *cp = datapos; cp < dstr; cp += utf8_size(cp))
				{
					characters++;
				}

				copy_len = (characters > numextra) ? utf8_offset(datapos, characters - numextra) : 0;
			}

			XMEMCPY(arglist[argpos], datapos, copy_len);
			arglist[argpos][copy_len] = '\0';
			datapos += copy_len;
			argpos++;

			/*
			 * Fill in any trailing '?'s that are left.
			 */

			while (numextra)
			{
				if (argpos >= numargs)
				{
					return 1;
				}
				/* Verify datapos is valid before dereference */
				if (!*datapos)
				{
					break; /* End of data reached */
				}

				datapos += keep_character(arglist[argpos], datapos);
				argpos++;
				numextra--;
			}

			/*
			 * It's done!
			 */
			return 1;
		}
		else
		{
			dstr++;
		}
	}
}

/**
 * @brief Does a text fit a pattern? Keep what each wildcard stands for
 *
 * @param tstr Pattern
 * @param dstr Text
 * @param arg  First place to fill in the global list of arguments
 * @return 1 or 0
 */
static int wild1(char *tstr, char *dstr, int arg)
{
	int st;

	if (!check_literals(tstr, dstr))
	{
		return 0;
	}

	mushstate.wild_times_lev = 0;
	st = real_wild1(tstr, dstr, arg);
	mushstate.wild_times_lev = 0; /* Always reset */

	if (st < 0)
	{
		return 0;
	}

	return st;
}

/**
 * @brief Do a wildcard match, remembering the wild data
 *
 * This routine will cause crashes if fed NULLs instead of strings. This function may crash if XTEXT(LBUF_SIZE, )
 * fails. Side Effect: this routine modifies the 'arglist' and 'numargs' global variables.
 *
 * @param tstr  Pattern
 * @param dstr  Text
 * @param args  Gets what each wildcard found
 * @param nargs How many at most
 */
int wild(char *tstr, char *dstr, char *args[], int nargs)
{
	size_t tsize, dsize;
	int i, value;
	char *scan;

	/* Guard against null inputs */
	if (!tstr || !dstr || !args || nargs <= 0)
	{
		return 0;
	}

	/*
	 * Initialize the return array.
	 */

	for (i = 0; i < nargs; i++)
	{
		args[i] = NULL;
	}

	/*
	 * Do fast match.
	 */

	while ((*tstr != '*') && (*tstr != '?'))
	{
		if (*tstr == '\\')
		{
			tstr++;
			if (!*tstr)
			{
				return 0; /* Escape at pattern end */
			}
		}

		if (!utf8_same_letter(dstr, tstr, &dsize, &tsize))
		{
			return 0;
		}

		if (!*dstr)
		{
			return 1;
		}

		tstr += tsize;
		dstr += dsize;
	}

	/*
	 * Allocate space for the return args.
	 */
	i = 0;
	scan = tstr;

	while (*scan && (i < nargs))
	{
		switch (*scan)
		{
		case '?':
			if (i < nargs)
			{
				args[i] = XTEXT(LBUF_SIZE, "args[i]");
				if (!args[i])
				{
					return 0; /* Allocation failed */
				}
				i++;
			}
			break;

		case '*':
			if (i < nargs)
			{
				args[i] = XTEXT(LBUF_SIZE, "args[i]");
				if (!args[i])
				{
					return 0; /* Allocation failed */
				}
				i++;
			}
		}

		scan++;
	}

	/*
	 * Put stuff in globals for quick recursion.
	 */
	arglist = args;
	numargs = nargs;
	/*
	 * Do the match.
	 */
	value = nargs ? wild1(tstr, dstr, 0) : quick_wild(tstr, dstr);

	/*
	 * Clean out any fake match data left by wild1.
	 */

	for (i = 0; i < nargs; i++)
		if ((args[i] != NULL) && (!*args[i] || !value))
		{
			XFREE(args[i]);
			args[i] = NULL;
		}

	return value;
}

/**
 * @brief Do either an order comparison or a wildcard match, remembering the wild data, if wildcard match is done
 *
 * This routine will cause crashes if fed NULLs instead of strings.
 *
 * @param tstr Pattern
 * @param dstr Text
 */
int wild_match(char *tstr, char *dstr)
{
	switch (*tstr)
	{
	case '>':
		tstr++;

		if (isdigit(*tstr) || (*tstr == '-'))
		{
			return ((int)strtol(tstr, (char **)NULL, 10) < (int)strtol(dstr, (char **)NULL, 10));
		}
		else
		{
			return (utf8_order(tstr, dstr, false) < 0);
		}

	case '<':
		tstr++;

		if (isdigit(*tstr) || (*tstr == '-'))
		{
			return ((int)strtol(tstr, (char **)NULL, 10) > (int)strtol(dstr, (char **)NULL, 10));
		}
		else
		{
			return (utf8_order(tstr, dstr, false) > 0);
		}
	}

	return quick_wild(tstr, dstr);
}

/**
 * @brief Do a wildcard match, setting the wild data into the global registers
 *
 * @param tstr  Pattern
 * @param dstr  Text
 * @param args  Gets what each wildcard found
 * @param nargs How many at most
 */
int register_match(char *tstr, char *dstr, char *args[], int nargs)
{
	size_t tsize, dsize;
	int i, value;
	char *buff, *scan, *p, *end;
	char **q_names;

	/* Allocate q_names array with same bounds as nargs */
	if (nargs <= 0)
	{
		return 0;
	}
	q_names = (char **)XCALLOC(nargs, sizeof(char *), "q_names");
	if (!q_names)
	{
		return 0; /* Allocation failed */
	}

	/*
	 * Initialize return array.
	 */

	for (i = 0; i < nargs; i++)
	{
		args[i] = q_names[i] = NULL;
	}

	/*
	 * Do fast match.
	 */

	while ((*tstr != '*') && (*tstr != '?'))
	{
		if (*tstr == '\\')
		{
			tstr++;
			if (!*tstr)
			{
				XFREE(q_names);
				return 0; /* Escape at pattern end */
			}
		}

		if (!utf8_same_letter(dstr, tstr, &dsize, &tsize))
		{
			XFREE(q_names);
			return 0;
		}

		if (!*dstr)
		{
			XFREE(q_names);
			return 1;
		}

		tstr += tsize;
		dstr += dsize;
	}

	/*
	 * Convert string, allocate space for the return args.
	 */
	i = 0;
	scan = tstr;
	buff = XTEXT(LBUF_SIZE, "buff");
	if (!buff)
	{
		XFREE(q_names);
		return 0; /* Allocation failed */
	}
	p = buff;

	while (*scan)
	{
		char c = *scan++;

		*p++ = c;

		if ((c == '\\') && *scan)
		{
			*p++ = *scan++; /* Not a wildcard */
		}
		else if ((c == '*') || (c == '?'))
		{
			/*
			 * The wildcards beyond nargs match, but are not remembered.
			 */
			if (i < nargs)
			{
				args[i] = XTEXT(LBUF_SIZE, "args[i]");
			}

			if ((*scan == '{') && ((end = strchr(scan + 1, '}')) != NULL))
			{
				if ((i < nargs) && (end > scan + 1))
				{
					size_t len = end - scan - 1;
					q_names[i] = XMALLOC(len + 1, "q_names[i]");
					XMEMCPY(q_names[i], scan + 1, len);
					q_names[i][len] = '\0';
				}

				scan = end + 1;
			}

			i++;
		}
	}

	*p = '\0';
	/*
	 * Go do it.
	 */
	arglist = args;
	numargs = nargs;
	value = nargs ? wild1(buff, dstr, 0) : quick_wild(buff, dstr);

	/*
	 * Copy things into registers. Clean fake match data from wild1().
	 */

	for (i = 0; i < nargs; i++)
	{
		if ((args[i] != NULL) && (!*args[i] || !value))
		{
			XFREE(args[i]);
			args[i] = NULL;
		}

		if (args[i] && q_names[i])
		{
			set_register("rmatch", q_names[i], args[i]);
		}

		if (q_names[i])
		{
			XFREE(q_names[i]);
		}
	}

	XFREE(buff);
	XFREE(q_names);
	return value;
}

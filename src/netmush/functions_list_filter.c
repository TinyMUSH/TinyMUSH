/**
 * @file functions_list_filter.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief List filter functions: element selection and exclusion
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

#include <ctype.h>
#include <string.h>



/**
 * @brief Remove from a slice the positions that are before or after the list
 *
 * The slice still goes through the same words, but no longer through billions
 * of positions where there is none.
 *
 * @param start First position, from 0
 * @param end Position after the last one, or the last one if the step is negative
 * @param step Step, not 0
 * @param nwords Number of words of the list
 */
static void trim_slice(long *start, long *end, long step, int nwords)
{
	if (step > 0)
	{
		if (*start < 0)
		{
			*start += (step - 1 - *start) / step * step;
		}

		if (*end > nwords)
		{
			*end = nwords;
		}
	}
	else
	{
		if (*start >= nwords)
		{
			*start += (*start - nwords - step) / -step * step;
		}

		if (*end < 0)
		{
			*end = 0;
		}
	}
}

/**
 * @brief Call a function for each position of a list of positions, such as "2 4 -1 3:8:2"
 *
 * @param list   Positions: numbers, and ranges start:end:step
 * @param nwords How many elements the positions are for. Those outside are left out
 * @param use    Function to call, with the position from 0
 * @param data   Given to the function
 */
static void each_position(char *list, int nwords, void (*use)(long position, void *data), void *data)
{
	long cur, start, end, stepn;
	char *s = Eat_Spaces(list), *r, *end_p, *step_p;

	do
	{
		r = split_token(&s, &SPACE_DELIM);

		if ((end_p = strchr(r, ':')) == NULL)
		{
			/**
			 * Just a number. If negative, count back from end of
			 * list.
			 *
			 */
			cur = (int)strtol(r, (char **)NULL, 10);

			if (cur < 0)
			{
				cur += nwords;
			}
			else
			{
				cur--;
			}

			if ((cur >= 0) && (cur < nwords))
			{
				use(cur, data);
			}
		}
		else
		{
			/**
			 * Support Python-style slicing syntax:
			 * &lt;start&gt;:&lt;end&gt;:&lt;step&gt; If start is empty, start from
			 * element 0. If start is positive, start from that
			 * number. If start is negative, start from that
			 * number back from the end (-1 is the last item, -2
			 * is second to last, etc.) If end is empty, stop at
			 * the last element. If end is positive, stop there.
			 * If end is negative, skip the last end elements.
			 * Note that Python numbers arrays from 0, and we
			 * number word lists from 1, so the syntax isn't
			 * Python-identical!
			 */

			/**
			 * r points to our start
			 *
			 */
			*end_p++ = '\0';

			if ((step_p = strchr(end_p, ':')) != NULL)
			{
				*step_p++ = '\0';
			}

			if (!step_p)
			{
				stepn = 1;
			}
			else
			{
				stepn = (int)strtol(step_p, (char **)NULL, 10);
			}

			if (stepn > 0)
			{
				if (*r == '\0')
				{
					/**
					 * Empty start
					 *
					 */
					start = 0;
				}
				else
				{
					cur = (int)strtol(r, (char **)NULL, 10);
					start = (cur < 0) ? (nwords + cur) : (cur - 1);
				}

				if (*end_p == '\0')
				{
					/**
					 * Empty end
					 *
					 */
					end = nwords;
				}
				else
				{
					cur = (int)strtol(end_p, (char **)NULL, 10);
					end = (cur < 0) ? (nwords + cur) : (cur);
				}

				if (start <= end)
				{
					trim_slice(&start, &end, stepn, nwords);

					for (cur = start; cur < end; cur += stepn)
					{
						if ((cur >= 0) && (cur < nwords))
						{
							use(cur, data);
						}
					}
				}
			}
			else if (stepn < 0)
			{
				if (*r == '\0')
				{
					/**
					 * Empty start, goes to the LAST element
					 *
					 */
					start = nwords - 1;
				}
				else
				{
					cur = (int)strtol(r, (char **)NULL, 10);
					start = (cur < 0) ? (nwords + cur) : (cur - 1);
				}

				if (*end_p == '\0')
				{
					/**
					 * Empty end
					 *
					 */
					end = 0;
				}
				else
				{
					cur = (int)strtol(end_p, (char **)NULL, 10);
					end = (cur < 0) ? (nwords + cur - 1) : (cur - 1);
				}

				if (start >= end)
				{
					trim_slice(&start, &end, stepn, nwords);

					for (cur = start; cur >= end; cur += stepn)
					{
						if ((cur >= 0) && (cur < nwords))
						{
							use(cur, data);
						}
					}
				}
			}
		}
	} while (s);
}

/** @brief What elements() needs to write an element */
typedef struct
{
	char **ptrs;	   /*!< Elements */
	const Delim *osep; /*!< Separator of the result */
	char *start;	   /*!< Start of the result */
	char *buff;		   /*!< Output buffer */
	char **bufc;	   /*!< Output buffer tracker */
} ELEMENTS_OUTPUT;

/** @brief Write an element of the list */
static void write_element(long position, void *data)
{
	const ELEMENTS_OUTPUT *out = data;

	if (!out->ptrs[position])
	{
		return;
	}

	if (out->start != *out->bufc)
	{
		print_separator(out->osep, out->buff, out->bufc);
	}

	XSAFELBSTR(out->ptrs[position], out->buff, out->bufc);
}

/** @brief Remember that an element is excluded */
static void mark_element(long position, void *data)
{
	((int *)data)[position] = 1;
}

/**
 * @brief given a list of numbers, get corresponding elements from the list.
 *
 * elements(ack bar eep foof yay,2 4) ==> bar foof The function takes
 * a separator, but the separator only applies to the first list.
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
void fun_elements(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	int nwords;
	char **ptrs;
	char *wordlist, *oldp;
	Delim isep, osep;

	if (!validate_list_args(((FUN *)fargs[-1])->name, buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 2, 4, 3, DELIM_STRING, &isep))
	{
		return;
	}

	if (!output_delim(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 4, &isep, &osep))
	{
		return;
	}

	oldp = *bufc;

	/**
	 * Turn the first list into an array.
	 *
	 */
	wordlist = XMALLOC(LBUF_SIZE, "wordlist");
	XSTRCPY(wordlist, fargs[0]);
	nwords = list2arr(&ptrs, LBUF_SIZE / 2, wordlist, &isep);

	/**
	 * Go through the second list, grabbing the numbers and finding the
	 * corresponding elements.
	 *
	 */
	each_position(fargs[1], nwords, write_element, &(ELEMENTS_OUTPUT){ptrs, &osep, oldp, buff, bufc});

	XFREE(wordlist);
	XFREE(ptrs);
}

/**
 * @brief Return the elements of a list EXCEPT the numbered items.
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
void fun_exclude(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	int nwords;
	char **ptrs;
	char *wordlist, *oldp;
	int *mapper;
	Delim isep, osep;

	if (!validate_list_args(((FUN *)fargs[-1])->name, buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 2, 4, 3, DELIM_STRING, &isep))
	{
		return;
	}

	if (!output_delim(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 4, &isep, &osep))
	{
		return;
	}

	oldp = *bufc;

	/**
	 * Turn the first list into an array.
	 *
	 */
	wordlist = XMALLOC(LBUF_SIZE, "wordlist");
	XSTRCPY(wordlist, fargs[0]);
	nwords = list2arr(&ptrs, LBUF_SIZE / 2, wordlist, &isep);

	/**
	 * Go through the second list, grabbing the numbers and mapping the
	 * corresponding elements.
	 *
	 */
	mapper = (int *)XCALLOC(nwords, sizeof(int), "mapper");

	each_position(fargs[1], nwords, mark_element, mapper);

	for (int cur = 0; cur < nwords; cur++)
	{
		if (!mapper[cur])
		{
			if (oldp != *bufc)
			{
				print_separator(&osep, buff, bufc);
			}

			XSAFELBSTR(ptrs[cur], buff, bufc);
		}
	}

	XFREE(wordlist);
	XFREE(ptrs);
	XFREE(mapper);
}

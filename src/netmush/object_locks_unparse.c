/**
 * @file object_locks_unparse.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Render locks and boolean expressions to printable strings for output and decompile
 * @ingroup object
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2025 TinyMUSH development team.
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

#include <string.h>

/**
 * @brief Take a dbref (loc) and generate a string.  -1, -3, or (\#loc) Note, this
 * will give players object numbers of stuff they don't control, but it's only
 * internal currently, so it's not a problem.
 *
 * @param loc dbref of location
 * @return char*
 */
static char *unparse_object_quiet(dbref loc)
{
	switch (loc)
	{
	case NOTHING:
		return XSTRDUP("-1", "NOTHING");

	case HOME:
		return XSTRDUP("-3", "HOME");

	default:
		return XASPRINTF("default", "(#%d)", loc);
	}
}

/**
 * @brief Convert a BOOLEXP tree into a printable string with the requested formatting
 *
 * @param player Player requesting the render (used for formatting decisions)
 * @param b Boolean expression tree to render
 * @param outer_type Parent node type to control parentheses insertion
 * @param format Output format selector (quiet/examine/decompile/function)
 * @param boolexp_buf Output buffer for the rendered string
 * @param buftop Output buffer cursor pointer
 */
static void unparse_boolexp1(dbref player, BOOLEXP *b, char outer_type, int format, char *boolexp_buf, char **buftop)
{
	ATTR *ap;
	char sep_ch;
	char *buff;

	if (b == TRUE_BOOLEXP)
	{
		if (format == F_EXAMINE)
		{
			XSAFELBSTR("*UNLOCKED*", boolexp_buf, buftop);
		}

		return;
	}

	switch (b->type)
	{
	case BOOLEXP_AND:
		if (outer_type == BOOLEXP_NOT)
		{
			XSAFELBCHR('(', boolexp_buf, buftop);
		}

		for (; b != TRUE_BOOLEXP && b->type == BOOLEXP_AND; b = b->sub2)
		{
			unparse_boolexp1(player, b->sub1, BOOLEXP_AND, format, boolexp_buf, buftop);
			XSAFELBCHR(AND_TOKEN, boolexp_buf, buftop);
		}

		unparse_boolexp1(player, b, BOOLEXP_AND, format, boolexp_buf, buftop);

		if (outer_type == BOOLEXP_NOT)
		{
			XSAFELBCHR(')', boolexp_buf, buftop);
		}

		break;

	case BOOLEXP_OR:
		if (outer_type == BOOLEXP_NOT || outer_type == BOOLEXP_AND)
		{
			XSAFELBCHR('(', boolexp_buf, buftop);
		}

		for (; b != TRUE_BOOLEXP && b->type == BOOLEXP_OR; b = b->sub2)
		{
			unparse_boolexp1(player, b->sub1, BOOLEXP_OR, format, boolexp_buf, buftop);
			XSAFELBCHR(OR_TOKEN, boolexp_buf, buftop);
		}

		unparse_boolexp1(player, b, BOOLEXP_OR, format, boolexp_buf, buftop);

		if (outer_type == BOOLEXP_NOT || outer_type == BOOLEXP_AND)
		{
			XSAFELBCHR(')', boolexp_buf, buftop);
		}

		break;

	case BOOLEXP_NOT:
		XSAFELBCHR('!', boolexp_buf, buftop);
		unparse_boolexp1(player, b->sub1, b->type, format, boolexp_buf, buftop);
		break;

	case BOOLEXP_INDIR:
		XSAFELBCHR(INDIR_TOKEN, boolexp_buf, buftop);
		unparse_boolexp1(player, b->sub1, b->type, format, boolexp_buf, buftop);
		break;

	case BOOLEXP_IS:
		XSAFELBCHR(IS_TOKEN, boolexp_buf, buftop);
		unparse_boolexp1(player, b->sub1, b->type, format, boolexp_buf, buftop);
		break;

	case BOOLEXP_CARRY:
		XSAFELBCHR(CARRY_TOKEN, boolexp_buf, buftop);
		unparse_boolexp1(player, b->sub1, b->type, format, boolexp_buf, buftop);
		break;

	case BOOLEXP_OWNER:
		XSAFELBCHR(OWNER_TOKEN, boolexp_buf, buftop);
		unparse_boolexp1(player, b->sub1, b->type, format, boolexp_buf, buftop);
		break;

	case BOOLEXP_CONST:
		if (!mushstate.standalone)
		{
			switch (format)
			{
			case F_QUIET:
				/*
				 * Quiet output - for dumps and internal use.
				 * Always #Num
				 */
				buff = unparse_object_quiet(b->thing);
				XSAFELBSTR(buff, boolexp_buf, buftop);
				XFREE(buff);
				break;

			case F_EXAMINE:
				/*
				 * Examine output - informative. *
				 * Name(#Num) or Name
				 */
				buff = unparse_object(player, b->thing, 0);
				XSAFELBSTR(buff, boolexp_buf, buftop);
				XFREE(buff);
				break;

			case F_DECOMPILE:

				/*
				 * Decompile output - should be usable on
				 * other MUSHes. *Name if player, Name if
				 * thing, else #Num
				 */
				switch (Good_obj(b->thing) ? Typeof(b->thing) : NOTYPE)
				{
				case TYPE_PLAYER:
					XSAFELBCHR('*', boolexp_buf, buftop);
					//[[fallthrough]];
					__attribute__((fallthrough));
				case TYPE_THING:
					safe_name(b->thing, boolexp_buf, buftop);
					break;

				default:
					XSAFELBCHR('#', boolexp_buf, buftop);
					XSAFELTOS(boolexp_buf, buftop, b->thing, LBUF_SIZE);
					break;
				}

				break;

			case F_FUNCTION:

				/*
				 * Function output - must be usable by @lock
				 * cmd.  *Name if player, else #Num
				 */
				switch (Good_obj(b->thing) ? Typeof(b->thing) : NOTYPE)
				{
				case TYPE_PLAYER:
					XSAFELBCHR('*', boolexp_buf, buftop);
					safe_name(b->thing, boolexp_buf, buftop);
					break;

				default:
					XSAFELBCHR('#', boolexp_buf, buftop);
					XSAFELTOS(boolexp_buf, buftop, b->thing, LBUF_SIZE);
					break;
				}
			}
		}
		else
		{
			buff = unparse_object_quiet(b->thing);
			XSAFELBSTR(buff, boolexp_buf, buftop);
			XFREE(buff);
		}

		break;

	case BOOLEXP_ATR:
	case BOOLEXP_EVAL:
		if (b->type == BOOLEXP_EVAL)
		{
			sep_ch = '/';
		}
		else
		{
			sep_ch = ':';
		}

		ap = atr_num(b->thing);

		if (ap && ap->number)
		{
			XSAFELBSTR((char *)ap->name, boolexp_buf, buftop);
		}
		else
		{
			XSAFELTOS(boolexp_buf, buftop, b->thing, LBUF_SIZE);
		}

		XSAFELBCHR(sep_ch, boolexp_buf, buftop);
		XSAFELBSTR((char *)b->sub1, boolexp_buf, buftop);
		break;

	default:
		log_write_raw(1, "ABORT! object_locks_unparse.c, bad boolexp type in unparse_boolexp1().\n");
		abort();
		break;
	}
}

/**
 * @brief Render a boolean expression in quiet form (no *UNLOCKED* marker)
 *
 * External
 *
 * @param player Player requesting the render
 * @param b Boolean expression tree to render
 * @return char* Newly allocated buffer containing the rendered expression
 */
char *unparse_boolexp_quiet(dbref player, BOOLEXP *b)
{
	char *boolexp_buf = XTEXT(LBUF_SIZE, "boolexp_buf");
	char *buftop;

	buftop = boolexp_buf;
	unparse_boolexp1(player, b, BOOLEXP_CONST, F_QUIET, boolexp_buf, &buftop);
	*buftop = '\0';

	return boolexp_buf;
}

/**
 * @brief Render a boolean expression for examine output (includes *UNLOCKED* handling)
 *
 * External
 *
 * @param player Player requesting the render
 * @param b Boolean expression tree to render
 * @return char* Newly allocated buffer containing the rendered expression
 */
char *unparse_boolexp(dbref player, BOOLEXP *b)
{
	char *boolexp_buf = XTEXT(LBUF_SIZE, "boolexp_buf");
	char *buftop;

	buftop = boolexp_buf;
	unparse_boolexp1(player, b, BOOLEXP_CONST, F_EXAMINE, boolexp_buf, &buftop);
	*buftop = '\0';

	return boolexp_buf;
}

/**
 * @brief Render a boolean expression in decompile form suitable for \@decompile/\@lock
 *
 * External
 *
 * @param player Player requesting the render
 * @param b Boolean expression tree to render
 * @return char* Newly allocated buffer containing the rendered expression
 */
char *unparse_boolexp_decompile(dbref player, BOOLEXP *b)
{
	char *boolexp_buf = XTEXT(LBUF_SIZE, "boolexp_buf");
	char *buftop;

	buftop = boolexp_buf;
	unparse_boolexp1(player, b, BOOLEXP_CONST, F_DECOMPILE, boolexp_buf, &buftop);
	*buftop = '\0';

	return boolexp_buf;
}

/**
 * @brief Render a boolean expression for function return strings
 *
 * External
 *
 * @param player Player requesting the render
 * @param b Boolean expression tree to render
 * @return char* Newly allocated buffer containing the rendered expression
 */
char *unparse_boolexp_function(dbref player, BOOLEXP *b)
{
	char *boolexp_buf = XTEXT(LBUF_SIZE, "boolexp_buf");
	char *buftop;

	buftop = boolexp_buf;
	unparse_boolexp1(player, b, BOOLEXP_CONST, F_FUNCTION, boolexp_buf, &buftop);
	*buftop = '\0';

	return boolexp_buf;
}

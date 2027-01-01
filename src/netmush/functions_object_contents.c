/**
 * @file functions_object_contents.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Object-focused built-ins: contents, exits and entrances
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

#include <string.h>

/**
 * @brief Return a partial list of contents of an object, starting from a
 *        specified element in the list and copying a specified number of
 *        elements.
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
void fun_xcon(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	dbref thing = NOTHING, it = NOTHING;
	char *bb_p = NULL;
	int i = 0, first = 0, last = 0;
	Delim osep;

	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 3, 4, buff, bufc))
	{
		return;
	}

	if (!delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 4, &osep, DELIM_STRING | DELIM_NULL | DELIM_CRLF))
	{
		return;
	}

	it = match_thing(player, fargs[0]);
	bb_p = *bufc;

	if (Good_loc(it) && (Examinable(player, it) || (Location(player) == it) || (it == cause)))
	{
		first = (int)strtol(fargs[1], (char **)NULL, 10);
		last = (int)strtol(fargs[2], (char **)NULL, 10);

		if ((first > 0) && (last > 0))
		{
			/**
			 * Move to the first object that we want
			 *
			 */
			for (thing = Contents(it), i = 1; (i < first) && (thing != NOTHING) && (Next(thing) != thing); thing = Next(thing), i++)
				;

			/**
			 * Grab objects until we reach the last one we want
			 *
			 */
			for (i = 0; (i < last) && (thing != NOTHING) && (Next(thing) != thing); thing = Next(thing), i++)
			{
				if (*bufc != bb_p)
				{
					print_separator(&osep, buff, bufc);
				}

				XSAFELBCHR('#', buff, bufc);
				XSAFELTOS(buff, bufc, thing, LBUF_SIZE);
			}
		}
	}
	else
	{
		XSAFENOTHING(buff, bufc);
	}
}

/**
 * @brief Return a list of contents.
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
void fun_lcon(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	dbref thing = NOTHING, it = NOTHING;
	char *bb_p = NULL;
	int exam = 0;
	Delim osep;

	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 1, 2, buff, bufc))
	{
		return;
	}

	if (!delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 2, &osep, DELIM_STRING | DELIM_NULL | DELIM_CRLF))
	{
		return;
	}

	it = match_thing(player, fargs[0]);
	bb_p = *bufc;

	exam = Good_loc(it) ? Examinable(player, it) : 0;
	if (Good_loc(it) && (exam || (Location(player) == it) || (it == cause)))
	{
		for (thing = Contents(it); (thing != NOTHING) && (Next(thing) != thing); thing = Next(thing))
		{
			if (*bufc != bb_p)
			{
				print_separator(&osep, buff, bufc);
			}
			XSAFELBCHR('#', buff, bufc);
			XSAFELTOS(buff, bufc, thing, LBUF_SIZE);
		}
	}
	else
	{
		XSAFENOTHING(buff, bufc);
	}
}

/**
 * @brief Return a list of exits.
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
void fun_lexits(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	dbref thing = NOTHING, it = NOTHING, parent = NOTHING;
	char *bb_p = NULL;
	int exam = 0, lev = 0, key = 0;
	Delim osep;

	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 1, 2, buff, bufc))
	{
		return;
	}

	if (!delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 2, &osep, DELIM_STRING | DELIM_NULL | DELIM_CRLF))
	{
		return;
	}

	it = match_thing(player, fargs[0]);

	if (!Good_obj(it) || !Has_exits(it))
	{
		XSAFENOTHING(buff, bufc);
		return;
	}

	exam = Examinable(player, it);

	if (!exam && (where_is(player) != it) && (it != cause))
	{
		XSAFENOTHING(buff, bufc);
		return;
	}

	/**
	 * Return info for all parent levels
	 *
	 */
	bb_p = *bufc;
	/* Cache base dark once for the original object */
	int base_dark_flag = Dark(it) ? VE_BASE_DARK : 0;
	for (lev = 0, parent = it; (Good_obj(parent) && (lev < mushconf.parent_nest_lim)); parent = Parent(parent), lev++)
	{
		/**
		 * Look for exits at each level
		 *
		 */
		if (!Has_exits(parent))
		{
			continue;
		}

		key = 0;
		if (Examinable(player, parent))
			key |= VE_LOC_XAM;
		if (Dark(parent))
			key |= VE_LOC_DARK;
		/* Reuse cached base dark flag for the starting room/object */
		key |= base_dark_flag;

		for (thing = Exits(parent); (thing != NOTHING) && (Next(thing) != thing); thing = Next(thing))
		{
			if (Exit_Visible(thing, player, key))
			{
				if (*bufc != bb_p)
				{
					print_separator(&osep, buff, bufc);
				}

				XSAFELBCHR('#', buff, bufc);
				XSAFELTOS(buff, bufc, thing, LBUF_SIZE);
			}
		}
	}
	return;
}

/**
 * @brief Approximate equivalent of \@entrances command.
 *        Borrowed in part from PennMUSH.
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player DBref of player
 * @param caller Not used
 * @param cause Not used
 * @param fargs Function's arguments
 * @param nfargs Number of function's arguments
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_entrances(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	dbref thing, i;
	char *bb_p;
	int low_bound, high_bound, control_thing;
	int find_ex, find_th, find_pl, find_rm;

	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 0, 4, buff, bufc))
	{
		return;
	}

	if (nfargs >= 3)
	{
		low_bound = (int)strtol(fargs[2] + (fargs[2][0] == NUMBER_TOKEN), (char **)NULL, 10);

		if (!Good_dbref(low_bound))
		{
			low_bound = 0;
		}
	}
	else
	{
		low_bound = 0;
	}

	if (nfargs == 4)
	{
		high_bound = (int)strtol(fargs[3] + (fargs[3][0] == NUMBER_TOKEN), (char **)NULL, 10);

		if (!Good_dbref(high_bound))
		{
			high_bound = mushstate.db_top - 1;
		}
	}
	else
	{
		high_bound = mushstate.db_top - 1;
	}

	find_ex = find_th = find_pl = find_rm = 0;

	if (nfargs >= 2)
	{
		for (bb_p = fargs[1]; *bb_p; ++bb_p)
		{
			switch (*bb_p)
			{
			case 'a':
			case 'A':
				find_ex = find_th = find_pl = find_rm = 1;
				break;

			case 'e':
			case 'E':
				find_ex = 1;
				break;

			case 't':
			case 'T':
				find_th = 1;
				break;

			case 'p':
			case 'P':
				find_pl = 1;
				break;

			case 'r':
			case 'R':
				find_rm = 1;
				break;

			default:
				XSAFELBSTR("#-1 INVALID TYPE", buff, bufc);
				return;
			}
		}
	}

	if (!find_ex && !find_th && !find_pl && !find_rm)
	{
		find_ex = find_th = find_pl = find_rm = 1;
	}

	if (!fargs[0] || !*fargs[0])
	{
		if (Has_location(player))
		{
			thing = Location(player);
		}
		else
		{
			thing = player;
		}

		if (!Good_obj(thing))
		{
			XSAFENOTHING(buff, bufc);
			return;
		}
	}
	else
	{
		init_match(player, fargs[0], NOTYPE);
		match_everything(MAT_EXIT_PARENTS);
		thing = noisy_match_result();

		if (!Good_obj(thing))
		{
			XSAFENOTHING(buff, bufc);
			return;
		}
	}

	if (!payfor(player, mushconf.searchcost))
	{
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "You don't have enough %s.", mushconf.many_coins);
		XSAFENOTHING(buff, bufc);
		return;
	}

	control_thing = Examinable(player, thing);
	bb_p = *bufc;

	for (i = low_bound; i <= high_bound; i++)
	{
		/* Cheap type/location checks first, defer Examinable unless needed */
		int match_exit = find_ex && isExit(i) && (Location(i) == thing);
		int match_room = find_rm && isRoom(i) && (Dropto(i) == thing);
		int match_thing = find_th && isThing(i) && (Home(i) == thing);
		int match_player = find_pl && isPlayer(i) && (Home(i) == thing);

		if (!(match_exit || match_room || match_thing || match_player))
		{
			continue;
		}

		if (!control_thing && !Examinable(player, i))
		{
			continue;
		}

		if (*bufc != bb_p)
		{
			XSAFELBCHR(' ', buff, bufc);
		}

		XSAFELBCHR('#', buff, bufc);
		XSAFELTOS(buff, bufc, i, LBUF_SIZE);
	}
}

/**
 * @brief lplayers(), lthings(), nplayers(), nthings() and ncon(): list or count what is in a place
 *
 * Only the connected players are there, and a player who hides only for those who can see it.
 */
void handle_contents(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	const dbref place = match_thing(player, fargs[0]);
	const bool players = Is_Func(CONTENTS_PLAYERS), things = Is_Func(CONTENTS_THINGS), counted = Is_Func(CONTENTS_COUNT);
	int count = 0;

	if (!Good_obj(place))
	{
		XSAFENOMATCH(buff, bufc);
		return;
	}

	if (Has_contents(place) && !Examinable(player, place) && Location(player) != place && place != cause)
	{
		XSAFENOPERM(buff, bufc);
		return;
	}

	for (dbref thing = Has_contents(place) ? Contents(place) : NOTHING; thing != NOTHING; thing = (Next(thing) != thing) ? Next(thing) : NOTHING)
	{
		if ((players && (!isPlayer(thing) || !Connected(thing) || (Hidden(thing) && !See_Hidden(player)))) || (things && !isThing(thing)))
		{
			continue;
		}

		if (!counted)
		{
			XSAFESPRINTF(buff, bufc, count ? " #%d" : "#%d", thing);
		}

		count++;
	}

	if (counted)
	{
		XSAFELTOS(buff, bufc, count, LBUF_SIZE);
	}
}

/** @brief followers(\<object>), following(\<object>): who follows this object, and who it follows */
void handle_follow(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	const dbref thing = match_thing(player, fargs[0]);

	if (!Good_obj(thing))
	{
		XSAFENOMATCH(buff, bufc);
	}
	else if (!Controls(player, thing))
	{
		XSAFENOPERM(buff, bufc);
	}
	else
	{
		follow_list(thing, Is_Func(FOLLOW_FOLLOWERS), buff, bufc);
	}
}

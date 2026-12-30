/**
 * @file cmd_scan.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Find which objects answer to a command, without running it: \@scan and scan()
 * @ingroup cmd
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 * The idea and the switches come from TinyMUX, and scan() from PennMUSH.
 */

#include "config.h"

#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"

#include <string.h>

/* Parts of SCAN_SELF, for scan() */
#define SCAN_ME 16
#define SCAN_INVENTORY 32
#define SCAN_ALL (SCAN_SELF | SCAN_ROOM | SCAN_ZONE | SCAN_GLOBALS)

/** A search in progress */
typedef struct scan
{
	dbref viewer; /*!< Who asks: only the attributes that this object can see are named */
	dbref player; /*!< Who would type the command */
	char *text;		   /*!< Command that is searched */
	const char *title; /*!< Place that is searched, until it is shown */
	int found;		   /*!< Number of attributes that match */
	char *buff;		   /*!< For scan(): what it returns. NULL for \@scan */
	char **bufc;	   /*!< Its end */
	char *start;	   /*!< Its start */
} SCAN;

/**
 * @brief Return the attributes of an object that match: #1/ATTR #1/OTHER
 *
 * @param scan  What to search
 * @param thing Object
 * @param names Buffer of the list
 */
static void return_matches(SCAN *scan, dbref thing, char *names)
{
	while (names && *names)
	{
		char *name = split_token(&names, &SPACE_DELIM);

		if (*scan->bufc != scan->start)
		{
			XSAFELBCHR(' ', scan->buff, scan->bufc);
		}

		XSAFESPRINTF(scan->buff, scan->bufc, "#%d", thing);
		XSAFELBCHR('/', scan->buff, scan->bufc);
		XSAFELBSTR(name, scan->buff, scan->bufc);
	}
}

/**
 * @brief Show what matches on an object, or on one of its parents
 *
 * @param scan   What to search
 * @param thing  Object
 * @param parent Object that has the attributes
 * @param names  Attributes found
 * @param note   Text to add
 */
static void show_matches(SCAN *scan, dbref thing, dbref parent, const char *names, const char *note)
{
	char *name = unparse_object(scan->player, thing, 0), *from = (parent == thing) ? NULL : unparse_object(scan->player, parent, 0);

	if (scan->title)
	{
		notify(scan->player, scan->title);
		scan->title = NULL;
	}

	notify_check(scan->player, scan->player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "  %s: %s%s%s%s", name, names, from ? ", from its parent " : "", from ? from : "", note);
	XFREE(name);
	XFREE(from);
}

/**
 * @brief Search on an object, in the order of atr_match()
 *
 * @param check_parents Does the server look at the parents of this object?
 * @param scan  What to search
 * @param thing Object
 */
static void scan_object(SCAN *scan, dbref thing, bool check_parents)
{
	const char *note = "";
	dbref parent = thing, unchecked = thing;

	if (Halted(thing))
	{
		note = " [ignored: the object is HALT]";
	}
	else if (mushconf.req_cmds_flag && !Has_Commands(thing))
	{
		note = " [ignored: the object has no COMMANDS flag]";
	}

	nhashflush(&mushstate.parent_htab, 0);

	for (int level = 0; Good_obj(parent) && level < mushconf.parent_nest_lim; parent = Parent(parent), level++)
	{
		int count = 0;
		char *names = matching_commands(scan->viewer, parent, scan->text, level > 0, &count);

		if (count)
		{
			/* The server stops at the first lock that refuses: the one of the object, then those of its parents */
			for (; !*note && unchecked != NOTHING; unchecked = (unchecked == parent) ? NOTHING : Parent(unchecked))
			{
				if (!could_doit(scan->player, unchecked, A_LUSE))
				{
					note = (unchecked == thing) ? " [ignored: you do not pass its UseLock]" : " [ignored: you do not pass the UseLock of a parent]";
				}
			}

			unchecked = Parent(parent);

			if (!scan->buff)
			{
				show_matches(scan, thing, parent, names, note);
				scan->found += count;
			}
			else if (!*note)
			{
				return_matches(scan, thing, names);
				scan->found += count;
			}
		}

		XFREE(names);

		if (!check_parents || Orphan(thing))
		{
			break;
		}
	}
}

/**
 * @brief Search on the objects that another one contains
 *
 * @param scan          What to search
 * @param container     Place
 * @param check_parents Also on the parents
 */
static void scan_contents(SCAN *scan, dbref container, bool check_parents)
{
	for (dbref thing = Contents(container); thing != NOTHING; thing = (Next(thing) == thing) ? NOTHING : Next(thing))
	{
		if (thing != scan->player)
		{
			scan_object(scan, thing, check_parents);
		}
	}
}

/**
 * @brief Search in the parents of an object that are zones, as match_parent_zones()
 *
 * @param scan          What to search
 * @param thing         Object
 * @param check_parents Also on the parents
 */
static void scan_parent_zones(SCAN *scan, dbref thing, bool check_parents)
{
	dbref parent = Parent(thing);

	for (int count = 0; Good_obj(parent) && ParentZone(parent) && count < mushconf.parent_nest_lim; count++, parent = Parent(parent))
	{
		if (Has_contents(parent))
		{
			scan_contents(scan, parent, check_parents);
		}
	}
}

/**
 * @brief Search in the zones of the player and of the location, as try_softcode()
 *
 * @param scan     What to search
 * @param location Place of the player
 */
static void scan_zones(SCAN *scan, dbref location)
{
	dbref player = scan->player, zone = Good_obj(location) ? Zone(location) : NOTHING;

	if (mushconf.local_masters)
	{
		if (Good_obj(location))
		{
			scan_parent_zones(scan, location, mushconf.match_zone_parents);
		}

		if (!Good_obj(location) || (Parent(player) != location && Parent(player) != Parent(location)))
		{
			scan_parent_zones(scan, player, false);
		}
	}

	if (mushconf.have_zones)
	{
		if (Good_obj(zone) && isRoom(zone))
		{
			if (zone != location)
			{
				scan_contents(scan, zone, true);
			}
		}
		else if (Good_obj(zone))
		{
			scan_object(scan, zone, true);
		}

		if (Good_obj(Zone(player)) && Zone(player) != zone)
		{
			scan_object(scan, Zone(player), true);
		}
	}
}

/**
 * @brief Search in the places where the server would look, in the same order
 *
 * @param key	Places
 * @param stop	Stop after the first place that has an answer
 * @param scan What to search
 */
static void scan_places(SCAN *scan, int key, bool stop)
{
	dbref player = scan->player, location = Has_location(player) ? Location(player) : NOTHING;

	if (key & (SCAN_SELF | SCAN_ME | SCAN_INVENTORY))
	{
		scan->title = "You, and what you carry:";

		if ((key & (SCAN_SELF | SCAN_ME)) && mushconf.match_mine && (!isPlayer(player) || mushconf.match_mine_pl))
		{
			scan_object(scan, player, true);
		}

		if ((key & (SCAN_SELF | SCAN_INVENTORY)) && Has_contents(player))
		{
			scan_contents(scan, player, true);
		}
	}

	if ((key & SCAN_ROOM) && Good_obj(location) && !(stop && scan->found))
	{
		scan->title = "The place where you are, and what is in it:";
		scan_contents(scan, location, true);
		scan_object(scan, location, true);
	}

	if ((key & SCAN_ZONE) && !(stop && scan->found))
	{
		scan->title = "The zones, if nothing above answers:";
		scan_zones(scan, location);
	}

	if ((key & SCAN_GLOBALS) && Good_loc(mushconf.master_room) && !(stop && scan->found))
	{
		scan->title = "The master room, if nothing above answers:";
		scan_contents(scan, mushconf.master_room, false);
		scan_object(scan, mushconf.master_room, false);
	}
}

/** @brief Find the $-commands that match a text, in all the places where the server would look */
void do_scan(dbref player, dbref cause __attribute__((unused)), int key, char *text)
{
	SCAN scan = {player, player, text, NULL, 0, NULL, NULL, NULL};

	if (!text || !*text)
	{
		notify(player, "Which command do you want to find?");
		return;
	}

	scan_places(&scan, key ? key : SCAN_ALL, false);

	if (!scan.found)
	{
		notify(player, "Nothing that you can examine answers to that.");
	}
}

/** @brief scan([\<looker>,] \<command>[, \<places>]): the attributes that would answer to a command */
void fun_scan(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	static const struct
	{
		const char *name;
		int key;
	} places[] = {{"me", SCAN_ME}, {"inventory", SCAN_INVENTORY}, {"self", SCAN_SELF}, {"room", SCAN_ROOM}, {"zone", SCAN_ZONE}, {"globals", SCAN_GLOBALS}, {"all", SCAN_ALL}};
	char *words = NULL;
	int key = 0;
	bool stop = false;

	(void)caller;
	(void)cause;
	(void)cargs;
	(void)ncargs;

	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 1, 3, buff, bufc))
	{
		return;
	}

	SCAN scan = {player, player, fargs[(nfargs > 1) ? 1 : 0], NULL, 0, buff, bufc, *bufc};

	if (nfargs > 1)
	{
		scan.player = match_thing(player, fargs[0]);

		if (!Good_obj(scan.player))
		{
			XSAFENOMATCH(buff, bufc);
			return;
		}

		if (!See_All(player) && !Controls(player, scan.player))
		{
			XSAFENOPERM(buff, bufc);
			return;
		}
	}

	words = (nfargs > 2) ? trim_space_sep(fargs[2], &SPACE_DELIM) : NULL;

	while (words && *words)
	{
		char *word = split_token(&words, &SPACE_DELIM);
		size_t i = 0;

		if (!strcasecmp(word, "break"))
		{
			stop = true;
			continue;
		}

		while (i < sizeof(places) / sizeof(places[0]) && strcasecmp(word, places[i].name))
		{
			i++;
		}

		if (i == sizeof(places) / sizeof(places[0]))
		{
			XSAFELBSTR("#-1 INVALID ARGUMENT", buff, bufc);
			return;
		}

		key |= places[i].key;
	}

	if (*scan.text)
	{
		scan_places(&scan, key ? key : SCAN_ALL, stop);
	}
}

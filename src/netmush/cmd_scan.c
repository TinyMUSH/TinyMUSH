/**
 * @file cmd_scan.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Find which objects answer to a command, without running it: @scan
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2025 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 * The idea and the switches come from TinyMUX.
 */

#include "config.h"

#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"

#include <string.h>

/** A search in progress */
typedef struct scan
{
	dbref player;
	char *text;		   /*!< Command that is searched */
	const char *title; /*!< Place that is searched, until it is shown */
	int found;		   /*!< Number of attributes that match */
} SCAN;

/** @brief Show what matches on an object, or on one of its parents */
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
		char *names = matching_commands(scan->player, parent, scan->text, level > 0, &count);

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

			show_matches(scan, thing, parent, names, note);
			scan->found += count;
		}

		XFREE(names);

		if (!check_parents || Orphan(thing))
		{
			break;
		}
	}
}

/** @brief Search on the objects that another one contains */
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

/** @brief Search in the parents of an object that are zones, as match_parent_zones() */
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

/** @brief Search in the zones of the player and of the location, as try_softcode() */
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

/** @brief Find the $-commands that match a text, in all the places where the server would look */
void do_scan(dbref player, dbref cause __attribute__((unused)), int key, char *text)
{
	dbref location = Has_location(player) ? Location(player) : NOTHING;
	SCAN scan = {player, text, NULL, 0};

	if (!text || !*text)
	{
		notify(player, "Which command do you want to find?");
		return;
	}

	key = key ? key : (SCAN_SELF | SCAN_ROOM | SCAN_ZONE | SCAN_GLOBALS);

	if (key & SCAN_SELF)
	{
		scan.title = "You, and what you carry:";

		if (mushconf.match_mine && (!isPlayer(player) || mushconf.match_mine_pl))
		{
			scan_object(&scan, player, true);
		}

		if (Has_contents(player))
		{
			scan_contents(&scan, player, true);
		}
	}

	if ((key & SCAN_ROOM) && Good_obj(location))
	{
		scan.title = "The place where you are, and what is in it:";
		scan_contents(&scan, location, true);
		scan_object(&scan, location, true);
	}

	if (key & SCAN_ZONE)
	{
		scan.title = "The zones, if nothing above answers:";
		scan_zones(&scan, location);
	}

	if ((key & SCAN_GLOBALS) && Good_loc(mushconf.master_room))
	{
		scan.title = "The master room, if nothing above answers:";
		scan_contents(&scan, mushconf.master_room, false);
		scan_object(&scan, mushconf.master_room, false);
	}

	if (!scan.found)
	{
		notify(player, "Nothing that you can examine answers to that.");
	}
}

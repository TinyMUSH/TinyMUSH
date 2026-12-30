/**
 * @file functions_object_route.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Paths between the rooms: route(), lrooms()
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

#define ROOMS_PER_CALL 50	/*!< Rooms that count for one more function: a command cannot search the map without end */
#define LROOMS_MAX_DEPTH 50 /*!< Longest distance for lrooms() */

/** @brief Tell if a path can use this exit. A DARK exit is a secret: it is only for those who can examine it */
static bool route_uses(dbref player, dbref exit)
{
	if (!isExit(exit))
	{
		return false;
	}

	const dbref room = Location(exit);
	return Good_obj(room) && isRoom(room) && Navigable(room) && !Going(room) && (!Dark(exit) || Examinable(player, exit));
}

/** @brief Tell if this exit, of a path found before, still goes from this room to another room of the map */
bool route_still_uses(dbref player, dbref room, dbref exit)
{
	int level = 0;

	if (!Good_obj(exit) || !route_uses(player, exit))
	{
		return false;
	}

	for (dbref parent = room; Good_obj(parent) && level < mushconf.parent_nest_lim; parent = Parent(parent), level++)
	{
		if (Has_exits(parent) && Exits(exit) == parent)
		{
			return true;
		}
	}

	return false;
}

/**
 * @brief Find the shortest path between two rooms, through the rooms that are NAVIGABLE
 *
 * The locks are not checked: a door can open before the traveler comes to it.
 *
 * @param player Who asks, or who travels
 * @param from   First room
 * @param to     Last room, not the same
 * @param length Number of exits of the path
 * @return dbref* Exits to take, to free with XFREE(), or NULL if there is no path
 */
dbref *route_find(dbref player, dbref from, dbref to, int *length)
{
	*length = 0;

	if (!Navigable(from) || !Navigable(to) || from == to)
	{
		return NULL;
	}

	/* For each room: the exit that found it plus one, and the room of this exit. Zero: not found yet */
	dbref *found_by = XCALLOC(mushstate.db_top, sizeof(dbref), "found_by");
	dbref *found_from = XCALLOC(mushstate.db_top, sizeof(dbref), "found_from");
	dbref *rooms = XCALLOC(mushstate.db_top, sizeof(dbref), "rooms");
	int count = 1, next = 0;
	rooms[0] = from;

	while (next < count && !found_by[to])
	{
		const dbref room = rooms[next++];
		int level = 0;

		for (dbref parent = room; Good_obj(parent) && level < mushconf.parent_nest_lim; parent = Parent(parent), level++)
		{
			for (dbref exit = Has_exits(parent) ? Exits(parent) : NOTHING; exit != NOTHING; exit = (Next(exit) != exit) ? Next(exit) : NOTHING)
			{
				if (route_uses(player, exit) && Location(exit) != from && !found_by[Location(exit)])
				{
					found_by[Location(exit)] = exit + 1;
					found_from[Location(exit)] = room;
					rooms[count++] = Location(exit);
				}
			}
		}
	}

	mushstate.func_invk_ctr += next / ROOMS_PER_CALL;
	dbref *path = NULL;

	if (found_by[to])
	{
		for (dbref room = to; room != from; room = found_from[room])
		{
			(*length)++;
		}

		path = XCALLOC(*length, sizeof(dbref), "path");
		int step = *length;

		for (dbref room = to; room != from; room = found_from[room])
		{
			path[--step] = found_by[room] - 1;
		}
	}

	XFREE(rooms);
	XFREE(found_from);
	XFREE(found_by);
	return path;
}

/** Options of route() */
enum
{
	ROUTE_DISTANCE = 1,
	ROUTE_PATH = 2,
	ROUTE_LOCKED = 4
};

/** @brief Read the options of route(). Return -1 if one of them does not exist */
static int route_options(const char *text)
{
	char *copy = XSTRDUP(text, "copy"), *next = NULL;
	int options = 0;

	for (char *word = strtok_r(copy, " ", &next); word && options >= 0; word = strtok_r(NULL, " ", &next))
	{
		if (!string_compare(word, "distance"))
		{
			options |= ROUTE_DISTANCE;
		}
		else if (!string_compare(word, "path"))
		{
			options |= ROUTE_PATH;
		}
		else if (!string_compare(word, "locked"))
		{
			options |= ROUTE_LOCKED;
		}
		else if (string_compare(word, "rebuild")) /* TinyMUX keeps tables that it can build again. We have none */
		{
			options = -1;
		}
	}

	XFREE(copy);
	return options;
}

/** @brief route(\<from>, \<to>[, \<options>]): the exit to take, the whole path, or its length */
void fun_route(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 2, 3, buff, bufc))
	{
		return;
	}

	const dbref from = match_thing(player, fargs[0]), to = match_thing(player, fargs[1]);
	const int options = (nfargs > 2) ? route_options(fargs[2]) : 0;

	if (!Good_obj(from) || !Good_obj(to))
	{
		XSAFENOMATCH(buff, bufc);
		return;
	}

	if (options < 0 || !isRoom(from) || !isRoom(to))
	{
		XSAFELBSTR("#-2", buff, bufc);
		return;
	}

	if (from == to)
	{
		XSAFELBSTR((options & ROUTE_DISTANCE) ? "0" : (options & ROUTE_PATH) ? "" : "#-1", buff, bufc);
		return;
	}

	if (!Navigable(from) || !Navigable(to))
	{
		XSAFELBSTR("#-1 NOT NAVIGABLE", buff, bufc);
		return;
	}

	int length = 0;
	dbref *path = route_find(player, from, to, &length);

	if (!path)
	{
		XSAFELBSTR("#-1 NO ROUTE", buff, bufc);
		return;
	}

	if ((options & ROUTE_LOCKED) && !could_doit(player, path[0], A_LOCK))
	{
		XSAFELBSTR("#-1 EXIT IMPASSABLE", buff, bufc);
	}
	else if (options & ROUTE_PATH)
	{
		for (int i = 0; i < length; i++)
		{
			XSAFESPRINTF(buff, bufc, i ? " #%d" : "#%d", path[i]);
		}
	}
	else if (options & ROUTE_DISTANCE)
	{
		XSAFELTOS(buff, bufc, length, LBUF_SIZE);
	}
	else
	{
		XSAFESPRINTF(buff, bufc, "#%d", path[0]);
	}

	XFREE(path);
}

/** @brief lrooms(\<room>[, \<depth>[, \<all>]]): the rooms around this one, through the exits that the player sees */
void fun_lrooms(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 1, 3, buff, bufc))
	{
		return;
	}

	const dbref start = match_thing(player, fargs[0]);
	const long depth = (nfargs > 1 && *fargs[1]) ? strtol(fargs[1], NULL, 10) : 1;
	const bool all = (nfargs < 3 || !*fargs[2]) ? true : xlate(fargs[2]);

	if (!Good_obj(start))
	{
		XSAFENOMATCH(buff, bufc);
		return;
	}

	if (!isRoom(start))
	{
		XSAFELBSTR("#-1 FIRST ARGUMENT MUST BE A ROOM", buff, bufc);
		return;
	}

	if (depth < 0)
	{
		XSAFELBSTR("#-1 SECOND ARGUMENT MUST BE A POSITIVE NUMBER", buff, bufc);
		return;
	}

	if (depth > LROOMS_MAX_DEPTH)
	{
		XSAFELBSTR("#-1 SECOND ARGUMENT IS TOO LARGE", buff, bufc);
		return;
	}

	/* For each room: its distance plus one. Zero: not found yet */
	unsigned char *distance = XCALLOC(mushstate.db_top, sizeof(unsigned char), "distance");
	dbref *rooms = XCALLOC(mushstate.db_top, sizeof(dbref), "rooms");
	int count = 1, next = 0;
	rooms[0] = start;
	distance[start] = 1;

	while (next < count && distance[rooms[next]] <= depth)
	{
		const dbref room = rooms[next++];
		int level = 0;

		for (dbref parent = room; Good_obj(parent) && level < mushconf.parent_nest_lim; parent = Parent(parent), level++)
		{
			const int key = (Examinable(player, parent) ? VE_LOC_XAM : 0) | (Dark(parent) ? VE_LOC_DARK : 0) | (Dark(room) ? VE_BASE_DARK : 0);

			for (dbref exit = Has_exits(parent) ? Exits(parent) : NOTHING; exit != NOTHING; exit = (Next(exit) != exit) ? Next(exit) : NOTHING)
			{
				const dbref place = Location(exit);

				if (Good_obj(place) && isRoom(place) && !distance[place] && Exit_Visible(exit, player, key))
				{
					distance[place] = distance[room] + 1;
					rooms[count++] = place;
				}
			}
		}
	}

	mushstate.func_invk_ctr += next / ROOMS_PER_CALL;
	const char *format = "#%d";

	for (dbref room = 0; room < mushstate.db_top; room++)
	{
		if (distance[room] && room != start && (all || distance[room] == depth + 1) && (Examinable(player, room) || Location(player) == room || room == cause))
		{
			XSAFESPRINTF(buff, bufc, format, room);
			format = " #%d";
		}
	}

	XFREE(rooms);
	XFREE(distance);
}

/**
 * @file cmd_walk.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Objects that travel by themselves, one exit per second: \@walk, \@patrol
 * @ingroup cmd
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

#include <stdarg.h>
#include <stdbool.h>
#include <string.h>
#include <time.h>

/** An object that travels */
typedef struct walk
{
	dbref object;	   /*!< Who travels */
	dbref player;	   /*!< Who asked */
	int key;		   /*!< Switches of the command */
	dbref *stops;	   /*!< Rooms to visit: only one for \@walk */
	int nstops;		   /*!< Number of these rooms */
	int stop;		   /*!< The one where it goes now */
	dbref *path;	   /*!< Exits to take to go there, or NULL */
	int length;		   /*!< Number of these exits */
	int done;		   /*!< Exits already taken */
	int unreachable;   /*!< Stops without a path, since the last move */
	bool told;		   /*!< The player knows what stops it now */
	bool ended;		   /*!< To remove. Softcode can end a travel during its own step */
	struct walk *next; /*!< Next travel */
} WALK;

static WALK *walks = NULL; /*!< All the travels */
static bool steps_in_progress = false; /*!< The list is in use: nothing can be removed from it */

/** @brief Tell something to the player who asked for this travel, if the object is still theirs */
static void PRINTF_FORMAT(2, 3) walk_tell(const WALK *walk, const char *format, ...)
{
	if ((walk->key & WALK_QUIET) || !Good_obj(walk->player) || !Good_obj(walk->object) || !Controls(walk->player, walk->object))
	{
		return;
	}

	char *text = XMALLOC(LBUF_SIZE, "text");
	va_list ap;
	va_start(ap, format);
	XVSNPRINTF(text, LBUF_SIZE, format, ap);
	va_end(ap);
	notify_check(walk->player, walk->player, MSG_PUP_ALWAYS | MSG_ME, "%s %s", Name(walk->object), text);
	XFREE(text);
}

/** @brief Forget the path: the next step looks for another one */
static void walk_forget_path(WALK *walk)
{
	XFREE(walk->path);
	walk->path = NULL;
	walk->length = walk->done = 0;
}

/** @brief Remove the travels that ended, unless the list is in use */
static void walk_clean(void)
{
	if (steps_in_progress)
	{
		return;
	}

	for (WALK **link = &walks; *link;)
	{
		WALK *walk = *link;

		if (!walk->ended)
		{
			link = &walk->next;
			continue;
		}

		*link = walk->next;
		walk_forget_path(walk);
		XFREE(walk->stops);
		XFREE(walk);
	}
}

/**
 * @brief End the travels of an object, or of all the objects of a player
 *
 * @param owner  Owner of the objects, or NOTHING for everybody
 * @param object Object, or NOTHING for all of them
 * @return int Number of travels that ended
 */
int walk_halt(dbref owner, dbref object)
{
	int count = 0;

	for (WALK *walk = walks; walk; walk = walk->next)
	{
		if (!walk->ended && (object == NOTHING || object == walk->object) && (owner == NOTHING || owner == Owner(walk->object)))
		{
			walk->ended = true;
			count++;
		}
	}

	walk_clean();
	return count;
}

/** @brief Find the exit to take now, or NOTHING. The path is only looked for again if the map changed */
static dbref walk_next_exit(WALK *walk, dbref room)
{
	if (!walk->path || walk->done >= walk->length || !route_still_uses(walk->object, room, walk->path[walk->done]))
	{
		walk_forget_path(walk);
		walk->path = route_find(walk->object, room, walk->stops[walk->stop], &walk->length);
	}

	return walk->path ? walk->path[walk->done] : NOTHING;
}

/** @brief There is no path to the next stop: a patrol tries the others */
static void walk_no_route(WALK *walk)
{
	walk->ended = !(walk->key & WALK_PATROL) || ++walk->unreachable >= walk->nstops;

	if (walk->ended || !walk->told)
	{
		walk_tell(walk, walk->ended ? "can't find a route from here." : "can't find a route to #%d.", walk->stops[walk->stop]);
	}

	walk->told = true;
	walk->stop = (walk->stop + 1) % walk->nstops;
}

/** @brief An exit does not let the object pass: a patrol waits in front of it */
static void walk_blocked(WALK *walk)
{
	if (!walk->told)
	{
		walk_tell(walk, "was blocked at an exit.");
	}

	walk->told = true;
	walk->ended = !(walk->key & WALK_PATROL);
}

/** @brief Make an object take one exit */
static void walk_step(WALK *walk)
{
	const dbref object = walk->object;

	if (!Good_obj(object) || Going(object) || Halted(object))
	{
		walk->ended = true;
		return;
	}

	const dbref room = Location(object);

	if (!Good_obj(room) || !isRoom(room))
	{
		walk_tell(walk, "is not in a room any more, and stops.");
		walk->ended = true;
		return;
	}

	if (room == walk->stops[walk->stop])
	{
		if (!(walk->key & WALK_PATROL))
		{
			walk_tell(walk, "has arrived at its destination.");
			walk->ended = true;
			return;
		}

		walk->stop = (walk->stop + 1) % walk->nstops;
		walk_forget_path(walk);

		if (room == walk->stops[walk->stop])
		{
			return;
		}
	}

	const dbref exit = walk_next_exit(walk, room);

	if (exit == NOTHING)
	{
		walk_no_route(walk);
		return;
	}

	if ((walk->key & WALK_LOCKED) && !could_doit(object, exit, A_LOCK))
	{
		walk_blocked(walk);
		return;
	}

	if (!walk->ended)
	{
		move_exit(object, exit, 0, "You can't go that way.", ((walk->key & WALK_QUIET) && Controls(object, exit)) ? HUSH_EXIT : 0);
	}

	if (walk->ended || !Good_obj(object))
	{
		return;
	}

	if (Location(object) == room)
	{
		walk_blocked(walk);
		return;
	}

	walk->done++;
	walk->unreachable = 0;
	walk->told = false;

	if (!(walk->key & WALK_PATROL) && Location(object) == walk->stops[0])
	{
		walk_tell(walk, "has arrived at its destination.");
		walk->ended = true;
	}
}

/** @brief Make every object that travels take one exit. Called every second */
void walk_do_second(void)
{
	if (!walks || !(mushconf.control_flags & CF_DEQUEUE))
	{
		return;
	}

	char *cmdsave = mushstate.debug_cmd;
	mushstate.debug_cmd = (char *)"< walk >";
	steps_in_progress = true;

	for (WALK *walk = walks; walk; walk = walk->next)
	{
		if (!walk->ended)
		{
			/* The softcode of the exits and of the rooms has the limits of a new command */
			mushstate.func_invk_ctr = 0;
			mushstate.f_limitmask = 0;
			mushstate.cmd_invk_ctr = 0;
			mushstate.cputime_base = clock();
			mushstate.curr_player = mushstate.curr_enactor = walk->object;
			walk_step(walk);
		}
	}

	mushstate.func_invk_ctr = 0;
	steps_in_progress = false;
	walk_clean();
	mushstate.debug_cmd = cmdsave;
}

/**
 * @brief Read the rooms to visit. Return their number, or 0 if one of them is wrong
 *
 * @param player Who does it
 * @param key    Switches
 * @param text   List, which is changed
 * @param stops  Gets the rooms
 * @param max    How many at most
 */
static int walk_read_stops(dbref player, int key, char *text, dbref *stops, int max)
{
	int count = 0;
	char *next = NULL;

	/* @walk only takes one room, that can have several words */
	for (char *word = (key & WALK_PATROL) ? strtok_r(text, " ", &next) : text; word && count < max; word = (key & WALK_PATROL) ? strtok_r(NULL, " ", &next) : NULL)
	{
		init_match(player, word, TYPE_ROOM);
		match_everything(MAT_NO_EXITS);
		const dbref room = match_result();

		if (!Good_obj(room) || !isRoom(room))
		{
			notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "\"%s\" is not a room.", word);
			return 0;
		}

		stops[count++] = room;
	}

	return count;
}

/** @brief Count the objects of a player that travel */
static int walk_count(dbref owner)
{
	int count = 0;

	for (const WALK *walk = walks; walk; walk = walk->next)
	{
		count += !walk->ended && Owner(walk->object) == owner;
	}

	return count;
}

/**
 * @brief \@walk \<object>=\<room> and \@patrol \<object>=\<room> \<room>...
 *
 * @param player Who does it
 * @param cause  Object that started everything
 * @param key    Switches
 * @param what   Object
 * @param where  Room, or rooms for \@patrol
 */
void do_walk(dbref player, dbref cause, int key, char *what, char *where)
{
	const bool patrol = key & WALK_PATROL;
	init_match(player, what, NOTYPE);
	match_everything(0);
	const dbref object = noisy_match_result();

	if (!Good_obj(object))
	{
		return;
	}

	if (!Controls(player, object))
	{
		notify_quiet(player, NOPERM_MESSAGE);
		return;
	}

	if (key & WALK_STOP)
	{
		const int count = walk_halt(NOTHING, object);
		notify_quiet(player, !count ? "It is not walking." : patrol ? "Patrol cancelled." : "Walk cancelled.");
		return;
	}

	if (!isThing(object))
	{
		notify_quiet(player, patrol ? "Only things can patrol." : "Only things can walk.");
		return;
	}

	if (!where || !*where)
	{
		notify_quiet(player, patrol ? "Patrol where?" : "Walk where?");
		return;
	}

	if (!Good_obj(Location(object)) || !isRoom(Location(object)))
	{
		notify_quiet(player, "It must be in a room.");
		return;
	}

	if (Halted(object))
	{
		notify_quiet(player, "It is HALTED.");
		return;
	}

	const int max = patrol ? (int)(strlen(where) / 2 + 1) : 1;
	dbref *stops = XCALLOC(max, sizeof(dbref), "stops");
	const int nstops = walk_read_stops(player, key, where, stops, max);

	if (!nstops || (patrol && nstops < 2))
	{
		if (nstops)
		{
			notify_quiet(player, "A patrol needs two rooms or more.");
		}

		XFREE(stops);
		return;
	}

	walk_halt(NOTHING, object);

	if (walk_count(Owner(object)) >= QueueMax(Owner(object)))
	{
		notify_quiet(player, "Too many of these objects are already walking.");
		XFREE(stops);
		return;
	}

	WALK *walk = XCALLOC(1, sizeof(WALK), "walk");
	walk->object = object;
	walk->player = player;
	walk->key = key;
	walk->stops = stops;
	walk->nstops = nstops;
	walk->next = walks;
	walks = walk;

	if (patrol)
	{
		walk_tell(walk, "begins patrolling %d rooms.", nstops);
	}
	else
	{
		walk_tell(walk, "begins walking toward %s(#%d).", Name(stops[0]), stops[0]);
	}
}

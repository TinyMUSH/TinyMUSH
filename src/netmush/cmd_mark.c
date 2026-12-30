/**
 * @file cmd_mark.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Mark bits of the objects: \@mark_all, \@apply_marked and \@floaters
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

/** @brief Tell a player that the marks cannot be used, because the server uses them */
void er_mark_disabled(dbref player)
{
	notify(player, "The mark commands are not allowed while DB cleaning is enabled.");
	notify(player, "Use the '@disable cleaning' command to disable automatic cleaning.");
	notify(player, "Remember to '@unmark_all' before re-enabling automatic cleaning.");
}

/* ---------------------------------------------------------------------------
 * do_floaters: Report floating rooms.
 */

/** @brief Iterative marking to avoid deep recursion on complex exit graphs */
static void mark_place(dbref start)
{
	if (!Good_obj(start))
	{
		return;
	}

	/* Simple stack for DFS */
	dbref *stack = (dbref *)XMALLOC(sizeof(dbref) * mushstate.db_top, "mark_stack");
	int sp = 0;

	stack[sp++] = start;

	while (sp > 0)
	{
		dbref loc = stack[--sp];
		if (!Good_obj(loc))
		{
			continue;
		}
		if (Marked(loc))
		{
			continue;
		}
		Mark(loc);

		for (dbref ex = Exits(loc); ex != NOTHING; ex = Next(ex))
		{
			dbref dest = Location(ex);
			if (Good_obj(dest) && !Marked(dest))
			{
				if (sp < mushstate.db_top)
				{
					stack[sp++] = dest;
				}
			}
		}
	}

	XFREE(stack);
}

/**
 * @brief The command \@floaters: rooms that nothing leads to
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    FLOATERS_*
 * @param name   Player
 */
void do_floaters(dbref player, dbref cause, int key, char *name)
{
	dbref owner, i, total;
	char *buff;

	/*
	 * Figure out who we're going to search.
	 */

	if (key & FLOATERS_ALL)
	{
		if (!Search(player))
		{
			notify(player, NOPERM_MESSAGE);
			return;
		}

		owner = NOTHING;
	}
	else
	{
		if (!name || !*name)
		{
			owner = Owner(player);
		}
		else
		{
			owner = lookup_player(player, name, 1);

			if (!Good_obj(owner))
			{
				notify(player, "Not found.");
				return;
			}

			if (!Controls(player, owner) && !Search(player))
			{
				notify(player, NOPERM_MESSAGE);
				return;
			}
		}
	}

	/*
	 * We're walking the db, so this costs as much as a search.
	 */

	if (!payfor(player, mushconf.searchcost))
	{
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "You don't have enough %s.", mushconf.many_coins);
		return;
	}

	/*
	 * Mark everyplace you can get to via exits from the starting room
	 */
	for ((i) = 0; (i) < ((mushstate.db_top + 7) >> 3); (i)++)
	{
		mushstate.markbits[i] = (char)0x0;
	}

	if (Good_loc(mushconf.guest_start_room))
	{
		mark_place(mushconf.guest_start_room);
	}

	mark_place(Good_loc(mushconf.start_room) ? mushconf.start_room : 0);
	/*
	 * Report rooms that aren't marked
	 */
	total = 0;

	for (i = 0; i < mushstate.db_top; i++)
	{
		if (isRoom(i) && !Going(i) && !Marked(i))
		{
			if ((owner == NOTHING) || (Owner(i) == owner))
			{
				total++;
				buff = unparse_object(player, i, 0);
				notify(player, buff);
				XFREE(buff);
			}
		}
	}
	notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "%d floating %s found.", total, (total == 1) ? "room" : "rooms");
}

/** @brief Set or clear the mark bits of all objects in the db */
void do_markall(dbref player, dbref cause, int key)
{
	int i;

	if (mushconf.control_flags & CF_DBCHECK)
	{
		er_mark_disabled(player);
		return;
	}

	if (key == MARK_SET)
	{
		for ((i) = 0; (i) < ((mushstate.db_top + 7) >> 3); (i)++)
		{
			mushstate.markbits[i] = (char)0xff;
		}
	}
	else if (key == MARK_CLEAR)
	{
		for ((i) = 0; (i) < ((mushstate.db_top + 7) >> 3); (i)++)
		{
			mushstate.markbits[i] = (char)0x0;
		}
	}

	if (!Quiet(player))
	{
		notify(player, "Done");
	}
}

/** @brief Perform a command for each marked obj in the db */
void do_apply_marked(dbref player, dbref cause, int key, char *command, char *cargs[], int ncargs)
{
	char *buff;
	int i;
	int number = 0;

	if (mushconf.control_flags & CF_DBCHECK)
	{
		er_mark_disabled(player);
		return;
	}

	buff = XMALLOC(SBUF_SIZE, "buff");

	for (i = 0; i < mushstate.db_top; i++)
	{
		if (Marked(i))
		{
			XSPRINTF(buff, "#%d", i);
			number++;
			bind_and_queue(player, cause, command, buff, cargs, ncargs, number, 0);
		}
	}
	XFREE(buff);

	if (!Quiet(player))
	{
		notify(player, "Done");
	}
}

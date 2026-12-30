/**
 * @file cmd_stats.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Number of objects of each type: \@stats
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

/**
 * @brief Count the objects of each type
 *
 * @param player Who asks
 * @param who    Owner, or NOTHING for all
 * @param info   Result
 * @return 0 if the player cannot know it, or pay for it
 */
int get_stats(dbref player, dbref who, STATS *info)
{
	dbref i;
	info->s_total = 0;
	info->s_rooms = 0;
	info->s_exits = 0;
	info->s_things = 0;
	info->s_players = 0;
	info->s_going = 0;
	info->s_garbage = 0;
	info->s_unknown = 0;

	/*
	 * Do we have permission?
	 */

	if (Good_obj(who) && !Controls(player, who) && !Stat_Any(player))
	{
		notify(player, NOPERM_MESSAGE);
		return 0;
	}

	/*
	 * Can we afford it?
	 */

	if (!payfor(player, mushconf.searchcost))
	{
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "You don't have enough %s.", mushconf.many_coins);
		return 0;
	}

	for (i = 0; i < mushstate.db_top; i++)
	{
		if ((who == NOTHING) || (who == Owner(i)))
		{
			info->s_total++;

			if (Going(i) && (Typeof(i) < GOODTYPE))
			{
				info->s_going++;
				continue;
			}

			switch (Typeof(i))
			{
			case TYPE_ROOM:
				info->s_rooms++;
				break;

			case TYPE_EXIT:
				info->s_exits++;
				break;

			case TYPE_THING:
				info->s_things++;
				break;

			case TYPE_PLAYER:
				info->s_players++;
				break;

			case TYPE_GARBAGE:
				info->s_garbage++;
				break;

			default:
				info->s_unknown++;
			}
		}
	}
	return 1;
}

/**
 * @brief The command \@stats
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    STAT_*
 * @param name   Player
 */
void do_stats(dbref player, dbref cause, int key, char *name)
{
	/*
	 * reworked by R'nice
	 */
	dbref owner;
	STATS statinfo;

	switch (key)
	{
	case STAT_ALL:
		owner = NOTHING;
		break;

	case STAT_ME:
		owner = Owner(player);
		break;

	case STAT_PLAYER:
		if (!(name && *name))
		{
			notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME,
						 "The universe contains %d objects (next free is #%d).",
						 mushstate.db_top,
						 ((mushstate.freelist == NOTHING) ? mushstate.db_top : mushstate.freelist));
			return;
		}

		owner = lookup_player(player, name, 1);

		if (owner == NOTHING)
		{
			notify(player, "Not found.");
			return;
		}

		break;

	default:
		notify(player, "Illegal combination of switches.");
		return;
	}

	if (!get_stats(player, owner, &statinfo))
	{
		return;
	}

	notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "%d objects = %d rooms, %d exits, %d things, %d players. (%d unknown, %d going, %d garbage)", statinfo.s_total, statinfo.s_rooms, statinfo.s_exits, statinfo.s_things, statinfo.s_players, statinfo.s_unknown, statinfo.s_going, statinfo.s_garbage);
}

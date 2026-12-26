/**
 * @file walkdb.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Support for database-wide traversal commands and statistics gathering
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

/*
 * Bind occurances of the universal var in ACTION to ARG, then run ACTION.
 * * Cmds run in low-prio Q after a 1 sec delay for the first one.
 */

void bind_and_queue(dbref player, dbref cause, char *action, char *argstr, char *cargs[], int ncargs, int number, int now)
{
	char *command, *command2; /* allocated by replace_string */
	char *s = XASPRINTF("s", "%d", number);
	command = replace_string(BOUND_VAR, argstr, action);
	command2 = replace_string(LISTPLACE_VAR, s, command);
	XFREE(s);

	if (now)
	{
		process_cmdline(player, cause, command2, cargs, ncargs, NULL);
	}
	else
		cque_wait_que(player, cause, 0, NOTHING, 0, command2, cargs, ncargs, mushstate.rdata);

	XFREE(command);
	XFREE(command2);
}

/*
 * New @dolist.  i.e.:
 * * @dolist #12 #34 #45 #123 #34644=@emit [name(##)]
 * *
 * * New switches added 12/92, /space (default) delimits list using spaces,
 * * and /delimit allows specification of a delimiter.
 */

void do_dolist(dbref player, dbref cause, int key, char *list, char *command, char *cargs[], int ncargs)
{
	char *tbuf, *curr, *objstring, delimiter = ' ';
	int number = 0, now;

	if (!list || *list == '\0')
	{
		notify(player, "That's terrific, but what should I do with the list?");
		return;
	}

	curr = list;
	now = key & DOLIST_NOW;

	if (key & DOLIST_DELIMIT)
	{
		char *tempstr;
		tempstr = parse_to(&curr, ' ', EV_STRIP);
		size_t dlen = strlen(tempstr);
		if (dlen != 1)
		{
			notify(player, "The delimiter must be a single character!");
			return;
		}
		delimiter = *tempstr;
	}

	while (curr && *curr)
	{
		while (*curr == delimiter)
		{
			curr++;
		}

		if (*curr)
		{
			number++;
			objstring = parse_to(&curr, delimiter, EV_STRIP);
			bind_and_queue(player, cause, command, objstring, cargs, ncargs, number, now);
		}
	}

	if (key & DOLIST_NOTIFY)
	{
		tbuf = XMALLOC(LBUF_SIZE, "tbuf");
		XSTRCPY(tbuf, (char *)"@notify me");
		cque_wait_que(player, cause, 0, NOTHING, A_SEMAPHORE, tbuf, cargs, ncargs, mushstate.rdata);
		XFREE(tbuf);
	}
}

/*
 * Regular @find command
 */

void do_find(dbref player, dbref cause, int key, char *name)
{
	dbref i, low_bound, high_bound;
	char *buff;

	if (!payfor(player, mushconf.searchcost))
	{
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "You don't have enough %s.", mushconf.many_coins);
		return;
	}

	parse_range(&name, &low_bound, &high_bound);

	for (i = low_bound; i <= high_bound; i++)
	{
		if ((Typeof(i) != TYPE_EXIT) && controls(player, i) && (!*name || string_match(PureName(i), name)))
		{
			buff = unparse_object(player, i, 0);
			notify(player, buff);
			XFREE(buff);
		}
	}

	notify(player, "***End of List***");
}

/*
 * ---------------------------------------------------------------------------
 * * get_stats, do_stats: Get counts of items in the db.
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

int chown_all(dbref from_player, dbref to_player, dbref acting_player, int key)
{
	register int i, count = 0, q_t = 0, q_p = 0, q_r = 0, q_e = 0;
	int fword1, fword2, fword3, strip_powers;

	if (!isPlayer(from_player))
	{
		from_player = Owner(from_player);
	}

	if (!isPlayer(to_player))
	{
		to_player = Owner(to_player);
	}

	if (God(from_player) && !God(to_player))
	{
		notify(acting_player, NOPERM_MESSAGE);
		return 0;
	}

	strip_powers = 1;

	if (key & CHOWN_NOSTRIP)
	{
		if (God(acting_player))
		{
			fword1 = CHOWN_OK;
			strip_powers = 0;
		}
		else
		{
			fword1 = CHOWN_OK | WIZARD;
		}

		fword2 = 0;
		fword3 = 0;
	}
	else
	{
		fword1 = CHOWN_OK | mushconf.stripped_flags.word1;
		fword2 = mushconf.stripped_flags.word2;
		fword3 = mushconf.stripped_flags.word3;
	}

	for (i = 0; i < mushstate.db_top; i++)
	{
		if ((Owner(i) == from_player) && (Owner(i) != i))
		{
			switch (Typeof(i))
			{
			case TYPE_PLAYER:
				s_Owner(i, i);
				q_p += mushconf.player_quota;
				break;

			case TYPE_THING:
				if (Going(i))
				{
					break;
				}

				s_Owner(i, to_player);
				q_t += mushconf.thing_quota;
				break;

			case TYPE_ROOM:
				s_Owner(i, to_player);
				q_r += mushconf.room_quota;
				break;

			case TYPE_EXIT:
				s_Owner(i, to_player);
				q_e += mushconf.exit_quota;
				break;

			default:
				s_Owner(i, to_player);
			}

			s_Flags(i, (Flags(i) & ~fword1) | HALT);
			s_Flags2(i, Flags2(i) & ~fword2);
			s_Flags3(i, Flags3(i) & ~fword3);

			if (strip_powers)
			{
				s_Powers(i, 0);
				s_Powers2(i, 0);
			}

			count++;
		}
	}
	payfees(to_player, 0, q_p, TYPE_PLAYER);
	payfees(from_player, 0, -q_p, TYPE_PLAYER);
	payfees(to_player, 0, q_r, TYPE_ROOM);
	payfees(from_player, 0, -q_r, TYPE_ROOM);
	payfees(to_player, 0, q_e, TYPE_EXIT);
	payfees(from_player, 0, -q_e, TYPE_EXIT);
	payfees(to_player, 0, q_t, TYPE_THING);
	payfees(from_player, 0, -q_t, TYPE_THING);
	return count;
}

void do_chownall(dbref player, dbref cause, int key, char *from, char *to)
{
	int count;
	dbref victim, recipient;
	init_match(player, from, TYPE_PLAYER);
	match_neighbor();
	match_absolute();
	match_player();

	if ((victim = noisy_match_result()) == NOTHING)
	{
		return;
	}

	if ((to != NULL) && *to)
	{
		init_match(player, to, TYPE_PLAYER);
		match_neighbor();
		match_absolute();
		match_player();

		if ((recipient = noisy_match_result()) == NOTHING)
		{
			return;
		}
	}
	else
	{
		recipient = player;
	}

	count = chown_all(victim, recipient, player, key);

	if (!Quiet(player))
	{
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "%d objects @chowned.", count);
	}
}

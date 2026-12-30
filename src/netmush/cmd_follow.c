/**
 * @file cmd_follow.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Players and objects that follow another one from place to place: \@follow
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

#include <stdbool.h>

#define FOLLOW_MAX 20 /*!< Leaders that one object can have */

/** Somebody who follows somebody */
typedef struct follow
{
	dbref follower;
	dbref leader;
	struct follow *next;
} FOLLOW;

static FOLLOW *follows = NULL; /*!< Nothing is kept in the database: this ends with the server */

/** @brief Does this one follow that one? */
static bool is_following(dbref follower, dbref leader)
{
	for (const FOLLOW *f = follows; f; f = f->next)
	{
		if (f->follower == follower && f->leader == leader)
		{
			return true;
		}
	}

	return false;
}

/**
 * @brief Forget who follows who, and tell them
 *
 * @param follower Who follows, or NOTHING for everybody
 * @param leader Who is followed, or NOTHING for everybody
 * @param quiet Tell nothing
 * @return int Number of links removed
 */
static int unfollow(dbref follower, dbref leader, bool quiet)
{
	int count = 0;

	for (FOLLOW **link = &follows; *link;)
	{
		FOLLOW *f = *link;

		if ((follower != NOTHING && f->follower != follower) || (leader != NOTHING && f->leader != leader))
		{
			link = &f->next;
			continue;
		}

		*link = f->next;
		count++;

		if (!quiet)
		{
			notify_check(f->follower, f->follower, MSG_PUP_ALWAYS | MSG_ME, "You stop following %s.", Name(f->leader));
			notify_check(f->leader, f->leader, MSG_PUP_ALWAYS | MSG_ME, "%s stops following you.", Name(f->follower));
		}

		XFREE(f);
	}

	return count;
}

/** @brief Forget an object that is destroyed: its number will be the one of another object */
void follow_forget(dbref object)
{
	unfollow(object, NOTHING, true);
	unfollow(NOTHING, object, true);
}

/**
 * @brief Write the numbers of those who follow an object, or of those that it follows
 *
 * @param object    Object
 * @param followers Those who follow it, not those that it follows
 * @param buff      Buffer of the result
 * @param bufc      Where to write next in it
 */
void follow_list(dbref object, bool followers, char *buff, char **bufc)
{
	const char *start = *bufc;

	for (const FOLLOW *f = follows; f; f = f->next)
	{
		if ((followers ? f->leader : f->follower) == object)
		{
			if (*bufc != start)
			{
				XSAFELBCHR(' ', buff, bufc);
			}

			XSAFELBCHR('#', buff, bufc);
			XSAFELTOS(buff, bufc, followers ? f->follower : f->leader, LBUF_SIZE);
		}
	}
}

/** @brief Tell the names of those who follow a player, or of those that the player follows */
static void follow_show(dbref player, bool followers)
{
	char *names = XMALLOC(LBUF_SIZE, "names"), *end = names;

	for (const FOLLOW *f = follows; f; f = f->next)
	{
		if ((followers ? f->leader : f->follower) == player)
		{
			if (end != names)
			{
				XSAFELBSTR(", ", names, &end);
			}

			safe_name(followers ? f->follower : f->leader, names, &end);
		}
	}

	*end = '\0';
	notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "%s %s", followers ? "You are followed by:" : "You are following:", *names ? names : "nobody");
	XFREE(names);
}

/**
 * @brief Can this follower go with that leader now?
 *
 * @param follower Object that follows
 * @param leader   Object that goes
 * @param place    Where they were
 */
static bool can_follow(dbref follower, dbref leader, dbref place)
{
	return Good_obj(follower) && !Going(follower) && Location(follower) == place && (isPlayer(follower) ? Connected(follower) : (isThing(follower) && !Halted(follower))) && (!Dark(leader) || Controls(follower, leader));
}

/**
 * @brief Make those who follow somebody take the same way
 *
 * Each one passes the same locks as if it went alone. Those who follow a follower come too, if this
 * one could pass. Nobody moves twice, and a move that starts during this one leads nobody.
 *
 * @param leader Who has just moved
 * @param from Place that the leader left
 * @param way Exit taken or object entered, or NOTHING if the leader left an object
 */
void follow_leader(dbref leader, dbref from, dbref way)
{
	static bool busy = false;

	if (busy || !follows || !Good_obj(from) || !Good_obj(leader) || Location(leader) == from)
	{
		return;
	}

	const dbref to = Location(leader);
	int count = 0, max = 0;

	for (const FOLLOW *f = follows; f; f = f->next)
	{
		max++;
	}

	/* The softcode of the way can change the list: it is only read between two moves */
	dbref *group = XCALLOC(max + 1, sizeof(dbref), "group");		/* Who arrived: they lead the others */
	dbref *candidates = XCALLOC(max + 1, sizeof(dbref), "candidates");
	group[count++] = leader;
	busy = true;

	for (int i = 0; i < count; i++)
	{
		int found = 0;

		for (const FOLLOW *f = follows; f && found < max; f = f->next)
		{
			if (f->leader == group[i])
			{
				candidates[found++] = f->follower;
			}
		}

		for (int j = 0; j < found; j++)
		{
			const dbref follower = candidates[j];

			if (!Good_obj(group[i]) || !can_follow(follower, group[i], from) || !is_following(follower, group[i]))
			{
				continue;
			}

			notify_check(follower, follower, MSG_PUP_ALWAYS | MSG_ME, "You follow %s.", Name(group[i]));

			if (way == NOTHING)
			{
				do_leave(follower, follower, 0);
			}
			else if (Good_obj(way) && isExit(way))
			{
				move_exit(follower, way, 0, "You can't go that way.", 0);
			}
			else if (Good_obj(way) && Has_contents(way))
			{
				do_enter_internal(follower, way, 0);
			}

			if (Good_obj(follower) && Location(follower) == to && count <= max)
			{
				group[count++] = follower;
			}
		}
	}

	busy = false;
	XFREE(candidates);
	XFREE(group);
}

/** @brief \@follow: follow somebody, or stop */
void do_follow(dbref player, dbref cause, int key, char *what)
{
	dbref leader = NOTHING;

	if (!isPlayer(player) && !isThing(player))
	{
		notify(player, "Only players and things can follow somebody.");
		return;
	}

	if (*what)
	{
		init_match(player, what, NOTYPE);
		match_neighbor();
		match_me();
		match_player();
		match_absolute();

		if ((leader = noisy_match_result()) == NOTHING)
		{
			return;
		}
	}

	if (key & (FOLLOW_STOP | FOLLOW_DISMISS))
	{
		int count = 0;

		if (key & FOLLOW_STOP)
		{
			count += unfollow(player, leader, false);
		}

		if (key & FOLLOW_DISMISS)
		{
			count += unfollow(leader, player, false);
		}

		if (!count)
		{
			notify(player, (key & FOLLOW_STOP) ? "You are not following anybody like that." : "Nobody like that is following you.");
		}

		return;
	}

	if (leader == NOTHING)
	{
		follow_show(player, false);
		follow_show(player, true);
		return;
	}

	int count = 0;

	for (const FOLLOW *f = follows; f; f = f->next)
	{
		count += (f->follower == player);
	}

	if (leader == player)
	{
		notify(player, "You cannot follow yourself.");
	}
	else if (!Good_obj(Location(player)) || !Has_location(leader) || Location(leader) != Location(player) || (isPlayer(leader) && !Connected(leader)) || !Can_See(player, leader, Sees_Always(player, Location(player))))
	{
		notify(player, "I don't see that here.");
	}
	else if (is_following(player, leader))
	{
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "You are already following %s.", Name(leader));
	}
	else if (count >= FOLLOW_MAX)
	{
		notify(player, "You are following too many people.");
	}
	else if (!could_doit(player, leader, A_LFOLLOW))
	{
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "You are not allowed to follow %s.", Name(leader));
	}
	else
	{
		FOLLOW *f = XMALLOC(sizeof(FOLLOW), "follow");
		f->follower = player;
		f->leader = leader;
		f->next = follows;
		follows = f;
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "You begin following %s.", Name(leader));
		notify_check(leader, leader, MSG_PUP_ALWAYS | MSG_ME, "%s begins following you.", Name(player));
	}
}

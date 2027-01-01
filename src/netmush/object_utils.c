/**
 * @file object_utils.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Lists of contents, homes, and the last objects created
 * @ingroup object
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
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

/**
 * @brief Can this object have this home?
 *
 * @param player Who sets it
 * @param thing  Object
 * @param home   Home
 */
bool can_set_home(dbref player, dbref thing, dbref home)
{
	if (!Good_obj(player) || !Good_obj(home) || (thing == home))
	{
		return false;
	}

	switch (Typeof(home))
	{
	case TYPE_PLAYER:
	case TYPE_ROOM:
	case TYPE_THING:
		if (Going(home))
		{
			return false;
		}

		if (Controls(player, home) || Abode(home) || LinkAnyHome(player))
		{
			return true;
		}
	}

	return false;
}

/**
 * @brief Is a place an object, or something inside of this object?
 *
 * Nothing can go to such a place: the places would make a loop, without a room.
 *
 * @param place Place, can be any number
 * @param thing Object
 */
bool is_within(dbref place, dbref thing)
{
	/* A damaged database can already have a loop */
	for (int left = mushstate.db_top; left > 0 && Good_obj(place); left--)
	{
		if (place == thing)
		{
			return true;
		}

		if (!Has_location(place))
		{
			return false;
		}

		place = Location(place);
	}

	return false;
}

/**
 * @brief Copy a list of objects, such as the contents of a place
 *
 * What is done with an object of the list can move it, or another one: the list
 * itself would then go on in another place. Check that each object is still there.
 *
 * @param first First object, or NOTHING
 * @param count Gets how many
 * @return The objects, to free with XFREE(), or NULL if there is none
 */
dbref *copy_list(dbref first, int *count)
{
	dbref *all = NULL;
	int total = 0;

	for (dbref thing = first; Good_obj(thing) && Next(thing) != thing && total < mushstate.db_top; thing = Next(thing))
	{
		total++;
	}

	*count = total;

	if (total)
	{
		all = XCALLOC(total, sizeof(dbref), "all");

		for (int i = 0; i < total; i++, first = Next(first))
		{
			all[i] = first;
		}
	}

	return all;
}

/**
 * @brief Where an object goes when it goes home
 *
 * It can carry its home: it then goes to the home of its owner, or to the default one.
 *
 * @param thing Object
 * @return The place, or NOTHING if its home does not exist
 */
dbref way_home(dbref thing)
{
	const dbref home = Home(thing), others[] = {Home(Owner(thing)), mushconf.default_home, mushconf.start_home, mushconf.start_room};

	if (!Good_obj(home) || !is_within(home, thing))
	{
		return Good_obj(home) ? home : NOTHING;
	}

	for (size_t i = 0; i < sizeof(others) / sizeof(others[0]); i++)
	{
		if (Good_home(others[i]) && !is_within(others[i], thing))
		{
			return others[i];
		}
	}

	return 0;
}

/**
 * @brief Find a home: the place of an object, or the home of its owner, or the default one
 *
 * @param player Object that needs a home, or the creator of a new one
 * @return The home
 */
dbref new_home(dbref player)
{
	dbref loc;
	loc = Location(player);

	if (can_set_home(Owner(player), player, loc))
	{
		return loc;
	}

	loc = Home(Owner(player));

	if (can_set_home(Owner(player), player, loc))
	{
		return loc;
	}

	if (Good_home(mushconf.default_home))
	{
		return mushconf.default_home;
	}

	if (Good_home(mushconf.start_home))
	{
		return mushconf.start_home;
	}

	if (Good_home(mushconf.start_room))
	{
		return mushconf.start_room;
	}

	return 0;
}

/**
 * @brief Find a home for the copy of an object
 *
 * @param player Who copies it
 * @param thing  First object
 * @return Its home, or what new_home() gives
 */
dbref clone_home(dbref player, dbref thing)
{
	dbref loc;
	loc = Home(thing);

	if (can_set_home(Owner(player), player, loc))
	{
		return loc;
	}

	return new_home(player);
}

/**
 * @brief Update a player's most-recently-created objects
 *
 * @param player   Who does it
 * @param obj_num  New object
 * @param obj_type TYPE_*
 */
void update_newobjs(dbref player, dbref obj_num, int obj_type)
{
	int i, aowner, aflags, alen;
	char *newobj_str, *p, *tbuf, *tokst;
	int obj_list[4];
	newobj_str = atr_get(player, A_NEWOBJS, &aowner, &aflags, &alen);

	for (i = 0; i < 4; i++)
	{
		obj_list[i] = -1;
	}

	if (*newobj_str)
	{
		for (p = strtok_r(newobj_str, " ", &tokst), i = 0; p && (i < 4); p = strtok_r(NULL, " ", &tokst), i++)
		{
			obj_list[i] = (int)strtol(p, (char **)NULL, 10);
		}
	}

	XFREE(newobj_str);

	switch (obj_type)
	{
	case TYPE_ROOM:
		obj_list[0] = obj_num;
		break;

	case TYPE_EXIT:
		obj_list[1] = obj_num;
		break;

	case TYPE_THING:
		obj_list[2] = obj_num;
		break;

	case TYPE_PLAYER:
		obj_list[3] = obj_num;
		break;
	}

	tbuf = XASPRINTF("tbuf", "%d %d %d %d", obj_list[0], obj_list[1], obj_list[2], obj_list[3]);
	atr_add_raw(player, A_NEWOBJS, tbuf);
	XFREE(tbuf);
}

/**
 * @brief Add an object at the start of a list
 *
 * @param head  First object of the list
 * @param thing Object to add
 * @return New first object
 */
dbref insert_first(dbref head, dbref thing)
{
	s_Next(thing, head);
	return thing;
}

/**
 * @brief Remove an object from a list
 *
 * @param head  First object of the list
 * @param thing Object to remove
 * @return New first object
 */
dbref remove_first(dbref head, dbref thing)
{
	dbref prev;
	int count = 0;

	if (head == thing)
	{
		return (Next(thing));
	}

	for (prev = head; (prev != NOTHING) && (Next(prev) != prev) && (count < mushstate.db_top); prev = Next(prev), count++)
	{
		if (Next(prev) == thing)
		{
			s_Next(prev, Next(thing));
			return head;
		}
	}
	return head;
}

/** @brief Reverse the order of members in a list */
dbref reverse_list(dbref list)
{
	dbref newlist, rest;
	int count = 0;
	newlist = NOTHING;

	while (list != NOTHING)
	{
		if (++count > mushstate.db_top)
		{
			/* Circular list detected */
			break;
		}
		rest = Next(list);
		s_Next(list, newlist);
		newlist = list;
		list = rest;
	}

	return newlist;
}

/** @brief Indicate if thing is in list */
int member(dbref thing, dbref list)
{
	int count = 0;
	for (; (list != NOTHING) && (Next(list) != list) && (count < mushstate.db_top); list = Next(list), count++)
	{
		if (list == thing)
		{
			return 1;
		}
	}
	return 0;
}

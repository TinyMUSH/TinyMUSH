/**
 * @file object_utils.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Lists of contents, homes, and the last objects created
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

#include <stdbool.h>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

/* ---------------------------------------------------------------------------
 * can_set_home, new_home, clone_home:
 * Routines for validating and determining homes.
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

/* ---------------------------------------------------------------------------
 * update_newobjs: Update a player's most-recently-created objects.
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

/* ---------------------------------------------------------------------------
 * insert_first, remove_first: Insert or remove objects from lists.
 */

dbref insert_first(dbref head, dbref thing)
{
	s_Next(thing, head);
	return thing;
}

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

/* ---------------------------------------------------------------------------
 * reverse_list: Reverse the order of members in a list.
 */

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

/* ---------------------------------------------------------------------------
 * member - indicate if thing is in list
 */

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

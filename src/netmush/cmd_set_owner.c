/**
 * @file cmd_set_owner.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Owners and zones of objects: \@chown, \@chzone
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

void do_chzone(dbref player, dbref cause, int key, const char *name, const char *newobj)
{
	dbref thing;
	dbref zone;

	if (!mushconf.have_zones)
	{
		notify(player, "Zones disabled.");
		return;
	}

	init_match(player, name, NOTYPE);
	match_everything(0);

	if ((thing = noisy_match_result()) == NOTHING)
	{
		return;
	}

	if (!newobj || !*newobj || !strcasecmp(newobj, "none"))
	{
		zone = NOTHING;
	}
	else
	{
		init_match(player, newobj, NOTYPE);
		match_everything(0);

		if ((zone = noisy_match_result()) == NOTHING)
		{
			return;
		}

		/* Allow self-zoning per TinyMUSH semantics (policy choice) */

		int zone_type = Typeof(zone);
		if ((zone_type != TYPE_THING) && (zone_type != TYPE_ROOM))
		{
			notify(player, "Invalid zone object type.");
			return;
		}
	}

	/* Cache common permission checks for clarity and minor performance gains */
	int is_wiz = Wizard(player);
	int controls_thing = Controls(player, thing);
	int same_owner_thing = (db[player].owner == db[thing].owner);
	int player_ok_in_zone = check_zone_for_player(player, thing);

	if (!is_wiz && !controls_thing && !player_ok_in_zone && !same_owner_thing)
	{
		notify(player, "You don't have the power to shift reality.");
		return;
	}

	/*
	 * a player may change an object's zone to NOTHING or to an object he
	 * * owns
	 */
	int controls_zone = (zone != NOTHING) ? Controls(player, zone) : 0;
	int same_owner_zone = (zone != NOTHING) ? (db[player].owner == db[zone].owner) : 0;

	if ((zone != NOTHING) && !is_wiz && !controls_zone && !same_owner_zone)
	{
		notify(player, "You cannot move that object to that zone.");
		return;
	}

	/*
	 * only rooms may be zoned to other rooms
	 */

	int zone_is_room = (zone != NOTHING) ? (Typeof(zone) == TYPE_ROOM) : 0;
	int thing_is_room = (Typeof(thing) == TYPE_ROOM);

	if (zone != NOTHING && zone_is_room && !thing_is_room)
	{
		notify(player, "Only rooms may have parent rooms.");
		return;
	}

	/*
	 * everything is okay, do the change
	 */
	/* Policy: permit self-zoning; no final guard */
	s_Zone(thing, zone);

	if (Typeof(thing) != TYPE_PLAYER)
	{
		/*
		 * We do not strip flags and powers on players, due to the
		 * * inconvenience involved in resetting them. Players will just
		 * * have to be careful when @chzone'ing players with special
		 * * privileges.
		 * * For all other objects, we behave like @chown does.
		 */
		if (key & CHZONE_NOSTRIP)
		{
			if (!God(player))
			{
				s_Flags(thing, Flags(thing) & ~WIZARD);
			}
		}
		else
		{
			s_Flags(thing, Flags(thing) & ~mushconf.stripped_flags.word1);
			s_Flags2(thing, Flags2(thing) & ~mushconf.stripped_flags.word2);
			s_Flags3(thing, Flags3(thing) & ~mushconf.stripped_flags.word3);
		}

		if (!(key & CHZONE_NOSTRIP) || !God(player))
		{
			s_Powers(thing, 0);
			s_Powers2(thing, 0);
		}
	}

	notify(player, "Zone changed.");
	s_Modified(thing);
}

/* ---------------------------------------------------------------------------
 * do_chown: Change ownership of an object or attribute.
 */

void do_chown(dbref player, dbref cause, int key, char *name, char *newown)
{
	dbref thing, owner, aowner;
	int atr, aflags, do_it, cost, quota;
	ATTR *ap;

	if (parse_attrib(player, name, &thing, &atr, 1))
	{
		if (atr != NOTHING)
		{
			if (!*newown)
			{
				owner = Owner(thing);
			}
			else if (!(string_compare(newown, "me")))
			{
				owner = Owner(player);
			}
			else
			{
				owner = lookup_player(player, newown, 1);
			}

			/*
			 * You may chown an attr to yourself if you
			 * own the object and the attr is not locked.
			 * You may chown an attr to the owner of the
			 * object if you own the attribute. To do
			 * anything else you must be a wizard. Only
			 * #1 can chown attributes on #1.
			 */

			if (!atr_get_info(thing, atr, &aowner, &aflags))
			{
				notify_quiet(player, "Attribute not present on object.");
				return;
			}

			do_it = 0;

			if (owner == NOTHING)
			{
				notify_quiet(player, "I couldn't find that player.");
			}
			else if (God(thing) && !God(player))
			{
				notify_quiet(player, NOPERM_MESSAGE);
			}
			else if (Wizard(player))
			{
				do_it = 1;
			}
			else if (owner == Owner(player))
			{
				/*
				 * chown to me: only if I own the obj
				 * and !locked
				 */
				if (!Controls(player, thing) || (aflags & AF_LOCK))
				{
					notify_quiet(player, NOPERM_MESSAGE);
				}
				else
				{
					do_it = 1;
				}
			}
			else if (owner == Owner(thing))
			{
				/*
				 * chown to obj owner: only if I own attr
				 * and !locked
				 */
				if ((Owner(player) != aowner) || (aflags & AF_LOCK))
				{
					notify_quiet(player, NOPERM_MESSAGE);
				}
				else
				{
					do_it = 1;
				}
			}
			else
			{
				notify_quiet(player, NOPERM_MESSAGE);
			}

			if (!do_it)
			{
				return;
			}

			ap = atr_num(atr);

			if (!ap || !Set_attr(player, player, ap, aflags))
			{
				notify_quiet(player, NOPERM_MESSAGE);
				return;
			}

			atr_set_owner(thing, atr, owner);

			if (!Quiet(player))
				notify_quiet(player, "Attribute owner changed.");

			s_Modified(thing);
			return;
		}
	}

	init_match(player, name, TYPE_THING);
	match_possession();
	match_here();
	match_exit();
	match_me();

	if (Chown_Any(player))
	{
		match_player();
		match_absolute();
	}

	switch (thing = match_result())
	{
	case NOTHING:
		notify_quiet(player, "You don't have that!");
		return;

	case AMBIGUOUS:
		notify_quiet(player, "I don't know which you mean!");
		return;
	}

	if (!*newown || !(string_compare(newown, "me")))
	{
		owner = Owner(player);
	}
	else
	{
		owner = lookup_player(player, newown, 1);
	}

	cost = 1;
	quota = 1;

	switch (Typeof(thing))
	{
	case TYPE_ROOM:
		cost = mushconf.digcost;
		quota = mushconf.room_quota;
		break;

	case TYPE_THING:
		cost = OBJECT_DEPOSIT(Pennies(thing));
		quota = mushconf.thing_quota;
		break;

	case TYPE_EXIT:
		cost = mushconf.opencost;
		quota = mushconf.exit_quota;
		break;

	case TYPE_PLAYER:
		cost = mushconf.robotcost;
		quota = mushconf.player_quota;
	}

	if (owner == NOTHING)
	{
		notify_quiet(player, "I couldn't find that player.");
	}
	else if (isPlayer(thing) && !God(player))
	{
		notify_quiet(player, "Players always own themselves.");
	}
	else
	{
		/* Permission checks broken down for clarity */
		int can_control_thing = controls(player, thing) || Chown_Any(player) || (Chown_ok(thing) && could_doit(player, thing, A_LCHOWN));
		int thing_not_held = isThing(thing) && (Location(thing) != player) && !Chown_Any(player);
		int can_control_owner = controls(player, owner) || Chown_Any(player);

		if (!can_control_thing || thing_not_held || !can_control_owner || God(thing))
		{
			notify_quiet(player, NOPERM_MESSAGE);
		}
		else if (canpayfees(player, owner, cost, quota, Typeof(thing)))
		{
			payfees(owner, cost, quota, Typeof(thing));
			payfees(Owner(thing), -cost, -quota, Typeof(thing));

			if (God(player))
			{
				s_Owner(thing, owner);
			}
			else
			{
				s_Owner(thing, Owner(owner));
			}

			atr_chown(thing);

			/*
			 * If we're not stripping flags, and we're God, don't strip the
			 * * WIZARD flag. Otherwise, do that, at least.
			 */
			if (key & CHOWN_NOSTRIP)
			{
				if (God(player))
				{
					s_Flags(thing, (Flags(thing) & ~CHOWN_OK) | HALT);
				}
				else
				{
					s_Flags(thing, (Flags(thing) & ~(CHOWN_OK | WIZARD)) | HALT);
				}
			}
			else
			{
				s_Flags(thing, (Flags(thing) & ~(CHOWN_OK | mushconf.stripped_flags.word1)) | HALT);
				s_Flags2(thing, (Flags2(thing) & ~(mushconf.stripped_flags.word2)));
				s_Flags3(thing, (Flags3(thing) & ~(mushconf.stripped_flags.word3)));
			}

			/*
			 * Powers are only preserved by God with nostrip
			 */

			if (!(key & CHOWN_NOSTRIP) || !God(player))
			{
				s_Powers(thing, 0);
				s_Powers2(thing, 0);
			}

			halt_que(NOTHING, thing);

			if (!Quiet(player))
			{
				notify_quiet(player, "Owner changed.");
			}

			s_Modified(thing);
		}
	}
}

/**
 * @file cmd_set_lock.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Locks of objects and attributes: \@lock, \@unlock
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

#include <string.h>

/**
 * @brief Find the attribute of a lock from the switches of \@lock and \@unlock, and tell the player if there is none
 *
 * @param player Player
 * @param key Switches: a lock, nothing for the default one, and LOCK_INHERIT for the one of the children
 * @return int Attribute, or 0
 */
static int lock_from_key(dbref player, int key)
{
	const int lock = (key & ~LOCK_INHERIT) ? (key & ~LOCK_INHERIT) : A_LOCK;
	const int number = (key & LOCK_INHERIT) ? children_lock(lock) : lock;

	if (!number)
	{
		notify_quiet(player, "The children of an object cannot inherit this lock.");
	}

	return number;
}

/**
 * @brief Set a lock on an object or attribute
 *
 * @param player  Who does it
 * @param cause   Object that started everything
 * @param key     Which lock: its attribute
 * @param name    Object, or `\<object>/\<attribute>`
 * @param keytext Lock
 */
void do_lock(dbref player, dbref cause, int key, char *name, char *keytext)
{
	dbref thing, aowner;
	int atr, aflags;
	ATTR *ap;
	struct boolexp *okey, *stored;
	char *s;

	if (parse_attrib(player, name, &thing, &atr, 0))
	{
		if (atr != NOTHING)
		{
			if (!atr_get_info(thing, atr, &aowner, &aflags))
			{
				notify_quiet(player, "Attribute not present on object.");
				return;
			}

			ap = atr_num(atr);

			if (ap && Lock_attr(player, thing, ap, aowner))
			{
				aflags |= AF_LOCK;
				atr_set_flags(thing, atr, aflags);

				if (!Quiet(player) && !Quiet(thing))
					notify_quiet(player, "Attribute locked.");
			}
			else
			{
				notify_quiet(player, NOPERM_MESSAGE);
			}

			return;
		}
	}

	init_match(player, name, NOTYPE);
	match_everything(MAT_EXIT_PARENTS);
	thing = match_result();

	switch (thing)
	{
	case NOTHING:
		notify_quiet(player, "I don't see what you want to lock!");
		return;

	case AMBIGUOUS:
		notify_quiet(player, "I don't know which one you want to lock!");
		return;

	default:
		if (!controls(player, thing))
		{
			notify_quiet(player, "You can't lock that!");
			return;
		}
	}

	if (!(key = lock_from_key(player, key)))
	{
		return;
	}

	okey = boolexp_parse(player, keytext, 0);

	if (okey == TRUE_BOOLEXP)
	{
		notify_quiet(player, "I don't understand that key.");
	}
	else
	{
		/*
		 * What is stored must be readable: the names become numbers, which
		 * can be longer, and a lock that cannot be read lets everyone pass.
		 */
		s = unparse_boolexp_quiet(player, okey);
		stored = boolexp_parse(player, s, 1);

		if ((stored == TRUE_BOOLEXP) || (strlen(s) >= LBUF_SIZE - 1))
		{
			notify_quiet(player, "That key is too long.");
		}
		else
		{
			atr_add_raw(thing, key, s);

			if (key == A_LDARK)
			{
				s_Has_Darklock(thing);
			}

			if (!Quiet(player) && !Quiet(thing))
			{
				notify_quiet(player, "Locked.");
			}
		}

		boolexp_free(stored);
		XFREE(s);
	}

	boolexp_free(okey);
}

/** @brief Remove a lock from an object of attribute */
void do_unlock(dbref player, dbref cause, int key, char *name)
{
	dbref thing, aowner;
	int atr, aflags;
	ATTR *ap;

	if (parse_attrib(player, name, &thing, &atr, 0))
	{
		if (atr != NOTHING)
		{
			if (!atr_get_info(thing, atr, &aowner, &aflags))
			{
				notify_quiet(player, "Attribute not present on object.");
				return;
			}

			ap = atr_num(atr);

			if (ap && Lock_attr(player, thing, ap, aowner))
			{
				aflags &= ~AF_LOCK;
				atr_set_flags(thing, atr, aflags);

				if (!Quiet(player) && !Quiet(thing))
					notify_quiet(player, "Attribute unlocked.");
			}
			else
			{
				notify_quiet(player, NOPERM_MESSAGE);
			}

			return;
		}
	}

	if (!(key = lock_from_key(player, key)))
	{
		return;
	}

	if ((thing = match_controlled(player, name)) != NOTHING)
	{
		atr_clr(thing, key);

		if (key == A_LDARK)
		{
			c_Has_Darklock(thing);
		}

		if (!Quiet(player) && !Quiet(thing))
		{
			notify_quiet(player, "Unlocked.");
		}
	}
}

/**
 * @file cmd_examine.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Debug examine and do_examine commands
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

#include <ctype.h>
#include <string.h>

/**
 * @brief Show the raw data of an object: \@examine/debug
 *
 * @param player Who looks
 * @param thing  Object
 */
static void debug_examine(dbref player, dbref thing)
{
	dbref aowner;
	char *buf;
	int aflags, alen, ca;
	BOOLEXP *bexp;
	ATTR *attr;
	char *as, *cp, *nbuf;
	notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Number  = %d", thing);

	if (!Good_obj(thing))
	{
		return;
	}

	notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Name    = %s", Name(thing));
	notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Location= %d", Location(thing));
	notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Contents= %d", Contents(thing));
	notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Exits   = %d", Exits(thing));
	notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Link    = %d", Link(thing));
	notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Next    = %d", Next(thing));
	notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Owner   = %d", Owner(thing));
	notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Pennies = %d", Pennies(thing));
	notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Zone    = %d", Zone(thing));
	buf = flag_description(player, thing);
	notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Flags   = %s", buf);
	XFREE(buf);
	buf = power_description(player, thing);
	notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Powers  = %s", buf);
	XFREE(buf);
	buf = atr_get(thing, A_LOCK, &aowner, &aflags, &alen);
	bexp = boolexp_parse(player, buf, 1);
	XFREE(buf);
	buf = unparse_boolexp(player, bexp);
	notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Lock    = %s", buf);
	XFREE(buf);
	boolexp_free(bexp);
	buf = XMALLOC(LBUF_SIZE, "buf");
	cp = buf;
	XSAFELBSTR((char *)"Attr list: ", buf, &cp);

	atr_push();

	for (ca = atr_head(thing, &as); ca; ca = atr_next(&as))
	{
		attr = atr_num(ca);

		if (!attr)
		{
			continue;
		}

		atr_get_info(thing, ca, &aowner, &aflags);

		if (Read_attr(player, thing, attr, aowner, aflags))
		{
			if (attr)
			{ /* Valid attr. */
				XSAFELBSTR((char *)attr->name, buf, &cp);
				XSAFELBCHR(' ', buf, &cp);
			}
			else
			{
				nbuf = ltos(ca);
				XSAFELBSTR(nbuf, buf, &cp);
				XFREE(nbuf);
				XSAFELBCHR(' ', buf, &cp);
			}
		}
	}

	notify(player, buf);
	XFREE(buf);

	for (ca = atr_head(thing, &as); ca; ca = atr_next(&as))
	{
		attr = atr_num(ca);

		if (!attr)
		{
			continue;
		}

		buf = atr_get(thing, ca, &aowner, &aflags, &alen);

		if (Read_attr_all(player, thing, attr, aowner, aflags, 1))
			view_atr(player, thing, attr, buf, aowner, aflags, 0, 0);

		XFREE(buf);
	}

	atr_pop();
}

/**
 * @brief Show the attributes of the current list
 *
 * @param player     Who looks
 * @param thing      Object
 * @param do_parent  Also those of the parents
 * @param is_special How to show them: 0 usual, 1 as with /pretty, 2 as with /pairs
 */
static void exam_wildattrs(dbref player, dbref thing, int do_parent, int is_special)
{
	int atr = NOTHING, aflags = 0, alen = 0, got_any = 0;
	char *buf = NULL;
	dbref aowner = NOTHING;
	ATTR *ap = NULL;

	for (atr = olist_first(); atr != NOTHING; atr = olist_next())
	{
		ap = atr_num(atr);

		if (!ap)
		{
			continue;
		}

		if (do_parent && !(ap->flags & AF_PRIVATE))
		{
			buf = atr_pget(thing, atr, &aowner, &aflags, &alen);
		}
		else
		{
			buf = atr_get(thing, atr, &aowner, &aflags, &alen);
		}

		/*
		 * Decide if the player should see the attr:
		 * If obj is Examinable and has rights to see, yes.
		 * If a player and has rights to see, yes...
		 *   except if faraway, attr=DESC, and
		 *   remote DESC-reading is not turned on.
		 * If I own the attrib and have rights to see, yes...
		 *   except if faraway, attr=DESC, and
		 *   remote DESC-reading is not turned on.
		 */

		if (ap && Examinable(player, thing) && Read_attr_all(player, thing, ap, aowner, aflags, 1))
		{
			got_any = 1;
			view_atr(player, thing, ap, buf, aowner, aflags, 0, is_special);
		}
		else if (ap && (Typeof(thing) == TYPE_PLAYER) && Read_attr_all(player, thing, ap, aowner, aflags, 1))
		{
			got_any = 1;

			if (aowner == Owner(player))
			{
				view_atr(player, thing, ap, buf, aowner, aflags, 0, is_special);
			}
			else if ((atr == A_DESC) && (mushconf.read_rem_desc || nearby(player, thing)))
			{
				show_desc(player, thing, 0);
			}
			else if (atr != A_DESC)
			{
				view_atr(player, thing, ap, buf, aowner, aflags, 0, is_special);
			}
			else
			{
				notify(player, "<Too far away to get a good look>");
			}
		}
		else if (ap && Read_attr_all(player, thing, ap, aowner, aflags, 1))
		{
			got_any = 1;

			if (aowner == Owner(player))
			{
				view_atr(player, thing, ap, buf, aowner, aflags, 0, is_special);
			}
			else if ((atr == A_DESC) && (mushconf.read_rem_desc || nearby(player, thing)))
			{
				show_desc(player, thing, 0);
			}
			else if (nearby(player, thing))
			{
				view_atr(player, thing, ap, buf, aowner, aflags, 0, is_special);
			}
			else
			{
				notify(player, "<Too far away to get a good look>");
			}
		}

		XFREE(buf);
	}

	if (!got_any)
	{
		notify_quiet(player, "No matching attributes found.");
	}
}

/**
 * @brief Show an object after a title, such as `Home: Limbo(#0R)`.
 *
 * @param player Who does it
 * @param title  Title
 * @param thing  Object
 */
static void _examine_object(dbref player, const char *title, dbref thing)
{
	char *name = unparse_object(player, thing, 0);

	notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%s: %s", title, name);
	XFREE(name);
}

/**
 * @brief Show a title, then the objects of a list.
 *
 * @param player Who does it
 * @param title  Title
 * @param first  First object
 */
static void _examine_list(dbref player, const char *title, dbref first)
{
	notify(player, title);

	for (dbref thing = first; (thing != NOTHING) && (Next(thing) != thing); thing = Next(thing))
	{
		char *name = unparse_object(player, thing, 0);

		notify(player, name);
		XFREE(name);
	}
}

/** @brief Show the exits of a room, a thing or a player. */
static void _examine_exits(dbref player, dbref thing)
{
	if (Exits(thing) != NOTHING)
	{
		_examine_list(player, "Exits:", Exits(thing));
	}
	else
	{
		notify(player, "No exits.");
	}
}

/** @brief Show who owns an object, for a player who cannot see more. */
static void _examine_owner(dbref player, dbref thing)
{
	if (mushconf.read_rem_name)
	{
		/* Name() may use the same buffer for both names */
		char *name = XSTRDUP(Name(thing), "name");

		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%s is owned by %s", name, Name(Owner(thing)));
		XFREE(name);
	}
	else
	{
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Owned by %s", Name(Owner(thing)));
	}
}

/**
 * @brief Find the object to examine. For `object/attribute`, show the attributes.
 *
 * @param player     Who does it
 * @param name       Object, or `<object>/<pattern>`
 * @param do_parent  Also the attributes of the parents
 * @param is_special 0 usual, 1 for /pretty, 2 for /pairs
 * @return The object, or NOTHING when there is nothing more to do
 */
static dbref _examine_find(dbref player, char *name, int do_parent, int is_special)
{
	dbref thing = NOTHING;

	if (!name || !*name)
	{
		return Location(player);
	}

	olist_push();
	bool attributes = parse_attrib_wild(player, name, &thing, do_parent, 1, 0, 1);

	if (attributes)
	{
		exam_wildattrs(player, thing, do_parent, is_special);
	}

	olist_pop();

	if (attributes)
	{
		return NOTHING;
	}

	init_match(player, name, NOTYPE);
	match_everything(MAT_EXIT_PARENTS);
	thing = noisy_match_result();
	return Good_obj(thing) ? thing : NOTHING;
}

/** @brief Show the name, number and flags of an object. */
static void _examine_header(dbref player, dbref thing)
{
	char *text = unparse_object(player, thing, 0);

	notify(player, text);
	XFREE(text);

	if (mushconf.ex_flags)
	{
		text = flag_description(player, thing);
		notify(player, text);
		XFREE(text);
	}
}

/**
 * @brief Show the description of an object, if the player is near enough.
 *
 * @param player     Who does it
 * @param thing      Object
 * @param control    The player can examine it
 * @param is_special 0 usual, 1 for /pretty, 2 for /pairs
 */
static void _examine_description(dbref player, dbref thing, int control, int is_special)
{
	dbref aowner = NOTHING;
	int aflags = 0, alen = 0;

	if (!control && !mushconf.read_rem_desc && !nearby(player, thing))
	{
		notify(player, "<Too far away to get a good look>");
		return;
	}

	char *text = atr_get(thing, A_DESC, &aowner, &aflags, &alen);

	if (*text)
	{
		if (Examinable(player, thing) || (aowner == Owner(player)))
		{
			view_atr(player, thing, atr_num(A_DESC), text, aowner, aflags, 1, is_special);
		}
		else
		{
			show_desc(player, thing, 0);
		}
	}

	XFREE(text);
}

/** @brief Show the owner, the lock and the money of an object. */
static void _examine_key(dbref player, dbref thing)
{
	dbref aowner = NOTHING;
	int aflags = 0, alen = 0;
	char *text = atr_get(thing, A_LOCK, &aowner, &aflags, &alen);
	/* No lock gives TRUE_BOOLEXP, shown as *UNLOCKED* */
	BOOLEXP *lock = boolexp_parse(player, text, 1);
	char *key = unparse_boolexp(player, lock);
	char *coins = XSTRDUP(mushconf.many_coins, "coins");

	*coins = toupper(*coins);
	notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Owner: %s  Key: %s %s: %d", Name(Owner(thing)), key, coins, Pennies(thing));
	XFREE(coins);
	XFREE(key);
	boolexp_free(lock);
	XFREE(text);
}

/** @brief Show the locks that an object has from its parents. */
static void _examine_inherited_locks(dbref player, dbref thing)
{
	for (const ATTR *type = attr; Good_obj(Parent(thing)) && type->name; type++)
	{
		dbref source = NOTHING;
		char *text = children_lock(type->number) ? object_lock(thing, type->number, &source) : NULL;

		if (Good_obj(source) && source != thing)
		{
			const bool visible = Examinable(player, source);
			BOOLEXP *lock = boolexp_parse(player, text, 1);
			char *key = visible ? unparse_boolexp(player, lock) : NULL;
			char *from = unparse_object(player, source, 0);

			notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Inherited %s: %s (from %s)", type->number == A_LOCK ? "key" : type->name, visible ? key : "*HIDDEN*", from);
			XFREE(from);
			XFREE(key);
			boolexp_free(lock);
		}

		XFREE(text);
	}
}

/**
 * @brief Show the dates of an object.
 *
 * @param player      Who does it
 * @param thing       Object
 * @param access_time Last use, read before this command changed it
 */
static void _examine_dates(dbref player, dbref thing, time_t access_time)
{
	char date[26], accessed[26];

	if (format_date(CreateTime(thing), date, sizeof(date)))
	{
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Created: %s", date);
	}

	format_date(access_time, accessed, sizeof(accessed));

	if (format_date(ModTime(thing), date, sizeof(date)))
	{
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Accessed: %s    Modified: %s", accessed, date);
	}
}

/** @brief Show the zone, the parent and the powers of an object. */
static void _examine_relations(dbref player, dbref thing)
{
	if (mushconf.have_zones)
	{
		_examine_object(player, "Zone", Zone(thing));
	}

	if (Parent(thing) != NOTHING)
	{
		_examine_object(player, "Parent", Parent(thing));
	}

	char *powers = power_description(player, thing);

	notify(player, powers);
	XFREE(powers);
}

/** @brief Show what an object contains and where it leads, for a player who controls it. */
static void _examine_places(dbref player, dbref thing)
{
	dbref loc = Location(thing);

	if (Contents(thing) != NOTHING)
	{
		_examine_list(player, "Contents:", Contents(thing));
	}

	switch (Typeof(thing))
	{
	case TYPE_ROOM:
		_examine_exits(player, thing);

		if (Dropto(thing) != NOTHING)
		{
			_examine_object(player, "Dropped objects go to", Dropto(thing));
		}

		break;

	case TYPE_THING:
	case TYPE_PLAYER:
		_examine_exits(player, thing);
		_examine_object(player, "Home", Home(thing));

		/* The location, if the player can link to it */
		if ((loc != NOTHING) && (Examinable(player, loc) || Examinable(player, thing) || Linkable(player, loc)))
		{
			_examine_object(player, "Location", loc);
		}

		break;

	case TYPE_EXIT:
		_examine_object(player, "Source", Exits(thing));

		if (loc == NOTHING)
		{
			notify(player, "Destination: *UNLINKED*");
		}
		else
		{
			_examine_object(player, "Destination", loc);
		}

		break;

	default:
		break;
	}
}

/** @brief Show the contents and exits that a player who does not control the object can see. */
static void _examine_visible_places(dbref player, dbref thing)
{
	if (Opaque(thing) || !nearby(player, thing))
	{
		return;
	}

	if (Has_contents(thing))
	{
		look_contents(player, thing, "Contents:", CONTENTS_REMOTE);
	}

	if (!isExit(thing))
	{
		look_exits(player, thing, "Obvious exits:");
	}
}

/**
 * @brief The examine command.
 *
 * @param player DBref of the player
 * @param cause  DBref of the enactor
 * @param key    Switches (EXAM_*)
 * @param name   Object, or object/attributes. Without a name, the location of the player
 */
void do_examine(dbref player, dbref cause, int key, char *name)
{
	int do_parent = key & EXAM_PARENT;
	int is_special = (key & EXAM_PAIRS) ? 2 : (key & EXAM_PRETTY) ? 1 : 0;

	/* This command is pointless if the player can't hear. */
	if (!Hearer(player))
	{
		return;
	}

	dbref thing = _examine_find(player, name, do_parent, is_special);

	if (thing == NOTHING)
	{
		return;
	}

	/* Examining the object changes its access time: keep the one before. */
	time_t access_time = AccessTime(thing);

	if (key & EXAM_DEBUG)
	{
		if (Examinable(player, thing))
		{
			debug_examine(player, thing);
		}
		else
		{
			notify_quiet(player, NOPERM_MESSAGE);
		}

		return;
	}

	int control = (Examinable(player, thing) || Link_exit(player, thing));

	if ((key & EXAM_OWNER) || (!control && !(key & (EXAM_BRIEF | EXAM_LONG)) && !mushconf.exam_public))
	{
		_examine_owner(player, thing);
		return;
	}

	if (control)
	{
		_examine_header(player, thing);
	}

	_examine_description(player, thing, control, is_special);

	if (control)
	{
		_examine_key(player, thing);
		_examine_inherited_locks(player, thing);
		_examine_dates(player, thing, access_time);
		_examine_relations(player, thing);
	}

	for (MODULE *mp = mushstate.modules_list; mp != NULL; mp = mp->next)
	{
		if (mp->examine)
		{
			(*(mp->examine))(player, cause, thing, control, key);
		}
	}

	if (!(key & EXAM_BRIEF))
	{
		look_atrs(player, thing, do_parent, is_special);
	}

	if (control)
	{
		_examine_places(player, thing);
	}
	else
	{
		_examine_visible_places(player, thing);
		_examine_owner(player, thing);
	}
}

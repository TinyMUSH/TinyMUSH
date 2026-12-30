/**
 * @file cmd_set.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Commands that act on an object: \@set, \@power, \@unlink, \@trigger, use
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
 * @brief Find an object that the player controls. If not, tell them
 *
 * @return The object, or NOTHING
 */
dbref match_controlled(dbref player, const char *name)
{
	dbref mat;
	init_match(player, name, NOTYPE);
	match_everything(MAT_EXIT_PARENTS);
	mat = noisy_match_result();

	if (Good_obj(mat) && !Controls(player, mat))
	{
		notify_quiet(player, NOPERM_MESSAGE);
		return NOTHING;
	}
	else
	{
		return (mat);
	}
}

/**
 * @brief As match_controlled(), without a message
 *
 * @return The object, or NOTHING
 */
dbref match_controlled_quiet(dbref player, const char *name)
{
	dbref mat;
	init_match(player, name, NOTYPE);
	match_everything(MAT_EXIT_PARENTS);
	mat = match_result();

	if (Good_obj(mat) && !Controls(player, mat))
	{
		return NOTHING;
	}
	else
	{
		return (mat);
	}
}

/**
 * @brief Find an object that the player controls, or that has the same owner. If not, tell them
 *
 * @return The object, or NOTHING
 */
dbref match_affected(dbref player, const char *name)
{
	dbref mat;
	/*
	 * We allow control, as well as having the same owner.
	 */
	init_match(player, name, NOTYPE);
	match_everything(MAT_EXIT_PARENTS);
	mat = noisy_match_result();

	if (Good_obj(mat) && (Owner(player) != Owner(mat)) && !Controls(player, mat))
	{
		notify_quiet(player, NOPERM_MESSAGE);
		return NOTHING;
	}
	else
	{
		return (mat);
	}
}

/** @brief Unlink an exit from its destination or remove a dropto */
void do_unlink(dbref player, dbref cause, int key, char *name)
{
	dbref exit;
	init_match(player, name, TYPE_EXIT);
	match_everything(0);
	exit = match_result();

	switch (exit)
	{
	case NOTHING:
		notify_quiet(player, "Unlink what?");
		break;

	case AMBIGUOUS:
		notify_quiet(player, AMBIGUOUS_MESSAGE);
		break;

	default:
		if (!controls(player, exit))
		{
			notify_quiet(player, NOPERM_MESSAGE);
		}
		else
		{
			switch (Typeof(exit))
			{
			case TYPE_EXIT:
				s_Location(exit, NOTHING);

				if (!Quiet(player))
				{
					notify_quiet(player, "Unlinked.");
				}

				break;

			case TYPE_ROOM:
				s_Dropto(exit, NOTHING);

				if (!Quiet(player))
					notify_quiet(player, "Dropto removed.");

				break;

			default:
				notify_quiet(player, "You can't unlink that!");
				break;
			}
		}
	}
}

/**
 * @brief Set flags or attributes on objects, or flags on attributes
 *
 * @param player Who does it
 * @param cause  Object that started everything
 * @param key    Switches
 * @param name   Object, or `\<object>/\<attribute>`
 * @param flag   Flag, with `!` to remove it, or `\<attribute>:\<text>`
 */
void do_set(dbref player, dbref cause, int key, char *name, char *flag)
{
	dbref thing, thing2, aowner;
	char *p, *buff;
	int atr, atr2, aflags, alen, clear, flagvalue, could_hear;
	ATTR *attr, *attr2;

	/*
	 * See if we have the <obj>/<attr> form, which is how you set * * *
	 * attribute * flags.
	 */

	if (parse_attrib(player, name, &thing, &atr, 1))
	{
		if (atr != NOTHING)
		{
			/*
			 * You must specify a flag name
			 */
			if (!flag || !*flag)
			{
				notify_quiet(player, "I don't know what you want to set!");
				return;
			}

			/*
			 * Check for clearing
			 */
			clear = 0;

			if (*flag == NOT_TOKEN)
			{
				flag++;
				clear = 1;
			}

			/*
			 * Make sure player specified a valid attribute flag
			 */
			flagvalue = search_nametab(player, indiv_attraccess_nametab, flag);

			if (flagvalue < 0)
			{
				notify_quiet(player, "You can't set that!");
				return;
			}

			/*
			 * Make sure the object has the attribute present
			 */

			if (!atr_get_info(thing, atr, &aowner, &aflags))
			{
				notify_quiet(player, "Attribute not present on object.");
				return;
			}

			/*
			 * Make sure we can write to the attribute
			 */
			attr = atr_num(atr);

			if (!attr || !Set_attr(player, thing, attr, aflags))
			{
				notify_quiet(player, NOPERM_MESSAGE);
				return;
			}

			/*
			 * Go do it
			 */

			if (clear)
			{
				aflags &= ~flagvalue;
			}
			else
			{
				aflags |= flagvalue;
			}

			could_hear = Hearer(thing);
			atr_set_flags(thing, atr, aflags);
			/*
			 * Tell the player about it.
			 */
			handle_ears(thing, could_hear, Hearer(thing));

			if (!(key & SET_QUIET) && !Quiet(player) && !Quiet(thing))
			{
				if (clear)
				{
					notify_quiet(player, "Cleared.");
				}
				else
				{
					notify_quiet(player, "Set.");
				}
			}

			return;
		}
	}

	/*
	 * find thing
	 */

	if ((thing = match_controlled(player, name)) == NOTHING)
	{
		return;
	}

	/*
	 * check for attribute set first
	 */
	for (p = flag; *p && (*p != ':'); p++)
		;

	if (*p)
	{
		*p++ = 0;
		atr = mkattr(flag);

		if (atr <= 0)
		{
			notify_quiet(player, "Couldn't create attribute.");
			return;
		}

		attr = atr_num(atr);

		if (!attr)
		{
			notify_quiet(player, NOPERM_MESSAGE);
			return;
		}

		atr_get_info(thing, atr, &aowner, &aflags);

		if (!Set_attr(player, thing, attr, aflags))
		{
			notify_quiet(player, NOPERM_MESSAGE);
			return;
		}

		buff = XMALLOC(LBUF_SIZE, "buff");

		/*
		 * check for _
		 */
		if (*p == '_')
		{
			XSTRCPY(buff, p + 1);

			if (!parse_attrib(player, p + 1, &thing2, &atr2, 0) || (atr2 == NOTHING))
			{
				notify_quiet(player, "No match.");
				XFREE(buff);
				return;
			}

			attr2 = atr_num(atr2);
			p = buff;
			atr_pget_str(buff, thing2, atr2, &aowner, &aflags, &alen);

			if (!attr2 || !See_attr(player, thing2, attr2, aowner, aflags))
			{
				notify_quiet(player, NOPERM_MESSAGE);
				XFREE(buff);
				return;
			}
		}

		/*
		 * Go set it
		 */
		set_attr_internal(player, thing, atr, p, key, NULL, NULL);
		XFREE(buff);
		return;
	}

	/*
	 * Set or clear a flag
	 */
	flag_set(thing, player, flag, key);
}

/**
 * @brief The command \@power
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    Not used
 * @param name   Object
 * @param flag   Power, with `!` to remove it
 */
void do_power(dbref player, dbref cause, int key, char *name, char *flag)
{
	dbref thing;

	if (!flag || !*flag)
	{
		notify_quiet(player, "I don't know what you want to set!");
		return;
	}

	/*
	 * find thing
	 */

	if ((thing = match_controlled(player, name)) == NOTHING)
	{
		return;
	}

	power_set(thing, player, flag, key);
}

/**
 * @brief The command \@trigger: run an attribute
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    TRIG_*
 * @param object `\<object>/\<attribute>`
 * @param argv   Arguments, `%0` to `%9`
 * @param nargs  How many
 */
void do_trigger(dbref player, dbref cause, int key, char *object, char *argv[], int nargs)
{
	dbref thing;
	int attrib;
	char *s;

	s = XASPRINTF("s", "me/%s", object);

	if (!((parse_attrib(player, object, &thing, &attrib, 0) && (attrib != NOTHING)) || (parse_attrib(player, s, &thing, &attrib, 0) && (attrib != NOTHING))))
	{
		notify_quiet(player, "No match.");
		XFREE(s);
		return;
	}
	XFREE(s);

	if (!controls(player, thing))
	{
		notify_quiet(player, NOPERM_MESSAGE);
		return;
	}


	did_it(player, thing, A_NULL, NULL, A_NULL, NULL, attrib, key & (TRIG_NOW | TRIG_INLINE), argv, nargs, 0);

	if (key & TRIG_NOTIFY)
	{
		queue_notify(player, cause, argv, nargs);
	}

	/*
	 * XXX be more descriptive as to what was triggered?
	 */
	if (!(key & TRIG_QUIET) && !Quiet(player))
	{
		notify_quiet(player, "Triggered.");
	}
}

/**
 * @brief The command `use`
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    Not used
 * @param object Object
 */
void do_use(dbref player, dbref cause, int key, char *object)
{
	char *df_use, *df_ouse, *temp, *bp;
	dbref thing, aowner;
	int aflags, alen, doit;
	init_match(player, object, NOTYPE);
	match_neighbor();
	match_possession();

	if (Wizard(player))
	{
		match_absolute();
		match_player();
	}

	match_me();
	match_here();
	thing = noisy_match_result();

	if (thing == NOTHING)
	{
		return;
	}

	/*
	 * Make sure player can use it
	 */

	if (!could_doit(player, thing, A_LUSE))
	{
		did_it(player, thing, A_UFAIL, "You can't figure out how to use that.", A_OUFAIL, NULL, A_AUFAIL, 0, (char **)NULL, 0, MSG_PRESENCE);
		return;
	}

	temp = XMALLOC(LBUF_SIZE, "temp");
	doit = 0;

	if (*atr_pget_str(temp, thing, A_USE, &aowner, &aflags, &alen))
	{
		doit = 1;
	}
	else if (*atr_pget_str(temp, thing, A_OUSE, &aowner, &aflags, &alen))
	{
		doit = 1;
	}
	else if (*atr_pget_str(temp, thing, A_AUSE, &aowner, &aflags, &alen))
	{
		doit = 1;
	}

	XFREE(temp);

	if (doit)
	{
		df_use = XMALLOC(LBUF_SIZE, "df_use");
		df_ouse = XMALLOC(LBUF_SIZE, "df_ouse");
		bp = df_use;
		XSAFESPRINTF(df_use, &bp, "You use %s", Name(thing));
		bp = df_ouse;
		XSAFESPRINTF(df_ouse, &bp, "uses %s", Name(thing));
		did_it(player, thing, A_USE, df_use, A_OUSE, df_ouse, A_AUSE, 1, (char **)NULL, 0, MSG_PRESENCE);
		XFREE(df_use);
		XFREE(df_ouse);
	}
	else
	{
		notify_quiet(player, "You can't figure out how to use that.");
	}
}

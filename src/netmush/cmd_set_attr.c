/**
 * @file cmd_set_attr.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Attributes: setting, copying, editing and wiping them, and parsing <object>/<attribute>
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
 * @brief Set an attribute, if the player can, and tell them
 *
 * @param player   Who sets it
 * @param thing    Object
 * @param attrnum  Attribute
 * @param attrtext Text
 * @param key      SET_*
 * @param buff     Buffer for an error of a function, or NULL
 * @param bufc     Where to write next in it, or NULL
 */
void set_attr_internal(dbref player, dbref thing, int attrnum, char *attrtext, int key, char *buff, char **bufc)
{
	dbref aowner;
	int aflags, could_hear;
	ATTR *attr;
	attr = atr_num(attrnum);
	atr_pget_info(thing, attrnum, &aowner, &aflags);

	if (attr && Set_attr(player, thing, attr, aflags))
	{
		if ((attr->check != NULL) && (!(*attr->check)(0, player, thing, attrnum, attrtext)))
		{
			if (buff)
			{
				XSAFENOPERM(buff, bufc);
			}

			return;
		}

		// Convert ANSI escape sequences to MUSH codes
		char *converted_attrtext = ansi_to_mushcode(attrtext);

		could_hear = Hearer(thing);
		atr_add(thing, attrnum, converted_attrtext, Owner(player), aflags & ~AF_STRUCTURE);
		handle_ears(thing, could_hear, Hearer(thing));

		XFREE(converted_attrtext);

		if (!(key & SET_QUIET) && !Quiet(player) && !Quiet(thing))
		{
			notify_quiet(player, "Set.");
		}
	}
	else
	{
		if (buff)
		{
			XSAFENOPERM(buff, bufc);
		}
		else
		{
			notify_quiet(player, NOPERM_MESSAGE);
		}
	}
}

/**
 * @brief The commands that set a built-in attribute: \@desc, \@succ
 *
 * @param player   Who types it
 * @param cause    Object that started everything
 * @param attrnum  Attribute
 * @param name     Object
 * @param attrtext Text
 */
void do_setattr(dbref player, dbref cause, int attrnum, char *name, char *attrtext)
{
	dbref thing;
	init_match(player, name, NOTYPE);
	match_everything(MAT_EXIT_PARENTS);
	thing = noisy_match_result();

	if (thing == NOTHING)
	{
		return;
	}

	set_attr_internal(player, thing, attrnum, attrtext, 0, NULL, NULL);
}

/**
 * @brief The command \@cpattr: copy an attribute
 *
 * @param player  Who types it
 * @param cause   Object that started everything
 * @param key     Not used
 * @param oldpair `\<object>/\<attribute>`
 * @param newpair Where to copy it, in the same form
 * @param nargs   How many
 */
void do_cpattr(dbref player, dbref cause, int key, char *oldpair, char *newpair[], int nargs)
{
	int i, ca, got = 0;
	dbref oldthing;
	char **newthings, **newattrs, *tp;
	ATTR *oldattr;
	char *s;

	/* Validate pointers before dereference. */
	if (!oldpair || !newpair)
	{
		return;
	}

	if (nargs < 1)
	{
		return;
	}

	/* Ensure non-empty source and destination specification. */
	if (!*oldpair || !*newpair[0])
	{
		return;
	}

	s = XMALLOC(MBUF_SIZE, "s");

	/*
	 * newpair gets whacked to bits by parse_to(). Do it just once.
	 */
	newthings = (char **)XCALLOC(nargs, sizeof(char *), "newthings");
	newattrs = (char **)XCALLOC(nargs, sizeof(char *), "newattrs");

	for (i = 0; i < nargs; i++)
	{
		tp = newpair[i];
		newthings[i] = parse_to(&tp, '/', 1);
		newattrs[i] = tp;
	}

	olist_push();
	XSNPRINTF(s, MBUF_SIZE, "me/%s", oldpair);

	if (parse_attrib_wild(player, ((strchr(oldpair, '/') == NULL) ? s : oldpair), &oldthing, 0, 0, 1, 0))
	{
		for (ca = olist_first(); ca != NOTHING; ca = olist_next())
		{
			oldattr = atr_num(ca);

			if (oldattr)
			{
				got = 1;

				for (i = 0; i < nargs; i++)
				{
					XSNPRINTF(s, MBUF_SIZE, "%s:_#%d/%s", (newattrs[i] ? newattrs[i] : oldattr->name), oldthing, oldattr->name);
					do_set(player, cause, 0, newthings[i], s);
				}
			}
		}
	}

	if (!got)
	{
		notify_quiet(player, "No matching attributes found.");
	}

	olist_pop();
	XFREE(s);
	XFREE(newthings);
	XFREE(newattrs);
}

/**
 * @brief The command \@mvattr: change the name of an attribute, and copy it
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    Not used
 * @param what   Object
 * @param args   Old name, then the new ones
 * @param nargs  How many
 */
void do_mvattr(dbref player, dbref cause, int key, char *what, char *args[], int nargs)
{
	dbref thing, aowner, axowner;
	ATTR *in_attr, *out_attr;
	int i, anum, in_anum, aflags, alen, axflags, no_delete, num_copied;
	char *astr;

	/*
	 * Make sure we have something to do.
	 */

	if (nargs < 2)
	{
		notify_quiet(player, "Nothing to do.");
		return;
	}

	/*
	 * Find and make sure we control the target object.
	 */
	thing = match_controlled(player, what);

	if (thing == NOTHING)
	{
		return;
	}

	/*
	 * Look up the source attribute.  If it either doesn't exist or isn't
	 * * * * * readable, use an empty string.
	 */
	in_anum = -1;
	astr = XMALLOC(LBUF_SIZE, "astr");
	in_attr = atr_str(args[0]);

	if (in_attr == NULL)
	{
		*astr = '\0';
	}
	else
	{
		atr_get_str(astr, thing, in_attr->number, &aowner, &aflags, &alen);

		if (!See_attr(player, thing, in_attr, aowner, aflags))
		{
			*astr = '\0';
		}
		else
		{
			in_anum = in_attr->number;
		}
	}

	/*
	 * Copy the attribute to each target in turn.
	 */
	no_delete = 0;
	num_copied = 0;

	for (i = 1; i < nargs; i++)
	{
		anum = mkattr(args[i]);

		if (anum <= 0)
		{
			notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "%s: That's not a good name for an attribute.", args[i]);
			continue;
		}

		out_attr = atr_num(anum);

		if (!out_attr)
		{
			notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "%s: Permission denied.", args[i]);
		}
		else if (out_attr->number == in_anum)
		{
			no_delete = 1;
		}
		else
		{
			atr_get_info(thing, out_attr->number, &axowner, &axflags);

			if (!Set_attr(player, thing, out_attr, axflags))
			{
				notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "%s: Permission denied.", args[i]);
			}
			else
			{
				/* The check, such as the one of @forwardlist, removes from the text what it refuses */
				char *text = XTEXT(LBUF_SIZE, "text");

				XSTRCPY(text, astr);

				if (out_attr->check && (!(*out_attr->check)(0, player, thing, out_attr->number, text) || (*astr && !*text)))
				{
					notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "%s: Not set.", out_attr->name);
					XFREE(text);
					continue;
				}

				atr_add(thing, out_attr->number, text, Owner(player), aflags);
				XFREE(text);
				num_copied++;

				if (!Quiet(player))
				{
					notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "%s: Set.", out_attr->name);
				}
			}
		}
	}

	/*
	 * Remove the source attribute if we can.
	 */

	if (num_copied < 1)
	{
		if (in_attr)
		{
			notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "%s: Not copied anywhere. Not cleared.", in_attr->name);
		}
		else
		{
			notify_quiet(player, "Not copied anywhere. Non-existent attribute.");
		}
	}
	else if ((in_anum > 0) && !no_delete)
	{
		in_attr = atr_num(in_anum);

		if (in_attr && Set_attr(player, thing, in_attr, aflags))
		{
			atr_clr(thing, in_attr->number);

			if (!Quiet(player))
			{
				notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "%s: Cleared.", in_attr->name);
			}
		}
		else
		{
			if (in_attr)
			{
				notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "%s: Could not remove old attribute.  Permission denied.", in_attr->name);
			}
			else
			{
				notify_quiet(player, "Could not remove old attribute. Non-existent attribute.");
			}
		}
	}

	XFREE(astr);
}

/**
 * @brief Read `\<object>/\<attribute>`
 *
 * @param player     Who types it
 * @param str        Text
 * @param thing      Gets the object
 * @param atr        Gets the attribute, or NOTHING if the player cannot read it
 * @param ok_structs Also accept the attributes that are only for the structures
 * @return 0 if the object is not found
 */
int parse_attrib(dbref player, char *str, dbref *thing, int *atr, int ok_structs)
{
	ATTR *attr;
	char *buff;
	dbref aowner;
	int aflags;

	if (!str)
	{
		return 0;
	}

	/*
	 * Break apart string into obj and attr.  Return on failure
	 */
	buff = XTEXT(LBUF_SIZE, "buff");
	XSTRCPY(buff, str);

	if (!parse_thing_slash(player, buff, &str, thing))
	{
		XFREE(buff);
		return 0;
	}

	/*
	 * Get the named attribute from the object if we can
	 */
	attr = atr_str(str);
	XFREE(buff);

	if (!attr)
	{
		*atr = NOTHING;
		return NOTHING;
	}
	else
	{
		atr_pget_info(*thing, attr->number, &aowner, &aflags);

		if (!See_attr_all(player, *thing, attr, aowner, aflags, ok_structs))
		{
			*atr = NOTHING;
		}
		else
		{
			*atr = attr->number;
		}
	}

	return 1;
}

/**
 * @brief Add to the current list the attributes of an object that fit a pattern
 *
 * @param player        Who looks
 * @param thing         Object
 * @param str           Pattern
 * @param check_exclude Leave out those that a child already has, or does not inherit
 * @param hash_insert   Remember them, for the next parent
 * @param get_locks     Also those that are locks
 * @param ok_structs    Also those that are only for the structures
 */
static void find_wild_attrs(dbref player, dbref thing, char *str, int check_exclude, int hash_insert, int get_locks, int ok_structs)
{
	ATTR *attr;
	char *as;
	dbref aowner;
	int ca, ok, aflags;
	/*
	 * Walk the attribute list of the object
	 */
	atr_push();

	for (ca = atr_head(thing, &as); ca; ca = atr_next(&as))
	{
		attr = atr_num(ca);

		/*
		 * Discard bad attributes and ones we've seen before.
		 */

		if (!attr)
		{
			continue;
		}

		if (check_exclude && ((attr->flags & AF_PRIVATE) || nhashfind(ca, &mushstate.parent_htab)))
		{
			continue;
		}

		/*
		 * If we aren't the top level remember this attr so we * * *
		 * exclude * it in any parents.
		 */
		atr_get_info(thing, ca, &aowner, &aflags);

		if (check_exclude && (aflags & AF_PRIVATE))
		{
			continue;
		}

		if (get_locks)
			ok = Read_attr_all(player, thing, attr, aowner, aflags, ok_structs);
		else
			ok = See_attr_all(player, thing, attr, aowner, aflags, ok_structs);

		/*
		 * Enforce locality restriction on descriptions
		 */

		if (ok && (attr->number == A_DESC) && !mushconf.read_rem_desc && !Examinable(player, thing) && !nearby(player, thing))
		{
			ok = 0;
		}

		if (ok && quick_wild(str, (char *)attr->name))
		{
			olist_add(ca);

			if (hash_insert)
			{
				nhashadd(ca, (int *)attr, &mushstate.parent_htab);
			}
		}
	}

	atr_pop();
}

/**
 * @brief Read `\<object>/\<pattern>`, and make the list of the attributes that fit
 *
 * @param player        Who types it
 * @param str           Text
 * @param thing         Gets the object
 * @param check_parents Also those of the parents
 * @param get_locks     Also those that are locks
 * @param df_star       Without a pattern, take them all
 * @param ok_structs    Also those that are only for the structures
 * @return 0 if the text is not valid
 */
int parse_attrib_wild(dbref player, char *str, dbref *thing, int check_parents, int get_locks, int df_star, int ok_structs)
{
	char *buff;
	dbref parent;
	int check_exclude, hash_insert, lev;

	if (!str)
	{
		return 0;
	}

	buff = XTEXT(LBUF_SIZE, "buff");
	XSTRCPY(buff, str);

	/*
	 * Separate name and attr portions at the first /
	 */

	if (!parse_thing_slash(player, buff, &str, thing))
	{
		/*
		 * Not in obj/attr format, return if not defaulting to *
		 */
		if (!df_star)
		{
			XFREE(buff);
			return 0;
		}

		/*
		 * Look for the object, return failure if not found
		 */
		init_match(player, buff, NOTYPE);
		match_everything(MAT_EXIT_PARENTS);
		*thing = match_result();

		if (!Good_obj(*thing))
		{
			XFREE(buff);
			return 0;
		}

		str = (char *)"*";
	}

	/*
	 * Check the object (and optionally all parents) for attributes
	 */

	if (check_parents)
	{
		check_exclude = 0;
		hash_insert = check_parents;
		nhashflush(&mushstate.parent_htab, 0);

		for (lev = 0, parent = (*thing); (Good_obj(parent) && (lev < mushconf.parent_nest_lim)); parent = Parent(parent), lev++)
		{
			if (!Good_obj(Parent(parent)))
			{
				hash_insert = 0;
			}

			find_wild_attrs(player, parent, str, check_exclude, hash_insert, get_locks, ok_structs);
			check_exclude = 1;
		}
	}
	else
	{
		find_wild_attrs(player, *thing, str, 0, 0, get_locks, ok_structs);
	}

	XFREE(buff);
	return 1;
}

/**
 * @brief Modify attributes
 *
 * @param player Who does it
 * @param cause  Object that started everything
 * @param key    Switches
 * @param it     `\<object>/\<pattern>`
 * @param args   Text to search, and what to put instead
 * @param nargs  How many
 */
void do_edit(dbref player, dbref cause, int key, char *it, char *args[], int nargs)
{
	dbref thing, aowner;
	int attr, got_one, aflags, alen, doit;
	int could_hear;
	char *from, *to, *result, *atext;
	ATTR *ap;

	/*
	 * Make sure we have something to do.
	 */

	if ((nargs < 1) || !*args[0])
	{
		notify_quiet(player, "Nothing to do.");
		return;
	}

	from = args[0];
	to = (nargs >= 2) ? args[1] : (char *)"";
	/*
	 * Look for the object and get the attribute (possibly wildcarded)
	 */
	olist_push();

	if (!it || !*it || !parse_attrib_wild(player, it, &thing, 0, 0, 0, 0))
	{
		notify_quiet(player, "No match.");
		olist_pop();
		return;
	}

	/*
	 * Iterate through matching attributes, performing edit
	 */
	got_one = 0;
	atext = XMALLOC(LBUF_SIZE, "atext");
	could_hear = Hearer(thing);

	for (attr = olist_first(); attr != NOTHING; attr = olist_next())
	{
		ap = atr_num(attr);

		if (ap)
		{
			/*
			 * Get the attr and make sure we can modify it.
			 */
			atr_get_str(atext, thing, ap->number, &aowner, &aflags, &alen);

			if (Set_attr(player, thing, ap, aflags))
			{
				/*
				 * Do the edit and save the result
				 */
				got_one = 1;
				edit_string(atext, &result, from, to, player, cause);

				if (ap->check != NULL)
				{
					doit = (*ap->check)(0, player, thing, ap->number, result);
				}
				else
				{
					doit = 1;
				}

				if (doit)
				{
					atr_add(thing, ap->number, result, Owner(player), aflags);

					if (!Quiet(player))
					{
						notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "Set - %s: %s", ap->name, result);
					}
				}

				XFREE(result);
			}
			else
			{
				/*
				 * No rights to change the attr
				 */
				notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "%s: Permission denied.", ap->name);
			}
		}
	}

	/*
	 * Clean up
	 */
	XFREE(atext);
	olist_pop();

	if (!got_one)
	{
		notify_quiet(player, "No matching attributes.");
	}
	else
	{
		handle_ears(thing, could_hear, Hearer(thing));
	}
}

/**
 * @brief The command \@wipe: remove attributes
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    Not used
 * @param it     `\<object>/\<pattern>`
 */
void do_wipe(dbref player, dbref cause, int key, char *it)
{
	dbref thing, aowner;
	int attr, got_one, aflags;
	int could_hear;
	ATTR *ap;
	olist_push();

	if (!it || !*it || !parse_attrib_wild(player, it, &thing, 0, 0, 1, 1))
	{
		notify_quiet(player, "No match.");
		olist_pop();
		return;
	}

	/*
	 * Iterate through matching attributes, zapping the writable ones
	 */
	got_one = 0;
	could_hear = Hearer(thing);

	for (attr = olist_first(); attr != NOTHING; attr = olist_next())
	{
		ap = atr_num(attr);

		if (ap)
		{
			atr_get_info(thing, ap->number, &aowner, &aflags);

			if (Set_attr(player, thing, ap, aflags))
			{
				atr_clr(thing, ap->number);
				got_one = 1;
			}
		}
	}

	/*
	 * Clean up
	 */
	olist_pop();

	if (!got_one)
	{
		notify_quiet(player, "No matching attributes.");
	}
	else
	{
		handle_ears(thing, could_hear, Hearer(thing));

		if (!Quiet(player))
		{
			notify_quiet(player, "Wiped.");
		}
	}
}

/**
 * @brief Set a user-named (or possibly a predefined) attribute
 *
 * @param player Who does it
 * @param cause  Object that started everything
 * @param key    Switches
 * @param arg1   `&\<attribute> \<object>`
 * @param arg2   Text
 */
void do_setvattr(dbref player, dbref cause, int key, char *arg1, char *arg2)
{
	char *s;
	int anum;
	arg1++; /*
			 * skip the '&'
			 */

	for (s = arg1; *s && !isspace(*s); s++)
		; /*

						 * take to the space
						 */

	if (*s)
	{
		*s++ = '\0';
	} /*

* split it
*/
	anum = mkattr(arg1); /*
						  * Get or make attribute
						  */

	if (anum <= 0)
	{
		notify_quiet(player, "That's not a good name for an attribute.");
		return;
	}

	do_setattr(player, cause, anum, s, arg2);
}

/**
 * @file cmd_set_name.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Names, aliases and references of objects and players: \@name, \@alias, \@reference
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
#include <string.h>
#include <ctype.h>

/**
 * @brief Give a new name to an object, and tell it to the softcode. The names of players are also in a table
 *
 * @param player Who does it
 * @param thing  Object
 * @param name   Name
 */
void rename_object(dbref player, dbref thing, char *name)
{
	char *before = XSTRDUP(Name(thing), "before");

	s_Name(thing, name);

	if (strcmp(before, Name(thing)))
	{
		run_event(player, "OBJECT`RENAME", "#%d\n%s\n%s", thing, Name(thing), before);
	}

	XFREE(before);
}

/**
 * @brief Tell if two names are the same for the index of the players
 *
 * @param name  Name
 * @param other The other name
 */
static bool same_player_name(const char *name, const char *other)
{
	char *key = player_key(name), *other_key = player_key(other);
	const bool same = !strcmp(key, other_key);

	XFREE(key);
	XFREE(other_key);
	return same;
}

/**
 * @brief Remove from the index of the players the aliases of this list
 *
 * @param thing Player
 * @param list  Aliases, separated by semicolons
 */
static void delete_player_aliases(dbref thing, const char *list)
{
	char *copy = XSTRDUP(list, "copy"), *next = NULL;

	for (char *name = strtok_r(copy, ";", &next); name; name = strtok_r(NULL, ";", &next))
	{
		delete_player_name(thing, name);
	}

	XFREE(copy);
}

/**
 * @brief Put the name of a player among its aliases, in place of the alias that becomes its name
 *
 * The player keeps both names: nobody can take the old one.
 *
 * @param thing   Player
 * @param newname New name
 */
static void swap_name_and_alias(dbref thing, const char *newname)
{
	dbref aowner;
	int aflags, alen;
	char *aliases = atr_get(thing, A_ALIAS, &aowner, &aflags, &alen), *next = NULL;
	char *text = XMALLOC(LBUF_SIZE, "text"), *end = text;

	*text = '\0';

	for (char *name = strtok_r(aliases, ";", &next); name; name = strtok_r(NULL, ";", &next))
	{
		if (end != text)
		{
			XSAFELBCHR(';', text, &end);
		}

		XSAFELBSTR(same_player_name(name, newname) ? Name(thing) : name, text, &end);
	}

	atr_add(thing, A_ALIAS, text, aowner, aflags);
	XFREE(text);
	XFREE(aliases);
}

/**
 * @brief The command \@name
 *
 * @param player  Who types it
 * @param cause   Object that started everything
 * @param key     Not used
 * @param name    Object
 * @param newname New name
 */
void do_name(dbref player, dbref cause, int key, const char *name, char *newname)
{
	dbref thing;
	char *buff, *thingname;

	if ((thing = match_controlled(player, name)) == NOTHING)
	{
		return;
	}

	/*
	 * check for bad name
	 */
	if ((*newname == '\0') || (ansi_strip_ansi_len(newname) == 0))
	{
		notify_quiet(player, "Give it what new name?");
		return;
	}

	/*
	 * check for renaming a player
	 */
	if (isPlayer(thing))
	{
		buff = trim_spaces((char *)newname);
		const char *old_name = Name(thing);
		const dbref user = lookup_player(NOTHING, buff, 0);
		const bool changes = string_compare(buff, old_name);

		if (!ok_player_name(buff) || !badname_check(buff))
		{
			notify_quiet(player, "You can't use that name.");
			XFREE(buff);
			return;
		}
		else if (changes && user != NOTHING && user != thing)
		{
			/*
			 * string_compare allows changing foo to Foo, etc.
			 */
			notify_quiet(player, "That name is already in use.");
			XFREE(buff);
			return;
		}

		/*
		 * everything ok, notify
		 */
		thingname = log_getname(thing);
		log_write(LOG_SECURITY, "SEC", "CNAME", "%s renamed to %s", thingname, buff);
		XFREE(thingname);

		if (Suspect(thing))
		{
			raw_broadcast(WIZARD, "[Suspect] %s renamed to %s", Name(thing), buff);
		}

		/* The name was an alias of this player */
		const bool swaps = changes && user == thing && !same_player_name(buff, old_name);

		if (swaps)
		{
			swap_name_and_alias(thing, buff);
		}

		/* delete_player_name expects a mutable string; duplicate safely */
		if (old_name && !swaps)
		{
			char *old_name_mut = XSTRDUP((char *)old_name, "do_name old_name_mut");
			delete_player_name(thing, old_name_mut);
			XFREE(old_name_mut);
		}
		rename_object(player, thing, buff);
		add_player_name(thing, Name(thing));

		if (!Quiet(player) && !Quiet(thing))
		{
			notify_quiet(player, swaps ? "Name set. The old name is now an alias." : "Name set.");
		}

		XFREE(buff);
		s_Modified(thing);
		return;
	}
	else
	{
		if (!ok_name(newname))
		{
			notify_quiet(player, "That is not a reasonable name.");
			return;
		}

		/*
		 * everything ok, change the name
		 */
		rename_object(player, thing, newname);

		if (!Quiet(player) && !Quiet(thing))
		{
			notify_quiet(player, "Name set.");
		}

		s_Modified(thing);
	}
}

/**
 * @brief Change the aliases of a player, if all are valid
 *
 * @param player   Who types it
 * @param target   Player
 * @param oldalias Old aliases
 * @param list     New ones, separated by semicolons
 * @param aflags   Flags of the attribute
 */
static void set_player_aliases(dbref player, dbref target, const char *oldalias, const char *list, int aflags)
{
	char *names[LBUF_SIZE / 2];
	char *copy = XSTRDUP(list, "copy"), *next = NULL;
	int count = 0;
	bool ok = true;

	/* Check everything first: after an error, the old aliases stay, and nobody can take them */
	for (char *word = strtok_r(copy, ";", &next); word && ok; word = strtok_r(NULL, ";", &next))
	{
		char *name = trim_spaces(word);

		if (!*name)
		{
			XFREE(name);
			continue;
		}

		if (count >= mushconf.max_player_aliases)
		{
			notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "You cannot have more than %d aliases.", mushconf.max_player_aliases);
			XFREE(name);
			ok = false;
			break;
		}

		const dbref user = lookup_player(NOTHING, name, 0);

		if (user != NOTHING && (user != target || same_player_name(name, Name(target))))
		{
			notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "The name '%s' is already in use.", name);
			ok = false;
		}
		else if (!badname_check(name) || !ok_player_name(name))
		{
			notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "You cannot use '%s' as an alias.", name);
			ok = false;
		}

		for (int i = 0; ok && i < count; i++)
		{
			if (same_player_name(name, names[i]))
			{
				notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "You have duplicated '%s' in your alias list.", names[i]);
				ok = false;
			}
		}

		names[count++] = name;
	}

	XFREE(copy);

	if (ok)
	{
		char *text = XMALLOC(LBUF_SIZE, "text"), *end = text;

		delete_player_aliases(target, oldalias);
		*text = '\0';

		for (int i = 0; i < count; i++)
		{
			add_player_name(target, names[i]);

			if (i)
			{
				XSAFELBCHR(';', text, &end);
			}

			XSAFELBSTR(names[i], text, &end);
		}

		atr_add(target, A_ALIAS, text, Owner(player), aflags);
		XFREE(text);

		if (!Quiet(player))
		{
			notify_quiet(player, "Alias set.");
		}
	}
	else
	{
		notify_quiet(player, "Alias not changed.");
	}

	for (int i = 0; i < count; i++)
	{
		XFREE(names[i]);
	}
}

/**
 * @brief Show the aliases of a player, for a command without '='
 *
 * @param player Who does it
 * @param thing  Player
 * @param alias  Its aliases
 */
static void show_alias(dbref player, dbref thing, const char *alias)
{
	if (*alias)
	{
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "Alias of %s: %s", Name(thing), alias);
	}
	else
	{
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "%s has no alias.", Name(thing));
	}
}

/**
 * @brief The command \@alias
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    Not used
 * @param name   Object
 * @param alias  Aliases
 */
void do_alias(dbref player, dbref cause, int key, char *name, char *alias)
{
	dbref thing, aowner;
	int aflags, alen;
	ATTR *ap;
	char *oldalias, *trimalias;

	if ((thing = match_controlled(player, name)) == NOTHING)
	{
		return;
	}

	/*
	 * check for renaming a player
	 */
	ap = atr_num(A_ALIAS);

	if (isPlayer(thing))
	{
		/*
		 * Fetch the old alias
		 */
		oldalias = atr_get(thing, A_ALIAS, &aowner, &aflags, &alen);
		trimalias = trim_spaces(alias);

		if (!Controls(player, thing))
		{
			/*
			 * Make sure we have rights to do it.  We can't do
			 * the normal Set_attr check because ALIAS is
			 * set CONSTANT and we want to keep people from
			 * doing &ALIAS and bypassing the player name checks.
			 */
			notify_quiet(player, NOPERM_MESSAGE);
			XFREE(trimalias);
			XFREE(oldalias);
		}
		else if (key & KEY_ASKS)
		{
			show_alias(player, thing, oldalias);
			XFREE(trimalias);
			XFREE(oldalias);
		}
		else if (!*trimalias)
		{
			/*
			 * New alias is null, just clear it
			 */
			delete_player_aliases(thing, oldalias);
			atr_clr(thing, A_ALIAS);

			if (!Quiet(player))
			{
				notify_quiet(player, "Alias removed.");
			}

			XFREE(trimalias);
			XFREE(oldalias);
		}
		else
		{
			/*
			 * Remove the old name and add the new name
			 */
			set_player_aliases(player, thing, oldalias, trimalias, aflags);
			XFREE(trimalias);
			XFREE(oldalias);
		}
	}
	else
	{
		atr_pget_info(thing, A_ALIAS, &aowner, &aflags);

		/*
		 * Make sure we have rights to do it
		 */

		if (!Set_attr(player, thing, ap, aflags))
		{
			notify_quiet(player, NOPERM_MESSAGE);
		}
		else
		{
			/* Basic validation: trim and reject empty alias for non-players */
			char *alias_trim = trim_spaces(alias);
			if (!*alias_trim)
			{
				atr_clr(thing, A_ALIAS);
				notify_quiet(player, "Alias removed.");
				XFREE(alias_trim);
				return;
			}

			atr_add(thing, A_ALIAS, alias_trim, Owner(player), aflags);
			XFREE(alias_trim);

			if (!Quiet(player))
			{
				notify_quiet(player, "Set.");
			}
		}
	}
}

/**
 * @brief Manipulate nrefs
 *
 * @param player   Who does it
 * @param cause    Object that started everything
 * @param key      Switches
 * @param ref_name Name, or the player whose names to list
 * @param obj_name Object, or nothing to remove the name
 */
void do_reference(dbref player, dbref cause, int key, char *ref_name, char *obj_name)
{
	HASHENT *hptr;
	HASHTAB *htab;
	int i, len, total, is_global;
	char *tbuf = XMALLOC(LBUF_SIZE, "tbuf");
	char *outbuf = XMALLOC(LBUF_SIZE, "outbuf");
	char *tp, *bp, *buff, *s;
	dbref target, *np;

	if (key & NREF_LIST)
	{
		htab = &mushstate.nref_htab;

		if (!ref_name || !*ref_name)
		{
			/*
			 * Global only.
			 */
			is_global = 1;
			tbuf[0] = '_';
			tbuf[1] = '\0';
			len = 1;
		}
		else
		{
			is_global = 0;

			if (!string_compare(ref_name, "me"))
			{
				target = player;
			}
			else
			{
				target = lookup_player(player, ref_name, 1);

				if (target == NOTHING)
				{
					notify(player, "No such player.");
					XFREE(outbuf);
					XFREE(tbuf);
					return;
				}

				if (!Controls(player, target))
				{
					notify(player, NOPERM_MESSAGE);
					XFREE(outbuf);
					XFREE(tbuf);
					return;
				}
			}

			tp = tbuf;
			XSAFELTOS(tbuf, &tp, target, LBUF_SIZE);
			XSAFELBCHR('.', tbuf, &tp);
			*tp = '\0';
			len = strlen(tbuf);
		}

		total = 0;

		for (i = 0; i < htab->hashsize; i++)
		{
			int entry_count = 0;
			for (hptr = htab->entry[i]; hptr != NULL && entry_count < mushstate.db_top; hptr = hptr->next, entry_count++)
			{
				if (!strncmp(tbuf, hptr->target.s, len))
				{
					total++;
					bp = outbuf;
					char *dot_pos = strchr(hptr->target.s, '.');
					XSAFESPRINTF(outbuf, &bp, "%s:  ", ((is_global) ? hptr->target.s : (dot_pos ? dot_pos + 1 : hptr->target.s)));
					buff = unparse_object(player, *(hptr->data), 0);
					XSAFELBSTR(buff, outbuf, &bp);
					XFREE(buff);

					if (Owner(player) != Owner(*(hptr->data)))
					{
						XSAFELBSTR((char *)" [owner: ", outbuf, &bp);
						buff = unparse_object(player, Owner(*(hptr->data)), 0);
						XSAFELBSTR(buff, outbuf, &bp);
						XFREE(buff);
						XSAFELBCHR(']', outbuf, &bp);
					}

					*bp = '\0';
					notify(player, outbuf);
				}
			}
		}

		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Total references: %d", total);
		XFREE(outbuf);
		XFREE(tbuf);
		return;
	}

	/*
	 * We can only reference objects that we can examine.
	 */

	if (obj_name && *obj_name)
	{
		target = match_thing(player, obj_name);

		if (!Good_obj(target))
		{
			XFREE(outbuf);
			XFREE(tbuf);
			return;
		}

		if (!Examinable(player, target))
		{
			notify(player, NOPERM_MESSAGE);
			XFREE(outbuf);
			XFREE(tbuf);
			return;
		}
	}
	else
	{
		target = NOTHING; /* indicates clear */
	}

	/*
	 * If the reference name starts with an underscore, it's global.
	 * * Only wizards can do that.
	 */
	tp = tbuf;

	if (*ref_name == '_')
	{
		if (!Wizard(player))
		{
			notify(player, NOPERM_MESSAGE);
			XFREE(outbuf);
			XFREE(tbuf);
			return;
		}
	}
	else
	{
		XSAFELTOS(tbuf, &tp, player, LBUF_SIZE);
		XSAFELBCHR('.', tbuf, &tp);
	}

	for (s = ref_name; *s; s++)
	{
		XSAFELBCHR(tolower(*s), tbuf, &tp);
	}

	*tp = '\0';
	/*
	 * Does this reference name exist already?
	 */
	np = (dbref *)hashfind(tbuf, &mushstate.nref_htab);

	if (np)
	{
		if (target == NOTHING)
		{
			XFREE(np);
			hashdelete(tbuf, &mushstate.nref_htab);
			notify(player, "Reference cleared.");
		}
		else if (*np == target)
		{
			/*
			 * Already got it.
			 */
			notify(player, "That reference has already been made.");
		}
		else
		{
			/*
			 * Replace it.
			 */
			XFREE(np);
			np = (dbref *)XMALLOC(sizeof(dbref), "np");
			*np = target;
			hashrepl(tbuf, np, &mushstate.nref_htab);
			notify(player, "Reference updated.");
		}
		XFREE(outbuf);
		XFREE(tbuf);
		return;
	}

	/*
	 * Didn't find it. We've got a new one (or an error if we have no
	 * * target but the reference didn't exist).
	 */

	if (target == NOTHING)
	{
		notify(player, "No such reference to clear.");
		XFREE(outbuf);
		XFREE(tbuf);
		return;
	}

	np = (dbref *)XMALLOC(sizeof(dbref), "np");
	*np = target;
	hashadd(tbuf, np, &mushstate.nref_htab, 0);
	notify(player, "Referenced.");
	XFREE(outbuf);
	XFREE(tbuf);
}

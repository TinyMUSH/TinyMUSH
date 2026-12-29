/**
 * @file cmd_set_name.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Names, aliases and references of objects and players: \@name, \@alias, \@reference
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
#include <ctype.h>

/** @brief Give a new name to an object, and tell it to the softcode. The names of players are also in a table */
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

		if (!ok_player_name(buff) || !badname_check(buff))
		{
			notify_quiet(player, "You can't use that name.");
			XFREE(buff);
			return;
		}
		else if (string_compare(buff, old_name) && (lookup_player(NOTHING, buff, 0) != NOTHING))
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

		/* delete_player_name expects a mutable string; duplicate safely */
		if (old_name)
		{
			char *old_name_mut = XSTRDUP((char *)old_name, "do_name old_name_mut");
			delete_player_name(thing, old_name_mut);
			XFREE(old_name_mut);
		}
		rename_object(player, thing, buff);
		add_player_name(thing, Name(thing));

		if (!Quiet(player) && !Quiet(thing))
		{
			notify_quiet(player, "Name set.");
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

/*
 * ---------------------------------------------------------------------------
 * * do_alias: Make an alias for a player or object.
 */

static void set_player_aliases(dbref player, dbref target, char *oldalias, char *list, int aflags)
{
	int i, j, n_aliases, retcode;
	char *tmp_buf, *cpa__p, *cpa__tokp, *p, *tokp, *alias_ptrs[LBUF_SIZE / 2];
	char *alias_buf = XMALLOC(LBUF_SIZE, "alias_buf");
	char *oldalias_copy;
	/*
	 * Clear out the original alias, so we can rewrite a new alias
	 * * that uses the same names, if necessary.
	 */

	oldalias_copy = XSTRDUP(oldalias, "oldalias_copy");
	for (cpa__p = strtok_r(oldalias_copy, ";", &cpa__tokp); cpa__p; cpa__p = strtok_r(NULL, ";", &cpa__tokp))
	{
		delete_player_name((target), cpa__p);
	}
	XFREE(oldalias_copy);

	/*
	 * Don't nibble the original buffer. Copy it all into an array, because
	 * * we have to eat leading and trailing spaces.
	 */
	retcode = 1;

	tmp_buf = XSTRDUP(list, "tmp_buf");
	for (n_aliases = 0, p = strtok_r(tmp_buf, ";", &tokp); p; p = strtok_r(NULL, ";", &tokp))
	{
		/* Skip empty or whitespace-only tokens early to reduce work */
		char *t = trim_spaces(p);
		if (!*t)
		{
			XFREE(t);
			continue;
		}
		if (n_aliases >= mushconf.max_player_aliases)
		{
			notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "You cannot have more than %d aliases.", mushconf.max_player_aliases);
			retcode = 0;
			break;
		}

		alias_ptrs[n_aliases++] = t;
	}
	XFREE(tmp_buf);

	/*
	 * Enforce player name regulations.
	 */

	for (i = 0; retcode && (i < n_aliases); i++)
	{
		if (lookup_player(NOTHING, alias_ptrs[i], 0) != NOTHING)
		{
			notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "The name '%s' is already in use.", alias_ptrs[i]);
			retcode = 0;
		}
		else if (!(badname_check(alias_ptrs[i]) && ok_player_name(alias_ptrs[i])))
		{
			notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "You cannot use '%s' as an alias.", alias_ptrs[i]);
			retcode = 0;
		}
		else
		{
			/*
			 * Make sure this alias doesn't duplicate another in the list.
			 */
			for (j = i + 1; retcode && (j < n_aliases); j++)
			{
				if (!strcasecmp(alias_ptrs[i], alias_ptrs[j]))
				{
					notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "You have duplicated '%s' in your alias list.", alias_ptrs[i]);
					retcode = 0;
				}
			}
		}
	}

	/*
	 * Construct a new alias list, with spaces removed.
	 */

	for (i = 0, p = alias_buf; retcode && (i < n_aliases); i++)
	{
		if (add_player_name(target, alias_ptrs[i]))
		{
			if (p != alias_buf)
			{
				XSAFELBCHR(';', alias_buf, &p);
			}

			XSAFELBSTR(alias_ptrs[i], alias_buf, &p);
		}
		else
		{
			retcode = 0;
			notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "The alias '%s' is already in use or is illegal.", alias_ptrs[i]);

			/*
			 * Ugh. Now we have to delete aliases we added up 'til now.
			 */

			for (j = 0; j < i; j++)
			{
				delete_player_name(target, alias_ptrs[j]);
			}
		}
	}

	/*
	 * Free memory allocated by trim_spaces().
	 */

	for (i = 0; i < n_aliases; i++)
	{
		XFREE(alias_ptrs[i]);
	}

	/*
	 * Twiddle the alias attribute on the object. Note that we have to
	 * * do this regardless of the outcome, since we wiped out the original
	 * * aliases from the player name table earlier.
	 */

	if (retcode)
	{
		atr_add(target, A_ALIAS, alias_buf, Owner(player), aflags);

		if (!Quiet(player))
		{
			notify_quiet(player, "Alias set.");
		}

		/* Free allocated alias buffer after successful set */
		XFREE(alias_buf);
	}
	else
	{
		atr_clr(target, A_ALIAS);
		notify_quiet(player, "Alias cleared due to error.");

		/* Free allocated alias buffer on error path */
		XFREE(alias_buf);
	}
}

void do_alias(dbref player, dbref cause, int key, char *name, char *alias)
{
	dbref thing, aowner;
	int aflags, alen;
	ATTR *ap;
	char *oldalias, *trimalias, *cpa__p, *cpa__tokp;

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
		else if (!*trimalias)
		{
			/*
			 * New alias is null, just clear it
			 */
			char *oldalias_copy = XSTRDUP(oldalias, "oldalias_copy");

			for (cpa__p = strtok_r(oldalias_copy, ";", &cpa__tokp); cpa__p; cpa__p = strtok_r(NULL, ";", &cpa__tokp))
			{
				delete_player_name((thing), cpa__p);
			}

			XFREE(oldalias_copy);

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

/* ---------------------------------------------------------------------------
 * do_reference: Manipulate nrefs.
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

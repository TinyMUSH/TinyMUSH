/**
 * @file cmd_set_name.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Names and aliases of objects and players: \@name, \@alias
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
		s_Name(thing, buff);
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
		s_Name(thing, newname);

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

void set_player_aliases(dbref player, dbref target, char *oldalias, char *list, int aflags)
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

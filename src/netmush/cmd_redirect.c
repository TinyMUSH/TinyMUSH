/**
 * @file cmd_redirect.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief The command \@redirect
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

/**
 * @brief Redirect PUPPET, TRACE, VERBOSE output to another player
 *
 * @param player    Who does it
 * @param cause     Object that started everything
 * @param key       Switches
 * @param from_name Object
 * @param to_name   Player who gets it, or nothing to stop
 */
void do_redirect(dbref player, dbref cause, int key, char *from_name, char *to_name)
{
	dbref from_ref, to_ref;
	NUMBERTAB *np;
	/*
	 * Find what object we're redirecting from. We must either control it,
	 * * or it must be REDIR_OK.
	 */
	init_match(player, from_name, NOTYPE);
	match_everything(0);
	from_ref = noisy_match_result();

	if (!Good_obj(from_ref))
	{
		return;
	}

	/*
	 * If we have no second argument, we are un-redirecting something
	 * * which is already redirected. We can get rid of it if we control
	 * * the object being redirected, or we control the target of the
	 * * redirection.
	 */

	if (!to_name || !*to_name)
	{
		if (!H_Redirect(from_ref))
		{
			notify(player, "That object is not being redirected.");
			return;
		}

		np = (NUMBERTAB *)nhashfind(from_ref, &mushstate.redir_htab);

		if (np)
		{
			/*
			 * This should always be true -- if we have the flag the
			 * * hashtable lookup should succeed -- but just in case,
			 * * we check. (We clear the flag upon startup.)
			 * * If we have a weird situation, we don't care whether
			 * * or not the control criteria gets met; we just fix it.
			 */
			if (!Controls(player, from_ref) && (np->num != player))
			{
				notify(player, NOPERM_MESSAGE);
				return;
			}

			if (np->num != player)
			{
				notify_check(np->num, np->num, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Output from %s(#%d) is no longer being redirected to you.", Name(from_ref), from_ref);
			}

			XFREE_LATER(np);
			nhashdelete(from_ref, &mushstate.redir_htab);
		}

		s_Flags3(from_ref, Flags3(from_ref) & ~HAS_REDIRECT);
		notify(player, "Redirection stopped.");

		if (from_ref != player)
		{
			notify(from_ref, "You are no longer being redirected.");
		}

		return;
	}

	/*
	 * If the object is already being redirected, we cannot do so again.
	 */

	if (H_Redirect(from_ref))
	{
		notify(player, "That object is already being redirected.");
		return;
	}

	/*
	 * Without the flag, a redirection is one of an object that had this
	 * number before.
	 */
	np = (NUMBERTAB *)nhashfind(from_ref, &mushstate.redir_htab);

	if (np)
	{
		nhashdelete(from_ref, &mushstate.redir_htab);
		XFREE_LATER(np);
	}

	/*
	 * To redirect something, it needs to either be REDIR_OK or we
	 * * need to control it.
	 */

	if (!Controls(player, from_ref) && !Redir_ok(from_ref))
	{
		notify(player, NOPERM_MESSAGE);
		return;
	}

	/*
	 * Find the player that we're redirecting to. We must control the
	 * * player.
	 */
	to_ref = lookup_player(player, to_name, 1);

	if (!Good_obj(to_ref))
	{
		notify(player, "No such player.");
		return;
	}

	if (!Controls(player, to_ref))
	{
		notify(player, NOPERM_MESSAGE);
		return;
	}

	/*
	 * Insert it into the hashtable.
	 */
	np = (NUMBERTAB *)XMALLOC(sizeof(NUMBERTAB), "np");
	np->num = to_ref;
	nhashadd(from_ref, (int *)np, &mushstate.redir_htab);
	s_Flags3(from_ref, Flags3(from_ref) | HAS_REDIRECT);

	if (from_ref != player)
	{
		notify_check(from_ref, from_ref, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "You have been redirected to %s.", Name(to_ref));
	}

	if (to_ref != player)
	{
		notify_check(to_ref, to_ref, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Output from %s(#%d) has been redirected to you.", Name(from_ref), from_ref);
	}

	notify(player, "Redirected.");
}

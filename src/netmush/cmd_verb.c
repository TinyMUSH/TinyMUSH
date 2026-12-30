/**
 * @file cmd_verb.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief The command \@verb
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
 * @brief Command interface to did_it
 *
 * @param player     Who does it
 * @param cause      Object that started everything
 * @param key        Switches
 * @param victim_str Object
 * @param args       The other arguments of \@verb
 * @param nargs      How many
 */
void do_verb(dbref player, dbref cause, int key, char *victim_str, char *args[], int nargs)
{
	dbref actor, victim, aowner;
	int what, owhat, awhat, nxargs, restriction, aflags, i;
	ATTR *ap;
	const char *whatd, *owhatd;
	char *xargs[NUM_ENV_VARS];

	/*
	 * Look for the victim
	 */

	if (!victim_str || !*victim_str)
	{
		notify(player, "Nothing to do.");
		return;
	}

	/*
	 * Get the victim
	 */
	init_match(player, victim_str, NOTYPE);
	match_everything(MAT_EXIT_PARENTS);
	victim = noisy_match_result();

	if (!Good_obj(victim))
	{
		return;
	}

	/*
	 * Get the actor.  Default is my cause
	 */

	if ((nargs >= 1) && args[0] && *args[0])
	{
		init_match(player, args[0], NOTYPE);
		match_everything(MAT_EXIT_PARENTS);
		actor = noisy_match_result();

		if (!Good_obj(actor))
		{
			return;
		}
	}
	else
	{
		actor = cause;
	}

	/*
	 * Check permissions.  There are two possibilities * 1: Player * * *
	 * controls both victim and actor.  In this case victim runs *    his
	 *
	 * *  * *  * * action list. * 2: Player controls actor.  In this case
	 * * victim * does  * not run his *    action list and any attributes
	 * * that * player cannot  * read from *    victim are defaulted.
	 */

	if (!controls(player, actor))
	{
		notify_quiet(player, NOPERM_MESSAGE);
		return;
	}

	restriction = !controls(player, victim);
	what = -1;
	owhat = -1;
	awhat = -1;
	whatd = NULL;
	owhatd = NULL;
	nxargs = 0;

	/*
	 * Get invoker message attribute
	 */

	if (nargs >= 2)
	{
		ap = atr_str(args[1]);

		if (ap && (ap->number > 0))
		{
			what = ap->number;
		}
	}

	/*
	 * Get invoker message default
	 */

	if ((nargs >= 3) && args[2] && *args[2])
	{
		whatd = args[2];
	}

	/*
	 * Get others message attribute
	 */

	if (nargs >= 4)
	{
		ap = atr_str(args[3]);

		if (ap && (ap->number > 0))
		{
			owhat = ap->number;
		}
	}

	/*
	 * Get others message default
	 */

	if ((nargs >= 5) && args[4] && *args[4])
	{
		owhatd = args[4];
	}

	/*
	 * Get action attribute
	 */

	if (nargs >= 6)
	{
		ap = atr_str(args[5]);

		if (ap)
		{
			awhat = ap->number;
		}
	}

	/*
	 * Get arguments
	 */

	if (nargs >= 7)
	{
		parse_arglist(victim, actor, actor, args[6], '\0', EV_STRIP_LS | EV_STRIP_TS, xargs, NUM_ENV_VARS, (char **)NULL, 0);

		for (nxargs = 0; (nxargs < NUM_ENV_VARS) && xargs[nxargs]; nxargs++)
			;
	}

	/*
	 * If player doesn't control both, enforce visibility restrictions.
	 * Regardless of control we still check if the player can read the
	 * attribute, since we don't want him getting wiz-readable-only attrs.
	 */
	atr_get_info(victim, what, &aowner, &aflags);

	if (what != -1)
	{
		ap = atr_num(what);

		if (!ap || !Read_attr(player, victim, ap, aowner, aflags) || (restriction && ((ap->number == A_DESC) && !mushconf.read_rem_desc && !Examinable(player, victim) && !nearby(player, victim))))
		{
			what = -1;
		}
	}

	atr_get_info(victim, owhat, &aowner, &aflags);

	if (owhat != -1)
	{
		ap = atr_num(owhat);

		if (!ap || !Read_attr(player, victim, ap, aowner, aflags) || (restriction && ((ap->number == A_DESC) && !mushconf.read_rem_desc && !Examinable(player, victim) && !nearby(player, victim))))
		{
			owhat = -1;
		}
	}

	if (restriction)
	{
		awhat = 0;
	}

	/*
	 * Go do it
	 */
	did_it(actor, victim, what, whatd, owhat, owhatd, awhat, key & (VERB_NOW | VERB_NONAME), xargs, nxargs, (((key & VERB_SPEECH) ? MSG_SPEECH : 0) | ((key & VERB_MOVE) ? MSG_MOVE : 0) | ((key & VERB_PRESENT) ? MSG_PRESENCE : 0)));

	/*
	 * Free user args
	 */

	for (i = 0; i < nxargs; i++)
	{
		XFREE(xargs[i]);
	}
}

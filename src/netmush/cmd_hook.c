/**
 * @file cmd_hook.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Hooks and permissions of commands: @hook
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

#include <ctype.h>

/* ---------------------------------------------------------------------------
 * Command hooks.
 */

void do_hook(dbref player, dbref cause, int key, char *cmdname, char *target)
{
	CMDENT *cmdp;
	char *p;
	ATTR *ap;
	HOOKENT *hp;
	dbref thing, aowner;
	int atr, aflags;

	for (p = cmdname; p && *p; p++)
	{
		*p = tolower(*p);
	}

	if (!cmdname || ((cmdp = (CMDENT *)hashfind(cmdname, &mushstate.command_htab)) == NULL) || (cmdp->callseq & CS_ADDED))
	{
		notify(player, "That is not a valid built-in command.");
		return;
	}

	if (key == 0)
	{
		/*
		 * List hooks only
		 */
		if (cmdp->pre_hook)
		{
			ap = atr_num(cmdp->pre_hook->atr);

			if (!ap)
			{
				notify(player, "Before Hook contains bad attribute number.");
			}
			else
			{
				notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Before Hook: #%d/%s", cmdp->pre_hook->thing, ap->name);
			}
		}
		else
		{
			notify(player, "Before Hook: none");
		}

		if (cmdp->post_hook)
		{
			ap = atr_num(cmdp->post_hook->atr);

			if (!ap)
			{
				notify(player, "After Hook contains bad attribute number.");
			}
			else
			{
				notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "After Hook: #%d/%s", cmdp->post_hook->thing, ap->name);
			}
		}
		else
		{
			notify(player, "After Hook: none");
		}

		if (cmdp->userperms)
		{
			ap = atr_num(cmdp->userperms->atr);

			if (!ap)
			{
				notify(player, "User Permissions contains bad attribute number.");
			}
			else
			{
				notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "User Permissions: #%d/%s", cmdp->userperms->thing, ap->name);
			}
		}
		else
		{
			notify(player, "User Permissions: none");
		}

		return;
	}

	/*
	 * Check for the hook flags.
	 */

	if (key & HOOK_PRESERVE)
	{
		cmdp->callseq &= ~CS_PRIVATE;
		cmdp->callseq |= CS_PRESERVE;
		notify(player, "Hooks will preserve the state of the global registers.");
		return;
	}

	if (key & HOOK_NOPRESERVE)
	{
		cmdp->callseq &= ~(CS_PRESERVE | CS_PRIVATE);
		notify(player, "Hooks will not preserve the state of the global registers.");
		return;
	}

	if (key & HOOK_PRIVATE)
	{
		cmdp->callseq &= ~CS_PRESERVE;
		cmdp->callseq |= CS_PRIVATE;
		notify(player, "Hooks will use private global registers.");
		return;
	}

	/*
	 * If we didn't get a target, this is a hook deletion.
	 */

	if (!target || !*target)
	{
		if (key & HOOK_BEFORE)
		{
			if (cmdp->pre_hook)
			{
				XFREE_LATER(cmdp->pre_hook);
				cmdp->pre_hook = NULL;
			}

			notify(player, "Hook removed.");
		}
		else if (key & HOOK_AFTER)
		{
			if (cmdp->post_hook)
			{
				XFREE_LATER(cmdp->post_hook);
				cmdp->post_hook = NULL;
			}

			notify(player, "Hook removed.");
		}
		else if (key & HOOK_PERMIT)
		{
			if (cmdp->userperms)
			{
				XFREE_LATER(cmdp->userperms);
				cmdp->userperms = NULL;
			}

			notify(player, "User-defined permissions removed.");
		}
		else
		{
			notify(player, "Unknown command switch.");
		}

		return;
	}

	/*
	 * Find target object and attribute. Make sure it can be read, and
	 * * that we control the object.
	 */

	if (!parse_attrib(player, target, &thing, &atr, 0))
	{
		notify(player, NOMATCH_MESSAGE);
		return;
	}

	if (!Controls(player, thing))
	{
		notify(player, NOPERM_MESSAGE);
		return;
	}

	if (atr == NOTHING)
	{
		notify(player, "No such attribute.");
		return;
	}

	ap = atr_num(atr);

	if (!ap)
	{
		notify(player, "No such attribute.");
		return;
	}

	atr_get_info(thing, atr, &aowner, &aflags);

	if (!See_attr(player, thing, ap, aowner, aflags))
	{
		notify(player, NOPERM_MESSAGE);
		return;
	}

	/*
	 * All right, we have what we need. Go allocate a hook.
	 */
	hp = (HOOKENT *)XMALLOC(sizeof(HOOKENT), "hp");
	hp->thing = thing;
	hp->atr = atr;

	/*
	 * If that kind of hook already existed, get rid of it. Put in the
	 * * new one.
	 */

	if (key & HOOK_BEFORE)
	{
		if (cmdp->pre_hook)
		{
			XFREE_LATER(cmdp->pre_hook);
		}

		cmdp->pre_hook = hp;
		notify(player, "Hook added.");
	}
	else if (key & HOOK_AFTER)
	{
		if (cmdp->post_hook)
		{
			XFREE_LATER(cmdp->post_hook);
		}

		cmdp->post_hook = hp;
		notify(player, "Hook added.");
	}
	else if (key & HOOK_PERMIT)
	{
		if (cmdp->userperms)
		{
			XFREE_LATER(cmdp->userperms);
		}

		cmdp->userperms = hp;
		notify(player, "User-defined permissions will now be checked.");
	}
	else
	{
		XFREE(hp);
		notify(player, "Unknown command switch.");
	}
}

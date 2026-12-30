/**
 * @file cmd_hook.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Hooks and permissions of commands: \@hook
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
#include <stdlib.h>
#include <string.h>

/* ---------------------------------------------------------------------------
 * Command hooks.
 */

/**
 * @brief Add a hook to the line of \@hook/list
 *
 * @param hook Hook
 * @param name `before`, `after`...
 * @param line Line
 * @param end  Where to write next in it
 */
static void add_hook(const HOOKENT *hook, const char *name, char *line, char **end)
{
	if (hook)
	{
		ATTR *ap = (hook->atr == NOTHING) ? NULL : atr_num(hook->atr);

		XSAFELBSTR(name, line, end);
		XSAFELBSTR(hook->now ? "/inline" : "", line, end);
		XSAFELBSTR(" #", line, end);
		XSAFELTOS(line, end, hook->thing, LBUF_SIZE);

		if (hook->atr != NOTHING)
		{
			XSAFELBCHR('/', line, end);
			XSAFELBSTR(ap ? (char *)ap->name : "(deleted attribute)", line, end);
		}
	}
}

/**
 * @brief Order of two commands by name, for qsort()
 *
 * @param a Place of a command
 * @param b Place of the other one
 */
static int compare_commands(const void *a, const void *b)
{
	const CMDENT *first = *(CMDENT *const *)a, *second = *(CMDENT *const *)b;
	int order = strcmp(first->cmdname, second->cmdname);

	return order ? order : (first > second) - (first < second);
}

/** @brief List the commands that have hooks. An alias is the same command as its original name */
static void list_hooks(dbref player, char *pattern)
{
	CMDENT **list = (CMDENT **)XCALLOC(mushstate.command_htab.entries + 1, sizeof(CMDENT *), "list");
	int count = 0, shown = 0;

	for (CMDENT *cmdp = (CMDENT *)hash_firstentry(&mushstate.command_htab); cmdp && count < mushstate.command_htab.entries; cmdp = (CMDENT *)hash_nextentry(&mushstate.command_htab))
	{
		if (!(cmdp->callseq & CS_ADDED) && (cmdp->pre_hook || cmdp->post_hook || cmdp->userperms || cmdp->override || cmdp->extend))
		{
			list[count++] = cmdp;
		}
	}

	qsort(list, count, sizeof(CMDENT *), compare_commands);

	for (int i = 0; i < count; i++)
	{
		if ((i > 0 && list[i] == list[i - 1]) || (pattern && *pattern && !quick_wild(pattern, list[i]->cmdname)))
		{
			continue;
		}

		char *line = XTEXT(LBUF_SIZE, "line"), *end = line;

		XSAFELBSTR(list[i]->cmdname, line, &end);
		XSAFELBCHR(':', line, &end);
		add_hook(list[i]->pre_hook, " before", line, &end);
		add_hook(list[i]->post_hook, " after", line, &end);
		add_hook(list[i]->userperms, " permit", line, &end);
		add_hook(list[i]->override, " override", line, &end);
		add_hook(list[i]->extend, " extend", line, &end);
		XSAFELBSTR((list[i]->callseq & CS_PRESERVE) ? " (preserve)" : ((list[i]->callseq & CS_PRIVATE) ? " (private)" : ""), line, &end);
		notify(player, line);
		XFREE(line);
		shown++;
	}

	if (!shown)
	{
		notify(player, "No hooks found.");
	}

	XFREE(list);
}

/**
 * @brief Tell which $-commands take the place of a command, if there are some
 *
 * @param player Who does it
 * @param hook   Hook
 * @param name   `ignore`, `override`...
 */
static void show_replacing_hook(dbref player, const HOOKENT *hook, const char *name)
{
	if (hook)
	{
		char *line = XMALLOC(LBUF_SIZE, "line"), *end = line;

		add_hook(hook, name, line, &end);
		*end = '\0';
		notify(player, line);
		XFREE(line);
	}
}

/**
 * @brief \@hook/override and \@hook/extend: the hooks with $-commands
 *
 * @param player Who sets the hook
 * @param key Switches
 * @param cmdp Command
 * @param target Object, or object/attribute. Nothing to remove the hook
 */
static void set_replacing_hook(dbref player, int key, CMDENT *cmdp, char *target)
{
	HOOKENT **where = (key & HOOK_OVERRIDE) ? &cmdp->override : &cmdp->extend;
	dbref thing = NOTHING, aowner = NOTHING;
	int atr = NOTHING, aflags = 0;

	if (!target || !*target)
	{
		XFREE_LATER(*where);
		*where = NULL;
		notify(player, "Hook removed.");
		return;
	}

	if (!strcmp(cmdp->cmdname, "@hook"))
	{
		notify(player, "This command must stay: you could not remove the hook.");
		return;
	}

	if (!strchr(target, '/'))
	{
		init_match(player, target, NOTYPE);
		match_everything(MAT_EXIT_PARENTS);

		if ((thing = noisy_match_result()) == NOTHING)
		{
			return;
		}
	}
	else if (!parse_attrib(player, target, &thing, &atr, 0) || !Good_obj(thing))
	{
		notify(player, NOMATCH_MESSAGE);
		return;
	}
	else if (atr == NOTHING || !atr_num(atr))
	{
		notify(player, "No such attribute.");
		return;
	}

	if (!Controls(player, thing) || (atr != NOTHING && (atr_get_info(thing, atr, &aowner, &aflags), !See_attr(player, thing, atr_num(atr), aowner, aflags))))
	{
		notify(player, NOPERM_MESSAGE);
		return;
	}

	HOOKENT *hook = (HOOKENT *)XMALLOC(sizeof(HOOKENT), "hook");
	hook->thing = thing;
	hook->atr = atr;
	hook->now = (key & HOOK_INLINE) != 0;
	hook->created = CreateTime(thing);
	XFREE_LATER(*where);
	*where = hook;
	notify(player, "Hook added.");
}

/**
 * @brief The command \@hook
 *
 * @param player  Who types it
 * @param cause   Object that started everything
 * @param key     HOOK_*
 * @param cmdname Command
 * @param target  `\<object>/\<attribute>`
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

	if (key & HOOK_LIST)
	{
		list_hooks(player, cmdname);
		return;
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

		show_replacing_hook(player, cmdp->override, "Override:");
		show_replacing_hook(player, cmdp->extend, "Extend:");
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

	if (key & (HOOK_OVERRIDE | HOOK_EXTEND))
	{
		set_replacing_hook(player, key, cmdp, target);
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
	hp->created = CreateTime(thing);
	hp->now = false;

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

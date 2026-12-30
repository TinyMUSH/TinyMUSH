/**
 * @file cmd_addcommand.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Commands written in the game: \@addcommand, \@delcommand, \@listcommands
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
 * @brief The command \@addcommand
 *
 * @param player  Who types it
 * @param cause   Object that started everything
 * @param key     ADDCMD_*
 * @param name    Name of the command
 * @param command `\<object>/\<attribute>`
 */
void do_addcommand(dbref player, dbref cause, int key, char *name, char *command)
{
	CMDENT *old, *cmd;
	ADDENT *add, *nextp;
	dbref thing;
	int atr;
	char *s;
	char *s1;

	/*
	 * Sanity-check the command name and make it case-insensitive.
	 */

	if (!*name || (name[0] == '_' && name[1] == '_'))
	{
		notify(player, "That is not a valid command name.");
		return;
	}

	for (s = name; *s; s++)
	{
		if (isspace(*s) || (*s == C_ANSI_ESC))
		{
			notify(player, "That is not a valid command name.");
			return;
		}

		*s = tolower(*s);
	}

	if (!parse_attrib(player, command, &thing, &atr, 0) || (atr == NOTHING))
	{
		notify(player, "No such attribute.");
		return;
	}

	old = (CMDENT *)hashfind(name, &mushstate.command_htab);

	if (old && (old->callseq & CS_ADDED))
	{
		/*
		 * If it's already found in the hash table, and it's being
		 * added using the same object and attribute...
		 */
		for (nextp = (ADDENT *)old->info.added; nextp != NULL; nextp = nextp->next)
		{
			if ((nextp->thing == thing) && (nextp->atr == atr) && same_object(nextp->thing, nextp->created))
			{
				notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%s already added.", name);
				return;
			}
		}

		/*
		 * else tack it on to the existing entry...
		 */
		add = (ADDENT *)XMALLOC(sizeof(ADDENT), "add");
		add->thing = thing;
		add->created = CreateTime(thing);
		add->atr = atr;
		add->name = XSTRDUP(name, "add->name");
		add->next = (ADDENT *)old->info.added;

		if (key & ADDCMD_PRESERVE)
		{
			old->callseq |= CS_ACTOR;
		}
		else
		{
			old->callseq &= ~CS_ACTOR;
		}

		old->info.added = add;
	}
	else
	{
		if (old)
		{
			/*
			 * Delete the old built-in
			 */
			hashdelete(name, &mushstate.command_htab);
		}

		cmd = (CMDENT *)XMALLOC(sizeof(CMDENT), "cmd");
		cmd->cmdname = XSTRDUP(name, "cmd->cmdname");
		cmd->switches = NULL;
		cmd->perms = 0;
		cmd->extra = 0;
		cmd->pre_hook = NULL;
		cmd->post_hook = NULL;
		cmd->override = NULL;
		cmd->extend = NULL;
		cmd->userperms = NULL;
		cmd->callseq = CS_ADDED | CS_ONE_ARG | ((old && (old->callseq & CS_LEADIN)) ? CS_LEADIN : 0) | ((key & ADDCMD_PRESERVE) ? CS_ACTOR : 0);
		add = (ADDENT *)XMALLOC(sizeof(ADDENT), "add");
		add->thing = thing;
		add->created = CreateTime(thing);
		add->atr = atr;
		add->name = XSTRDUP(name, "add->name");
		add->next = NULL;
		cmd->info.added = add;
		hashadd(cmd->cmdname, (int *)cmd, &mushstate.command_htab, 0);

		if (old)
		{
			/*
			 * If this command was the canonical form of the
			 * * command (not an alias), point its aliases to
			 * * the added command, while keeping the __ alias.
			 */
			if (!strcmp(name, old->cmdname))
			{
				s1 = XASPRINTF("s1", "__%s", old->cmdname);
				hashdelete(s1, &mushstate.command_htab);
				hashreplall((int *)old, (int *)cmd, &mushstate.command_htab);
				hashadd(s1, (int *)old, &mushstate.command_htab, 0);
				XFREE(s1);
			}
		}
	}

	/*
	 * We reset the one letter commands here so you can overload them
	 */
	reset_prefix_cmds();
	notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Command %s added.", name);
}

/**
 * @brief The command \@listcommands
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    Not used
 * @param name   Command, or nothing for all
 */
void do_listcommands(dbref player, dbref cause, int key, char *name)
{
	CMDENT *old;
	ADDENT *nextp;
	int didit = 0;
	char *s, *keyname;

	/*
	 * Let's make this case insensitive...
	 */

	for (s = name; *s; s++)
	{
		*s = tolower(*s);
	}

	if (*name)
	{
		old = (CMDENT *)hashfind(name, &mushstate.command_htab);

		if (old && (old->callseq & CS_ADDED))
		{
			if (strcmp(name, old->cmdname))
			{
				notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%s: alias for %s", name, old->cmdname);
				return;
			}

			for (nextp = (ADDENT *)old->info.added; nextp != NULL; nextp = nextp->next)
			{
				ATTR *ap_check = (ATTR *)atr_num(nextp->atr);
				if (ap_check)
				{
					notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%s: #%d/%s", nextp->name, nextp->thing, ap_check->name);
				}
				else
				{
					notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%s: #%d/<invalid>", nextp->name, nextp->thing);
				}
			}
		}
		else
		{
			notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%s not found in command table.", name);
		}

		return;
	}
	else
	{
		for (keyname = hash_firstkey(&mushstate.command_htab); keyname != NULL; keyname = hash_nextkey(&mushstate.command_htab))
		{
			old = (CMDENT *)hashfind(keyname, &mushstate.command_htab);

			if (old && (old->callseq & CS_ADDED))
			{
				if (strcmp(keyname, old->cmdname))
				{
					notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%s: alias for %s", keyname, old->cmdname);
					continue;
				}

				for (nextp = (ADDENT *)old->info.added; nextp != NULL; nextp = nextp->next)
				{
					ATTR *ap_check = (ATTR *)atr_num(nextp->atr);
					if (ap_check)
					{
						notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%s: #%d/%s", nextp->name, nextp->thing, ap_check->name);
					}
					else
					{
						notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%s: #%d/<invalid>", nextp->name, nextp->thing);
					}
					didit = 1;
				}
			}
		}
	}

	if (!didit)
	{
		notify(player, "No added commands found in command table.");
	}
}

/**
 * @brief The command \@delcommand
 *
 * @param player  Who types it
 * @param cause   Object that started everything
 * @param key     Not used
 * @param name    Name of the command
 * @param command `\<object>/\<attribute>`, or nothing for all
 */
void do_delcommand(dbref player, dbref cause, int key, char *name, char *command)
{
	CMDENT *old, *cmd;
	ADDENT *prev = NULL, *nextp;
	dbref thing;
	int atr;
	char *s;
	char *s1 = XMALLOC(MBUF_SIZE, "s1");

	if (!*name)
	{
		notify(player, "Sorry.");
		XFREE(s1);
		return;
	}

	if (*command)
	{
		if (!parse_attrib(player, command, &thing, &atr, 0) || (atr == NOTHING))
		{
			notify(player, "No such attribute.");
			XFREE(s1);
			return;
		}
	}

	/*
	 * Let's make this case insensitive...
	 */

	for (s = name; *s; s++)
	{
		*s = tolower(*s);
	}

	old = (CMDENT *)hashfind(name, &mushstate.command_htab);

	if (old && (old->callseq & CS_ADDED))
	{
		if (!*command)
		{
			for (prev = (ADDENT *)old->info.added; prev != NULL; prev = nextp)
			{
				nextp = prev->next;
				/*
				 * Delete it!
				 */
				XFREE_LATER(prev->name);
				XFREE_LATER(prev);
			}

			hashdelete(name, &mushstate.command_htab);
			XSNPRINTF(s1, MBUF_SIZE, "__%s", old->cmdname);

			if ((cmd = (CMDENT *)hashfind(s1, &mushstate.command_htab)) != NULL)
			{
				hashadd(cmd->cmdname, (int *)cmd, &mushstate.command_htab, 0);

				/*
				 * in case we deleted by alias
				 */
				if (strcmp(name, cmd->cmdname))
				{
					hashadd(name, (int *)cmd, &mushstate.command_htab, HASH_ALIAS);
				}

				/*
				 * the __ alias may have been temporarily
				 * * marked as the original hash entry
				 */
				XSNPRINTF(s1, MBUF_SIZE, "__%s", cmd->cmdname);
				hashdelete(s1, &mushstate.command_htab);
				hashadd(s1, (int *)cmd, &mushstate.command_htab, HASH_ALIAS);
				hashreplall((int *)old, (int *)cmd, &mushstate.command_htab);
			}
			else
			{
				hashdelall((int *)old, &mushstate.command_htab);
			}

			XFREE_LATER(old->cmdname);
			XFREE_LATER(old);
			reset_prefix_cmds();
			notify(player, "Done");
			XFREE(s1);
			return;
		}
		else
		{
			for (nextp = (ADDENT *)old->info.added; nextp != NULL; nextp = nextp->next)
			{
				if ((nextp->thing == thing) && (nextp->atr == atr))
				{
					/*
					 * Delete it!
					 */
					XFREE_LATER(nextp->name);

					if (!prev)
					{
						if (!nextp->next)
						{
							hashdelete(name, &mushstate.command_htab);
							XSNPRINTF(s1, MBUF_SIZE, "__%s", name);

							if ((cmd = (CMDENT *)hashfind(s1, &mushstate.command_htab)) != NULL)
							{
								hashadd(cmd->cmdname, (int *)cmd, &mushstate.command_htab, 0);

								/*
								 * in case we deleted by alias
								 */
								if (strcmp(name, cmd->cmdname))
								{
									hashadd(name, (int *)cmd, &mushstate.command_htab, HASH_ALIAS);
								}

								/*
								 * the __ alias may have been temporarily
								 * * marked as the original hash entry
								 */
								XSNPRINTF(s1, MBUF_SIZE, "__%s", cmd->cmdname);
								hashdelete(s1, &mushstate.command_htab);
								hashadd(s1, (int *)cmd, &mushstate.command_htab, HASH_ALIAS);
								hashreplall((int *)old, (int *)cmd, &mushstate.command_htab);
							}
							else
							{
								hashdelall((int *)old, &mushstate.command_htab);
							}

							XFREE_LATER(old->cmdname);
							XFREE_LATER(old);
							XFREE_LATER(nextp);
						}
						else
						{
							old->info.added = nextp->next;
							XFREE_LATER(nextp);
						}
					}
					else
					{
						prev->next = nextp->next;
						XFREE_LATER(nextp);
					}

					reset_prefix_cmds();
					notify(player, "Done");
					XFREE(s1);
					return;
				}

				prev = nextp;
			}

			notify(player, "Command not found in command table.");
		}
	}
	else
	{
		notify(player, "Command not found in command table.");
	}
	XFREE(s1);
}

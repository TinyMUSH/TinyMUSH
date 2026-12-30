/**
 * @file cmd_program.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Interactive programs: \@program, \@quitprogram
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
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <string.h>
#include <unistd.h>
#include <dlfcn.h>

/**
 * @brief \@program 'glues' a user's input to a command
 *
 * Once executed, the first string input from any of the doer's logged in descriptors will be substituted in \<command>
 * as %0. Commands already queued by the doer will be processed normally.
 *
 * @param d       Connection
 * @param message Line that the player typed
 */
void handle_prog(DESC *d, char *message)
{
	DESC *all;
	char *cmd;
	dbref aowner;
	int aflags, alen;

	/*
	 * Allow the player to pipe a command while in interactive mode.
	 * * A prompt shows it
	 */

	if (*message == '|')
	{
		do_command(d, message + 1, 1);

		if (desc_is_active(d))
		{
			/*
			 * We MUST check if we still have a descriptor, and it's
			 * * the same one, since we could have piped a LOGOUT or
			 * * QUIT!
			 */

			/*
			 * Show the prompt, make sure that we haven't been issues an @quitprogram
			 */
			if (d->program_data != NULL)
			{
				session_prompt(d, "> ");
			}
		}

		return;
	}

	cmd = atr_get(d->player, A_PROGCMD, &aowner, &aflags, &alen);

	if (!cmd)
	{
		return;
	}

	all = (DESC *)nhashfind((int)d->player, &mushstate.desc_htab);

	if (!all)
	{
		XFREE(cmd);
		return;
	}

	if (!all->program_data)
	{
		XFREE(cmd);
		return;
	}

	/* The program ends here, even if something below starts or stops another one */
	PROG *program = all->program_data;

	for (all = (DESC *)nhashfind((int)d->player, &mushstate.desc_htab); all; all = all->hashnext)
	{
		all->program_data = NULL;
	}

	atr_clr(d->player, A_PROGCMD);

	/*
	 * Run the program with the input as %0. This copies the registers, which
	 * are freed below. Its owner may have been destroyed in the meantime.
	 */
	if (Good_obj(program->wait_cause))
	{
		cque_wait_que(program->wait_cause, d->player, 0, NOTHING, 0, cmd, &message, 1, program->wait_data);
	}

	free_gdata(program->wait_data);
	XFREE(program);
	XFREE(cmd);
}

/**
 * @brief Can this player use \@program on another one? If not, tell why
 *
 * @param player Who types it
 * @param doer   The other one
 * @return 1 or 0
 */
static int ok_program(dbref player, dbref doer)
{
	if ((!(Prog(player) || Prog(Owner(player))) && !Controls(player, doer)) || (God(doer) && !God(player)))
	{
		notify(player, NOPERM_MESSAGE);
		return 0;
	}

	if (!isPlayer(doer) || !Good_obj(doer))
	{
		notify(player, "No such player.");
		return 0;
	}

	if (!Connected(doer))
	{
		notify(player, "Sorry, that player is not connected.");
		return 0;
	}

	return 1;
}

/**
 * @brief The command \@quitprogram
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    Not used
 * @param name   Player, or nothing for themselves
 */
void do_quitprog(dbref player, dbref cause, int key, char *name)
{
	DESC *d;
	dbref doer;
	int isprog = 0;

	if (*name)
	{
		doer = match_thing(player, name);
	}
	else
	{
		doer = player;
	}

	if (!ok_program(player, doer))
	{
		return;
	}

	for (d = (DESC *)nhashfind((int)doer, &mushstate.desc_htab); d; d = d->hashnext)
	{
		if (d->program_data != NULL)
		{
			isprog = 1;
		}
	}

	if (!isprog)
	{
		notify(player, "Player is not in an @program.");
		return;
	}

	d = (DESC *)nhashfind(doer, &mushstate.desc_htab);

	if (!d)
	{
		notify(player, "Player descriptor not found.");
		return;
	}

	if (!d->program_data)
	{
		notify(player, "Player has no program data.");
		return;
	}

	free_gdata(d->program_data->wait_data);

	XFREE(d->program_data);
	/*
	 * Set info for all player descriptors to NULL
	 */
	for (d = (DESC *)nhashfind((int)doer, &mushstate.desc_htab); d; d = d->hashnext)
	{
		d->program_data = NULL;
	}
	atr_clr(doer, A_PROGCMD);
	notify(player, "@program cleared.");
	notify(doer, "Your @program has been terminated.");
}

/**
 * @brief The command \@program: the next line that a player types runs an attribute
 *
 * @param player  Who types it
 * @param cause   Object that started everything
 * @param key     Not used
 * @param name    Player
 * @param command `[\<prompt>:]\<object>/\<attribute>`
 */
void do_prog(dbref player, dbref cause, int key, char *name, char *command)
{
	DESC *d;
	PROG *program;
	int atr, aflags, lev, found;
	dbref doer, thing, aowner, parent;
	ATTR *ap;
	char *attrib, *msg;

	if (!name || !*name)
	{
		notify(player, "No players specified.");
		return;
	}

	doer = match_thing(player, name);

	if (!ok_program(player, doer))
	{
		return;
	}

	msg = command;
	attrib = parse_to(&msg, ':', 1);

	if (msg && *msg)
	{
		notify(doer, msg);
	}

	/* Without the form object/attribute, thing and atr are not set */
	if (parse_attrib(player, attrib, &thing, &atr, 0) && (atr != NOTHING))
	{
		if (!atr_pget_info(thing, atr, &aowner, &aflags))
		{
			notify(player, "Attribute not present on object.");
			return;
		}

		ap = atr_num(atr);

		if (!ap)
		{
			notify(player, "No such attribute.");
			return;
		}

		found = 0;

		for (lev = 0, parent = thing; (Good_obj(parent) && (lev < mushconf.parent_nest_lim)); parent = Parent(parent), lev++)
		{
			if (atr_get_info(parent, atr, &aowner, &aflags))
			{
				found = 1;
				break;
			}
		}

		if (!found)
		{
			notify(player, "Attribute not present on object.");
			return;
		}

		if (God(player) || (!God(thing) && See_attr(player, thing, ap, aowner, aflags) && (Wizard(player) || (aowner == Owner(player)))))
		{
			/*
			 * Check if cause already has an @prog input pending
			 */
			int has_pending = 0;
			for (d = (DESC *)nhashfind((int)doer, &mushstate.desc_htab); d; d = d->hashnext)
			{
				if (d->program_data != NULL)
				{
					has_pending = 1;
					break;
				}
			}
			if (has_pending)
			{
				notify(player, "Input already pending.");
				return;
			}
			char *prog_cmd = atr_get_raw(parent, atr);

			if (prog_cmd)
			{
				atr_add_raw(doer, A_PROGCMD, prog_cmd);
				XFREE(prog_cmd);
			}
		}
		else
		{
			notify(player, NOPERM_MESSAGE);
			return;
		}
	}
	else
	{
		notify(player, "No such attribute.");
		return;
	}

	program = (PROG *)XMALLOC(sizeof(PROG), "program");
	program->wait_cause = player;

	program->wait_data = copy_gdata(mushstate.rdata, "do_prog");

	/*
	 * Now, start waiting.
	 */
	int desc_count = 0;
	for (d = (DESC *)nhashfind((int)doer, &mushstate.desc_htab); d && desc_count < 1000; d = d->hashnext, desc_count++)
	{
		d->program_data = program;
		session_prompt(d, "> ");
	}
}

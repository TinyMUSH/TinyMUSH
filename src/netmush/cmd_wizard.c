/**
 * @file cmd_wizard.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Wizard/admin commands for control, security, and game maintenance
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
#include <unistd.h>
#include <errno.h>
#include <dlfcn.h>

/**
 * @brief The command \@teleport
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    TELEPORT_*
 * @param arg1   Object, or the destination of the player
 * @param arg2   Destination
 */
void do_teleport(dbref player, dbref cause, int key, char *arg1, char *arg2)
{
	if (key & TELEPORT_LIST)
	{
		char *next = NULL;

		if (!arg2 || !*arg2)
		{
			notify_quiet(player, "Teleport them to where?");
			return;
		}

		for (char *name = strtok_r(arg1, " ", &next); name; name = strtok_r(NULL, " ", &next))
		{
			do_teleport(player, cause, key & ~TELEPORT_LIST, name, arg2);
		}

		return;
	}

	dbref victim, destination, loc, exitloc;
	char *to;
	int hush = 0;

	if (!arg1 || !arg2)
	{
		notify_quiet(player, "Invalid arguments.");
		return;
	}

	if (Is_Fixed(player) && !Tel_Anywhere(player))
	{
		notify(player, mushconf.fixed_tel_msg);
		return;
	}

	/*
	 * get victim
	 */

	if (*arg2 == '\0')
	{
		victim = player;
		to = arg1;
	}
	else
	{
		init_match(player, arg1, NOTYPE);
		match_everything(0);
		victim = noisy_match_result();

		if (victim == NOTHING)
		{
			return;
		}

		to = arg2;
	}

	/*
	 * Validate type of victim
	 */

	if (!Has_location(victim) && !isExit(victim))
	{
		notify_quiet(player, "You can't teleport that.");
		return;
	}

	/*
	 * If this is an exit, we need to control it, or it must be
	 * * unlinked. (Same permissions as @link.)  Or, we can control
	 * * the room. (Same permissions as get.)
	 * * Otherwise, fail if we're not Tel_Anything, and we don't control
	 * * the victim or the victim's location.
	 */

	if (isExit(victim))
	{
		dbref victim_loc = Location(victim);
		if ((victim_loc != NOTHING) && !Controls(player, victim) && !Controls(player, Exits(victim)))
		{
			notify_quiet(player, NOPERM_MESSAGE);
			return;
		}
	}
	else if (!Controls(player, victim) && !Controls(player, Location(victim)) && !Tel_Anything(player))
	{
		notify_quiet(player, NOPERM_MESSAGE);
		return;
	}
	else if (Fixed(victim) && victim != player && !Tel_Anything(player))
	{
		/* The owner of a room can remove the objects of a FIXED player, but not the player */
		notify_quiet(player, NOPERM_MESSAGE);
		return;
	}

	/*
	 * Check for teleporting home. Exits don't have homes.
	 */

	if (!string_compare(to, "home"))
	{
		if (isExit(victim))
		{
			notify_quiet(player, NOPERM_MESSAGE);
		}
		else if (Is_Fixed(player) && !WizRoy(player))
		{
			/* As the command "home", which Tel_Anywhere() does not give back */
			notify(player, mushconf.fixed_home_msg);
		}
		else
		{
			move_via_teleport(victim, HOME, cause, 0);
		}

		return;
	}

	/*
	 * Find out where to send the victim
	 */
	init_match(player, to, NOTYPE);
	match_everything(0);
	destination = match_result();

	switch (destination)
	{
	case NOTHING:
		notify_quiet(player, "No match.");
		return;

	case AMBIGUOUS:
		notify_quiet(player, "I don't know which destination you mean!");
		return;

	default:
		if (!Good_obj(destination))
		{
			notify_quiet(player, "Destination no longer exists.");
			return;
		}
		if (is_within(destination, victim) || Going(destination))
		{
			notify_quiet(player, "Bad destination.");
			return;
		}
	}

	/*
	 * If fascist teleport is on, you must control the victim's ultimate
	 * location (after LEAVEing any objects) or it must be JUMP_OK.
	 */

	loc = NOTHING;
	if (mushconf.fascist_tport)
	{
		loc = where_room(victim);

		if (!Good_obj(loc) || !isRoom(loc) || !(Controls(player, loc) || Jump_ok(loc) || Tel_Anywhere(player)))
		{
			notify_quiet(player, NOPERM_MESSAGE);
			return;
		}
	}

	/*
	 * If this is an exit, the same privs involved as @open apply. Who controls the
	 * destination does not need its OpenLock: they can remove it.
	 */

	if (isExit(victim))
	{
		if (!Has_exits(destination) || (!Controls(player, destination) && !(Openable(player, destination) && Passes_Openlock(player, destination))))
		{
			notify_quiet(player, NOPERM_MESSAGE);
			return;
		}

		exitloc = Exits(victim);
		if (exitloc == NOTHING)
		{
			notify_quiet(player, "Exit has no source location.");
			return;
		}
		if (!Good_obj(destination))
		{
			notify_quiet(player, "Destination is invalid.");
			return;
		}
		/* Both can be the same place: the second list is read when the first one is changed */
		s_Exits(exitloc, remove_first(Exits(exitloc), victim));
		s_Exits(destination, insert_first(Exits(destination), victim));
		s_Exits(victim, destination);
		s_Modified(victim);
		notify_quiet(player, "Teleported.");
		return;
	}

	if (Has_contents(destination))
	{
		/*
		 * You must control the destination, or it must be a JUMP_OK
		 * room where the victim passes its TELEPORT lock, or you
		 * must be Tel_Anywhere.
		 */
		if (!(Controls(player, destination) || (Jump_ok(destination) && could_doit(victim, destination, A_LTPORT)) || Tel_Anywhere(player)))
		{
			/*
			 * Nope, report failure
			 */
			if (player != victim)
			{
				notify_quiet(player, NOPERM_MESSAGE);
			}

			did_it(victim, destination, A_TFAIL, "You can't teleport there!", A_OTFAIL, NULL, A_ATFAIL, 0, (char **)NULL, 0, MSG_MOVE);
			return;
		}

		/*
		 * We're OK, do the teleport
		 */

		if (key & TELEPORT_QUIET)
		{
			hush = HUSH_ENTER | HUSH_LEAVE;
		}

		if (move_via_teleport(victim, destination, cause, hush))
		{
			if (player != victim)
			{
				if (!Quiet(player))
				{
					notify_quiet(player, "Teleported.");
				}
			}
		}
	}
	else if (isExit(destination))
	{
		dbref dest_exits = Exits(destination);
		dbref victim_loc = Location(victim);
		if (dest_exits != NOTHING && dest_exits == victim_loc)
		{
			move_exit(victim, destination, 0, "You can't go that way.", 0);
		}
		else
		{
			notify_quiet(player, "I can't find that exit.");
		}
	}
}

/**
 * @brief Interlude to do_force for the # command
 *
 * @param player  Who does it
 * @param cause   Object that started everything
 * @param key     Switches
 * @param command Line, with the number of the object first
 * @param args    Arguments
 * @param nargs   How many
 */
void do_force_prefixed(dbref player, dbref cause, int key, char *command, char *args[], int nargs)
{
	char *cp;
	cp = parse_to(&command, ' ', 0);

	if (!cp || !command)
	{
		return;
	}

	command = (char *) skip_whitespace(command);

	if (*command)
	{
		do_force(player, cause, key, cp, command, args, nargs);
	}
}

/**
 * @brief Force an object to do something
 *
 * @param player  Who does it
 * @param cause   Object that started everything
 * @param key     Switches
 * @param what    Object
 * @param command Command
 * @param args    Arguments
 * @param nargs   How many
 */
void do_force(dbref player, dbref cause, int key, char *what, char *command, char *args[], int nargs)
{
	dbref victim;

	if ((victim = match_controlled(player, what)) == NOTHING)
	{
		return;
	}

	/*
	 * force victim to do command
	 */

	if (key & FRC_NOW)
	{
		process_cmdline(victim, player, command, args, nargs, NULL);
	}
	else
		cque_wait_que(victim, player, 0, NOTHING, 0, command, args, nargs, mushstate.rdata);
}

/**
 * @brief Turn a player into an object
 *
 * @param player   Who does it
 * @param cause    Object that started everything
 * @param key      Switches
 * @param toad     Player
 * @param newowner Who gets their objects
 */
void do_toad(dbref player, dbref cause, int key, char *toad, char *newowner)
{
	dbref victim, recipient, loc, aowner;
	char *buf, *pname, *vname, *alias, *tokst;
	int count, aflags, alen;
	init_match(player, toad, TYPE_PLAYER);
	match_neighbor();
	match_absolute();
	match_player();

	if ((victim = noisy_match_result()) == NOTHING)
	{
		return;
	}

	if (!isPlayer(victim))
	{
		notify_quiet(player, "Try @destroy instead.");
		return;
	}

	if (No_Destroy(victim))
	{
		notify_quiet(player, "You can't toad that player.");
		return;
	}

	if ((newowner != NULL) && *newowner)
	{
		init_match(player, newowner, TYPE_PLAYER);
		match_neighbor();
		match_absolute();
		match_player();

		if ((recipient = noisy_match_result()) == NOTHING)
		{
			return;
		}
		if (!Good_obj(recipient) || !isPlayer(recipient))
		{
			notify_quiet(player, "Invalid new owner.");
			return;
		}
	}
	else
	{
		recipient = player;
	}

	vname = log_getname(victim);
	pname = log_getname(player);
	if (vname && pname)
	{
		log_write(LOG_WIZARD, "WIZ", "TOAD", "%s was @toaded by %s", vname, pname);
	}
	if (vname)
	{
		XFREE(vname);
	}
	if (pname)
	{
		XFREE(pname);
	}

	/*
	 * Clear everything out
	 */
	if (key & TOAD_NO_CHOWN)
	{
		count = -1;
	}
	else
	{
		count = chown_all(victim, recipient, player, 0);
		s_Owner(victim, recipient); /*
									 * you get it
									 */
	}

	/* The money of the player would be written again later */
	pcache_forget(victim);
	s_Flags(victim, TYPE_THING | HALT);
	s_Flags2(victim, 0);
	s_Flags3(victim, 0);
	s_Module_flags(victim, 0);
	s_Pennies(victim, 1);
	/*
	 * notify people
	 */
	loc = Location(victim);
	buf = XMALLOC(MBUF_SIZE, "buf");
	if (!buf)
	{
		notify_quiet(player, "Memory allocation failed.");
		return;
	}
	XSPRINTF(buf, "%s has been turned into a slimy toad!", Name(victim));
	notify_except2(loc, player, victim, player, 0, NULL, buf);
	*buf = '\0'; /* Clear buffer for reuse */
	XSPRINTF(buf, "You toaded %s! (%d objects @chowned)", Name(victim), count + 1);
	notify_quiet(player, buf);
	/*
	 * Zap the name from the name hash table
	 */
	delete_player_name(victim, Name(victim));
	*buf = '\0'; /* Clear buffer for reuse */
	XSPRINTF(buf, "a slimy toad named %s", Name(victim));
	rename_object(player, victim, buf);
	XFREE(buf);
	/*
	 * Zap the aliases too
	 */
	buf = atr_pget(victim, A_ALIAS, &aowner, &aflags, &alen);

	for (alias = strtok_r(buf, ";", &tokst); alias; alias = strtok_r(NULL, ";", &tokst))
	{
		delete_player_name(victim, alias);
	}

	XFREE(buf);
	count = boot_off(victim, (char *)"You have been turned into a slimy toad!");
	history_forget(victim);
	notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "%d connection%s closed.", count, (count == 1 ? "" : "s"));
}

/**
 * @brief The command \@newpassword
 *
 * @param player   Who types it
 * @param cause    Object that started everything
 * @param key      Not used
 * @param name     Player
 * @param password New password
 */
void do_newpassword(dbref player, dbref cause, int key, char *name, char *password)
{
	dbref victim;
	char *pname, *vname;

	if ((victim = lookup_player(player, name, 0)) == NOTHING)
	{
		notify_quiet(player, "No such player.");
		return;
	}

	if (*password != '\0' && !ok_password(password, player))
	{
		/*
		 * Can set null passwords, but not bad passwords.
		 * * Notification of reason done by ok_password().
		 */
		return;
	}

	if (God(victim))
	{
		notify_quiet(player, "You cannot change that player's password.");
		return;
	}

	vname = log_getname(victim);
	pname = log_getname(player);
	if (vname && pname)
	{
		log_write(LOG_WIZARD, "WIZ", "PASS", "%s changed the password of %s", pname, vname);
	}
	if (vname)
	{
		XFREE(vname);
	}
	if (pname)
	{
		XFREE(pname);
	}
	/*
	 * it's ok, do it
	 */
	char *new_hash = hash_password(password);
	if (!new_hash)
	{
		notify_quiet(player, "Password encryption failed.");
		return;
	}
	s_Pass(victim, new_hash);
	XFREE(new_hash);
	notify_quiet(player, "Password changed.");
	notify_check(victim, victim, MSG_PUP_ALWAYS | MSG_ME, "Your password has been changed by %s.", Name(player));

	/* This command gives a character back to its player: nobody else must keep a way in */
	if (count_ssh_keys(victim))
	{
		atr_clr(victim, A_SSHKEYS);
		notify_quiet(player, "The SSH keys of this player are removed.");
		notify_check(victim, victim, MSG_PUP_ALWAYS | MSG_ME, "Your SSH keys are removed.");
	}
}

/**
 * @brief The command \@boot: disconnect a player
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    BOOT_*
 * @param name   Player, or number of a connection
 */
void do_boot(dbref player, dbref cause, int key, char *name)
{
	dbref victim;
	char *buf, *bp, *pname, *vname, *lname;
	int count;

	if (!(Can_Boot(player)))
	{
		notify(player, NOPERM_MESSAGE);
		return;
	}

	if (key & BOOT_PORT)
	{
		if (is_number(name))
		{
			char *endptr;
			char *pnum = (char *)name;
			long port_num = strtol(pnum, &endptr, 10);
			/* Validate conversion succeeded, entire string consumed, and port in valid range */
			if (pnum == endptr || *endptr != '\0' || port_num <= 0 || port_num > 65535)
			{
				notify_quiet(player, "Invalid port number.");
				return;
			}
			victim = (int)port_num;
		}
		else
		{
			notify_quiet(player, "That's not a number!");
			return;
		}

		pname = log_getname(player);
		if (pname)
		{
			log_write(LOG_WIZARD, "WIZ", "BOOT", "Port %d was @booted by %s", victim, pname);
			XFREE(pname);
		}
	}
	else
	{
		init_match(player, name, TYPE_PLAYER);
		match_neighbor();
		match_absolute();
		match_player();

		if ((victim = noisy_match_result()) == NOTHING)
		{
			return;
		}

		if (God(victim))
		{
			notify_quiet(player, "You cannot boot that player!");
			return;
		}

		if ((!isPlayer(victim) && !God(player)) || (player == victim))
		{
			notify_quiet(player, "You can only boot off other players!");
			return;
		}

		vname = log_getname(victim);
		pname = log_getname(player);
		dbref player_loc = Location(player);
		lname = (Good_obj(player_loc)) ? log_getname(player_loc) : NULL;
		if (vname && pname && lname)
		{
			log_write(LOG_WIZARD, "WIZ", "BOOT", "%s in %s was @booted by %s", vname, lname, pname);
		}
		if (vname)
		{
			XFREE(vname);
		}
		if (pname)
		{
			XFREE(pname);
		}
		if (lname)
		{
			XFREE(lname);
		}
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "You booted %s off!", Name(victim));
	}

	if (key & BOOT_QUIET)
	{
		buf = NULL;
	}
	else
	{
		bp = buf = XMALLOC(LBUF_SIZE, "buf");
		if (!buf)
		{
			notify_quiet(player, "Memory allocation failed.");
			return;
		}
		safe_name(player, buf, &bp);
		XSAFELBSTR((char *)" gently shows you the door.", buf, &bp);
		*bp = '\0';
	}

	if (key & BOOT_PORT)
	{
		count = boot_by_port(victim, !God(player), buf);
	}
	else
	{
		count = boot_off(victim, buf);
	}

	notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "%d connection%s closed.", count, (count == 1 ? "" : "s"));

	if (buf)
	{
		XFREE(buf);
	}
}

/** @brief Reduce the wealth of anyone over a specified amount */
void do_poor(dbref player, dbref cause, int key, char *arg1)
{
	dbref a;
	int amt, curamt;

	if (!is_number(arg1))
	{
		return;
	}

	char *endptr;
	amt = (int)strtol(arg1, &endptr, 10);
	/* Validate entire string was consumed */
	if (*endptr != '\0')
	{
		return;
	}

	/* Validate: only iterate if amt is non-negative and db_top is valid */
	if (amt < 0 || mushstate.db_top <= 0)
	{
		return;
	}

	for (a = 0; a < mushstate.db_top; a++)
	{
		if (isPlayer(a))
		{
			curamt = Pennies(a);

			if (amt < curamt)
			{
				s_Pennies(a, amt);
			}
		}
	}
	/* Note: Function is silent by design (wizard bulk operation) */
}

/** @brief Chop off a contents or exits chain after the named item */
void do_cut(dbref player, dbref cause, int key, char *thing)
{
	dbref object;
	object = match_controlled(player, thing);

	switch (object)
	{
	case NOTHING:
		notify_quiet(player, "No match.");
		break;

	case AMBIGUOUS:
		notify_quiet(player, "I don't know which one");
		break;

	default:
		s_Next(object, NOTHING);
		notify_quiet(player, "Cut.");
		break;
	}
}

/** @brief Wizard-settable message of the day (displayed on connect) */
void do_motd(dbref player, dbref cause, int key, char *message)
{
	int is_brief;
	is_brief = 0;

	if (key & MOTD_BRIEF)
	{
		is_brief = 1;
		key = key & ~MOTD_BRIEF;

		if (key == MOTD_ALL)
		{
			key = MOTD_LIST;
		}
		else if (key != MOTD_LIST)
		{
			key |= MOTD_BRIEF;
		}
	}

	/* Validate message pointer and truncate safely */
	if (!message)
	{
		notify_quiet(player, "Invalid message.");
		return;
	}

	size_t msg_len = strlen(message);
	if (msg_len >= GBUF_SIZE)
	{
		/* Message is too long - truncate at GBUF_SIZE-1 boundary */
		message[utf8_cut(message, GBUF_SIZE - 1)] = '\0';
	}

	switch (key)
	{
	case MOTD_ALL:
		if (mushconf.motd_msg)
		{
			XFREE(mushconf.motd_msg);
		}

		mushconf.motd_msg = XSTRDUP(message, "mushconf.motd_msg");
		if (!mushconf.motd_msg)
		{
			notify_quiet(player, "Memory allocation failed.");
			return;
		}

		if (!Quiet(player))
		{
			notify_quiet(player, "Set: MOTD.");
		}

		break;

	case MOTD_WIZ:
		if (mushconf.wizmotd_msg)
		{
			XFREE(mushconf.wizmotd_msg);
		}

		mushconf.wizmotd_msg = XSTRDUP(message, "mushconf.wizmotd_msg");
		if (!mushconf.wizmotd_msg)
		{
			notify_quiet(player, "Memory allocation failed.");
			return;
		}

		if (!Quiet(player))
		{
			notify_quiet(player, "Set: Wizard MOTD.");
		}

		break;

	case MOTD_DOWN:
		if (mushconf.downmotd_msg)
		{
			XFREE(mushconf.downmotd_msg);
		}

		mushconf.downmotd_msg = XSTRDUP(message, "do_motd.downmotd");
		if (!mushconf.downmotd_msg)
		{
			notify_quiet(player, "Memory allocation failed.");
			return;
		}

		if (!Quiet(player))
		{
			notify_quiet(player, "Set: Down MOTD.");
		}

		break;

	case MOTD_FULL:
		if (mushconf.fullmotd_msg)
		{
			XFREE(mushconf.fullmotd_msg);
		}

		mushconf.fullmotd_msg = XSTRDUP(message, "mushconf.fullmotd_msg");
		if (!mushconf.fullmotd_msg)
		{
			notify_quiet(player, "Memory allocation failed.");
			return;
		}

		if (!Quiet(player))
		{
			notify_quiet(player, "Set: Full MOTD.");
		}

		break;

	case MOTD_LIST:
		if (Wizard(player))
		{
			if (!is_brief)
			{
				notify_quiet(player, "----- motd file -----");
				fcache_send(player, FC_MOTD);
				notify_quiet(player, "----- wizmotd file -----");
				fcache_send(player, FC_WIZMOTD);
				notify_quiet(player, "----- motd messages -----");
			}

			/* Optimized MOTD display using && for null-safety */
			if (mushconf.motd_msg && *mushconf.motd_msg)
			{
				notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "MOTD: %s", mushconf.motd_msg);
			}
			else
			{
				notify_quiet(player, "No MOTD.");
			}

			if (mushconf.wizmotd_msg && *mushconf.wizmotd_msg)
			{
				notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "Wizard MOTD: %s", mushconf.wizmotd_msg);
			}
			else
			{
				notify_quiet(player, "No Wizard MOTD.");
			}

			if (mushconf.downmotd_msg && *mushconf.downmotd_msg)
			{
				notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "Down MOTD: %s", mushconf.downmotd_msg);
			}
			else
			{
				notify_quiet(player, "No Down MOTD.");
			}

			if (mushconf.fullmotd_msg && *mushconf.fullmotd_msg)
			{
				notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "Full MOTD: %s", mushconf.fullmotd_msg);
			}
			else
			{
				notify_quiet(player, "No Full MOTD.");
			}
		}
		else
		{
			if (Guest(player))
			{
				fcache_send(player, FC_CONN_GUEST);
			}
			else
			{
				fcache_send(player, FC_MOTD);
			}

			if (mushconf.motd_msg)
			{
				if (*mushconf.motd_msg)
				{
					notify_quiet(player, mushconf.motd_msg);
				}
			}
			else
			{
				notify_quiet(player, "No MOTD.");
			}
		}

		break;

	default:
		notify_quiet(player, "Illegal combination of switches.");
	}
}

/** @brief Enable or disable global control flags */
void do_global(dbref player, dbref cause, int key, char *flag)
{
	int flagvalue;
	char *name;
	/*
	 * Set or clear the indicated flag
	 */
	flagvalue = search_nametab(player, enable_names, flag);

	if (flagvalue < 0)
	{
		notify_quiet(player, "I don't know about that flag.");
	}
	else if (key == GLOB_ENABLE)
	{
		mushconf.control_flags |= flagvalue;
		name = log_getname(player);
		if (name)
		{
			log_write(LOG_CONFIGMODS, "CFG", "GLOBAL", "%s enabled: %s", name, flag);
			XFREE(name);
		}

		if (!Quiet(player))
		{
			notify_quiet(player, "Enabled.");
		}
	}
	else if (key == GLOB_DISABLE)
	{
		mushconf.control_flags &= ~flagvalue;
		name = log_getname(player);
		if (name)
		{
			log_write(LOG_CONFIGMODS, "CFG", "GLOBAL", "%s disabled: %s", name, flag);
			XFREE(name);
		}

		if (!Quiet(player))
		{
			notify_quiet(player, "Disabled.");
		}
	}
	else
	{
		notify_quiet(player, "Illegal combination of switches.");
	}
}

/** @brief Restarts the game */
void do_restart(dbref player, dbref cause, int key)
{
	MODULE *mp = NULL;
	char *name = NULL;
	int err = 0;

	if (mushstate.dumping)
	{
		notify(player, "Dumping. Please try again later.");
		return;
	}

	/* Once everything is closed, it is too late to find that the program cannot run */
	if (!mushconf.game_exec || access(mushconf.game_exec, X_OK))
	{
		notify(player, "The program of the server cannot be run: no restart.");
		log_write(LOG_ALWAYS, "WIZ", "RSTRT", "Cannot run %s: no restart", mushconf.game_exec ? mushconf.game_exec : "the program of the server");
		return;
	}

	if (!slaves_exist())
	{
		notify(player, "The program that carries the connections cannot be run: no restart.");
		return;
	}

	/*
	 * Make sure what follows knows we're restarting. No need to clear
	 * * this, since this process is going away-- this is also set on
	 * * startup when the restart.db is read.
	 */
	mushstate.restarting = 1;
	raw_broadcast(0, "GAME: Restart by %s, please wait.", Name(Owner(player)));
	name = log_getname(player);
	log_write(LOG_ALWAYS, "WIZ", "RSTRT", "Restart by %s", name);
	XFREE(name);
	session_close_all(R_GOING_DOWN);
	/*
	 * Do a dbck first so we don't end up with an inconsistent state.
	 * * Otherwise, since we don't write out GOING objects, the initial
	 * * dbck at startup won't have valid data to work with in order to
	 * * clean things out.
	 */
	do_dbck(NOTHING, NOTHING, 0);
	/*
	 * Dump databases, etc.
	 */
	al_store(); /* Persist any in-memory attribute list before restart */
	dump_database_internal(DUMP_DB_RESTART);

	db_sync_attributes();
	dddb_close();

	logfile_close();
	alarm(0);
	dump_restart_db();

	call_all_modules_nocache("shutdown");

	for (mp = mushstate.modules_list; mp != NULL; mp = mp->next)
	{
		dlclose(mp->handle);
	}

	err = execl(mushconf.game_exec, mushconf.game_exec, mushconf.config_file, (char *)NULL);

	if (err == -1)
	{
		int saved_errno = errno;
		log_write(LOG_ALWAYS, "WIZ", "RSTRT", "execl report an error %s", safe_strerror(saved_errno));
	}
}

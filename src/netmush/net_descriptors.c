/**
 * @file net_descriptors.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Descriptors of the players, and the commands that they send
 * @ingroup net
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 * @note This file contains routines used by the networking code that do not
 * depend on the implementation of the networking code.  The network-specific
 * portions of the descriptor data structure are not used.
 */

#include "config.h"

#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"
#include "slaves/messages.h"

#include <stdbool.h>
#include <ctype.h>
#include <string.h>

/**
 * @brief Return difference between two times as a timeval
 *
 * @param now  Later time
 * @param then Earlier time
 */
struct timeval timeval_sub(struct timeval now, struct timeval then)
{
	now.tv_sec -= then.tv_sec;
	now.tv_usec -= then.tv_usec;

	if (now.tv_usec < 0)
	{
		now.tv_usec += 1000000;
		now.tv_sec--;
	}

	return now;
}

/**
 * @brief Return difference between two times in milliseconds
 *
 * @param now  Later time
 * @param then Earlier time
 */
int msec_diff(struct timeval now, struct timeval then)
{
	return ((now.tv_sec - then.tv_sec) * 1000 + (now.tv_usec - then.tv_usec) / 1000);
}

/**
 * @brief Add milliseconds to a timeval
 *
 * @param t Time
 * @param x Milliseconds
 */
struct timeval msec_add(struct timeval t, int x)
{
	t.tv_sec += x / 1000;
	t.tv_usec += (x % 1000) * 1000;

	if (t.tv_usec >= 1000000)
	{
		t.tv_sec += t.tv_usec / 1000000;
		t.tv_usec = t.tv_usec % 1000000;
	}

	return t;
}

/**
 * @brief Update timeslice quotas
 *
 * @param last    Time of the last call
 * @param current Time now
 */
struct timeval update_quotas(struct timeval last, struct timeval current)
{
	int nslices;
	DESC *d, *dnext;
	nslices = msec_diff(current, last) / mushconf.timeslice;

	if (nslices > 0)
	{
		for (d = descriptor_list, dnext = ((d != NULL) ? d->next : NULL); d; d = dnext, dnext = ((dnext != NULL) ? dnext->next : NULL))
		{
			d->quota += mushconf.cmd_quota_incr * nslices;

			if (d->quota > mushconf.cmd_quota_max)
			{
				d->quota = mushconf.cmd_quota_max;
			}
		}
	}

	return msec_add(last, nslices * mushconf.timeslice);
}

/** @brief Clear out prefix and suffix strings */
void clearstrings(DESC *d)
{
	if (!d)
	{
		return;
	}

	if (d->output_prefix)
	{
		XFREE(d->output_prefix);
		d->output_prefix = NULL;
	}

	if (d->output_suffix)
	{
		XFREE(d->output_suffix);
		d->output_suffix = NULL;
	}
}

/** @brief Add a net descriptor to its player hash list */
void desc_addhash(DESC *d)
{
	dbref player;
	DESC *hdesc;
	player = d->player;
	hdesc = (DESC *)nhashfind((int)player, &mushstate.desc_htab);

	if (hdesc == NULL)
	{
		d->hashnext = NULL;
		nhashadd((int)player, (int *)d, &mushstate.desc_htab);
	}
	else
	{
		d->hashnext = hdesc;
		nhashrepl((int)player, (int *)d, &mushstate.desc_htab);
	}
}

/** @brief Remove a net descriptor from its player hash list */
void desc_delhash(DESC *d)
{
	DESC *hdesc, *last;
	dbref player;
	player = d->player;
	last = NULL;
	hdesc = (DESC *)nhashfind((int)player, &mushstate.desc_htab);

	while (hdesc != NULL)
	{
		if (d == hdesc)
		{
			if (last == NULL)
			{
				if (d->hashnext == NULL)
				{
					nhashdelete((int)player, &mushstate.desc_htab);
				}
				else
				{
					nhashrepl((int)player, (int *)d->hashnext, &mushstate.desc_htab);
				}
			}
			else
			{
				last->hashnext = d->hashnext;
			}

			break;
		}

		last = hdesc;
		hdesc = hdesc->hashnext;
	}

	d->hashnext = NULL;
}

/**
 * @brief Add a line to those that wait for their turn
 *
 * @param d    Connection
 * @param text Line, without its end
 */
void save_command(DESC *d, const char *text)
{
	/* A block can hold the longest line: only take what this one needs, many can wait */
	size_t size = strlen(text) + 1;
	CBLK *command = (CBLK *)XMALLOC(sizeof(CBLKHDR) + size, "command");

	XMEMCPY(command->cmd, text, size);
	command->hdr.nxt = NULL;

	if (d->input_tail == NULL)
	{
		d->input_head = command;
	}
	else
	{
		d->input_tail->hdr.nxt = command;
	}

	d->input_tail = command;
}

/**
 * @brief Keep the text of OUTPUTPREFIX or OUTPUTSUFFIX, or forget it if there is none
 *
 * @param userstring Text to change, NULL if there is none
 * @param command    What the player typed after the command
 */
static void set_userstring(char **userstring, const char *command)
{
	while (*command && isascii(*command) && isspace(*command))
	{
		command++;
	}

	if (!*command)
	{
		if (*userstring != NULL)
		{
			XFREE(*userstring);
			*userstring = NULL;
		}
	}
	else
	{
		if (*userstring == NULL)
		{
			*userstring = XMALLOC(LBUF_SIZE, "userstring");
		}

		XSTRCPY(*userstring, command);
	}
}

/** @brief Reload parts of net descriptor that are based on db info */
void desc_reload(dbref player)
{
	DESC *d;
	char *buf;
	dbref aowner;
	int aflags, alen;

	if (!Good_obj(player))
	{
		return;
	}

	for (d = (DESC *)nhashfind((int)player, &mushstate.desc_htab); d; d = d->hashnext)
	{
		buf = atr_pget(player, A_TIMEOUT, &aowner, &aflags, &alen);
		d->timeout = (int)strtol(buf, (char **)NULL, 10);

		if (d->timeout <= 0)
		{
			d->timeout = mushconf.idle_timeout;
		}

		XFREE(buf);
	}
}

/** @brief Disconnect who is idle for too long, and who does not log in */
void check_idle(void)
{
	DESC *d, *dnext;
	time_t idletime;

	for (d = descriptor_list, dnext = ((d != NULL) ? d->next : NULL); d; d = dnext, dnext = ((dnext != NULL) ? dnext->next : NULL))
	{
		if (d->flags & DS_CONNECTED)
		{
			idletime = mushstate.now - d->last_time;

			if ((idletime > d->timeout) && !Can_Idle(d->player))
			{
				queue_rawstring(d, NULL, "*** Inactivity Timeout ***\r\n");
				bsd_conn_shutdown(d, R_TIMEOUT);
			}
			else if (mushconf.idle_wiz_dark && (idletime > mushconf.idle_timeout) && Can_Idle(d->player) && Can_Hide(d->player) && !Hidden(d->player))
			{
				raw_notify(d->player, NULL, "*** Inactivity AutoDark ***");
				s_Flags(d->player, Flags(d->player) | DARK);
				d->flags |= DS_AUTODARK;
			}
		}
		else
		{
			idletime = mushstate.now - d->connected_at;

			if (idletime > mushconf.conn_timeout)
			{
				queue_rawstring(d, NULL, "*** Login Timeout ***\r\n");
				bsd_conn_shutdown(d, R_TIMEOUT);
			}
		}
	}
}

/** @brief Make the table of the commands of the login screen: WHO, QUIT */
void init_logout_cmdtab(void)
{
	NAMETAB *cp;
	/*
	 * Make the htab bigger than the number of entries so that we find
	 * * things on the first check.  Remember that the admin can add
	 * * aliases.
	 */
	hashinit(&mushstate.logout_cmd_htab, 3 * mushconf.hash_factor, HT_STR);

	for (cp = logout_cmdtable; cp->flag; cp++)
	{
		hashadd(cp->name, (int *)cp, &mushstate.logout_cmd_htab, 0);
	}
}

/** @brief Connection whose command runs now. A command can close it: only compare it with those that are open */
static DESC *typing = NULL;

/**
 * @brief Run a command of the login screen that needs nothing else
 *
 * @param d   Connection
 * @param key CMD_*
 * @param arg Text after the command
 */
static void logged_out_internal(DESC *d, int key, char *arg)
{
	switch (key)
	{
	case CMD_QUIT:
		bsd_conn_shutdown(d, R_QUIT);
		break;

	case CMD_LOGOUT:
		bsd_conn_shutdown(d, R_LOGOUT);
		break;

	case CMD_WHO:
	case CMD_DOING:
	case CMD_SESSION:
		dump_users(d, arg, key);
		break;

	case CMD_PREFIX:
		set_userstring(&d->output_prefix, arg);
		break;

	case CMD_SUFFIX:
		set_userstring(&d->output_suffix, arg);
		break;

	case CMD_INFO:
		dump_info(d);
		break;

	case CMD_CHARSET:
		if (mushconf.charset != CHARSET_UTF8)
		{
			queue_rawstring(d, NULL, "This game only uses ASCII.\r\n");
		}
		else
		{
			const char *name = d->handler->charset ? d->handler->charset(d, arg) : "UTF-8";

			if (name)
			{
				queue_rawstring(d, "Character set: %s\r\n", name);
			}
			else
			{
				queue_rawstring(d, NULL, "The character sets are UTF-8, Latin-1 and ASCII.\r\n");
			}
		}
		break;

	case CMD_PUEBLOCLIENT:
		if (mushconf.have_pueblo == 1)
		{
			/*
			 * Set the descriptor's flag
			 */
			d->flags |= DS_PUEBLOCLIENT;

			/*
			 * If we're already connected, set the player's flag
			 */
			if (d->flags & DS_CONNECTED)
			{
				s_Html(d->player);
			}

			queue_rawstring(d, NULL, mushconf.pueblo_msg);
			queue_write(d, "\r\n", 2);
			fcache_dump(d, FC_CONN_HTML);
			log_write(LOG_LOGIN, "CON", "HTML", "[%d/%s] PuebloClient enabled.", d->descriptor, d->addr);
		}
		else
		{
			queue_rawstring(d, NULL, "Sorry. This MUSH does not have Pueblo support enabled.\r\n");
		}

		break;

	default:
		log_write(LOG_BUGS, "BUG", "PARSE", "Logged-out command with no handler: '%s'", mushstate.debug_cmd);
	}
}

/**
 * @brief Tell if a descriptor is still open.
 *
 * Running a command can close any connection (QUIT, \@boot...), which frees its
 * descriptor. Call this before using a descriptor again after a command.
 *
 * @param d Descriptor to look for, only its address is used
 * @return true if it is still in the descriptor list
 */
bool desc_is_active(const DESC *d)
{
	for (const DESC *dtemp = descriptor_list; dtemp; dtemp = dtemp->next)
	{
		if (dtemp == d)
		{
			return true;
		}
	}

	return false;
}

/**
 * @brief Run a line typed on a connection: a command of the login screen, a login, or a command of the game
 *
 * @param d       Connection
 * @param command Line
 * @param first   Not used
 */
void do_command(DESC *d, char *command, int first)
{
	dbref player = d->player;
	NAMETAB *cp = NULL;
	long begin_time = 0L, used_time = 0L;
	char *arg = NULL, *cmdsave = NULL, *log_cmdbuf = NULL, *pname = NULL, *lname = NULL;

	cmdsave = mushstate.debug_cmd;
	mushstate.debug_cmd = XSTRDUP("< do_command >", "mushstate.debug_cmd");

	if (d->flags & DS_CONNECTED)
	{
		/*
		 * Normal logged-in command processing
		 */
		d->command_count++;

		if (d->output_prefix)
		{
			queue_string(d, NULL, d->output_prefix);
			queue_write(d, "\r\n", 2);
		}

		mushstate.curr_player = d->player;
		mushstate.curr_enactor = d->player;

		free_gdata(mushstate.rdata);

		mushstate.rdata = NULL;

		/* The command can change this setting */
		const bool lag_check = mushconf.lag_check;

		if (lag_check)
		{
			begin_time = time(NULL);
		}

		mushstate.cmd_invk_ctr = 0;
		start_cpu_limit();
		typing = d;
		log_cmdbuf = process_command(d->player, d->player, 1, command, (char **)NULL, 0);
		typing = NULL;

		if (lag_check)
		{
			used_time = time(NULL) - begin_time;

			if (used_time >= mushconf.max_cmdsecs)
			{
				char *text = log_command_text(log_cmdbuf);

				pname = log_getname(player);

				if ((mushconf.log_info & LOGOPT_LOC) && Has_location(player))
				{
					lname = log_getname(Location(player));
					log_write(LOG_PROBLEMS, "CMD", "CPU", "%s in %s entered command taking %ld secs: %s", pname, lname, used_time, text);
					XFREE(lname);
				}
				else
				{
					log_write(LOG_PROBLEMS, "CMD", "CPU", "%s entered command taking %ld secs: %s", pname, used_time, text);
				}

				XFREE(text);
				XFREE(pname);
			}
		}
		XFREE(log_cmdbuf);

		mushstate.curr_cmd = (char *)"";

		if (desc_is_active(d) && d->output_suffix)
		{
			queue_string(d, NULL, d->output_suffix);
			queue_write(d, "\r\n", 2);
		}

		XFREE(mushstate.debug_cmd);
		mushstate.debug_cmd = cmdsave;
		return;
	}

	/*
	 * After "cn <name>", the line is a password, even if it is also a command.
	 */
	if (d->login_name != NULL)
	{
		XFREE(mushstate.debug_cmd);
		mushstate.debug_cmd = cmdsave;
		check_connect(d, command);
		return;
	}

	/*
	 * Login screen (logged-out) command processing.
	 */
	/*
	 * Split off the command from the arguments
	 */
	arg = command;

	while (*arg && !isspace(*arg))
	{
		arg++;
	}

	if (*arg)
	{
		*arg++ = '\0';
	}

	/*
	 * Look up the command in the logged-out command table.
	 */
	cp = (NAMETAB *)hashfind(command, &mushstate.logout_cmd_htab);

	if (cp == NULL)
	{
		/*
		 * Not in the logged-out command table, so maybe a
		 * * connect attempt.
		 */
		if (*arg)
		{
			*--arg = ' '; /* restore nullified space */
		}

		XFREE(mushstate.debug_cmd);
		mushstate.debug_cmd = cmdsave;
		check_connect(d, command);
		return;
	}

	/*
	 * The command was in the logged-out command table.  Perform prefix
	 * * and suffix processing, and invoke the command handler.
	 */
	d->command_count++;

	if (!(cp->flag & CMD_NOxFIX))
	{
		if (d->output_prefix)
		{
			queue_string(d, NULL, d->output_prefix);
			queue_write(d, "\r\n", 2);
		}
	}

	if (cp->perm != CA_PUBLIC)
	{
		queue_rawstring(d, NULL, "Permission denied.\r\n");
	}
	else
	{
		XFREE(mushstate.debug_cmd);
		mushstate.debug_cmd = cp->name;
		logged_out_internal(d, cp->flag & CMD_MASK, arg);
	}

	/*
	 * QUIT or LOGOUT will close the connection and cause the
	 * * descriptor to be freed!
	 */
	if (((cp->flag & CMD_MASK) != CMD_QUIT) && ((cp->flag & CMD_MASK) != CMD_LOGOUT) && !(cp->flag & CMD_NOxFIX))
	{
		if (d->output_suffix)
		{
			queue_string(d, NULL, d->output_suffix);
			queue_write(d, "\r\n", 2);
		}
	}

	XFREE(mushstate.debug_cmd);
	mushstate.debug_cmd = cmdsave;
}

/**
 * @brief Commands of the login screen typed by a connected player, such as WHO
 *
 * It acts on the connection used last, except PUEBLOCLIENT, for all those of the player.
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    CMD_*
 * @param arg    Text after the command
 */
void logged_out(dbref player, dbref cause, int key, char *arg)
{
	DESC *d, *dlast;

	if (key == CMD_PUEBLOCLIENT)
	{
		/*
		 * PUEBLOCLIENT affects all the player's connections.
		 */
		for (d = (DESC *)nhashfind((int)player, &mushstate.desc_htab); d; d = d->hashnext)
		{
			logged_out_internal(d, key, arg);
		}
	}
	else
	{
		/*
		 * Other logged-out commands affect only the connection that
		 * * typed them, or the player's most recently used connection.
		 */
		dlast = NULL;
		for (d = (DESC *)nhashfind((int)player, &mushstate.desc_htab); d; d = d->hashnext)
		{
			if (d == typing)
			{
				dlast = d;
				break;
			}

			if (dlast == NULL || d->last_time > dlast->last_time)
			{
				dlast = d;
			}
		}

		if (dlast)
		{
			logged_out_internal(dlast, key, arg);
		}
	}
}

/**
 * @brief The same for a command without text, such as QUIT
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    CMD_*
 */
void logged_out_no_args(dbref player, dbref cause, int key)
{
	char none[1] = "";

	logged_out(player, cause, key, none);
}

/** @brief Free a line from save_command(). It can have a password: erase it */
void free_command(CBLK *command)
{
	erase_secret(command->cmd, strlen(command->cmd));
	XFREE(command);
}

/**
 * @brief Give a waiting line the room of the longest one: the commands change their text in place
 *
 * @param command Line from save_command(), released
 * @return The same line. Erase it, then release it with XFREE()
 */
static CBLK *full_command(CBLK *command)
{
	CBLK *block = (CBLK *)XTEXT(sizeof(CBLK), "block") /* Only its text would need to be clear */;

	block->hdr.nxt = NULL;
	XMEMCPY(block->cmd, command->cmd, strlen(command->cmd) + 1);
	free_command(command);
	return block;
}

/** @brief Run the lines that the players typed, one for each connection at each turn, while their quota allows it */
void process_commands(void)
{
	int nprocessed;
	DESC *d, *dnext;
	CBLK *t;
	char *cmdsave;
	cmdsave = mushstate.debug_cmd;
	mushstate.debug_cmd = XSTRDUP("process_commands", "mushstate.debug_cmd");

	do
	{
		nprocessed = 0;
		for (d = descriptor_list; d; d = dnext)
		{
			dnext = d->next;

			if (d->quota > 0 && (t = d->input_head) && !login_must_wait(d, t->cmd))
			{
				d->quota--;
				nprocessed++;
				d->input_head = (CBLK *)t->hdr.nxt;

				if (!d->input_head)
				{
					d->input_tail = NULL;
				}

				d->input_size -= (strlen(t->cmd) + 1);
				t = full_command(t);
				const size_t typed = strlen(t->cmd); /* A command can cut its own text */
				login_use(d);

				if (mushconf.log_options & LOG_KBCOMMANDS)
				{
					char *text = (d->flags & DS_CONNECTED) ? log_command_text(t->cmd) : d->login_name ? XSTRDUP("***", "text") : log_login_text(t->cmd);

					log_write(LOG_KBCOMMANDS, "CMD", "KBRD", "[%d/%s] Cmd: %s", d->descriptor, d->addr, text);
					XFREE(text);
				}

				/*
				 * ignore the IDLE psuedo-command
				 */
				if (d->handler->command_begin)
				{
					d->handler->command_begin(d);
				}

				if (d->login_asked || strcmp(t->cmd, (char *)"IDLE"))
				{
					d->last_time = mushstate.now;

					if (session_run_command(d, t->cmd))
					{
						/* The module of this session did it */
					}
					else if (d->program_data != NULL)
					{
						handle_prog(d, t->cmd);
					}
					else
					{
						do_command(d, t->cmd, 1);
					}
				}

				erase_secret(t->cmd, typed);
				XFREE(t);

				/*
				 * The command may have closed this connection, or
				 * * the next one. If both are gone, stop here: the
				 * * outer loop starts again from the first one.
				 */
				if (desc_is_active(d))
				{
					login_forget(d);

					if (d->handler->command_end)
					{
						d->handler->command_end(d);
					}

					dnext = d->next;
				}
				else if (!desc_is_active(dnext))
				{
					dnext = NULL;
				}
			}
		}
	} while (nprocessed > 0);

	XFREE(mushstate.debug_cmd);
	mushstate.debug_cmd = cmdsave;
}

/** @brief Get the dbref of the controlling programmer, if any */
dbref get_programmer(dbref target)
{
	DESC *d, *dnext;

	for (d = descriptor_list, dnext = ((d != NULL) ? d->next : NULL); d; d = dnext, dnext = ((dnext != NULL) ? dnext->next : NULL))
		if (d->flags & DS_CONNECTED)
		{
			if ((d->player == target) && (d->program_data != NULL))
			{
				return (d->program_data->wait_cause);
			}
		}
	return NOTHING;
}

/**
 * @brief Resolve a playername from the list of connected players using prefix matching
 *
 * We only return a match if the prefix was unique.
 */
dbref find_connected_name(dbref player, char *name)
{
	DESC *d, *dnext;
	dbref found;
	found = NOTHING;

	for (d = descriptor_list, dnext = ((d != NULL) ? d->next : NULL); d; d = dnext, dnext = ((dnext != NULL) ? dnext->next : NULL))
		if (d->flags & DS_CONNECTED)
		{
			if (Good_obj(player) && !See_Hidden(player) && Hidden(d->player))
			{
				continue;
			}

			if (!string_prefix(Name(d->player), name))
			{
				continue;
			}

			if ((found != NOTHING) && (found != d->player))
			{
				return NOTHING;
			}

			found = d->player;
		}
	return found;
}

/**
 * @brief Resolve a playername from the list of connected players using prefix matching
 *
 * If the prefix is non-unique, we return the AMBIGUOUS token; if it does not exist, we return the NOTHING token. was
 * unique.
 */
dbref find_connected_ambiguous(dbref player, char *name)
{
	DESC *d, *dnext;
	dbref found;
	found = NOTHING;

	for (d = descriptor_list, dnext = ((d != NULL) ? d->next : NULL); d; d = dnext, dnext = ((dnext != NULL) ? dnext->next : NULL))
		if (d->flags & DS_CONNECTED)
		{
			if (Good_obj(player) && !See_Hidden(player) && Hidden(d->player))
			{
				continue;
			}

			if (!string_prefix(Name(d->player), name))
			{
				continue;
			}

			if ((found != NOTHING) && (found != d->player))
			{
				return AMBIGUOUS;
			}

			found = d->player;
		}
	return found;
}

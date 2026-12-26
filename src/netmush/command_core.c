/**
 * @file command_core.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Command initialization, parsing, dispatch, and execution engine
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2025 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 * This module handles the core command execution pipeline: table initialization,
 * argument parsing, call sequence dispatch, and hook invocation. It contains no
 * permission-related functions (see command_access.c) or administrative reporting
 * (see command_admin.c).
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
#include <string.h>
#include <pcre2.h>
#include <sys/resource.h>
#include <sys/time.h>
#include <dlfcn.h>
#include <unistd.h>
#include <libgen.h>

/**
 * @brief Command handler function pointers for various call sequences
 *
 */
handler_cs_no_args_t handler_cs_no_args;													   /*!< Handler for no-arg commands */
handler_cs_one_args_t handler_cs_one_args;											   /*!< Handler for one-arg commands */
handler_cs_one_args_unparse_t handler_cs_one_args_unparse;												   /*!< Handler for one-arg unparsed commands */
handler_cs_one_args_cmdargs_t handler_cs_one_args_cmdargs;					   /*!< Handler for one-arg commands with cmdargs */
handler_cs_two_args_t handler_cs_two_args;									   /*!< Handler for two-arg commands */
handler_cs_two_args_cmdargs_t handler_cs_two_args_cmdargs;			   /*!< Handler for two-arg commands with cmdargs */
handler_cs_two_args_argv_t handler_cs_two_args_argv;						   /*!< Handler for two-arg commands with argv */
handler_cs_two_args_cmdargs_argv_t handler_cs_two_args_cmdargs_argv; /*!< Handler for two-arg commands with cmdargs and argv */

/**
 * @brief Command hash table and prefix command array
 */
CMDENT *prefix_cmds[256];										 /*!< Builtin prefix commands */
CMDENT *goto_cmdp, *enter_cmdp, *leave_cmdp, *internalgoto_cmdp; /*!< Commonly used command pointers */

/**
 * @brief Initialize the command hash table and populate it with all available commands.
 *
 * This function performs a complete initialization of the MUSH command system by:
 * 1. Creating the command hash table with appropriate sizing based on configuration
 * 2. Generating attribute-setter commands (\@name, \@desc, etc.) from the attribute table
 * 3. Registering all builtin commands from the static command_table
 * 4. Setting up prefix command dispatch array for single-character command leaders
 * 5. Caching frequently-used command pointers for performance optimization
 *
 * Each attribute-setter command is dynamically allocated and configured with:
 * - Lowercased "\@attribute" naming convention
 * - Standard permission mask (no guests/slaves, wizard-only if attribute requires it)
 * - CS_TWO_ARG calling sequence (command arg1=arg2)
 * - Double-underscore alias (__\@name) for programmatic access
 *
 * Builtin commands are registered directly from command_table with their aliases.
 * Prefix commands (:, ;, #, &, ", \) enable single-character command dispatch.
 *
 * @note This function must be called during server initialization before any
 *       command processing occurs. Hash collisions are handled by freeing the
 *       duplicate command entry.
 * @see reset_prefix_cmds() for re-synchronizing prefix command pointers
 * @see command_table for the static builtin command definitions
 */
void init_cmdtab(void)
{
	CMDENT *cp = NULL;
	ATTR *ap = NULL;
	char *alias = NULL;
	size_t cmdname_len = 0;
	char cbuff[SBUF_SIZE]; /* Stack allocation for temporary command name buffer */

	/* Initialize hash table with size based on configuration factor */
	hashinit(&mushstate.command_htab, 250 * mushconf.hash_factor, HT_STR);

	/* Dynamically create attribute-setter commands (@name, @desc, @flags, etc.) */
	for (ap = attr; ap->name; ap++)
	{
		/* Skip attributes marked as non-command (AF_NOCMD flag) */
		if (ap->flags & AF_NOCMD)
		{
			continue;
		}

		/* Construct lowercased "@attributename" command string */
		cbuff[0] = '@';
		cmdname_len = 1;

		for (const char *src = ap->name; *src && cmdname_len < SBUF_SIZE - 1; src++)
		{
			cbuff[cmdname_len++] = tolower(*src);
		}

		cbuff[cmdname_len] = '\0';

		/* Allocate and initialize command entry structure */
		cp = (CMDENT *)XMALLOC(sizeof(CMDENT), "cp");
		cp->cmdname = XSTRDUP(cbuff, "cp->cmdname");
		cp->perms = CA_NO_GUEST | CA_NO_SLAVE; /* Base permissions: no guests or slaves */
		cp->switches = NULL;

		/* Elevate to wizard permission if attribute requires it */
		if (ap->flags & (AF_WIZARD | AF_MDARK))
		{
			cp->perms |= CA_WIZARD;
		}

		/* Configure command entry for attribute setting */
		cp->extra = ap->number;	  /* Store attribute number for handler */
		cp->callseq = CS_TWO_ARG; /* Standard cmd obj=value format */
		cp->pre_hook = NULL;
		cp->post_hook = NULL;
		cp->userperms = NULL;
		cp->info.handler = do_setattr; /* All attribute setters use same handler */

		/* Add primary command to hash table; if collision occurs, free the duplicate */
		if (hashadd(cp->cmdname, (int *)cp, &mushstate.command_htab, 0))
		{
			XFREE(cp->cmdname);
			XFREE(cp);
		}
		else
		{
			/* Register double-underscore alias for programmatic command execution */
			alias = XASPRINTF("alias", "__%s", cp->cmdname);
			hashadd(alias, (int *)cp, &mushstate.command_htab, HASH_ALIAS);
			XFREE(alias);
		}
	}

	/* Register all builtin commands from static command_table with __ aliases */
	for (cp = command_table; cp->cmdname; cp++)
	{
		hashadd(cp->cmdname, (int *)cp, &mushstate.command_htab, 0);

		alias = XASPRINTF("alias", "__%s", cp->cmdname);
		hashadd(alias, (int *)cp, &mushstate.command_htab, HASH_ALIAS);
		XFREE(alias);
	}

	/* Initialize prefix command dispatch array (256 entries for all ASCII+extended chars) */
	for (int i = 0; i < 256; i++)
	{
		prefix_cmds[i] = NULL;
	}

	/* Register single-character command leaders: " : ; \ # & */
	register_prefix_cmds("\":;\\#&");

	/* Cache frequently-used command pointers to avoid repeated hash lookups */
	goto_cmdp = (CMDENT *)hashfind("goto", &mushstate.command_htab);
	enter_cmdp = (CMDENT *)hashfind("enter", &mushstate.command_htab);
	leave_cmdp = (CMDENT *)hashfind("leave", &mushstate.command_htab);
	internalgoto_cmdp = (CMDENT *)hashfind("internalgoto", &mushstate.command_htab);
}

/**
 * @brief Re-synchronize prefix command pointers after hash table modifications.
 *
 * This function refreshes the prefix_cmds[] dispatch array by re-querying the
 * command hash table for each registered prefix command. It ensures that prefix
 * command pointers remain valid after operations that may invalidate or relocate
 * hash table entries (e.g., rehashing, dynamic command registration/removal).
 *
 * The prefix_cmds array provides O(1) dispatch for single-character command
 * leaders (", :, ;, \, #, &) without requiring hash lookups during command
 * processing. This function maintains that optimization after structural changes.
 *
 * @note This should be called after any operation that modifies the command hash
 *       table structure, such as adding/removing commands dynamically or after
 *       table rehashing. It is NOT needed after initial initialization via
 *       register_prefix_cmds() since those pointers are already fresh.
 *
 * @see init_cmdtab() for initial prefix command registration
 * @see register_prefix_cmds() for setting up prefix command entries
 * @see prefix_cmds[] for the global prefix dispatch array (256 entries)
 */
void reset_prefix_cmds(void)
{
	char lookup_key[2] = {0, 0}; /* Single-character lookup string + null terminator */

	/* Re-query hash table for each registered prefix command */
	for (int i = 0; i < 256; i++)
	{
		/* Skip empty slots in the prefix dispatch array */
		if (!prefix_cmds[i])
		{
			continue;
		}

		/* Build single-character key and refresh pointer from hash table */
		lookup_key[0] = (char)i;
		prefix_cmds[i] = (CMDENT *)hashfind(lookup_key, &mushstate.command_htab);
	}
}

/**
 * @brief Tell if an attribute still belongs to a command made by @addcommand.
 *
 * The softcode of a command may delete the command itself.
 */
static bool added_command_has(const char *name, dbref thing, int atr)
{
	CMDENT *cmdp = (CMDENT *)hashfind((char *)name, &mushstate.command_htab);

	if (cmdp && (cmdp->callseq & CS_ADDED))
	{
		for (ADDENT *add = (ADDENT *)cmdp->info.added; add != NULL; add = add->next)
		{
			if ((add->thing == thing) && (add->atr == atr))
			{
				return true;
			}
		}
	}

	return false;
}

void process_cmdent(CMDENT *cmdp, char *switchp, dbref player, dbref cause, bool interactive, char *arg, char *unp_command, char *cargs[], int ncargs)
{
	int nargs = 0, i = 0, interp = 0, key = 0, xkey = 0, aflags = 0, alen = 0;
	int cmd_matches = 0;
	char *buf1 = NULL, *buf2 = NULL, *bp = NULL, *str = NULL, *buff = NULL;
	char *s = NULL, *j = NULL, *new = NULL, *pname = NULL, *lname = NULL;
	char *args[mushconf.max_command_args], *aargs[NUM_ENV_VARS];
	char tchar = 0;
	dbref aowner = NOTHING;
	int callseq = 0;
	GDATA *preserve = NULL;

	/* Validate argument count to prevent buffer overflow attacks */
	if (ncargs < 0 || ncargs > NUM_ENV_VARS)
	{
		return;
	}

	callseq = cmdp->callseq;

	/* Validate player object type compatibility */
	if (Invalid_Objtype(player))
	{
		notify(player, "Command incompatible with invoker type.");
		return;
	}

	/* Perform comprehensive permission check (core/module/user-defined) */
	if (!check_cmd_access(player, cmdp, cargs, ncargs))
	{
		notify(player, NOPERM_MESSAGE);
		return;
	}

	/* Check global building restriction flag */
	if (!Builder(player) && Protect(CA_GBL_BUILD) && !(mushconf.control_flags & CF_BUILD))
	{
		notify(player, "Sorry, building is not allowed now.");
		return;
	}

	/* Check global queueing/triggering restriction flag */
	if (Protect(CA_GBL_INTERP) && !(mushconf.control_flags & CF_INTERP))
	{
		notify(player, "Sorry, queueing and triggering are not allowed now.");
		return;
	}

	/* Initialize key with command's extra flags, masking out SW_MULTIPLE */
	key = cmdp->extra & ~SW_MULTIPLE;

	/* Track whether we've seen a non-SW_MULTIPLE switch (for exclusivity checking) */
	bool seen_exclusive_switch = (key & SW_GOT_UNIQUE) != 0;
	if (seen_exclusive_switch)
	{
		key &= ~SW_GOT_UNIQUE; /* Remove marker bit from key */
	}

	/* Parse and validate command switches (e.g., /quiet/force) */
	if (switchp && cmdp->switches)
	{
		do
		{
			/* Find next switch separator or end of string */
			buf1 = strchr(switchp, '/');
			if (buf1)
			{
				*buf1++ = '\0'; /* Terminate current switch, advance to next */
			}

			/* Look up switch in command's switch table */
			xkey = search_nametab(player, cmdp->switches, switchp);

			if (xkey == -1) /* Unrecognized switch */
			{
				notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN,
							 "Unrecognized switch '%s' for command '%s'.", switchp, cmdp->cmdname);
				return;
			}
			else if (xkey == -2) /* Permission denied for this switch */
			{
				notify(player, NOPERM_MESSAGE);
				return;
			}
			else if (!(xkey & SW_MULTIPLE)) /* Exclusive switch (cannot combine with others) */
			{
				if (seen_exclusive_switch)
				{
					notify(player, "Illegal combination of switches.");
					return;
				}
				seen_exclusive_switch = true;
			}
			else /* SW_MULTIPLE flag set - strip it before ORing into key */
			{
				xkey &= ~SW_MULTIPLE;
			}

			key |= xkey;	/* Accumulate switch flags */
			switchp = buf1; /* Move to next switch */
		} while (buf1);
	}
	else if (switchp && !(cmdp->callseq & CS_ADDED))
	{
		/* Switches specified but command doesn't support them */
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN,
					 "Command %s does not take switches.", cmdp->cmdname);
		return;
	}

	/* Execute pre-command hook if registered (not for CS_ADDED commands) */
	if (cmdp->pre_hook && !(cmdp->callseq & CS_ADDED))
	{
		process_hook(cmdp->pre_hook, cmdp->callseq & (CS_PRESERVE | CS_PRIVATE), player, cause, cargs, ncargs);
	}

	/* Determine argument interpretation mode based on command flags and switches */
	if ((cmdp->callseq & CS_INTERP) && (key & SW_NOEVAL))
	{
		/* Command normally evaluates, but /noeval switch specified */
		interp = EV_STRIP;
		key &= ~SW_NOEVAL; /* Remove switch from key (already processed) */
	}
	else if ((cmdp->callseq & CS_INTERP) || (!(cmdp->callseq & CS_NOINTERP) && !interactive))
	{
		/* If CS_INTERP is set, always interpret the arg. */
		/* Else if CS_NOINTERP is set, never interpret the arg. */
		/* If neither flag is set, interpret the arg in non-interactive mode only. */
		/* Therefore: If CS_NOINTERP is NOT set, then we must check for interactivity, and only interpret if we're NOT interactive. */
		interp = EV_EVAL | EV_STRIP;
	}
	else if (cmdp->callseq & CS_INTERP_RAW)
	{
		interp = EV_EVAL;
	}
	else if (cmdp->callseq & CS_STRIP)
	{
		/* Strip leading/trailing whitespace only */
		interp = EV_STRIP;
	}
	else if (cmdp->callseq & CS_STRIP_AROUND)
	{
		/* Strip whitespace around delimiters */
		interp = EV_STRIP_AROUND;
	}
	else
	{
		/* No interpretation - raw text */
		interp = 0;
	}

	/* Dispatch command based on argument structure (calling sequence) */
	switch (cmdp->callseq & CS_NARG_MASK)
	{
	case CS_NO_ARGS: /* Commands with no arguments (e.g., WHO, QUIT, INVENTORY) */
	{
		handler_cs_no_args = cmdp->info.handler;
		(*handler_cs_no_args)(player, cause, key);
		break;
	}

	case CS_ONE_ARG: /* Commands with single argument (e.g., LOOK <object>) */
		/* Handle unparsed commands (raw text passed directly to handler) */
		if (cmdp->callseq & CS_UNPARSE)
		{
			handler_cs_one_args_unparse = cmdp->info.handler;
			(*handler_cs_one_args_unparse)(player, unp_command);
			break;
		}

		/* Interpret/parse argument based on evaluation mode */
		if ((interp & EV_EVAL) && !(cmdp->callseq & CS_ADDED))
		{
			/* Evaluate argument with full softcode interpretation */
			buf1 = XMALLOC(LBUF_SIZE, "buf1");
			bp = buf1;
			str = arg;
			eval_expression_string(buf1, &bp, player, cause, cause,
								   interp | EV_FCHECK | EV_TOP, &str, cargs, ncargs);
		}
		else
		{
			/* Parse argument without evaluation (or CS_ADDED handles it separately) */
			buf1 = parse_to(&arg, '\0', interp | EV_TOP);
		}

		/* Dispatch to handler based on CS_CMDARG and CS_ADDED flags */
		if (cmdp->callseq & CS_CMDARG)
		{
			/* Pass original command arguments (%0-%9) to handler */
			handler_cs_one_args_cmdargs = cmdp->info.handler;
			(*handler_cs_one_args_cmdargs)(player, cause, key, buf1, cargs, ncargs);
		}
		else if (cmdp->callseq & CS_ADDED)
		{
			/* Handle dynamic softcode commands registered via \@addcommand */
			preserve = save_global_regs("process_cmdent_added");

			/* Determine where command arguments start (skip prefix/command name) */
			if (cmdp->callseq & CS_LEADIN)
			{
				/* Single-character prefix command (e.g., ":", ";") - skip 1 char */
				j = unp_command + 1;
			}
			else
			{
				/* Multi-character command - skip to first space or end */
				for (j = unp_command; *j && (*j != ' '); j++)
					;
			}

			/* Reconstruct command with switches for pattern matching */
			new = XMALLOC(LBUF_SIZE, "new");
			bp = new;

			if (!*j) /* No arguments after command name */
			{
				/* Build: <cmdname>[/switches] */
				char *cmdname_str = (cmdp->callseq & CS_LEADIN) ? unp_command : cmdp->cmdname;
				XSAFELBSTR(cmdname_str, new, &bp);
				if (switchp)
				{
					XSAFELBCHR('/', new, &bp);
					XSAFELBSTR(switchp, new, &bp);
				}
			}
			else /* Arguments present */
			{
				/* Build: <cmdname>[/switches] <args> */
				if (!(cmdp->callseq & CS_LEADIN))
				{
					j++; /* Skip space separator */
				}
				XSAFELBSTR(cmdp->cmdname, new, &bp);
				if (switchp)
				{
					XSAFELBCHR('/', new, &bp);
					XSAFELBSTR(switchp, new, &bp);
				}
				if (!(cmdp->callseq & CS_LEADIN))
				{
					XSAFELBCHR(' ', new, &bp);
				}
				XSAFELBSTR(j, new, &bp);
			}
			*bp = '\0';

			/*
			 * Match command against registered attribute patterns. Their softcode may
			 * delete the command: from here, use a copy of the list, and not cmdp.
			 */
			int nadded = 0;

			for (ADDENT *add = (ADDENT *)cmdp->info.added; add != NULL; add = add->next)
			{
				nadded++;
			}

			ADDENT *added = XCALLOC(nadded + 1, sizeof(ADDENT), "added");
			char *cmdname = XSTRDUP(cmdp->cmdname, "cmdname");

			nadded = 0;

			for (ADDENT *add = (ADDENT *)cmdp->info.added; add != NULL; add = add->next)
			{
				added[nadded++] = *add;
			}

			for (int n = 0; n < nadded; n++)
			{
				dbref thing = added[n].thing;

				/* The softcode of an attribute before this one may have deleted it */
				if ((n > 0) && !added_command_has(cmdname, thing, added[n].atr))
				{
					continue;
				}

				/* Retrieve attribute containing pattern:action */
				buff = atr_get(thing, added[n].atr, &aowner, &aflags, &alen);

				/* Skip '$' marker and find ':' separator (handle escaped colons) */
				for (s = buff + (*buff ? 1 : 0); *s && ((*s != ':') || (*(s - 1) == '\\')); s++)
					;

				if (!*s) /* Not a command: the attribute was changed or removed */
				{
					XFREE(buff);
					continue;
				}

				*s++ = '\0'; /* Terminate pattern, s now points to action code */

				/* Match pattern against reconstructed command */
				bool pattern_matches = false;
				if (aflags & AF_REGEXP)
				{
					/* Regex matching with optional case-insensitivity */
					pattern_matches = regexp_match(buff + 1, new,
												   (aflags & AF_CASE) ? 0 : PCRE2_CASELESS,
												   aargs, NUM_ENV_VARS);
				}
				else
				{
					/* Wildcard matching */
					pattern_matches = wild(buff + 1, new, aargs, NUM_ENV_VARS);
				}

				if (pattern_matches)
				{
					/* Check uselock if configured */
					if (!mushconf.addcmd_obey_uselocks || could_doit(player, thing, A_LUSE))
					{
						/* Execute action softcode with captured wildcard/regex groups */
						dbref executor = (!(callseq & CS_ACTOR) || God(player)) ? thing : player;
						process_cmdline(executor, player, s, aargs, NUM_ENV_VARS, NULL);
						cmd_matches++;
					}

					/* Free captured argument strings */
					for (i = 0; i < NUM_ENV_VARS; i++)
					{
						XFREE(aargs[i]);
					}
				}

				XFREE(buff);

				/* Stop processing if match found and STOP_MATCH flag set */
				if (cmd_matches && mushconf.addcmd_obey_stop && Stop_Match(thing))
				{
					break;
				}
			}

			XFREE(cmdname);
			XFREE(added);

			/* Handle no matches (if not configured to match blindly) */
			if (!cmd_matches && !mushconf.addcmd_match_blindly)
			{
				notify(player, mushconf.huh_msg);

				/* Log failed command attempt */
				pname = log_getname(player);
				if ((mushconf.log_info & LOGOPT_LOC) && Has_location(player))
				{
					lname = log_getname(Location(player));
					log_write(LOG_BADCOMMANDS, "CMD", "BAD", "%s in %s entered: %s",
							  pname, lname, new);
					XFREE(lname);
				}
				else
				{
					log_write(LOG_BADCOMMANDS, "CMD", "BAD", "%s entered: %s", pname, new);
				}
				XFREE(pname);
			}

			XFREE(new);
			restore_global_regs("process_cmdent", preserve);
		}
		else
		{
			/* Standard one-argument command handler */
			handler_cs_one_args = cmdp->info.handler;
			(*handler_cs_one_args)(player, cause, key, buf1);
		}

		/* Free allocated buffer if we performed evaluation */
		if ((interp & EV_EVAL) && !(callseq & CS_ADDED))
		{
			XFREE(buf1);
		}
		break;

	case CS_TWO_ARG: /* Commands with two arguments: cmd arg1=arg2 */
		/* Parse and interpret first argument (before '=') */
		buf2 = parse_to(&arg, '=', EV_STRIP_TS);

		/* Handle missing '=' separator */
		if (!arg || !*arg)
		{
			arg = &tchar;
			*arg = '\0';
		}

		/* Evaluate first argument */
		buf1 = XMALLOC(LBUF_SIZE, "buf1");
		bp = buf1;
		str = buf2;
		eval_expression_string(buf1, &bp, player, cause, cause,
							   EV_STRIP | EV_FCHECK | EV_EVAL | EV_TOP, &str, cargs, ncargs);

		if (cmdp->callseq & CS_ARGV)
		{
			/* Second argument is ARGV-style (space-separated list) */
			parse_arglist(player, cause, cause, arg, '\0',
						  interp | EV_STRIP_LS | EV_STRIP_TS,
						  args, mushconf.max_command_args, cargs, ncargs);

			/* Count arguments */
			for (nargs = 0; (nargs < mushconf.max_command_args) && args[nargs]; nargs++)
				;

			/* Dispatch to handler with or without cmdargs */
			if (cmdp->callseq & CS_CMDARG)
			{
				handler_cs_two_args_cmdargs_argv = cmdp->info.handler;
				(*handler_cs_two_args_cmdargs_argv)(player, cause, key, buf1, args, nargs,
													cargs, ncargs);
			}
			else
			{
				handler_cs_two_args_argv = cmdp->info.handler;
				(*handler_cs_two_args_argv)(player, cause, key, buf1, args, nargs);
			}

			/* Free ARGV argument buffers */
			for (i = 0; i < nargs; i++)
			{
				XFREE(args[i]);
			}
		}
		else
		{
			/* Second argument is normal style (single string) */
			if (interp & EV_EVAL)
			{
				/* Evaluate second argument */
				buf2 = XMALLOC(LBUF_SIZE, "buf2");
				bp = buf2;
				str = arg;
				eval_expression_string(buf2, &bp, player, cause, cause,
									   interp | EV_FCHECK | EV_TOP, &str, cargs, ncargs);
			}
			else if (cmdp->callseq & CS_UNPARSE)
			{
				/* Preserve whitespace for unparsed commands */
				buf2 = parse_to(&arg, '\0', interp | EV_TOP | EV_NO_COMPRESS);
			}
			else
			{
				/* Strip whitespace from parsed argument */
				buf2 = parse_to(&arg, '\0', interp | EV_STRIP_LS | EV_STRIP_TS | EV_TOP);
			}

			/* Dispatch to handler with or without cmdargs */
			if (cmdp->callseq & CS_CMDARG)
			{
				handler_cs_two_args_cmdargs = cmdp->info.handler;
				(*handler_cs_two_args_cmdargs)(player, cause, key, buf1, buf2, cargs, ncargs);
			}
			else
			{
				handler_cs_two_args = cmdp->info.handler;
				(*handler_cs_two_args)(player, cause, key, buf1, buf2);
			}

			/* Free evaluated buffer if allocated */
			if (interp & EV_EVAL)
			{
				XFREE(buf2);
			}
		}

		/* Free first argument buffer (always allocated) */
		XFREE(buf1);
		break;
	}

	/* Execute post-command hook if registered (not for CS_ADDED commands) */
	if (!(callseq & CS_ADDED) && cmdp->post_hook)
	{
		process_hook(cmdp->post_hook, cmdp->callseq & (CS_PRESERVE | CS_PRIVATE),
					 player, cause, cargs, ncargs);
	}
}

/**
 * @brief A command to execute, with what comes with it
 */
typedef struct
{
	dbref player;	   /*!< Object that executes the command */
	dbref cause;	   /*!< Object that caused it */
	int interactive;   /*!< Is the command typed by a player? */
	char *command;	   /*!< Command, with its spaces compressed */
	char *raw_command; /*!< Command as it was given */
	char **args;	   /*!< Arguments */
	int nargs;		   /*!< Number of arguments */
} COMMAND_CALL;

/**
 * @brief Log a command, with the name of the player and of the location
 *
 * @param key		Log key
 * @param type		Secondary type of the message
 * @param player	Object that executes the command
 * @param command	Command
 */
static void log_command(int key, const char *type, dbref player, const char *command)
{
	char *pname = log_getname(player);

	if ((mushconf.log_info & LOGOPT_LOC) && Has_location(player))
	{
		char *lname = log_getname(Location(player));

		log_write(key, "CMD", type, "%s in %s entered: %s", pname, lname, command);
		XFREE(lname);
	}
	else
	{
		log_write(key, "CMD", type, "%s entered: %s", pname, command);
	}

	XFREE(pname);
}

/**
 * @brief Show a command to the owner of a VERBOSE object, and to God when it monitors
 *
 * @param player		Object that executes the command
 * @param interactive	Is the command typed by a player?
 * @param command		Command
 */
static void show_command(dbref player, int interactive, const char *command)
{
	if (Verbose(player))
	{
		dbref target = Owner(player);

		if (H_Redirect(player))
		{
			NUMBERTAB *np = (NUMBERTAB *)nhashfind(player, &mushstate.redir_htab);

			target = np ? np->num : NOTHING;

			if (!np)
			{
				/* We have no pointer, we should have no flags. */
				s_Flags3(player, Flags3(player) & ~HAS_REDIRECT);
			}
		}

		if (target != NOTHING)
		{
			notify_check(target, target, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%s] %s", Name(player), command);
		}
	}

	/* NOTE THAT THIS WILL BREAK IF "GOD" IS NOT A DBREF. */
	if (mushconf.control_flags & CF_GODMONITOR)
	{
		raw_notify(GOD, "%s(#%d)%c %s", Name(player), player, interactive ? '|' : ':', command);
	}
}

/**
 * @brief Replace each group of spaces by one space, and remove those at the end
 *
 * @param text Text to change
 */
static void compress_spaces(char *text)
{
	char *p = text, *q = text;

	while (*p)
	{
		while (*p && !isspace(*p))
		{
			*q++ = *p++;
		}

		while (*p && isspace(*p))
		{
			p++;
		}

		if (*p)
		{
			*q++ = ' ';
		}
	}

	*q = '\0';
}

/**
 * @brief Run a hook of a command, if there is one
 *
 * @param call	Command being executed
 * @param cmdp	Command that has the hook
 * @param hook	Hook, can be NULL
 */
static void run_hook(const COMMAND_CALL *call, const CMDENT *cmdp, HOOKENT *hook)
{
	if (hook && !(cmdp->callseq & CS_ADDED))
	{
		process_hook(hook, cmdp->callseq & (CS_PRESERVE | CS_PRIVATE), call->player, call->cause, call->args, call->nargs);
	}
}

/**
 * @brief Go through the exit that was just matched, if any
 *
 * @param call		Command being executed
 * @param divest	Is it an exit of the master room or of a zone?
 * @return true if there was an exit
 */
static bool use_matched_exit(const COMMAND_CALL *call, int divest)
{
	dbref exit = last_match_result();

	if (exit == NOTHING)
	{
		return false;
	}

	if (mushconf.exit_calls_move)
	{
		CMDENT *cmdp = (CMDENT *)hashfind("goto", &mushstate.command_htab);

		if (cmdp)
		{
			char *buf = XMALLOC(LBUF_SIZE, "buf"), *bp = buf;

			XSAFELBSTR(cmdp->cmdname, buf, &bp);
			XSAFELBCHR(' ', buf, &bp);
			XSAFELBSTR(call->command, buf, &bp);
			*bp = '\0';
			process_cmdent(cmdp, NULL, call->player, call->cause, call->interactive, call->command, buf, call->args, call->nargs);
			XFREE(buf);
		}
	}
	else
	{
		run_hook(call, goto_cmdp, goto_cmdp->pre_hook);
		move_exit(call->player, exit, divest, NOGO_MESSAGE, 0);
		run_hook(call, goto_cmdp, goto_cmdp->post_hook);
	}

	return true;
}

/**
 * @brief Try the command as "home"
 *
 * @param call Command being executed
 * @return true if it is
 */
static bool try_home(const COMMAND_CALL *call)
{
	dbref player = call->player;

	if (!Has_location(player) || string_compare(call->command, "home"))
	{
		return false;
	}

	if ((Fixed(player) || Fixed(Owner(player))) && !WizRoy(player))
	{
		notify(player, mushconf.fixed_home_msg);
	}
	else
	{
		do_move(player, call->cause, 0, "home");
	}

	return true;
}

/**
 * @brief Try the command as an exit of the location, of its parents or of the master room
 *
 * @param call Command being executed
 * @return true if it is
 */
static bool try_exits(const COMMAND_CALL *call)
{
	/* Only check for exits if we may use the goto command */
	if (!check_cmd_access(call->player, goto_cmdp, call->args, call->nargs))
	{
		return false;
	}

	init_match_check_keys(call->player, call->command, TYPE_EXIT);
	match_exit_with_parents();

	if (use_matched_exit(call, 0))
	{
		return true;
	}

	init_match_check_keys(call->player, call->command, TYPE_EXIT);
	match_master_exit();
	return use_matched_exit(call, 1);
}

/**
 * @brief Try the command as a builtin command, or an alias of one
 *
 * @param call Command being executed
 * @return true if it is
 */
static bool try_builtin(const COMMAND_CALL *call)
{
	char *name = XMALLOC(LBUF_SIZE, "name"), *arg = call->command, *q = name, *switches = NULL;
	CMDENT *cmdp = NULL;

	while (*arg && !isspace(*arg))
	{
		*q++ = tolower(*arg++);
	}

	*q = '\0';
	arg = (char *)skip_whitespace(arg);
	switches = strchr(name, '/');

	if (switches)
	{
		*switches++ = '\0';
	}

	cmdp = (CMDENT *)hashfind(name, &mushstate.command_htab);

	if (cmdp)
	{
		if (mushconf.space_compress && (cmdp->callseq & CS_NOSQUISH))
		{
			/* Take back the spaces of the argument */
			XSTRCPY(call->command, call->raw_command);
			arg = call->command;

			while (*arg && !isspace(*arg))
			{
				arg++;
			}

			if (*arg)
			{
				arg++;
			}
		}

		process_cmdent(cmdp, switches, call->player, call->cause, call->interactive, arg, call->command, call->args, call->nargs);
	}

	XFREE(name);
	return cmdp != NULL;
}

/**
 * @brief Tell if a text is one of the aliases in an attribute
 *
 * @param thing	Object that has the attribute
 * @param attr	Attribute
 * @param text	Text
 * @return bool
 */
static bool is_alias(dbref thing, int attr, char *text)
{
	dbref aowner = NOTHING;
	int aflags = 0, alen = 0;
	char *aliases = atr_pget(thing, attr, &aowner, &aflags, &alen);
	bool found = *aliases && matches_exit_from_list(text, aliases);

	XFREE(aliases);
	return found;
}

/**
 * @brief Try the command as a leave alias of the location, or an enter alias of an object in it
 *
 * Idea from R'nice\@TinyTIM
 *
 * @param call Command being executed
 * @param text Command, evaluated
 * @return true if it is
 */
static bool try_move_aliases(const COMMAND_CALL *call, char *text)
{
	dbref player = call->player;

	if (!Has_location(player) || !Good_obj(Location(player)))
	{
		return false;
	}

	if (check_cmd_access(player, leave_cmdp, call->args, call->nargs) && is_alias(Location(player), A_LALIAS, text))
	{
		run_hook(call, leave_cmdp, leave_cmdp->pre_hook);
		do_leave(player, player, 0);
		run_hook(call, leave_cmdp, leave_cmdp->post_hook);
		return true;
	}

	if (check_cmd_access(player, enter_cmdp, call->args, call->nargs))
	{
		for (dbref thing = Contents(Location(player)); (thing != NOTHING) && (Next(thing) != thing); thing = Next(thing))
		{
			if (is_alias(thing, A_EALIAS, text))
			{
				run_hook(call, enter_cmdp, enter_cmdp->pre_hook);
				do_enter_internal(player, thing, 0);
				run_hook(call, enter_cmdp, enter_cmdp->post_hook);
				return true;
			}
		}
	}

	return false;
}

/**
 * @brief Try the $-commands of an object
 *
 * @param call			Command being executed
 * @param text			Command, evaluated
 * @param thing			Object
 * @param check_parent	Look at its parents too?
 * @return Positive if a command matched
 */
static int match_object(const COMMAND_CALL *call, char *text, dbref thing, int check_parent)
{
	return atr_match(thing, call->player, AMATCH_CMD, text, call->raw_command, check_parent);
}

/**
 * @brief Try the $-commands of the objects in another one
 *
 * @param call			Command being executed
 * @param text			Command, evaluated
 * @param container		Object that contains the others
 * @param check_parent	Look at their parents too?
 * @param stop			Set to 1 if the object that matched has the flag STOP
 * @return 1 if a command matched
 */
static int match_contents(const COMMAND_CALL *call, char *text, dbref container, int check_parent, int *stop)
{
	return list_check(Contents(container), call->player, AMATCH_CMD, text, call->raw_command, check_parent, stop);
}

/**
 * @brief Try the $-commands of the objects in the parents of an object that are zones
 *
 * @param call			Command being executed
 * @param text			Command, evaluated
 * @param thing			Object
 * @param check_parent	Look at the parents of these objects too?
 * @param stop			Set to 1 if the object that matched has the flag STOP
 * @return 1 if a command matched
 */
static int match_parent_zones(const COMMAND_CALL *call, char *text, dbref thing, int check_parent, int *stop)
{
	dbref parent = Parent(thing);
	int succ = 0;

	for (int count = 0; !succ && !*stop && Good_obj(parent) && ParentZone(parent) && (count < mushconf.parent_nest_lim); count++)
	{
		if (Has_contents(parent))
		{
			succ = match_contents(call, text, parent, check_parent, stop);
		}

		parent = Parent(parent);
	}

	return succ;
}

/**
 * @brief Try the $-commands of the player, of what is around, and of the inventory
 *
 * @param call	Command being executed
 * @param text	Command, evaluated
 * @param stop	Set to 1 if the object that matched has the flag STOP
 * @return Number of matches
 */
static int match_nearby(const COMMAND_CALL *call, char *text, int *stop)
{
	dbref player = call->player;
	int succ = 0;

	if (mushconf.match_mine && ((Typeof(player) != TYPE_PLAYER) || mushconf.match_mine_pl) && (match_object(call, text, player, 1) > 0))
	{
		succ++;
		*stop = Stop_Match(player);
	}

	if (!*stop && Has_location(player))
	{
		succ += match_contents(call, text, Location(player), 1, stop);

		if (!*stop && (match_object(call, text, Location(player), 1) > 0))
		{
			succ++;
			*stop = Stop_Match(Location(player));
		}
	}

	if (!*stop && Has_contents(player))
	{
		succ += match_contents(call, text, player, 1, stop);
	}

	return succ;
}

/**
 * @brief Try the zone of the location: its exits and the $-commands of its contents if
 *        it is a room, or its own $-commands
 *
 * @param call	Command being executed
 * @param text	Command, evaluated
 * @param stop	Set to 1 if the object that matched has the flag STOP
 * @return Not 0 if something matched
 */
static int match_location_zone(const COMMAND_CALL *call, char *text, int *stop)
{
	dbref player = call->player, zone = Zone(Location(player));

	if (Typeof(zone) != TYPE_ROOM)
	{
		return *stop ? 0 : match_object(call, text, zone, 1);
	}

	if (Location(player) == zone)
	{
		return 0;
	}

	init_match_check_keys(player, call->command, TYPE_EXIT);
	match_zone_exit();

	if (use_matched_exit(call, 1))
	{
		return 1;
	}

	return *stop ? 0 : match_contents(call, text, zone, 1, stop);
}

/**
 * @brief Try the $-commands: nearby, then in the parents and zones, then in the master room
 *
 * After each match on an object that has the flag STOP, the search ends.
 *
 * @param call Command being executed
 * @param text Command, evaluated
 * @return true if something matched
 */
static bool try_softcode(const COMMAND_CALL *call, char *text)
{
	dbref player = call->player;
	int stop = 0, succ = match_nearby(call, text, &stop);
	bool located = Has_location(player) && Good_obj(Location(player));

	if (located)
	{
		/* 2.2 style location */
		if (!succ && mushconf.local_masters)
		{
			succ = match_parent_zones(call, text, Location(player), mushconf.match_zone_parents, &stop);
		}

		/* MUX style location */
		if (!succ && mushconf.have_zones && (Zone(Location(player)) != NOTHING))
		{
			succ = match_location_zone(call, text, &stop);
		}
	}

	/* 2.2 style player */
	if (!succ && mushconf.local_masters && (!located || ((Parent(player) != Location(player)) && (Parent(player) != Parent(Location(player))))))
	{
		succ = match_parent_zones(call, text, player, 0, &stop);
	}

	/* MUX style player */
	if (!stop && !succ && mushconf.have_zones && (Zone(player) != NOTHING) && (!located || (Zone(Location(player)) != Zone(player))))
	{
		succ = match_object(call, text, Zone(player), 1);
	}

	/* If we didn't find anything, try in the master room */
	if (!stop && !succ && Good_loc(mushconf.master_room))
	{
		succ = match_contents(call, text, mushconf.master_room, 0, &stop);

		if (!stop && (match_object(call, text, mushconf.master_room, 0) > 0))
		{
			succ++;
		}
	}

	return succ != 0;
}

/**
 * @brief Let the modules look at a command before anything else
 *
 * @param call Command being executed
 * @return true if one of them handled it
 */
static bool try_modules(const COMMAND_CALL *call)
{
	int handled = 0;

	for (MODULE *mp = mushstate.modules_list; mp && !handled; mp = mp->next)
	{
		if (mp->process_command)
		{
			handled = (*(mp->process_command))(call->player, call->cause, call->interactive, call->command, call->args, call->nargs);
		}
	}

	return handled > 0;
}

/**
 * @brief Let the modules handle a command that nothing matched
 *
 * @param call Command being executed
 * @param text Command, evaluated
 * @return true if one of them handled it
 */
static bool try_modules_no_match(const COMMAND_CALL *call, char *text)
{
	int handled = 0;

	for (MODULE *mp = mushstate.modules_list; mp && !handled; mp = mp->next)
	{
		if (mp->process_no_match)
		{
			handled = (*(mp->process_no_match))(call->player, call->cause, call->interactive, text, call->raw_command, call->args, call->nargs);
		}
	}

	return handled != 0;
}

/**
 * @brief Try the evaluated command as an alias, a $-command, or a command of a module
 *
 * @param call Command being executed
 * @return true if something matched
 */
static bool try_evaluated(const COMMAND_CALL *call)
{
	char *text = XMALLOC(LBUF_SIZE, "text"), *bp = text;
	char *command = XMALLOC(LBUF_SIZE, "command"), *str = command;
	bool found = false;

	XSTRCPY(command, call->command);
	eval_expression_string(text, &bp, call->player, call->cause, call->cause, EV_EVAL | EV_FCHECK | EV_STRIP | EV_TOP, &str, call->args, call->nargs);
	XFREE(command);
	found = try_move_aliases(call, text) || try_softcode(call, text) || try_modules_no_match(call, text);
	XFREE(text);
	return found;
}

/**
 * @brief Reset the limits of recursion and time, for a new command
 */
static void reset_limits(void)
{
	mushstate.func_nest_lev = 0;
	mushstate.func_invk_ctr = 0;
	mushstate.f_limitmask = 0;
	mushstate.ntfy_nest_lev = 0;
	mushstate.lock_nest_lev = 0;

	if (mushconf.func_cpu_lim > 0)
	{
		mushstate.cputime_base = clock();
	}
}

/**
 * @brief Execute a command
 *
 * @param call Command to execute
 */
static void execute_command(COMMAND_CALL *call)
{
	dbref player = call->player;

	if (!Good_obj(player))
	{
		log_write(LOG_BUGS, "CMD", "PLYR", "Bad player in process_command: %d", player);
		return;
	}

	/* Make sure player isn't going or halted */
	if (Going(player) || (Halted(player) && !((Typeof(player) == TYPE_PLAYER) && call->interactive)))
	{
		notify_check(Owner(player), Owner(player), MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Attempt to execute command by halted object #%d", player);
		return;
	}

	log_command(log_command_key(player), Suspect(player) ? "SUSP" : "ALL", player, call->command);
	s_Accessed(player);
	reset_limits();
	show_command(player, call->interactive, call->command);

	/* Eat leading whitespace, and space-compress if configured */
	call->command = (char *)skip_whitespace(call->command);
	mushstate.debug_cmd = call->command;
	mushstate.curr_cmd = call->raw_command;

	if (mushconf.space_compress)
	{
		compress_spaces(call->command);
	}

	if (try_modules(call))
	{
		return;
	}

	/* Fast path: single-character lead-in commands */
	if (call->command[0] && prefix_cmds[call->command[0] & 0xff])
	{
		process_cmdent(prefix_cmds[call->command[0] & 0xff], NULL, player, call->cause, call->interactive, call->command, call->command, call->args, call->nargs);
		return;
	}

	if (try_home(call) || try_exits(call) || try_builtin(call) || try_evaluated(call))
	{
		return;
	}

	/* If we still didn't find anything, tell how to get help. */
	notify(player, mushconf.huh_msg);
	log_command(LOG_BADCOMMANDS, "BAD", player, call->command);
}

/**
 * @brief Execute a command, and restore the current command after it.
 *
 * @param player		DBref of player
 * @param cause			DBref of cause
 * @param interactive	Is the command typed by a player?
 * @param command		Command, which may be modified
 * @param args			Arguments
 * @param nargs			Number of arguments
 * @return char*		Copy of the command as it was given, to be freed by the caller
 */
char *process_command(dbref player, dbref cause, int interactive, char *command, char *args[], int nargs)
{
	char *preserve_cmd = NULL, *debug_cmd = mushstate.debug_cmd, *curr_cmd = mushstate.curr_cmd;

	if (!command)
	{
		log_write_raw(1, "ABORT! command_core.c, null command in process_command().\n");
		abort();
	}

	preserve_cmd = XMALLOC(LBUF_SIZE, "preserve_cmd");
	XSTRCPY(preserve_cmd, skip_whitespace(command));

	if (mushstate.cmd_invk_ctr != mushconf.cmd_invk_lim)
	{
		mushstate.cmd_invk_ctr++;
		mushstate.debug_cmd = (char *)"< process_command >";
		execute_command(&(COMMAND_CALL){player, cause, interactive, command, preserve_cmd, args, nargs});
		mushstate.debug_cmd = debug_cmd;
		mushstate.curr_cmd = curr_cmd;
	}

	return preserve_cmd;
}

void process_cmdline(dbref player, dbref cause, char *cmdline, char *args[], int nargs, BQUE *qent)
{
	char *cmdsave = NULL, *save_poutnew = NULL, *save_poutbufc = NULL, *save_pout = NULL;
	char *cp = NULL, *log_cmdbuf = NULL, *pname = NULL, *lname = NULL;
	int save_inpipe = 0, numpipes = 0, used_time = 0;
	dbref save_poutobj = NOTHING, save_enactor = NOTHING, save_player = NOTHING;
	struct timeval begin_time, end_time, obj_time;
	struct rusage b_usage, e_usage;

	if (mushstate.cmd_nest_lev == mushconf.cmd_nest_lim)
	{
		return;
	}

	mushstate.cmd_nest_lev++;
	cmdsave = mushstate.debug_cmd;
	save_enactor = mushstate.curr_enactor;
	save_player = mushstate.curr_player;
	mushstate.curr_enactor = cause;
	mushstate.curr_player = player;
	save_inpipe = mushstate.inpipe;
	save_poutobj = mushstate.poutobj;
	save_poutnew = mushstate.poutnew;
	save_poutbufc = mushstate.poutbufc;
	save_pout = mushstate.pout;
	mushstate.break_called = 0;

	while (cmdline && (!qent || qent == mushstate.qfirst) && !mushstate.break_called)
	{
		cp = parse_to(&cmdline, ';', 0);

		if (cp && *cp)
		{
			numpipes = 0;
			/* Scan consecutive pipes for this segment */
			while (cmdline && (*cmdline == '|') && (!qent || qent == mushstate.qfirst) && (numpipes < mushconf.ntfy_nest_lim))
			{
				cmdline++;
				numpipes++;
				mushstate.inpipe = 1;
				mushstate.poutnew = XMALLOC(LBUF_SIZE, "mushstate.poutnew");
				mushstate.poutbufc = mushstate.poutnew;
				mushstate.poutobj = player;
				mushstate.debug_cmd = cp;
				log_cmdbuf = process_command(player, cause, 0, cp, args, nargs);
				XFREE(log_cmdbuf);

				if (mushstate.pout && mushstate.pout != save_pout)
				{
					XFREE(mushstate.pout);
				}

				*mushstate.poutbufc = '\0';
				mushstate.pout = mushstate.poutnew;
				cp = parse_to(&cmdline, ';', 0);
			}

			mushstate.inpipe = save_inpipe;
			mushstate.poutnew = save_poutnew;
			mushstate.poutbufc = save_poutbufc;
			mushstate.poutobj = save_poutobj;
			mushstate.debug_cmd = cp;
			if (qent && qent != mushstate.qfirst)
			{
				if (mushstate.pout && mushstate.pout != save_pout)
				{
					XFREE(mushstate.pout);
					mushstate.pout = save_pout;
				}
				break;
			}

			if (mushconf.lag_check)
			{
				gettimeofday(&begin_time, NULL);
				if (mushconf.lag_check_cpu)
				{
					getrusage(RUSAGE_SELF, &b_usage);
				}
			}

			log_cmdbuf = process_command(player, cause, 0, cp, args, nargs);

			if (mushstate.pout && mushstate.pout != save_pout)
			{
				XFREE(mushstate.pout);
				mushstate.pout = save_pout;
			}

			save_poutbufc = mushstate.poutbufc;

			if (mushconf.lag_check)
			{
				gettimeofday(&end_time, NULL);
				if (mushconf.lag_check_cpu)
				{
					getrusage(RUSAGE_SELF, &e_usage);
				}
				used_time = msec_diff(end_time, begin_time);
				if ((used_time / 1000) >= mushconf.max_cmdsecs)
				{
					pname = log_getname(player);
					if ((mushconf.log_info & LOGOPT_LOC) && Has_location(player))
					{
						lname = log_getname(Location(player));
						log_write(LOG_PROBLEMS, "CMD", "CPU", "%s in %s queued command taking %.2f secs (enactor #%d): %s", pname, lname, (double)(used_time / 1000), mushstate.qfirst->cause, log_cmdbuf);
						XFREE(lname);
					}
					else
					{
						log_write(LOG_PROBLEMS, "CMD", "CPU", "%s queued command taking %.2f secs (enactor #%d): %s", pname, (double)(used_time / 1000), mushstate.qfirst->cause, log_cmdbuf);
					}
					XFREE(pname);
				}
				if (mushconf.lag_check_clk)
				{
					obj_time = Time_Used(player);
					if (mushconf.lag_check_cpu)
					{
						obj_time.tv_usec += e_usage.ru_utime.tv_usec;
						obj_time.tv_sec += e_usage.ru_utime.tv_sec - b_usage.ru_utime.tv_sec;
					}
					else
					{
						obj_time.tv_usec += end_time.tv_usec - begin_time.tv_usec;
						obj_time.tv_sec += end_time.tv_sec - begin_time.tv_sec;
					}
					if (obj_time.tv_usec < 0)
					{
						obj_time.tv_usec += 1000000;
						obj_time.tv_sec--;
					}
					else if (obj_time.tv_usec >= 1000000)
					{
						obj_time.tv_sec += obj_time.tv_usec / 1000000;
						obj_time.tv_usec = obj_time.tv_usec % 1000000;
					}
					db[player].cpu_time_used.tv_sec = obj_time.tv_sec;
					db[player].cpu_time_used.tv_usec = obj_time.tv_usec;
				}
			}

			XFREE(log_cmdbuf);
		}
	}

	mushstate.debug_cmd = cmdsave;
	mushstate.curr_enactor = save_enactor;
	mushstate.curr_player = save_player;
	mushstate.cmd_nest_lev--;
}

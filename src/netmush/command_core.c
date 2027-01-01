/**
 * @file command_core.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Command initialization, parsing, dispatch, and execution engine
 * @ingroup command
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 * This module handles the core command execution pipeline: table initialization,
 * argument parsing, call sequence dispatch, and hook invocation. It contains no
 * permission-related functions (see command_access.c) or administrative reporting
 * (see command_list_settings.c).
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

static void process_cmdent(CMDENT *cmdp, char *switchp, dbref player, dbref cause, bool interactive, char *arg, char *unp_command, char *cargs[], int ncargs);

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
		cp->override = NULL;
		cp->extend = NULL;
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
 * @brief Tell if an attribute still belongs to a command made by \@addcommand.
 *
 * The softcode of a command may delete the command itself.
 *
 * @param name  Name
 * @param thing Object
 * @param atr   Attribute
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

/**
 * @brief A command being run by process_cmdent()
 */
typedef struct cmdrun
{
	CMDENT *cmdp;	   /*!< Command; the softcode of an added command may free it */
	char *switchp;	   /*!< Switches, or NULL */
	dbref player;	   /*!< Who runs the command */
	dbref cause;	   /*!< Who caused it */
	bool interactive;  /*!< Typed by a player, not run by a queue */
	char *arg;		   /*!< Text of the arguments, modified by the parser */
	char *unp_command; /*!< Command as it was entered */
	char **cargs;	   /*!< %0 to %9 */
	int ncargs;		   /*!< Number of cargs */
	int key;		   /*!< Switches and flags given to the handler */
	int interp;		   /*!< How the arguments are evaluated, EV_* */
} CMDRUN;

/**
 * @brief Tell the player why they cannot run this command, if this is the case.
 */
static bool cmdent_allowed(const CMDRUN *run)
{
	CMDENT *cmdp = run->cmdp; /* Used by the macros below */
	dbref player = run->player;

	if (Invalid_Objtype(player))
	{
		notify(player, "Command incompatible with invoker type.");
		return false;
	}

	if (!check_cmd_access(player, cmdp, run->cargs, run->ncargs))
	{
		notify(player, NOPERM_MESSAGE);
		return false;
	}

	if (!Builder(player) && Protect(CA_GBL_BUILD) && !(mushconf.control_flags & CF_BUILD))
	{
		notify(player, "Sorry, building is not allowed now.");
		return false;
	}

	if (Protect(CA_GBL_INTERP) && !(mushconf.control_flags & CF_INTERP))
	{
		notify(player, "Sorry, queueing and triggering are not allowed now.");
		return false;
	}

	return true;
}

/**
 * @brief Read the switches of a command into run->key.
 *
 * @return false if a switch is refused: the player was told
 */
static bool cmdent_switches(CMDRUN *run)
{
	CMDENT *cmdp = run->cmdp;
	bool exclusive = (cmdp->extra & SW_GOT_UNIQUE) != 0; /* Seen a switch that cannot be combined */

	run->key = cmdp->extra & ~(SW_MULTIPLE | SW_GOT_UNIQUE);

	if (!run->switchp)
	{
		return true;
	}

	if (!cmdp->switches)
	{
		if (cmdp->callseq & CS_ADDED)
		{
			return true; /* The softcode will read them */
		}

		notify_check(run->player, run->player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Command %s does not take switches.", cmdp->cmdname);
		return false;
	}

	for (char *next = NULL, *name = run->switchp; name; name = next)
	{
		next = strchr(name, '/');

		if (next)
		{
			*next++ = '\0';
		}

		int xkey = search_nametab(run->player, cmdp->switches, name);

		if (xkey == -1)
		{
			notify_check(run->player, run->player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Unrecognized switch '%s' for command '%s'.", name, cmdp->cmdname);
			return false;
		}

		if (xkey == -2)
		{
			notify(run->player, NOPERM_MESSAGE);
			return false;
		}

		if (!(xkey & SW_MULTIPLE))
		{
			if (exclusive)
			{
				notify(run->player, "Illegal combination of switches.");
				return false;
			}

			exclusive = true;
		}

		run->key |= xkey & ~SW_MULTIPLE;
	}

	return true;
}

/**
 * @brief Choose how the arguments are evaluated: the EV_* flags of run->interp.
 *
 * Without a flag of the command, they are evaluated only when the command does
 * not come directly from a player.
 */
static void cmdent_interp(CMDRUN *run)
{
	int callseq = run->cmdp->callseq;

	if ((callseq & CS_INTERP) && (run->key & SW_NOEVAL))
	{
		run->interp = EV_STRIP;
		run->key &= ~SW_NOEVAL; /* Not for the handler */
	}
	else if ((callseq & CS_INTERP) || (!(callseq & CS_NOINTERP) && !run->interactive))
	{
		run->interp = EV_EVAL | EV_STRIP;
	}
	else if (callseq & CS_INTERP_RAW)
	{
		run->interp = EV_EVAL;
	}
	else if (callseq & CS_STRIP)
	{
		run->interp = EV_STRIP;
	}
	else if (callseq & CS_STRIP_AROUND)
	{
		run->interp = EV_STRIP_AROUND;
	}
	else
	{
		run->interp = 0;
	}
}

/**
 * @brief Evaluate an argument of a command.
 *
 * @param run   Command that runs
 * @param text  Text
 * @param flags EV_*
 * @return Result, to be freed by the caller
 */
static char *cmdent_eval(const CMDRUN *run, char *text, int flags)
{
	char *result = XTEXT(LBUF_SIZE, "result"), *bp = result;

	eval_expression_string(result, &bp, run->player, run->cause, run->cause, flags | EV_FCHECK | EV_TOP, &text, run->cargs, run->ncargs);
	return result;
}

/**
 * @brief Build the text that the patterns of an added command are compared to:
 *        full name of the command, switches and arguments.
 *
 * @return Text, to be freed by the caller
 */
static char *added_command_text(const CMDRUN *run)
{
	bool leadin = (run->cmdp->callseq & CS_LEADIN) != 0;
	char *text = XTEXT(LBUF_SIZE, "text"), *bp = text;
	const char *args = run->unp_command + (leadin ? 1 : strcspn(run->unp_command, " "));

	const char *name = (leadin && !*args) ? run->unp_command : run->cmdp->cmdname;

	XSAFELBSTR(name, text, &bp);

	if (run->switchp)
	{
		XSAFELBCHR('/', text, &bp);
		XSAFELBSTR(run->switchp, text, &bp);
	}

	if (*args)
	{
		if (!leadin)
		{
			XSAFELBCHR(' ', text, &bp);
			args++;
		}

		XSAFELBSTR(args, text, &bp);
	}

	*bp = '\0';
	return text;
}

/**
 * @brief Cut the attribute of an added command, "$pattern:action", in two texts.
 *
 * @param text Attribute: ends after the pattern when this returns
 * @return Action, or NULL if the attribute is not a command: it was changed or removed
 */
static char *added_command_action(char *text)
{
	char *s;

	/* The pattern ends at the first ':' without a backslash */
	for (s = text + (*text ? 1 : 0); *s && ((*s != ':') || (*(s - 1) == '\\')); s++)
		;

	if (!*s)
	{
		return NULL;
	}

	*s = '\0';
	return s + 1;
}

/**
 * @brief Run the action of an added command, if its pattern matches the text.
 *
 * @param player   Who typed the command
 * @param thing	   Object that has the attribute
 * @param as_actor Run the action as the player, not as the object
 * @param pattern  Pattern, without the '$'
 * @param aflags   Flags of the attribute
 * @param action   Commands to run
 * @param text	   Text to compare to the pattern
 * @return true if the action was run
 */
static bool added_command_run(dbref player, dbref thing, bool as_actor, char *pattern, int aflags, char *action, char *text)
{
	bool matched, allowed;
	char *args[NUM_ENV_VARS];

	if (aflags & AF_REGEXP)
	{
		matched = regexp_match(pattern, text, (aflags & AF_CASE) ? 0 : PCRE2_CASELESS, args, NUM_ENV_VARS);
	}
	else
	{
		matched = wild(pattern, text, args, NUM_ENV_VARS);
	}

	if (!matched)
	{
		return false;
	}

	allowed = !mushconf.addcmd_obey_uselocks || could_doit(player, thing, A_LUSE);

	if (allowed)
	{
		process_cmdline((!as_actor || God(player)) ? thing : player, player, action, args, NUM_ENV_VARS, NULL);
	}

	for (int i = 0; i < NUM_ENV_VARS; i++)
	{
		XFREE(args[i]);
	}

	return allowed;
}

/**
 * @brief Tell the player that no attribute of an added command matches, and log it.
 */
static void added_command_unknown(dbref player, const char *text)
{
	char *pname = log_getname(player);

	notify(player, mushconf.huh_msg);

	if ((mushconf.log_info & LOGOPT_LOC) && Has_location(player))
	{
		char *lname = log_getname(Location(player));

		log_write(LOG_BADCOMMANDS, "CMD", "BAD", "%s in %s entered: %s", pname, lname, text);
		XFREE(lname);
	}
	else
	{
		log_write(LOG_BADCOMMANDS, "CMD", "BAD", "%s entered: %s", pname, text);
	}

	XFREE(pname);
}

/**
 * @brief Run a command made by \@addcommand: every attribute that matches.
 *
 * The softcode may delete the command: once it has run, only the copies made
 * here can be read, not run->cmdp.
 */
static void cmdent_added(const CMDRUN *run)
{
	GDATA *preserve = save_global_regs("process_cmdent_added");
	char *text = added_command_text(run);
	char *cmdname = XSTRDUP(run->cmdp->cmdname, "cmdname");
	bool as_actor = (run->cmdp->callseq & CS_ACTOR) != 0, stop = false;
	int nadded = 0, nrun = 0;

	for (ADDENT *add = (ADDENT *)run->cmdp->info.added; add != NULL; add = add->next)
	{
		nadded++;
	}

	ADDENT *added = XCALLOC(nadded + 1, sizeof(ADDENT), "added");

	nadded = 0;

	for (ADDENT *add = (ADDENT *)run->cmdp->info.added; add != NULL; add = add->next)
	{
		added[nadded++] = *add;
	}

	for (int n = 0; (n < nadded) && !stop; n++)
	{
		dbref thing = added[n].thing, aowner = NOTHING;
		int aflags = 0, alen = 0;

		/* The softcode of an attribute before this one may have deleted it, and its object may be gone */
		if (((n > 0) && !added_command_has(cmdname, thing, added[n].atr)) || !same_object(thing, added[n].created))
		{
			continue;
		}

		char *buff = atr_get(thing, added[n].atr, &aowner, &aflags, &alen);
		char *action = added_command_action(buff);

		if (action)
		{
			if (added_command_run(run->player, thing, as_actor, buff + 1, aflags, action, text))
			{
				nrun++;
			}

			stop = nrun && mushconf.addcmd_obey_stop && Stop_Match(thing);
		}

		XFREE(buff);
	}

	if (!nrun && !mushconf.addcmd_match_blindly)
	{
		added_command_unknown(run->player, text);
	}

	XFREE(added);
	XFREE(cmdname);
	XFREE(text);
	restore_global_regs("process_cmdent", preserve);
}

/**
 * @brief Run a command that takes one argument.
 */
static void cmdent_one_arg(CMDRUN *run)
{
	CMDENT *cmdp = run->cmdp;
	bool evaluated = (run->interp & EV_EVAL) && !(cmdp->callseq & CS_ADDED);
	char *arg;

	if (cmdp->callseq & CS_UNPARSE)
	{
		((handler_cs_one_args_unparse_t)cmdp->info.handler)(run->player, run->unp_command);
		return;
	}

	/* For an added command too: this may strip the spaces of unp_command, which is often the same text */
	arg = evaluated ? cmdent_eval(run, run->arg, run->interp) : parse_to(&run->arg, '\0', run->interp | EV_TOP);

	if (cmdp->callseq & CS_CMDARG)
	{
		((handler_cs_one_args_cmdargs_t)cmdp->info.handler)(run->player, run->cause, run->key, arg, run->cargs, run->ncargs);
	}
	else if (cmdp->callseq & CS_ADDED)
	{
		cmdent_added(run);
	}
	else
	{
		((handler_cs_one_args_t)cmdp->info.handler)(run->player, run->cause, run->key, arg);
	}

	if (evaluated)
	{
		XFREE(arg);
	}
}

/**
 * @brief Run a command that takes a list after the '='.
 *
 * @param run	Command; run->arg is the text of the list
 * @param first Argument before the '='
 */
static void cmdent_arg_list(CMDRUN *run, char *first)
{
	CMDENT *cmdp = run->cmdp;
	char *args[mushconf.max_command_args];
	int nargs = 0;

	parse_arglist(run->player, run->cause, run->cause, run->arg, '\0', run->interp | EV_STRIP_LS | EV_STRIP_TS, args, mushconf.max_command_args, run->cargs, run->ncargs);

	while ((nargs < mushconf.max_command_args) && args[nargs])
	{
		nargs++;
	}

	if (cmdp->callseq & CS_CMDARG)
	{
		((handler_cs_two_args_cmdargs_argv_t)cmdp->info.handler)(run->player, run->cause, run->key, first, args, nargs, run->cargs, run->ncargs);
	}
	else
	{
		((handler_cs_two_args_argv_t)cmdp->info.handler)(run->player, run->cause, run->key, first, args, nargs);
	}

	for (int i = 0; i < nargs; i++)
	{
		XFREE(args[i]);
	}
}

/**
 * @brief Run a command that takes one text after the '='.
 *
 * @param run	Command; run->arg is the text after the '='
 * @param first Argument before the '='
 */
static void cmdent_second_arg(CMDRUN *run, char *first)
{
	CMDENT *cmdp = run->cmdp;
	char *second;

	if (run->interp & EV_EVAL)
	{
		second = cmdent_eval(run, run->arg, run->interp);
	}
	else if (cmdp->callseq & CS_UNPARSE)
	{
		second = parse_to(&run->arg, '\0', run->interp | EV_TOP | EV_NO_COMPRESS);
	}
	else
	{
		second = parse_to(&run->arg, '\0', run->interp | EV_STRIP_LS | EV_STRIP_TS | EV_TOP);
	}

	if (cmdp->callseq & CS_CMDARG)
	{
		((handler_cs_two_args_cmdargs_t)cmdp->info.handler)(run->player, run->cause, run->key, first, second, run->cargs, run->ncargs);
	}
	else
	{
		((handler_cs_two_args_t)cmdp->info.handler)(run->player, run->cause, run->key, first, second);
	}

	if (run->interp & EV_EVAL)
	{
		XFREE(second);
	}
}

/**
 * @brief Run a command that takes two arguments, separated by '='.
 */
static void cmdent_two_args(CMDRUN *run)
{
	char empty[1] = "";
	char *text = parse_to(&run->arg, '=', EV_STRIP_TS);

	if (!run->arg && (run->cmdp->callseq & CS_ASKS))
	{
		run->key |= KEY_ASKS;
	}

	if (!run->arg || !*run->arg)
	{
		run->arg = empty;
	}

	char *first = cmdent_eval(run, text, EV_STRIP | EV_EVAL);

	if (run->cmdp->callseq & CS_ARGV)
	{
		cmdent_arg_list(run, first);
	}
	else
	{
		cmdent_second_arg(run, first);
	}

	XFREE(first);
}

/**
 * @brief Evaluate what the pattern of a hook found, as the arguments of the command would be
 *
 * @param data The command, a CMDRUN
 * @param args What each wildcard found, which is replaced by its value
 */
static void hook_evaluate(void *data, char *args[])
{
	const CMDRUN *run = data;

	for (int i = 0; (i < NUM_ENV_VARS) && (run->interp & EV_EVAL); i++)
	{
		if (args[i])
		{
			char *value = cmdent_eval(run, args[i], run->interp);

			XFREE(args[i]);
			args[i] = value;
		}
	}
}

/**
 * @brief Try the $-command of a hook in place of a command
 *
 * The pattern is compared to the command as it was typed, and only what it found is evaluated: when
 * it does not match, the command evaluates its arguments, and nothing runs twice. The object of the
 * hook has the original command: its $-command can use it.
 *
 * @param run Command, before its arguments are evaluated
 * @param hook Hook, or NULL
 * @param text Command with its full name, its switches and its arguments
 * @return true if the $-command took the place of the command
 */
static bool cmdent_hook(const CMDRUN *run, const HOOKENT *hook, char *text)
{
	if (!hook || !same_object(hook->thing, hook->created) || (hook->thing == run->player))
	{
		return false;
	}

	CMDRUN copy = *run;
	copy.key = 0;

	/* The switches are not read yet: the one that prevents the evaluation counts here too */
	if (run->switchp && run->cmdp->switches)
	{
		char *names = XSTRDUP(run->switchp, "names"), *next = NULL;

		for (char *name = strtok_r(names, "/", &next); name; name = strtok_r(NULL, "/", &next))
		{
			const int key = search_nametab(run->player, run->cmdp->switches, name);

			copy.key |= (key >= 0) ? (key & SW_NOEVAL) : 0;
		}

		XFREE(names);
	}

	cmdent_interp(&copy);

	const MATCHHOOK match = {hook->atr, hook->now, hook_evaluate, &copy};

	return atr_match_hook(hook->thing, run->player, text, &match);
}

/** @brief Is there a switch that this command does not have? */
static bool cmdent_unknown_switch(const CMDRUN *run)
{
	bool unknown = false;

	if (run->switchp)
	{
		char *names = XSTRDUP(run->switchp, "names"), *next = NULL;

		for (char *name = strtok_r(names, "/", &next); name && !unknown; name = strtok_r(NULL, "/", &next))
		{
			unknown = !run->cmdp->switches || (search_nametab(run->player, run->cmdp->switches, name) == -1);
		}

		XFREE(names);
	}

	return unknown;
}

/** @brief The command that a character replaces: a hook of 'say' is also for "text */
static const char *leadin_name(const CMDRUN *run)
{
	switch (*run->cmdp->cmdname)
	{
	case '"':
		return "say";

	case ':':
		return (run->unp_command[0] && run->unp_command[1] == ' ') ? "pose/nospace" : "pose";

	case ';':
		return "pose/nospace";

	case '\\':
		return "@emit";

	default:
		return NULL;
	}
}

/**
 * @brief Try the hooks that take the place of a command: \@hook/override and \@hook/extend
 *
 * @return true if a $-command ran: there is nothing more to do
 */
static bool cmdent_replaced(const CMDRUN *run)
{
	const CMDENT *cmdp = run->cmdp;
	char *text = NULL;
	bool replaced = false;

	if (cmdp->override || (cmdp->extend && cmdent_unknown_switch(run)))
	{
		const HOOKENT *extend = cmdent_unknown_switch(run) ? cmdp->extend : NULL;

		text = added_command_text(run);
		replaced = cmdent_hook(run, cmdp->override, text) || cmdent_hook(run, extend, text);
	}
	else if (cmdp->callseq & CS_LEADIN)
	{
		const char *name = leadin_name(run);
		char word[SBUF_SIZE];

		if (name)
		{
			XSTRCPY(word, name);
			word[strcspn(word, "/")] = '\0';

			const CMDENT *full = (CMDENT *)hashfind(word, &mushstate.command_htab);

			if (full && !(full->callseq & CS_ADDED) && full->override)
			{
				text = XASPRINTF("text", "%s %s", name, skip_whitespace(run->unp_command + 1));
				replaced = cmdent_hook(run, full->override, text);
			}
		}
	}

	XFREE(text);
	return replaced;
}

/**
 * @brief Check the permissions of a command, read its switches and its arguments, run it, and its hooks
 *
 * @param cmdp        Command
 * @param switchp     Switches, or NULL
 * @param player      Object that runs it
 * @param cause       Object that started everything
 * @param interactive Typed by a player, not from the queue
 * @param arg         Text after the command
 * @param unp_command Whole line, before it was evaluated
 * @param cargs       `%0` to `%9`
 * @param ncargs      How many
 */
static void process_cmdent(CMDENT *cmdp, char *switchp, dbref player, dbref cause, bool interactive, char *arg, char *unp_command, char *cargs[], int ncargs)
{
	CMDRUN run = {cmdp, switchp, player, cause, interactive, arg, unp_command, cargs, ncargs, 0, 0};
	bool added = (cmdp->callseq & CS_ADDED) != 0; /* Has no hooks, and may be freed when it returns */

	/* Validate argument count to prevent buffer overflow attacks */
	if (ncargs < 0 || ncargs > NUM_ENV_VARS)
	{
		return;
	}

	if (!cmdent_allowed(&run) || (!added && cmdent_replaced(&run)) || !cmdent_switches(&run))
	{
		return;
	}

	if (!added && cmdp->pre_hook)
	{
		process_hook(cmdp->pre_hook, cmdp->callseq & (CS_PRESERVE | CS_PRIVATE), player, cause, cargs, ncargs);
	}

	cmdent_interp(&run);

	switch (cmdp->callseq & CS_NARG_MASK)
	{
	case CS_NO_ARGS:
		((handler_cs_no_args_t)cmdp->info.handler)(player, cause, run.key);
		break;

	case CS_ONE_ARG:
		cmdent_one_arg(&run);
		break;

	case CS_TWO_ARG:
		cmdent_two_args(&run);
		break;
	}

	if (!added && cmdp->post_hook)
	{
		process_hook(cmdp->post_hook, cmdp->callseq & (CS_PRESERVE | CS_PRIVATE), player, cause, cargs, ncargs);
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
	if (!(mushconf.log_options & key))
	{
		return;
	}

	char *pname = log_getname(player);
	char *text = log_command_text(command);

	if ((mushconf.log_info & LOGOPT_LOC) && Has_location(player))
	{
		char *lname = log_getname(Location(player));

		log_write(key, "CMD", type, "%s in %s entered: %s", pname, lname, text);
		XFREE(lname);
	}
	else
	{
		log_write(key, "CMD", type, "%s entered: %s", pname, text);
	}

	XFREE(text);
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
 * @brief Try the \@hook/override of a command that moves, when an exit or an alias replaces its name
 *
 * @param call Command being executed
 * @param cmdp Command: goto, enter or leave
 * @param where What comes after its name, or NULL
 * @return true if a $-command took its place
 */
static bool run_override(const COMMAND_CALL *call, CMDENT *cmdp, const char *where)
{
	if ((cmdp->callseq & CS_ADDED) || !cmdp->override)
	{
		return false;
	}

	const CMDRUN run = {cmdp, NULL, call->player, call->cause, call->interactive, NULL, NULL, call->args, call->nargs, 0, 0};
	char *text = XASPRINTF("text", "%s%s%s", cmdp->cmdname, where ? " " : "", where ? where : "");
	const bool replaced = cmdent_hook(&run, cmdp->override, text);

	XFREE(text);
	return replaced;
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
			char *buf = XTEXT(LBUF_SIZE, "buf"), *bp = buf;

			XSAFELBSTR(cmdp->cmdname, buf, &bp);
			XSAFELBCHR(' ', buf, &bp);
			XSAFELBSTR(call->command, buf, &bp);
			*bp = '\0';
			process_cmdent(cmdp, NULL, call->player, call->cause, call->interactive, call->command, buf, call->args, call->nargs);
			XFREE(buf);
		}
	}
	else if (!run_override(call, goto_cmdp, call->command))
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
		if (!run_override(call, leave_cmdp, NULL))
		{
			run_hook(call, leave_cmdp, leave_cmdp->pre_hook);
			do_leave(player, player, 0);
			run_hook(call, leave_cmdp, leave_cmdp->post_hook);
		}

		return true;
	}

	if (check_cmd_access(player, enter_cmdp, call->args, call->nargs))
	{
		for (dbref thing = Contents(Location(player)); (thing != NOTHING) && (Next(thing) != thing); thing = Next(thing))
		{
			if (is_alias(thing, A_EALIAS, text))
			{
				char number[SBUF_SIZE];

				XSPRINTF(number, "#%d", thing);

				if (!run_override(call, enter_cmdp, number))
				{
					run_hook(call, enter_cmdp, enter_cmdp->pre_hook);
					do_enter_internal(player, thing, 0);
					run_hook(call, enter_cmdp, enter_cmdp->post_hook);
				}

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
	char *text = XTEXT(LBUF_SIZE, "text"), *bp = text;
	char *command = XTEXT(LBUF_SIZE, "command"), *str = command;
	bool found = false;

	XSTRCPY(command, call->command);
	eval_expression_string(text, &bp, call->player, call->cause, call->cause, EV_EVAL | EV_FCHECK | EV_STRIP | EV_TOP, &str, call->args, call->nargs);
	XFREE(command);
	found = try_move_aliases(call, text) || try_softcode(call, text) || try_modules_no_match(call, text);
	XFREE(text);
	return found;
}

/** Limits that a command has for itself */
typedef struct command_limits
{
	int func_nest_lev;
	int func_invk_ctr;
	int f_limitmask;
	int ntfy_nest_lev;
	int lock_nest_lev;
} COMMAND_LIMITS;

/**
 * @brief Reset the limits of recursion, for a new command
 *
 * The CPU time goes on: a command can run many others, with \@dolist/now or force(), and the whole game
 * waits for all of them. start_cpu_limit() is called where a line, or an entry of the queue, begins.
 * The time that sql() waited starts again, except for a command that a function or a lock runs.
 *
 * @return Limits of the command in progress, for restore_limits()
 */
static COMMAND_LIMITS reset_limits(void)
{
	const COMMAND_LIMITS before = {mushstate.func_nest_lev, mushstate.func_invk_ctr, mushstate.f_limitmask, mushstate.ntfy_nest_lev, mushstate.lock_nest_lev};

	if (before.func_nest_lev <= 0 && before.lock_nest_lev <= 0)
	{
		mushstate.slave_waited = 0;
	}

	mushstate.func_nest_lev = 0;
	mushstate.func_invk_ctr = 0;
	mushstate.f_limitmask = 0;
	mushstate.ntfy_nest_lev = 0;
	mushstate.lock_nest_lev = 0;
	return before;
}

/** @brief Give back its limits to the command in progress. Without this, its recursion has no end */
static void restore_limits(const COMMAND_LIMITS *before)
{
	mushstate.func_nest_lev = before->func_nest_lev;
	mushstate.func_invk_ctr = before->func_invk_ctr;
	mushstate.f_limitmask = before->f_limitmask;
	mushstate.ntfy_nest_lev = before->ntfy_nest_lev;
	mushstate.lock_nest_lev = before->lock_nest_lev;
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

	if (call->interactive)
	{
		suggest_command(player, call->command);
	}

	log_command(LOG_BADCOMMANDS, "BAD", player, call->command);
}

/** What the server did before a command */
typedef struct
{
	double seconds; /*!< Time of the processor */
	unsigned long functions;
	unsigned long reads;
} COST;

/* What to show of a command */
#define COST_TEXT 60

/** @brief What the server did until now */
static COST cost_now(void)
{
	struct timespec now = {0};

	clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &now);
	return (COST){(double)now.tv_sec + (double)now.tv_nsec / 1e9, mushstate.total_functions, mushstate.total_reads};
}

/**
 * @brief Tell what a command cost, to whom receives the trace of this object
 *
 * @param player  Object with the flag COST
 * @param command Command
 * @param before  cost_now() before the command
 */
static void show_cost(dbref player, const char *command, const COST *before)
{
	const COST after = cost_now();

	/* The command could destroy it */
	if (!Good_obj(player) || Going(player))
	{
		return;
	}

	const dbref target = trace_target(player);
	const int in_pipe = mushstate.inpipe;
	char *text = ansi_strip_ansi(command);
	/* A player can type a password */
	size_t size = isPlayer(player) ? strcspn(text, " ") : strlen(text);
	const char *more = "";

	if (size > COST_TEXT)
	{
		size = COST_TEXT;
		more = "...";

		while (size && ((unsigned char)text[size] & 0xC0) == 0x80)
		{
			size--;
		}
	}

	/* This is not for the next command of the pipe */
	mushstate.inpipe = 0;
	notify_check(target, target, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%s(#%d)} %.*s%s: %.2f ms, %lu functions, %lu attributes read", Name(player), player, (int)size, text, more,
				 (after.seconds - before->seconds) * 1000, after.functions - before->functions, after.reads - before->reads);
	mushstate.inpipe = in_pipe;
	XFREE(text);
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

	preserve_cmd = XTEXT(LBUF_SIZE, "preserve_cmd");
	XSTRCPY(preserve_cmd, skip_whitespace(command));

	if (mushstate.cmd_invk_ctr != mushconf.cmd_invk_lim)
	{
		mushstate.cmd_invk_ctr++;
		mushstate.debug_cmd = (char *)"< process_command >";

		const COMMAND_LIMITS before = reset_limits();
		const bool shows_cost = Good_obj(player) && Show_cost(player);
		const COST cost = shows_cost ? cost_now() : (COST){0};

		execute_command(&(COMMAND_CALL){player, cause, interactive, command, preserve_cmd, args, nargs});

		if (shows_cost)
		{
			show_cost(player, preserve_cmd, &cost);
		}

		restore_limits(&before);
		mushstate.debug_cmd = debug_cmd;
		mushstate.curr_cmd = curr_cmd;
	}

	return preserve_cmd;
}

/**
 * @brief Run a list of commands separated by semicolons or pipes
 *
 * @param player  Object that runs them
 * @param cause   Object that started everything
 * @param cmdline Commands
 * @param args    `%0` to `%9`
 * @param nargs   How many
 * @param qent    Entry of the queue that runs, or NULL
 */
void process_cmdline(dbref player, dbref cause, char *cmdline, char *args[], int nargs, BQUE *qent)
{
	char *cmdsave = NULL, *save_poutnew = NULL, *save_poutbufc = NULL, *save_pout = NULL;
	char *cp = NULL, *log_cmdbuf = NULL, *pname = NULL, *lname = NULL;
	char *actions = NULL, **retry_args = NULL; /* For @retry: the text, which parse_to() cuts, and the new arguments */
	int retry_nargs = 0;
	int save_inpipe = 0, numpipes = 0, used_time = 0;
	dbref save_poutobj = NOTHING, save_enactor = NOTHING, save_player = NOTHING;
	struct timeval begin_time, end_time, obj_time;
	struct rusage b_usage, e_usage;

	if (mushstate.cmd_nest_lev == mushconf.cmd_nest_lim || stack_is_full())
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
	mushstate.retry_called = false;
	actions = cmdline ? XSTRDUP(cmdline, "actions") : NULL;
	char *copy = NULL;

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

			/* The command can change these settings */
			const bool lag_check = mushconf.lag_check, lag_check_cpu = mushconf.lag_check_cpu;

			if (lag_check)
			{
				gettimeofday(&begin_time, NULL);
				if (lag_check_cpu)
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

			if (lag_check)
			{
				gettimeofday(&end_time, NULL);
				if (lag_check_cpu)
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
						log_write(LOG_PROBLEMS, "CMD", "CPU", "%s in %s queued command taking %.2f secs (enactor #%d): %s", pname, lname, used_time / 1000.0, cause, log_cmdbuf);
						XFREE(lname);
					}
					else
					{
						log_write(LOG_PROBLEMS, "CMD", "CPU", "%s queued command taking %.2f secs (enactor #%d): %s", pname, used_time / 1000.0, cause, log_cmdbuf);
					}
					XFREE(pname);
				}
				if (mushconf.lag_check_clk)
				{
					obj_time = Time_Used(player);
					if (lag_check_cpu)
					{
						obj_time.tv_usec += e_usage.ru_utime.tv_usec - b_usage.ru_utime.tv_usec;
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

			if (mushstate.retry_called)
			{
				mushstate.retry_called = false;

				if (mushstate.retry_args)
				{
					free_retry_args(retry_args, retry_nargs);
					args = retry_args = mushstate.retry_args;
					nargs = retry_nargs = mushstate.retry_nargs;
					mushstate.retry_args = NULL;
					mushstate.retry_nargs = 0;
				}

				XFREE(copy);
				cmdline = copy = XSTRDUP(actions, "copy");
			}
		}
	}

	XFREE(copy);
	XFREE(actions);
	free_retry_args(retry_args, retry_nargs);
	mushstate.debug_cmd = cmdsave;
	mushstate.curr_enactor = save_enactor;
	mushstate.curr_player = save_player;
	mushstate.cmd_nest_lev--;
}

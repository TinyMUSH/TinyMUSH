/**
 * @file cmd_flow.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Commands that choose, repeat or evaluate others: \@switch, \@end, \@dolist, \@include, \@eval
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

#include <string.h>

/**
 * @brief The command \@switch
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    SWITCH_*
 * @param expr   Text to compare
 * @param args   Patterns and commands, in turn
 * @param nargs  How many
 * @param cargs  `%0` to `%9`
 * @param ncargs How many
 */
void do_switch(dbref player, dbref cause, int key, char *expr, char *args[], int nargs, char *cargs[], int ncargs)
{
	int a, any, now;
	char *buff, *tbuf, *bp, *str, *plain;

	if (!expr || (nargs <= 0))
	{
		return;
	}

	now = key & SWITCH_NOW;
	key &= ~SWITCH_NOW;

	if (key == SWITCH_DEFAULT)
	{
		if (mushconf.switch_df_all)
		{
			key = SWITCH_ANY;
		}
		else
		{
			key = SWITCH_ONE;
		}
	}

	/*
	 * now try a wild card match of buff with stuff in args
	 */
	any = 0;

	/* Only allocate if we have arguments to process */
	if (nargs < 2 || !args[0] || !args[1])
	{
		/* No switch cases, check for default */
		if (nargs > 0 && args[0])
		{
			tbuf = replace_string(SWITCH_VAR, expr, args[0]);

			if (now)
			{
				process_cmdline(player, cause, tbuf, cargs, ncargs, NULL);
			}
			else
			{
				cque_wait_que(player, cause, 0, NOTHING, 0, tbuf, cargs, ncargs, mushstate.rdata);
			}

			XFREE(tbuf);
		}
		return;
	}

	buff = bp = XMALLOC(LBUF_SIZE, "bp");
	plain = ansi_strip_ansi(expr); /* The text decides, not its colors */

	for (a = 0; (a < (nargs - 1)) && args[a] && args[a + 1]; a += 2)
	{
		bp = buff;
		str = args[a];
		eval_expression_string(buff, &bp, player, cause, cause, EV_FCHECK | EV_EVAL | EV_TOP, &str, cargs, ncargs);

		remove_color_codes(buff);

		if (wild_match(buff, plain))
		{
			tbuf = replace_string(SWITCH_VAR, expr, args[a + 1]);

			if (now)
			{
				process_cmdline(player, cause, tbuf, cargs, ncargs, NULL);
			}
			else
			{
				cque_wait_que(player, cause, 0, NOTHING, 0, tbuf, cargs, ncargs, mushstate.rdata);
			}

			XFREE(tbuf);

			if (key == SWITCH_ONE)
			{
				XFREE(plain);
				XFREE(buff);
				return;
			}

			any = 1;
		}
	}

	XFREE(plain);
	XFREE(buff);

	if ((a < nargs) && !any && args[a])
	{
		tbuf = replace_string(SWITCH_VAR, expr, args[a]);

		if (now)
		{
			process_cmdline(player, cause, tbuf, cargs, ncargs, NULL);
		}
		else
		{
			cque_wait_que(player, cause, 0, NOTHING, 0, tbuf, cargs, ncargs, mushstate.rdata);
		}

		XFREE(tbuf);
	}
}

/**
 * @brief Stop processing an action list, based on a conditional
 *
 * @param player  Who does it
 * @param cause   Object that started everything
 * @param key     ENDCMD_*
 * @param condstr Condition, or value
 * @param cmdstr  Commands to run before it stops
 * @param args    `%0` to `%9`
 * @param nargs   How many
 */
void do_end(dbref player, dbref cause, int key, char *condstr, char *cmdstr, char *args[], int nargs)
{
	int k = key & ENDCMD_ASSERT;
	int n = xlate(condstr);

	if ((!k && n) || (k && !n))
	{
		mushstate.break_called = 1;

		if (cmdstr && *cmdstr)
		{
			cque_wait_que(player, cause, 0, NOTHING, 0, cmdstr, args, nargs, mushstate.rdata);
		}
	}
}

/**
 * @brief Free the arguments that \@retry gave to a list of actions
 *
 * @param args  Arguments
 * @param nargs How many
 */
void free_retry_args(char *args[], int nargs)
{
	for (int i = 0; args && i < nargs; i++)
	{
		XFREE(args[i]);
	}

	XFREE(args);
}

/**
 * @brief \@retry \<condition>[=\<arg>,...]: the list of actions in progress starts again if the condition is true
 *
 * process_cmdline() does it, after this command. The arguments replace all those
 * of the list, as with \@include. They are only evaluated when they are needed.
 *
 * @param player    Who does it
 * @param cause     Object that started everything
 * @param key       Switches
 * @param condition Condition
 * @param argv      New arguments
 * @param nargs     How many
 * @param cargs     `%0` to `%9`
 * @param ncargs    How many
 */
void do_retry(dbref player, dbref cause, int key, char *condition, char *argv[], int nargs, char *cargs[], int ncargs)
{
	(void)key;

	/* Typed by a player: there is no list */
	if (!mushstate.cmd_nest_lev || !xlate(condition))
	{
		return;
	}

	free_retry_args(mushstate.retry_args, mushstate.retry_nargs);
	mushstate.retry_args = NULL;
	mushstate.retry_nargs = 0;

	if (nargs > 1 || (nargs == 1 && argv[0] && *argv[0]))
	{
		char **args = XCALLOC(nargs, sizeof(char *), "retry_args");

		for (int i = 0; i < nargs; i++)
		{
			char *bufc = args[i] = XMALLOC(LBUF_SIZE, "retry_args[i]");
			char *text = argv[i];

			if (text)
			{
				eval_expression_string(args[i], &bufc, player, cause, cause, EV_FCHECK | EV_EVAL | EV_TOP, &text, cargs, ncargs);
			}
		}

		mushstate.retry_args = args;
		mushstate.retry_nargs = nargs;
	}

	mushstate.retry_called = true;
}

/**
 * @brief Implement the @@ (comment) command
 *
 * Very cpu-intensive :-) do_eval is similar, except it gets passed on arg.
 */
void do_comment(dbref player, dbref cause, int key)
{
}

/**
 * @brief The command \@eval: it does nothing, its argument was already evaluated
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    Not used
 * @param str    Text
 */
void do_eval(dbref player, dbref cause, int key, char *str)
{
}

/**
 * @brief Run included text
 *
 * This is very similar to a \@trigger/now, except that we only need to be able to read the attr, not control the
 * object, and it uses the original stack by default. If we get passed args, we replace the entirety of the included
 * text, just like a \@trigger/now. Also, unlike a trigger, we remain the thing running the action, and we do not
 * deplete charges.
 *
 * @param player Who does it
 * @param cause  Object that started everything
 * @param key    Switches
 * @param object `<object>/<attribute>`
 * @param argv   Arguments
 * @param nargs  How many
 * @param cargs  `%0` to `%9`
 * @param ncargs How many
 */
void do_include(dbref player, dbref cause, int key, char *object, char *argv[], int nargs, char *cargs[], int ncargs)
{
	dbref thing, aowner;
	int attrib, aflags, alen;
	char *act, *tp;
	char *s;
	/*
	 * Get the attribute. Default to getting it off ourselves.
	 */
	s = XASPRINTF("s", "me/%s", object);

	if (!((parse_attrib(player, object, &thing, &attrib, 0) && (attrib != NOTHING)) || (parse_attrib(player, s, &thing, &attrib, 0) && (attrib != NOTHING))))
	{
		notify_quiet(player, "No match.");
		XFREE(s);
		return;
	}
	XFREE(s);

	act = atr_pget(thing, attrib, &aowner, &aflags, &alen);

	if (!act)
	{
		return;
	}

	if (*act)
	{
		/*
		 * Skip leading $command: or ^monitor:
		 */
		if ((*act == '$') || (*act == '^'))
		{
			for (tp = act + 1; *tp && ((*tp != ':') || (*(tp - 1) == '\\')); tp++)
				;

			if (!*tp)
			{
				tp = act;
			}
			else
			{
				tp++; /* must advance past the ':' */
			}
		}
		else
		{
			tp = act;
		}

		/*
		 * Go do it. Use stack if we have it, otherwise use command stack.
		 * * Note that an empty stack is still one arg but it's empty.
		 */

		if ((nargs > 1) || ((nargs == 1) && *argv[0]))
		{
			process_cmdline(player, cause, tp, argv, nargs, NULL);
		}
		else
		{
			process_cmdline(player, cause, tp, cargs, ncargs, NULL);
		}
	}

	XFREE(act);
}

/**
 * @brief Put a word in the place of each `##` of some commands, then run them
 *
 * Cmds run in low-prio Q after a 1 sec delay for the first one.
 *
 * @param player Who does it
 * @param cause  Object that started everything
 * @param action Commands, with `##`
 * @param argstr What `##` becomes
 * @param cargs  `%0` to `%9`
 * @param ncargs How many
 * @param number What `#@` becomes
 * @param now    Run it now, not from the queue
 */
void bind_and_queue(dbref player, dbref cause, char *action, char *argstr, char *cargs[], int ncargs, int number, int now)
{
	char *command, *command2; /* allocated by replace_string */
	char *s = XASPRINTF("s", "%d", number);
	command = replace_string(BOUND_VAR, argstr, action);
	command2 = replace_string(LISTPLACE_VAR, s, command);
	XFREE(s);

	if (now)
	{
		process_cmdline(player, cause, command2, cargs, ncargs, NULL);
	}
	else
		cque_wait_que(player, cause, 0, NOTHING, 0, command2, cargs, ncargs, mushstate.rdata);

	XFREE(command);
	XFREE(command2);
}

/** @brief Queue a \@notify of the player, after the commands that are already there */
void queue_notify(dbref player, dbref cause, char *cargs[], int ncargs)
{
	char *command = XSTRDUP("@notify me", "command");

	cque_wait_que(player, cause, 0, NOTHING, A_SEMAPHORE, command, cargs, ncargs, mushstate.rdata);
	XFREE(command);
}

/**
 * @brief The command \@dolist: run commands for each word of a list, `@dolist #12 #34=@emit [name(##)]`
 *
 * With /delimit, the first word is the separator of the list. Without it, a space is.
 *
 * @param player  Who does it
 * @param cause   Object that started everything
 * @param key     Switches
 * @param list    Words
 * @param command Commands for each word, with `##` and `#@`
 * @param cargs   `%0` to `%9`
 * @param ncargs  How many
 */
void do_dolist(dbref player, dbref cause, int key, char *list, char *command, char *cargs[], int ncargs)
{
	char *curr, *objstring, delimiter = ' ';
	int number = 0, now;

	if (!list || *list == '\0')
	{
		notify(player, "That's terrific, but what should I do with the list?");
		return;
	}

	curr = list;
	now = key & DOLIST_NOW;

	if (key & DOLIST_DELIMIT)
	{
		char *tempstr;
		tempstr = parse_to(&curr, ' ', EV_STRIP);
		size_t dlen = strlen(tempstr);
		if (dlen != 1)
		{
			notify(player, "The delimiter must be a single character!");
			return;
		}
		delimiter = *tempstr;
	}

	while (curr && *curr)
	{
		while (*curr == delimiter)
		{
			curr++;
		}

		if (*curr)
		{
			number++;
			objstring = parse_to(&curr, delimiter, EV_STRIP);
			bind_and_queue(player, cause, command, objstring, cargs, ncargs, number, now);

			if (now && (key & DOLIST_BREAK) && mushstate.break_called)
			{
				break;
			}
		}
	}

	if (key & DOLIST_NOTIFY)
	{
		queue_notify(player, cause, cargs, ncargs);
	}
}

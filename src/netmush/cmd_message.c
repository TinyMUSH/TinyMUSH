/**
 * @file cmd_message.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Messages that each recipient can have in another form: Pageformat, Chatformat, \@message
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
#include <string.h>

/** What \@message sends: the result of an attribute, for each recipient */
struct message
{
	dbref cause;		  /*!< Who started this */
	dbref object;		  /*!< Object that has the attribute, or NOTHING for each recipient */
	char *name;			  /*!< Name of the attribute */
	const char *standard; /*!< For those without this attribute */
	char **args;		  /*!< Arguments of the attribute */
	int nargs;			  /*!< Number of these arguments */
};

/**
 * @brief Evaluate an attribute that gives the form of a message
 *
 * One message can have many recipients: each evaluation has its own number of functions, so that the
 * attribute of a player cannot spoil the message of the others. The time is for the whole command.
 *
 * @param thing Object that runs the text
 * @param caller Object that asks for it
 * @param cause Who started this
 * @param text Text of the attribute
 * @param args Arguments, which do not change
 * @param nargs Number of arguments
 * @return char* Message, to free, or NULL if the limits stopped the evaluation
 */
static char *message_eval(dbref thing, dbref caller, dbref cause, char *text, char *args[], int nargs)
{
	if (Too_Much_CPU())
	{
		return NULL;
	}

	char *copies[MAX_NFARGS] = {NULL}, *result = XMALLOC(LBUF_SIZE, "result"), *end = result;
	const int calls = mushstate.func_invk_ctr;

	nargs = (nargs > MAX_NFARGS) ? MAX_NFARGS : nargs;

	for (int i = 0; i < nargs; i++)
	{
		copies[i] = XSTRDUP(args[i] ? args[i] : "", "copies");
	}

	GDATA *preserve = save_global_regs("message_eval");
	mushstate.func_invk_ctr = 0;
	eval_expression_string(result, &end, thing, caller, cause, EV_FCHECK | EV_EVAL | EV_TOP, &text, copies, nargs);
	*end = '\0';

	const bool stopped = mushstate.func_invk_ctr >= mushconf.func_invk_lim || Too_Much_CPU();

	mushstate.func_invk_ctr = calls;
	restore_global_regs("message_eval", preserve);

	for (int i = 0; i < nargs; i++)
	{
		XFREE(copies[i]);
	}

	if (stopped)
	{
		XFREE(result);
		return NULL;
	}

	return result;
}

/**
 * @brief The form that somebody wants for a message, from an attribute such as Pageformat
 *
 * These attributes are not of the server: they have no number, and those of a game that comes from
 * TinyMUX or PennMUSH work at once.
 *
 * @param thing Who receives the message, and has the attribute
 * @param speaker Who sends it
 * @param name Name of the attribute
 * @param args Arguments
 * @param nargs Number of arguments
 * @return char* Message, to free. It is empty if the message must not be seen. NULL: send the usual one
 */
char *message_format(dbref thing, dbref speaker, const char *name, char *args[], int nargs)
{
	static bool busy = false; /* A format can send a message, which has another format, and so on */
	char upper[SBUF_SIZE], *result = NULL;
	int aflags = 0, alen = 0;
	dbref aowner = NOTHING;

	if (busy || !Good_obj(thing))
	{
		return NULL;
	}

	XSTRNCPY(upper, name, SBUF_SIZE);
	upper[SBUF_SIZE - 1] = '\0';

	ATTR *attr = atr_str(upper);

	if (!attr)
	{
		return NULL;
	}

	char *text = atr_pget(thing, attr->number, &aowner, &aflags, &alen);

	if (*text)
	{
		busy = true;
		result = message_eval(thing, thing, speaker, text, args, nargs);
		busy = false;
	}

	XFREE(text);
	return result;
}

/**
 * @brief Set Pageformat, Outpageformat or Chatformat: their attributes are not of the server, so they need commands
 *
 * @param player Who does it
 * @param cause  Object that started everything
 * @param key    FORMAT_*
 * @param what   Object, or nothing
 * @param text   Format, or nothing to remove it
 */
void do_message_format(dbref player, dbref cause, int key, char *what, char *text)
{
	char name[SBUF_SIZE];

	XSTRCPY(name, (key == FORMAT_PAGE) ? "PAGEFORMAT" : (key == FORMAT_OUTPAGE) ? "OUTPAGEFORMAT"
																				 : "CHATFORMAT");

	const int number = mkattr(name);

	if (number > 0)
	{
		do_setattr(player, cause, number, what, text);
	}
}

/**
 * @brief Send the message of \@message to one object
 *
 * The attribute runs as in u(): as the object that has it, if the sender can read it.
 *
 * @param message Message
 * @param player Who sends it
 * @param who Recipient
 */
void message_send(const MESSAGE *message, dbref player, dbref who)
{
	const dbref thing = (message->object == NOTHING) ? who : message->object;
	char *result = NULL, name[SBUF_SIZE], self[SBUF_SIZE], *args[MAX_NFARGS];
	int aflags = 0, alen = 0;
	dbref aowner = NOTHING;

	XSTRNCPY(name, message->name, SBUF_SIZE);
	name[SBUF_SIZE - 1] = '\0';

	ATTR *attr = Good_obj(thing) ? atr_str(name) : NULL;

	if (attr)
	{
		char *text = atr_pget(thing, attr->number, &aowner, &aflags, &alen);

		if (*text && See_attr(player, thing, attr, aowner, aflags))
		{
			XSPRINTF(self, "#%d", who);

			for (int i = 0; i < message->nargs; i++)
			{
				args[i] = (message->args[i] && !strcmp(message->args[i], "##")) ? self : message->args[i];
			}

			result = message_eval(thing, player, message->cause, text, args, message->nargs);
		}

		XFREE(text);
	}

	const char *shown = result ? result : message->standard;

	if (shown && *shown && Good_obj(who))
	{
		notify_with_cause(who, player, shown);
	}

	XFREE(result);
}

/**
 * @brief Send the message of \@message to a place and to those who are there
 *
 * @param message Message
 * @param player Who sends it
 * @param place Place
 * @param except Objects that do not receive it
 * @param count Number of these objects
 */
void message_send_inside(const MESSAGE *message, dbref player, dbref place, const dbref *except, int count)
{
	int total = 1, limit = 0;
	dbref who;

	if (!Good_obj(place) || !Has_contents(place))
	{
		return;
	}

	/* The attributes can move somebody: the list comes first */
	for (who = Contents(place); who != NOTHING && Next(who) != who; who = Next(who))
	{
		limit++;
	}

	dbref *all = XCALLOC(limit + 1, sizeof(dbref), "all");
	all[0] = place;

	for (who = Contents(place); who != NOTHING && Next(who) != who && total <= limit; who = Next(who))
	{
		if (Hearer(who))
		{
			all[total++] = who;
		}
	}

	for (int i = 0; i < total; i++)
	{
		bool skip = !Good_obj(all[i]);

		for (int j = 0; j < count && !skip; j++)
		{
			skip = (except[j] == all[i]);
		}

		if (!skip)
		{
			message_send(message, player, all[i]);
		}
	}

	XFREE(all);
}

/**
 * @brief \@message: send to each recipient the result of an attribute
 *
 * @param player Who sends it
 * @param cause Who started this
 * @param key PEMIT_PEMIT, PEMIT_OEMIT, or PEMIT_CONTENTS for places
 * @param list Recipients
 * @param args Usual message, attribute, and arguments of the attribute
 * @param nargs Number of args
 */
void do_message(dbref player, dbref cause, int key, char *list, char *args[], int nargs)
{
	MESSAGE message = {cause, NOTHING, NULL, NULL, NULL, 0};

	if (nargs < 2 || !args[1] || !*args[1])
	{
		notify(player, "Which attribute gives the message?");
		return;
	}

	message.standard = args[0] ? args[0] : "";
	message.name = strchr(args[1], '/');
	message.args = args + 2;
	message.nargs = (nargs - 2 > MAX_NFARGS) ? MAX_NFARGS : nargs - 2;

	if (!message.name)
	{
		message.name = args[1];
	}
	else
	{
		*message.name++ = '\0';

		if (*args[1] && strcmp(args[1], "#-2"))
		{
			init_match(player, args[1], NOTYPE);
			match_everything(MAT_EXIT_PARENTS);

			if ((message.object = noisy_match_result()) == NOTHING)
			{
				return;
			}
		}
	}

	if (key & PEMIT_OEMIT)
	{
		do_oemit_list(player, list, NULL, 0, &message);
	}
	else
	{
		do_pemit_list(player, list, NULL, (key & PEMIT_CONTENTS) != 0, &message);
	}
}

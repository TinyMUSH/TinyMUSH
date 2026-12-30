/**
 * @file object_messages.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Messages and actions of an object: its attributes such as SUCC, OSUCC and ASUCC
 * @ingroup object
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
 * @brief Get the evaluated text string of a master attribute
 *
 * Note that this returns an lbuf, which must be freed by the caller.
 *
 * @param player Who does it
 * @param thing  Object
 * @param what   Attribute
 * @param sargs  Arguments
 * @param nsargs How many
 * @param f_ptr  Gets the flags of the attribute, or NULL
 */
char *master_attr(dbref player, dbref thing, int what, char **sargs, int nsargs, int *f_ptr)
{
	/*
	 * If the attribute exists, evaluate it and return pointer to lbuf.
	 * * If not, return NULL.
	 * * Respect global overrides.
	 * * what is assumed to be more than 0.
	 */
	char *d, *m, *buff, *bp, *str, *tbuf, *tp, *sp, *list, *bb_p, *lp;
	int t, aflags, alen, is_ok, lev;
	dbref aowner, master, parent, obj;
	ATTR *ap;
	GDATA *preserve;

	if (NoDefault(thing))
	{
		master = NOTHING;
	}
	else
	{
		switch (Typeof(thing))
		{
		case TYPE_ROOM:
			master = mushconf.room_defobj;
			break;

		case TYPE_EXIT:
			master = mushconf.exit_defobj;
			break;

		case TYPE_PLAYER:
			master = mushconf.player_defobj;
			break;

		case TYPE_GARBAGE:
			return NULL;
			break; /* NOTREACHED */

		default:
			master = mushconf.thing_defobj;
		}

		if (master == thing)
		{
			master = NOTHING;
		}
	}

	m = NULL;
	d = atr_pget(thing, what, &aowner, &aflags, &alen);

	if (Good_obj(master))
	{
		ap = atr_num(what);
		t = (ap && (ap->flags & AF_DEFAULT)) ? 1 : 0;
	}
	else
	{
		t = 0;
	}

	if (t)
	{
		m = atr_pget(master, what, &aowner, &aflags, &alen);
	}

	if (f_ptr)
	{
		*f_ptr = aflags;
	}

	const int has_d = (d && *d);
	const int has_m = (t && m && *m);

	if (!(has_d || has_m))
	{
		if (d)
		{
			XFREE(d);
		}

		if (m)
		{
			XFREE(m);
		}

		return NULL;
	}

	/*
	 * Construct any arguments that we're going to pass along on the
	 * * stack.
	 */

	switch (what)
	{
	case A_LEXITS_FMT:
		list = XTEXT(LBUF_SIZE, "list");
		bb_p = lp = list;
		is_ok = Darkened(player, thing);

		for (lev = 0, parent = thing; (Good_obj(parent) && (lev < mushconf.parent_nest_lim)); parent = Parent(parent), lev++)
		{
			if (!Has_exits(parent))
			{
				continue;
			}

			int exit_count = 0;
			for (obj = Exits(parent); (obj != NOTHING) && (Next(obj) != obj) && (exit_count < mushstate.db_top); obj = Next(obj), exit_count++)
			{
				if (Can_See_Exit(player, obj, is_ok))
				{
					if (lp != bb_p)
					{
						XSAFELBCHR(' ', list, &lp);
					}

					XSAFELBCHR('#', list, &lp);
					XSAFELTOS(list, &lp, obj, LBUF_SIZE);
				}
			}
		}
		*lp = '\0';
		is_ok = 1;
		break;

	case A_LCON_FMT:
		list = XTEXT(LBUF_SIZE, "list");
		bb_p = lp = list;
		is_ok = Sees_Always(player, thing);

		int cont_count = 0;
		for (obj = Contents(thing); (obj != NOTHING) && (Next(obj) != obj) && (cont_count < mushstate.db_top); obj = Next(obj), cont_count++)
		{
			if (Can_See(player, obj, is_ok))
			{
				if (lp != bb_p)
				{
					XSAFELBCHR(' ', list, &lp);
				}

				XSAFELBCHR('#', list, &lp);
				XSAFELTOS(list, &lp, obj, LBUF_SIZE);
			}
		}
		*lp = '\0';
		is_ok = 1;
		break;

	default:
		list = NULL;
		is_ok = nsargs;
		break;
	}

	/*
	 * Go do it.
	 */
	preserve = save_global_regs("master_attr_save");
	buff = bp = XTEXT(LBUF_SIZE, "bp");

	if (has_m)
	{
		str = m;

		if (has_d)
		{
			sp = d;
			tbuf = tp = XTEXT(LBUF_SIZE, "tp");
			eval_expression_string(tbuf, &tp, thing, player, player, EV_EVAL | EV_FIGNORE | EV_TOP, &sp, ((list == NULL) ? sargs : &list), is_ok);
			eval_expression_string(buff, &bp, thing, player, player, EV_EVAL | EV_FIGNORE | EV_TOP, &str, &tbuf, 1);
			XFREE(tbuf);
		}
		else
		{
			eval_expression_string(buff, &bp, thing, player, player, EV_EVAL | EV_FIGNORE | EV_TOP, &str, ((list == NULL) ? sargs : &list), is_ok);
		}
	}
	else if (has_d)
	{
		str = d;
		eval_expression_string(buff, &bp, thing, player, player, EV_EVAL | EV_FIGNORE | EV_TOP, &str, ((list == NULL) ? sargs : &list), is_ok);
	}

	*bp = '\0';
	if (d)
	{
		XFREE(d);
	}

	if (m)
	{
		XFREE(m);
	}

	if (list)
	{
		XFREE(list);
	}

	restore_global_regs("master_attr_restore", preserve);
	return buff;
}

/**
 * @brief Have player do something to/with thing
 *
 * @param player     Who does it
 * @param thing      Object
 * @param what       Attribute shown to the player
 * @param def        Its default text
 * @param owhat      Attribute shown to the others
 * @param odef       Its default text
 * @param awhat      Attribute that runs
 * @param ctrl_flags VERB_*
 * @param args       `%0` to `%9`
 * @param nargs      How many
 * @param msg_key    MSG_* to add
 */
void did_it(dbref player, dbref thing, int what, const char *def, int owhat, const char *odef, int awhat, int ctrl_flags, char *args[], int nargs, int msg_key)
{
	GDATA *preserve = NULL;
	dbref loc = NOTHING, aowner = NOTHING, master = NOTHING;
	ATTR *ap = NULL;
	char *d = NULL, *m = NULL, *buff = NULL, *act = NULL, *charges = NULL, *bp = NULL, *str = NULL;
	char *tbuf = NULL, *tp = NULL, *sp = NULL;
	int t = 0, num = 0, aflags = 0, alen = 0, need_pres = 0, retval = 0;


	/*
	 * If we need to call eval_expression_string() from within this function, we first save
	 * * the state of the global registers, in order to avoid munging them
	 * * inappropriately. Do note that the restoration to their original
	 * * values occurs BEFORE the execution of the @a-attribute. Therefore,
	 * * any changing of setq() values done in the @-attribute and @o-attribute
	 * * will NOT be passed on. This prevents odd behaviors that result from
	 * * odd @verbs and so forth (the idea is to preserve the caller's control
	 * * of the global register values).
	 */
	need_pres = 0;

	if (NoDefault(thing))
	{
		master = NOTHING;
	}
	else
	{
		switch (Typeof(thing))
		{
		case TYPE_ROOM:
			master = mushconf.room_defobj;
			break;

		case TYPE_EXIT:
			master = mushconf.exit_defobj;
			break;

		case TYPE_PLAYER:
			master = mushconf.player_defobj;
			break;

		default:
			master = mushconf.thing_defobj;
		}

		if (master == thing || !Good_obj(master))
		{
			master = NOTHING;
		}
	}

	/*
	 * Module call. Modules can return a negative number, zero, or a
	 * * positive number.
	 * * Positive: Stop calling modules. Return; do not execute normal did_it().
	 * * Zero: Continue calling modules. Execute normal did_it() if we get
	 * *       to the end of the modules and nothing has returned non-zero.
	 * * Negative: Stop calling modules. Execute normal did_it().
	 */

	retval = 0;
	for (MODULE *csm__mp = mushstate.modules_list; (csm__mp != NULL) && !retval; csm__mp = csm__mp->next)
	{
		if (csm__mp->did_it)
		{
			retval = (*(csm__mp->did_it))(player, thing, master, what, def, owhat, odef, awhat, ctrl_flags, args, nargs, msg_key);
		}
	}

	if (retval > 0)
	{
		return;
	}

	/*
	 * message to player
	 */
	m = NULL;

	if (what > 0)
	{
		/*
		 * Check for global attribute format override. If it exists,
		 * * use that. The actual attribute text we were provided
		 * * will be passed to that as %0. (Note that if a global
		 * * override exists, we never use a supplied server default.)
		 * *
		 * * Otherwise, we just go evaluate what we've got, and
		 * * if that's nothing, we go do the default.
		 */
		d = atr_pget(thing, what, &aowner, &aflags, &alen);

		if (Good_obj(master))
		{
			ap = atr_num(what);
			t = (ap && (ap->flags & AF_DEFAULT)) ? 1 : 0;
		}
		else
		{
			t = 0;
		}

		if (t)
		{
			m = atr_pget(master, what, &aowner, &aflags, &alen);
		}

		const int has_d = (d && *d);
		const int has_m = (t && m && *m);

		if (has_d || has_m)
		{
			need_pres = 1;
			preserve = save_global_regs("did_it_save");
			buff = bp = XTEXT(LBUF_SIZE, "bp");

			if (has_m)
			{
				str = m;

				if (has_d)
				{
					sp = d;
					tbuf = tp = XTEXT(LBUF_SIZE, "tp");
					eval_expression_string(tbuf, &tp, thing, player, player, EV_EVAL | EV_FIGNORE | EV_TOP, &sp, args, nargs);
					eval_expression_string(buff, &bp, thing, player, player, EV_EVAL | EV_FIGNORE | EV_TOP, &str, &tbuf, 1);
					XFREE(tbuf);
				}
				else
				{
					eval_expression_string(buff, &bp, thing, player, player, EV_EVAL | EV_FIGNORE | EV_TOP, &str, (char **)NULL, 0);
				}
			}
			else if (has_d)
			{
				str = d;
				eval_expression_string(buff, &bp, thing, player, player, EV_EVAL | EV_FIGNORE | EV_TOP, &str, args, nargs);
			}

			*bp = '\0';

			if (mushconf.have_pueblo == 1)
			{
				if ((aflags & AF_HTML) && Html(player))
				{
					char *buff_cp = buff + strlen(buff);
					XSAFECRLF(buff, &buff_cp);
					notify_html(player, buff);
				}
				else
				{
					notify(player, buff);
				}
			}
			else
			{
				notify(player, buff);
			}

			XFREE(buff);
		}
		else if (def)
		{
			notify(player, def);
		}

		if (d)
		{
			XFREE(d);
		}
	}
	else if ((what < 0) && def)
	{
		notify(player, def);
	}

	if (m)
	{
		XFREE(m);
	}

	/*
	 * message to neighbors
	 */
	m = NULL;

	if ((owhat > 0) && Has_location(player) && Good_obj(loc = Location(player)))
	{
		d = atr_pget(thing, owhat, &aowner, &aflags, &alen);

		if (Good_obj(master))
		{
			ap = atr_num(owhat);
			t = (ap && (ap->flags & AF_DEFAULT)) ? 1 : 0;
		}
		else
		{
			t = 0;
		}

		if (t)
		{
			m = atr_pget(master, owhat, &aowner, &aflags, &alen);
		}

		const int has_d = (d && *d);
		const int has_m = (t && m && *m);

		if (has_d || has_m)
		{
			if (!need_pres)
			{
				need_pres = 1;
				preserve = save_global_regs("did_it_save");
			}

			buff = bp = XTEXT(LBUF_SIZE, "bp");

			if (has_m)
			{
				str = m;

				if (has_d)
				{
					sp = d;
					tbuf = tp = XTEXT(LBUF_SIZE, "tp");
					eval_expression_string(tbuf, &tp, thing, player, player, EV_EVAL | EV_FIGNORE | EV_TOP, &sp, args, nargs);
					eval_expression_string(buff, &bp, thing, player, player, EV_EVAL | EV_FIGNORE | EV_TOP, &str, &tbuf, 1);
					XFREE(tbuf);
				}
				else if (odef)
				{
					eval_expression_string(buff, &bp, thing, player, player, EV_EVAL | EV_FIGNORE | EV_TOP, &str, (char **)&odef, 1);
				}
				else
				{
					eval_expression_string(buff, &bp, thing, player, player, EV_EVAL | EV_FIGNORE | EV_TOP, &str, (char **)NULL, 0);
				}
			}
			else if (has_d)
			{
				str = d;
				eval_expression_string(buff, &bp, thing, player, player, EV_EVAL | EV_FIGNORE | EV_TOP, &str, args, nargs);
			}

			*bp = '\0';

			if (*buff)
			{
				if (aflags & AF_NONAME)
				{
					notify_except2(loc, player, player, thing, msg_key, NULL, buff);
				}
				else
				{
					notify_except2(loc, player, player, thing, msg_key, "%s %s", Name(player), buff);
				}
			}

			XFREE(buff);
		}
		else if (odef)
		{
			if (ctrl_flags & VERB_NONAME)
			{
				notify_except2(loc, player, player, thing, msg_key, NULL, odef);
			}
			else
			{
				notify_except2(loc, player, player, thing, msg_key, "%s %s", Name(player), odef);
			}
		}

		if (d)
		{
			XFREE(d);
		}
	}
	else if ((owhat < 0) && odef && Has_location(player) && Good_obj(loc = Location(player)))
	{
		if (ctrl_flags & VERB_NONAME)
		{
			notify_except2(loc, player, player, thing, msg_key, NULL, odef);
		}
		else
		{
			notify_except2(loc, player, player, thing, msg_key, "%s %s", Name(player), odef);
		}
	}

	if (m)
	{
		XFREE(m);
	}

	/*
	 * If we preserved the state of the global registers, restore them.
	 */

	if (need_pres)
	{
		restore_global_regs("did_it_restore", preserve);
	}

	/*
	 * do the action attribute
	 */

	if (awhat > 0)
	{
		act = atr_pget(thing, awhat, &aowner, &aflags, &alen);

		/* Without an action, there is nothing to queue and no charge to use */
		if (!act || !*act)
		{
			XFREE(act);
			return;
		}

		/* A charge pays for the action. When none is left, @runout replaces it */
		charges = atr_pget(thing, A_CHARGES, &aowner, &aflags, &alen);

		if (charges && *charges)
		{
			num = (int)strtol(charges, (char **)NULL, 10);

			if (num > 0)
			{
				buff = XTEXT(LBUF_SIZE, "buff");
				XSPRINTF(buff, "%d", num - 1);
				atr_add_raw(thing, A_CHARGES, buff);
				XFREE(buff);
			}
			else
			{
				XFREE(act);
				act = atr_pget(thing, A_RUNOUT, &aowner, &aflags, &alen);

				if (!act || !*act)
				{
					XFREE(act);
					XFREE(charges);
					return;
				}
			}
		}

		XFREE(charges);

		/*
		 * Skip any leading $<command>: or ^<monitor>: pattern.
		 * * If we run off the end of string without finding an unescaped
		 * * ':' (or there's nothing after it), go back to the beginning
		 * * of the string and just use that.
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
		 * Go do it.
		 */

		if (ctrl_flags & (VERB_NOW | TRIG_NOW))
		{
			if (ctrl_flags & TRIG_INLINE)
			{
				process_cmdline(thing, player, tp, args, nargs, NULL);
			}
			else
			{
				preserve = save_global_regs("did_it_save2");
				process_cmdline(thing, player, tp, args, nargs, NULL);
				restore_global_regs("did_it_restore2", preserve);
			}
		}
		else
		{
			cque_wait_que(thing, player, 0, NOTHING, 0, tp, args, nargs, mushstate.rdata);
		}
	}

	XFREE(act);
}

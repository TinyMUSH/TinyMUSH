/**
 * @file notify.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Message delivery to objects: listening, filters, forwarding and nospoof
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2025 TinyMUSH development team.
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
#include <pcre2.h>

/*
 * ---------------------------------------------------------------------------
 * notify_check: notifies the object #target of the message msg, and
 * optionally notify the contents, neighbors, and location also.
 */

int check_filter(dbref object, dbref player, int filter, const char *msg)
{
	int aflags, alen;
	dbref aowner;
	char *buf, *nbuf, *cp, *dp, *str;
	int len, case_opt, errorcode;
	PCRE2_SIZE erroroffset;
	int subpatterns;
	GDATA *preserve;
	buf = atr_pget(object, filter, &aowner, &aflags, &alen);

	if (!*buf)
	{
		XFREE(buf);
		return (1);
	}

	if (!(aflags & AF_NOPARSE))
	{
		preserve = save_global_regs("check_filter.save");
		nbuf = dp = XMALLOC(LBUF_SIZE, "dp");
		str = buf;
		eval_expression_string(nbuf, &dp, object, player, player, EV_FIGNORE | EV_EVAL | EV_TOP, &str, (char **)NULL, 0);
		dp = nbuf;
		XFREE(buf);
		restore_global_regs("check_filter.restore", preserve);
	}
	else
	{
		dp = buf;
		nbuf = buf; /* this way, buf will get freed correctly */
	}

	if (!(aflags & AF_REGEXP))
	{
		do
		{
			cp = parse_to(&dp, ',', EV_STRIP);

			if (quick_wild(cp, (char *)msg))
			{
				XFREE(nbuf);
				return (0);
			}
		} while (dp != NULL);
	}
	else
	{
		len = strlen(msg);
		case_opt = (aflags & AF_CASE) ? 0 : PCRE2_CASELESS;

		do
		{
			cp = parse_to(&dp, ',', EV_STRIP);
			pcre2_code *re;
			pcre2_match_data *match_data;
			re = pcre2_compile((PCRE2_SPTR)cp, PCRE2_ZERO_TERMINATED, case_opt, &errorcode, &erroroffset, NULL);

			if (re != NULL)
			{
				match_data = pcre2_match_data_create_from_pattern(re, NULL);
				subpatterns = pcre2_match(re, (PCRE2_SPTR)msg, len, 0, 0, match_data, NULL);

				if (subpatterns >= 0)
				{
					pcre2_match_data_free(match_data);
					pcre2_code_free(re);
					XFREE(nbuf);
					return (0);
				}

				pcre2_match_data_free(match_data);
				pcre2_code_free(re);
			}
		} while (dp != NULL);
	}

	XFREE(nbuf);
	return (1);
}

char *add_prefix(dbref object, dbref player, int prefix, const char *msg, const char *dflt)
{
	int aflags, alen;
	dbref aowner;
	char *buf, *nbuf, *cp, *str;
	GDATA *preserve;
	buf = atr_pget(object, prefix, &aowner, &aflags, &alen);

	if (!*buf)
	{
		cp = buf;
		XSAFELBSTR((char *)dflt, buf, &cp);
	}
	else
	{
		preserve = save_global_regs("add_prefix_save");
		nbuf = cp = XMALLOC(LBUF_SIZE, "cp");
		str = buf;
		eval_expression_string(nbuf, &cp, object, player, player, EV_FIGNORE | EV_EVAL | EV_TOP, &str, (char **)NULL, 0);
		XFREE(buf);
		restore_global_regs("add_prefix_restore", preserve);
		buf = nbuf;
	}

	if (cp != buf)
	{
		XSAFELBCHR(' ', buf, &cp);
	}

	XSAFELBSTR((char *)msg, buf, &cp);
	return (buf);
}

char *dflt_from_msg(dbref sender, dbref sendloc)
{
	char *tp, *tbuff;
	tp = tbuff = XMALLOC(LBUF_SIZE, "tbuff");
	XSAFESTRNCAT(tbuff, &tp, (char *)"From ", 5, LBUF_SIZE);

	if (Good_obj(sendloc))
	{
		safe_name(sendloc, tbuff, &tp);
	}
	else
	{
		safe_name(sender, tbuff, &tp);
	}

	XSAFELBCHR(',', tbuff, &tp);
	return tbuff;
}

/*
 * Do HTML escaping, converting < to &lt;, etc.  'dest' needs to be allocated
 * & freed by the caller.
 *
 * If you're using this to append to a string, you can pass in the
 * safe_{str|chr} (char **) so we can just do the append directly, saving you
 * an XMALLOC(LBUF_SIZE, )...XFREE().  If you want us to append from the start of
 * 'dest', just pass in a 0 for 'destp'.
 */

void html_escape(const char *src, char *dest, char **destp)
{
	const char *msg_orig;
	char *temp;

	if (destp == 0)
	{
		temp = dest;
		destp = &temp;
	}

	for (msg_orig = src; msg_orig && *msg_orig; msg_orig++)
	{
		switch (*msg_orig)
		{
		case '<':
			XSAFESTRNCAT(dest, destp, "&lt;", 4, LBUF_SIZE);
			break;

		case '>':
			XSAFESTRNCAT(dest, destp, "&gt;", 4, LBUF_SIZE);
			break;

		case '&':
			XSAFESTRNCAT(dest, destp, "&amp;", 5, LBUF_SIZE);
			break;

		case '\"':
			XSAFESTRNCAT(dest, destp, "&quot;", 6, LBUF_SIZE);
			break;

		default:
			XSAFELBCHR(*msg_orig, dest, destp);
			break;
		}
	}

	**destp = '\0';
}

/**
 * @brief Internal notification with va_list parameter
 *
 * Delivers messages to objects with optional nospoof, forwarding, listening,
 * and propagation based on key flags. This version accepts a va_list parameter
 * for use by wrapper functions.
 *
 * @param target  DBref of target to notify
 * @param sender  DBref of sender
 * @param key     Message flags controlling behavior
 * @param format  Printf-style format string (NULL means first vararg is message)
 * @param ap      Variable argument list
 *
 * @note Thread-safe: No (modifies mushstate)
 * @note Recursion-limited by mushconf.ntfy_nest_lim
 */
void _notify_check_va(dbref target, dbref sender, int key, const char *format, va_list ap)
{
	char *msg = XMALLOC(LBUF_SIZE, "msg");
	char *msg_ns, *mp, *tbuff, *tp, *buff;
	char *args[NUM_ENV_VARS];
	dbref aowner, targetloc, recip, obj;
	int i, nargs, aflags, alen, has_neighbors, pass_listen, herekey;
	int check_listens, pass_uselock, is_audible, will_send;
	FWDLIST *fp;
	NUMBERTAB *np;
	GDATA *preserve;

	/*
	 * Allow callers to pass a NULL format string and supply the message as the
	 * first vararg (matches raw_notify()/notify_except behavior). Previously we
	 * returned early, dropping all such notifications (e.g., the notify() macro
	 * which passes format=NULL), so help/listcommands output never reached the
	 * client.
	 */
	if (!format || !(*format))
	{
		va_list ap_copy;
		va_copy(ap_copy, ap);
		char *s = va_arg(ap_copy, char *);
		va_end(ap_copy);

		if (s)
		{
			XSTRNCPY(msg, s, LBUF_SIZE - 1);
		}
		else
		{
			XFREE(msg);
			return;
		}
	}
	else
	{
		va_list ap_copy;
		va_copy(ap_copy, ap);
		XVSNPRINTF(msg, LBUF_SIZE, format, ap_copy);
		va_end(ap_copy);
	}

	/*
	 * If speaker is invalid or message is empty, just exit
	 */

	if (!Good_obj(target) || !msg)
	{
		XFREE(msg);
		return;
	}

	/*
	 * Enforce a recursion limit
	 */
	mushstate.ntfy_nest_lev++;

	if (mushstate.ntfy_nest_lev >= mushconf.ntfy_nest_lim)
	{
		mushstate.ntfy_nest_lev--;
		XFREE(msg);
		return;
	}

	/*
	 * If we want NOSPOOF output, generate it.  It is only needed if we
	 * are sending the message to the target object
	 */

	if (key & MSG_ME)
	{
		mp = msg_ns = XMALLOC(LBUF_SIZE, "msg_ns");

		if (Nospoof(target) && (target != sender) && (target != mushstate.curr_enactor) && (target != mushstate.curr_player))
		{
			if (sender != Owner(sender))
			{
				if (sender != mushstate.curr_enactor)
				{
					XSAFESPRINTF(msg_ns, &mp, "[%s(#%d){%s}<-(#%d)] ", Name(sender), sender, Name(Owner(sender)), mushstate.curr_enactor);
				}
				else
				{
					XSAFESPRINTF(msg_ns, &mp, "[%s(#%d){%s}] ", Name(sender), sender, Name(Owner(sender)));
				}
			}
			else if (sender != mushstate.curr_enactor)
			{
				XSAFESPRINTF(msg_ns, &mp, "[%s(#%d)<-(#%d)] ", Name(sender), sender, mushstate.curr_enactor);
			}
			else
			{
				XSAFESPRINTF(msg_ns, &mp, "[%s(#%d)] ", Name(sender), sender);
			}
		}

		XSAFELBSTR(msg, msg_ns, &mp);
	}
	else
	{
		msg_ns = NULL;
	}

	/*
	 * msg contains the raw message, msg_ns contains the NOSPOOFed msg
	 */
	s_Accessed(target);
	check_listens = Halted(target) ? 0 : 1;
	herekey = key & (MSG_SPEECH | MSG_MOVE | MSG_PRESENCE);
	will_send = OK_To_Send(sender, target);

	switch (Typeof(target))
	{
	case TYPE_PLAYER:
		if (will_send)
		{
			if (!mushconf.have_pueblo)
			{
				if (key & MSG_ME)
				{
					raw_notify(target, NULL, msg_ns);
				}
			}
			else
			{
				if (key & MSG_ME)
				{
					if (key & MSG_HTML)
					{
						raw_notify_html(target, NULL, msg_ns);
					}
					else
					{
						if (Html(target))
						{
							char *msg_ns_escaped;
							msg_ns_escaped = XMALLOC(LBUF_SIZE, "msg_ns_escaped");
							html_escape(msg_ns, msg_ns_escaped, 0);
							raw_notify(target, NULL, msg_ns_escaped);
							XFREE(msg_ns_escaped);
						}
						else
						{
							raw_notify(target, NULL, msg_ns);
						}
					}
				}
			}

			if (!mushconf.player_listen)
			{
				check_listens = 0;
			}
		}
		//[[fallthrough]];
		__attribute__((fallthrough));
	case TYPE_THING:
	case TYPE_ROOM:

		/*
		 * If we're in a pipe, objects can receive raw_notify if
		 * they're not a player (players were already notified
		 * above).
		 */
		if (mushstate.inpipe && !isPlayer(target) && will_send)
		{
			raw_notify(target, NULL, msg_ns);
		}

		/*
		 * Forward puppet message if it is for me
		 */
		has_neighbors = Has_location(target);
		targetloc = where_is(target);
		is_audible = Audible(target);

		if (will_send && (key & MSG_ME) && Puppet(target) && (target != Owner(target)) && ((key & MSG_PUP_ALWAYS) || ((targetloc != Location(Owner(target))) && (targetloc != Owner(target)))))
		{
			tp = tbuff = XMALLOC(LBUF_SIZE, "tbuff");
			safe_name(target, tbuff, &tp);
			XSAFESTRNCAT(tbuff, &tp, (char *)"> ", 2, LBUF_SIZE);
			XSAFELBSTR(msg_ns, tbuff, &tp);

			/*
			 * Criteria for redirection of a puppet is based on
			 * the "normal" conditions for hearing and not
			 * conditions based on who the target of the
			 * redirection. Use of raw_notify() means that
			 * recursion is avoided.
			 */
			if (H_Redirect(target))
			{
				np = (NUMBERTAB *)nhashfind(target, &mushstate.redir_htab);

				if (np && Good_obj(np->num))
				{
					raw_notify(Owner(np->num), NULL, tbuff);
				}
			}
			else
			{
				raw_notify(Owner(target), NULL, tbuff);
			}

			XFREE(tbuff);
		}

		/*
		 * Make sure that we're passing an empty set of global
		 * registers to the evaluations we are going to run. We are
		 * specifically not calling a save, since that doesn't empty
		 * the registers.
		 */
		preserve = mushstate.rdata;
		mushstate.rdata = NULL;
		/*
		 * Check for @Listen match if it will be useful
		 */
		pass_listen = 0;
		nargs = 0;

		if (will_send && check_listens && (key & (MSG_ME | MSG_INV_L)) && H_Listen(target))
		{
			tp = atr_get(target, A_LISTEN, &aowner, &aflags, &alen);

			if (*tp && ((!(aflags & AF_REGEXP) && wild(tp, msg, args, NUM_ENV_VARS)) || ((aflags & AF_REGEXP) && regexp_match(tp, msg, ((aflags & AF_CASE) ? 0 : PCRE2_CASELESS), args, NUM_ENV_VARS))))
			{
				for (nargs = NUM_ENV_VARS; nargs && (!args[nargs - 1] || !(*args[nargs - 1])); nargs--)
					;

				pass_listen = 1;
			}

			XFREE(tp);
		}

		/*
		 * If we matched the @listen or are monitoring, check the * *
		 * USE lock
		 */
		pass_uselock = 0;

		if (will_send && (key & MSG_ME) && check_listens && (pass_listen || Monitor(target)))
		{
			pass_uselock = could_doit(sender, target, A_LUSE);
		}

		/*
		 * Process AxHEAR if we pass LISTEN, USElock and it's for me
		 */

		if (will_send && (key & MSG_ME) && pass_listen && pass_uselock)
		{
			if (sender != target)
				did_it(sender, target, A_NULL, NULL, A_NULL, NULL, A_AHEAR, 0, args, nargs, 0);
			else
				did_it(sender, target, A_NULL, NULL, A_NULL, NULL, A_AMHEAR, 0, args, nargs, 0);

			did_it(sender, target, A_NULL, NULL, A_NULL, NULL, A_AAHEAR, 0, args, nargs, 0);
		}

		/*
		 * Get rid of match arguments. We don't need them any more
		 */

		if (pass_listen)
		{
			/* Not only nargs: it does not count the empty ones at the end */
			for (i = 0; i < NUM_ENV_VARS; i++)
			{
				XFREE(args[i]);
			}
		}

		/*
		 * Process ^-listens if for me, MONITOR, and we pass UseLock
		 */

		if (will_send && (key & MSG_ME) && pass_uselock && (sender != target) && Monitor(target))
		{
			(void)atr_match(target, sender, AMATCH_LISTEN, msg, msg, 0);
		}

		/*
		 * Deliver message to forwardlist members. No presence
		 * control is done on forwarders; if the target can get it,
		 * so can they.
		 */

		if (will_send && (key & MSG_FWDLIST) && Audible(target) && H_Fwdlist(target) && check_filter(target, sender, A_FILTER, msg))
		{
			tbuff = dflt_from_msg(sender, target);
			buff = add_prefix(target, sender, A_PREFIX, msg, tbuff);
			XFREE(tbuff);
			fp = fwdlist_get(target);

			if (fp && (fp->count > 0))
			{
				/* The softcode of those who receive the message can change the list */
				int count = fp->count;
				int *recips = XMALLOC(count * sizeof(int), "recips");

				XMEMCPY(recips, fp->data, count * sizeof(int));

				for (i = 0; i < count; i++)
				{
					recip = recips[i];

					if (!Good_obj(recip) || (recip == target))
					{
						continue;
					}

					notify_check(recip, sender, (MSG_ME | MSG_F_UP | MSG_F_CONTENTS | MSG_S_INSIDE), NULL, buff);
				}

				XFREE(recips);
			}

			XFREE(buff);
		}

		/*
		 * Deliver message through audible exits. If the exit can get
		 * it, we don't do further checking for whatever is beyond
		 * it. Otherwise we have to continue checking.
		 */

		if (will_send && (key & MSG_INV_EXITS))
		{
			for (obj = Exits(target); (obj != NOTHING) && (Next(obj) != obj); obj = Next(obj))
			{
				recip = Location(obj);

				if (Audible(obj) && ((recip != target) && check_filter(obj, sender, A_FILTER, msg)))
				{
					buff = add_prefix(obj, target, A_PREFIX, msg, "From a distance,");
					notify_check(recip, sender, MSG_ME | MSG_F_UP | MSG_F_CONTENTS | MSG_S_INSIDE | (OK_To_Send(sender, obj) ? 0 : herekey), NULL, buff);
					XFREE(buff);
				}
			}
		}

		/*
		 * Deliver message through neighboring audible exits. Note
		 * that the target doesn't have to hear it in order for us to
		 * do this check. If the exit can get it, we don't do further
		 * checking for whatever is beyond it. Otherwise we have to
		 * continue checking.
		 */

		if (has_neighbors && ((key & MSG_NBR_EXITS) || ((key & MSG_NBR_EXITS_A) && is_audible)))
		{
			/*
			 * If from inside, we have to add the prefix string
			 * of the container.
			 */
			if (key & MSG_S_INSIDE)
			{
				tbuff = dflt_from_msg(sender, target);
				buff = add_prefix(target, sender, A_PREFIX, msg, tbuff);
				XFREE(tbuff);
			}
			else
			{
				buff = msg;
			}

			for (obj = Exits(Location(target)); (obj != NOTHING) && (Next(obj) != obj); obj = Next(obj))
			{
				recip = Location(obj);

				if (Good_obj(recip) && Audible(obj) && (recip != targetloc) && (recip != target) && check_filter(obj, sender, A_FILTER, msg))
				{
					tbuff = add_prefix(obj, target, A_PREFIX, buff, "From a distance,");
					notify_check(recip, sender, MSG_ME | MSG_F_UP | MSG_F_CONTENTS | MSG_S_INSIDE | (OK_To_Send(sender, obj) ? 0 : herekey), NULL, tbuff);
					XFREE(tbuff);
				}
			}

			if (key & MSG_S_INSIDE)
			{
				XFREE(buff);
			}
		}

		if (Bouncer(target))
		{
			pass_listen = 1;
		}

		/*
		 * Deliver message to contents only if target passes check.
		 * But things within it must still pass the check.
		 */

		if (will_send && ((key & MSG_INV) || ((key & MSG_INV_L) && pass_listen && check_filter(target, sender, A_INFILTER, msg))))
		{
			/*
			 * Don't prefix the message if we were given the
			 * MSG_NOPREFIX key.
			 */
			if (key & MSG_S_OUTSIDE)
			{
				buff = add_prefix(target, sender, A_INPREFIX, msg, "");
			}
			else
			{
				buff = msg;
			}

			for (obj = Contents(target); (obj != NOTHING) && (Next(obj) != obj); obj = Next(obj))
			{
				if (obj != target)
				{
					if (mushconf.have_pueblo == 1)
					{
						notify_check(obj, sender, MSG_ME | MSG_F_DOWN | MSG_S_OUTSIDE | (key & MSG_HTML) | herekey, NULL, buff);
					}
					else
					{
						notify_check(obj, sender, MSG_ME | MSG_F_DOWN | MSG_S_OUTSIDE | herekey, NULL, buff);
					}
				}
			}

			if (key & MSG_S_OUTSIDE)
			{
				XFREE(buff);
			}
		}

		/*
		 * Deliver message to neighbors
		 */

		if (has_neighbors && ((key & MSG_NBR) || ((key & MSG_NBR_A) && is_audible && check_filter(target, sender, A_FILTER, msg))))
		{
			if (key & MSG_S_INSIDE)
			{
				buff = add_prefix(target, sender, A_PREFIX, msg, "");
			}
			else
			{
				buff = msg;
			}

			for (obj = Contents(targetloc); (obj != NOTHING) && (Next(obj) != obj); obj = Next(obj))
			{
				if ((obj != target) && (obj != targetloc))
				{
					notify_check(obj, sender, MSG_ME | MSG_F_DOWN | MSG_S_OUTSIDE | herekey, NULL, buff);
				}
			}

			if (key & MSG_S_INSIDE)
			{
				XFREE(buff);
			}
		}

		/*
		 * Deliver message to container
		 */

		if (has_neighbors && ((key & MSG_LOC) || ((key & MSG_LOC_A) && is_audible && check_filter(target, sender, A_FILTER, msg))))
		{
			if (key & MSG_S_INSIDE)
			{
				tbuff = dflt_from_msg(sender, target);
				buff = add_prefix(target, sender, A_PREFIX, msg, tbuff);
				XFREE(tbuff);
			}
			else
			{
				buff = msg;
			}

			notify_check(targetloc, sender, MSG_ME | MSG_F_UP | MSG_S_INSIDE | herekey, NULL, buff);

			if (key & MSG_S_INSIDE)
			{
				XFREE(buff);
			}
		}

		/*
		 * mushstate.rdata should be empty, but empty it just in case
		 */

		if (mushstate.rdata)
		{
			for (int z = 0; z < mushstate.rdata->q_alloc; z++)
			{
				if (mushstate.rdata->q_regs[z])
					XFREE(mushstate.rdata->q_regs[z]);
			}

			for (int z = 0; z < mushstate.rdata->xr_alloc; z++)
			{
				if (mushstate.rdata->x_names[z])
					XFREE(mushstate.rdata->x_names[z]);

				if (mushstate.rdata->x_regs[z])
					XFREE(mushstate.rdata->x_regs[z]);
			}

			if (mushstate.rdata->q_regs)
			{
				XFREE(mushstate.rdata->q_regs);
			}

			if (mushstate.rdata->q_lens)
			{
				XFREE(mushstate.rdata->q_lens);
			}

			if (mushstate.rdata->x_names)
			{
				XFREE(mushstate.rdata->x_names);
			}

			if (mushstate.rdata->x_regs)
			{
				XFREE(mushstate.rdata->x_regs);
			}

			if (mushstate.rdata->x_lens)
			{
				XFREE(mushstate.rdata->x_lens);
			}

			XFREE(mushstate.rdata);
		}

		mushstate.rdata = preserve;
	}

	if (msg_ns)
	{
		XFREE(msg_ns);
	}

	XFREE(msg);

	mushstate.ntfy_nest_lev--;
}

/**
 * @brief Deliver a message to an object with optional forwarding and listening
 *
 * Wrapper function that accepts variadic arguments and calls _notify_check_va().
 * See _notify_check_va() for detailed documentation.
 *
 * @param target  DBref of target to notify
 * @param sender  DBref of sender
 * @param key     Message flags controlling behavior
 * @param format  Printf-style format string (NULL means first vararg is message)
 * @param ...     Variable arguments for format string
 *
 * @note Thread-safe: No (modifies mushstate)
 */
void notify_check(dbref target, dbref sender, int key, const char *format, ...)
{
	va_list ap;
	va_start(ap, format);
	_notify_check_va(target, sender, key, format, ap);
	va_end(ap);
}

void notify_except(dbref loc, dbref player, dbref exception, int flags, const char *format, ...)
{
	dbref first;
	char *msg = XMALLOC(LBUF_SIZE, "msg");
	char *s;
	va_list ap;
	va_start(ap, format);

	if ((!format || !*format))
	{
		if ((s = va_arg(ap, char *)) != NULL)
		{
			XSTRNCPY(msg, s, LBUF_SIZE - 1);
		}
		else
		{
			va_end(ap);
			XFREE(msg);
			return;
		}
	}
	else
	{
		XVSNPRINTF(msg, LBUF_SIZE, format, ap);
	}

	va_end(ap);

	if (loc != exception)
	{
		notify_check(loc, player, (MSG_ME_ALL | MSG_F_UP | MSG_S_INSIDE | MSG_NBR_EXITS_A | flags), NULL, msg);
	}

	for (first = Contents(loc); (first != NOTHING) && (Next(first) != first); first = Next(first))
	{
		if (first != exception)
		{
			notify_check(first, player, (MSG_ME | MSG_F_DOWN | MSG_S_OUTSIDE | flags), NULL, msg);
		}
	}
	XFREE(msg);
}

void notify_except2(dbref loc, dbref player, dbref exc1, dbref exc2, int flags, const char *format, ...)
{
	dbref first;
	char *msg = XMALLOC(LBUF_SIZE, "msg");
	char *s;
	va_list ap;
	va_start(ap, format);

	if ((!format || !*format))
	{
		if ((s = va_arg(ap, char *)) != NULL)
		{
			XSTRNCPY(msg, s, LBUF_SIZE - 1);
		}
		else
		{
			va_end(ap);
			XFREE(msg);
			return;
		}
	}
	else
	{
		XVSNPRINTF(msg, LBUF_SIZE, format, ap);
	}

	va_end(ap);

	if ((loc != exc1) && (loc != exc2))
	{
		notify_check(loc, player, (MSG_ME_ALL | MSG_F_UP | MSG_S_INSIDE | MSG_NBR_EXITS_A | flags), NULL, msg);
	}

	for (first = Contents(loc); (first != NOTHING) && (Next(first) != first); first = Next(first))
	{
		if (first != exc1 && first != exc2)
		{
			notify_check(first, player, (MSG_ME | MSG_F_DOWN | MSG_S_OUTSIDE | flags), NULL, msg);
		}
	}
	XFREE(msg);
}

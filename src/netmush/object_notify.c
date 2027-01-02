/**
 * @file object_notify.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Message delivery to objects: listening, filters, forwarding and nospoof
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
#include <pcre2.h>

/**
 * @brief Can a message go through a filter?
 *
 * @param object Object that hears it
 * @param player Who speaks
 * @param filter Attribute with the patterns
 * @param msg    Message
 * @return 0 if a pattern fits: the message must stop here
 */
static int check_filter(dbref object, dbref player, int filter, const char *msg)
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
		nbuf = dp = XTEXT(LBUF_SIZE, "dp");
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
			re = pcre2_compile((PCRE2_SPTR)cp, PCRE2_ZERO_TERMINATED, case_opt | regex_options(cp, msg), &errorcode, &erroroffset, NULL);

			if (re != NULL)
			{
				match_data = pcre2_match_data_create_from_pattern(re, NULL);
				subpatterns = regex_search(re, msg, len, 0, 0, match_data, REGEX_LIMIT_EACH);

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

/**
 * @brief Add the prefix of an object to a message
 *
 * @param object Object
 * @param player Who speaks
 * @param prefix Attribute with the prefix
 * @param msg    Message
 * @param dflt   Prefix without this attribute
 * @return Text, to free with XFREE()
 */
static char *add_prefix(dbref object, dbref player, int prefix, const char *msg, const char *dflt)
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
		nbuf = cp = XTEXT(LBUF_SIZE, "cp");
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

/**
 * @brief Usual prefix of a message that comes from another place
 *
 * @param sender  Who speaks
 * @param sendloc Their place
 * @return `From <place>,`, to free with XFREE()
 */
static char *dflt_from_msg(dbref sender, dbref sendloc)
{
	char *tp, *tbuff;
	tp = tbuff = XTEXT(LBUF_SIZE, "tbuff");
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

/**
 * @brief Do HTML escaping, converting < to &lt;, etc
 *
 * 'dest' needs to be allocated & freed by the caller. If you're using this to append to a string, you can pass in the
 * safe_{str|chr} (char **) so we can just do the append directly, saving you an XMALLOC(LBUF_SIZE, )...XFREE(). If you
 * want us to append from the start of 'dest', just pass in a 0 for 'destp'.
 *
 * @param src   Text
 * @param dest  Buffer
 * @param destp Where to write next in it, or NULL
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
 * @brief A message that is being delivered to an object, and those around it
 */
typedef struct
{
	dbref target;		/*!< Object that receives the message */
	dbref sender;		/*!< Object that sends it */
	int key;			/*!< Flags MSG_* */
	int herekey;		/*!< Those of the flags that tell its kind: speech, movement, presence */
	char *msg;			/*!< Message */
	char *msg_ns;		/*!< Message with the NOSPOOF header, NULL without MSG_ME */
	dbref targetloc;	/*!< Place where the target is */
	bool will_send;		/*!< Can the target perceive the sender? */
	bool has_neighbors; /*!< Does the target have a location? */
	bool is_audible;	/*!< Is the target AUDIBLE? */
} NOTICE;

/**
 * @brief Tell if an object can perceive the sender of a message
 *
 * @param notice	Message
 * @param listener	Object
 * @return bool
 */
static bool can_perceive(const NOTICE *notice, dbref listener)
{
	const dbref sender = notice->sender;
	const int key = notice->key;

	if (!notice->herekey)
	{
		return true;
	}

	/* An unreal sender must pass the locks of the listener for this kind of message */
	if (Unreal(sender) &&
		!((key & MSG_SPEECH) && Check_Heard(listener, sender)) &&
		!((key & MSG_MOVE) && Check_Noticed(listener, sender)) &&
		!((key & MSG_PRESENCE) && Check_Known(listener, sender)))
	{
		return false;
	}

	/* An unreal listener must pass those of the sender */
	return !Unreal(listener) ||
		   ((key & MSG_SPEECH) && Check_Hears(sender, listener)) ||
		   ((key & MSG_MOVE) && Check_Notices(sender, listener)) ||
		   ((key & MSG_PRESENCE) && Check_Knows(sender, listener));
}

/**
 * @brief Make the text of a message
 *
 * @param format	Printf-style format string (NULL means first vararg is message)
 * @param ap		Variable argument list
 * @return char*	Text, to be freed by the caller, or NULL if there is none
 */
static char *format_message(const char *format, va_list ap)
{
	char *msg = NULL;
	va_list ap_copy;

	va_copy(ap_copy, ap);

	if (format && *format)
	{
		msg = XTEXT(LBUF_SIZE, "msg");
		XVSNPRINTF(msg, LBUF_SIZE, format, ap_copy);
	}
	else
	{
		char *s = va_arg(ap_copy, char *);

		if (s)
		{
			msg = XTEXT(LBUF_SIZE, "msg");
			XSTRNCPY(msg, s, LBUF_SIZE - 1);
		}
	}

	va_end(ap_copy);
	return msg;
}

/**
 * @brief Add the NOSPOOF header to a message, if the target wants it
 *
 * @param target	Object that receives the message
 * @param sender	Object that sends it
 * @param msg		Message
 * @return char*	Message with its header, to be freed by the caller
 */
static char *add_nospoof(dbref target, dbref sender, const char *msg)
{
	char *buff = XTEXT(LBUF_SIZE, "msg_ns"), *bp = buff;

	if (Nospoof(target) && (target != sender) && (target != mushstate.curr_enactor) && (target != mushstate.curr_player))
	{
		if (sender != Owner(sender))
		{
			if (sender != mushstate.curr_enactor)
			{
				XSAFESPRINTF(buff, &bp, "[%s(#%d){%s}<-(#%d)] ", Name(sender), sender, Name(Owner(sender)), mushstate.curr_enactor);
			}
			else
			{
				XSAFESPRINTF(buff, &bp, "[%s(#%d){%s}] ", Name(sender), sender, Name(Owner(sender)));
			}
		}
		else if (sender != mushstate.curr_enactor)
		{
			XSAFESPRINTF(buff, &bp, "[%s(#%d)<-(#%d)] ", Name(sender), sender, mushstate.curr_enactor);
		}
		else
		{
			XSAFESPRINTF(buff, &bp, "[%s(#%d)] ", Name(sender), sender);
		}
	}

	XSAFELBSTR((char *)msg, buff, &bp);
	return buff;
}

/**
 * @brief Send a message to the connections of a player
 *
 * @param notice Message
 */
static void send_to_player(const NOTICE *notice)
{
	dbref player = notice->target;

	if (mushconf.have_pueblo && (notice->key & MSG_HTML))
	{
		raw_notify_html(player, NULL, notice->msg_ns);
	}
	else if (mushconf.have_pueblo && Html(player))
	{
		char *escaped = XTEXT(LBUF_SIZE, "escaped");

		html_escape(notice->msg_ns, escaped, 0);
		raw_notify(player, NULL, escaped);
		XFREE(escaped);
	}
	else
	{
		raw_notify(player, NULL, notice->msg_ns);
	}
}

/**
 * @brief Send the message heard by a puppet to its owner
 *
 * The owner does not see it when they are in the same place, unless the key has
 * MSG_PUP_ALWAYS. The criteria for a redirection are the normal conditions for
 * hearing, not conditions based on who the target of the redirection is. Use of
 * raw_notify() means that recursion is avoided.
 *
 * @param notice Message
 */
static void send_to_puppet_owner(const NOTICE *notice)
{
	dbref puppet = notice->target, owner = Owner(puppet);
	char *buff = NULL, *bp = NULL;

	if (!Puppet(puppet) || (puppet == owner))
	{
		return;
	}

	if (!(notice->key & MSG_PUP_ALWAYS) && ((notice->targetloc == Location(owner)) || (notice->targetloc == owner)))
	{
		return;
	}

	buff = bp = XTEXT(LBUF_SIZE, "buff");
	safe_name(puppet, buff, &bp);
	XSAFESTRNCAT(buff, &bp, "> ", 2, LBUF_SIZE);
	XSAFELBSTR(notice->msg_ns, buff, &bp);

	if (H_Redirect(puppet))
	{
		NUMBERTAB *np = (NUMBERTAB *)nhashfind(puppet, &mushstate.redir_htab);

		if (np && Good_obj(np->num))
		{
			raw_notify(Owner(np->num), NULL, buff);
		}
	}
	else
	{
		raw_notify(owner, NULL, buff);
	}

	XFREE(buff);
}

/**
 * @brief Compare a message with the \@listen of the target
 *
 * @param notice	Message
 * @param args		Texts matched, to be freed by the caller if there is a match
 * @return bool
 */
static bool match_listen(const NOTICE *notice, char *args[])
{
	dbref aowner = NOTHING;
	int aflags = 0, alen = 0, matched = 0;
	char *pattern = atr_get(notice->target, A_LISTEN, &aowner, &aflags, &alen);

	if (*pattern)
	{
		if (aflags & AF_REGEXP)
		{
			matched = regexp_match(pattern, notice->msg, (aflags & AF_CASE) ? 0 : PCRE2_CASELESS, args, NUM_ENV_VARS);
		}
		else
		{
			matched = wild(pattern, notice->msg, args, NUM_ENV_VARS);
		}
	}

	XFREE(pattern);
	return matched != 0;
}

/**
 * @brief Run the actions of an object that hears a message: \@ahear, \@amhear,
 *        \@aahear and the ^-listens
 *
 * @param notice Message
 * @return true if the message matches the \@listen of the object
 */
static bool hear_message(const NOTICE *notice)
{
	dbref target = notice->target, sender = notice->sender;
	char *args[NUM_ENV_VARS];
	bool matched = false;

	if (!notice->will_send || !(notice->key & (MSG_ME | MSG_INV_L)) || Halted(target) || (isPlayer(target) && !mushconf.player_listen))
	{
		return false;
	}

	matched = H_Listen(target) && match_listen(notice, args);

	if ((notice->key & MSG_ME) && (matched || Monitor(target)) && could_doit(sender, target, A_LUSE))
	{
		if (matched)
		{
			int nargs = NUM_ENV_VARS;

			while (nargs && (!args[nargs - 1] || !*args[nargs - 1]))
			{
				nargs--;
			}

			did_it(sender, target, A_NULL, NULL, A_NULL, NULL, (sender != target) ? A_AHEAR : A_AMHEAR, 0, args, nargs, 0);
			did_it(sender, target, A_NULL, NULL, A_NULL, NULL, A_AAHEAR, 0, args, nargs, 0);
		}

		if ((sender != target) && Monitor(target))
		{
			(void)atr_match(target, sender, AMATCH_LISTEN, notice->msg, notice->msg, 0);
		}
	}

	if (matched)
	{
		for (int i = 0; i < NUM_ENV_VARS; i++)
		{
			XFREE(args[i]);
		}
	}

	return matched;
}

/**
 * @brief Tell if the target lets a message out: its \@filter does not match
 *
 * @param notice Message
 * @return bool
 */
static bool passes_filter(const NOTICE *notice)
{
	return check_filter(notice->target, notice->sender, A_FILTER, notice->msg);
}

/**
 * @brief Add the \@prefix of the target to a message that leaves it
 *
 * @param notice	Message
 * @param named		Without a \@prefix, tell where the message comes from?
 * @return char*	Message with its prefix, to be freed by the caller
 */
static char *add_exit_prefix(const NOTICE *notice, bool named)
{
	char *dflt = named ? dflt_from_msg(notice->sender, notice->target) : NULL;
	char *buff = add_prefix(notice->target, notice->sender, A_PREFIX, notice->msg, named ? dflt : "");

	XFREE(dflt);
	return buff;
}

/**
 * @brief Deliver a message to the members of the \@forwardlist
 *
 * No presence control is done on forwarders; if the target can get it, so can they.
 *
 * @param notice Message
 */
static void send_to_forwardlist(const NOTICE *notice)
{
	FWDLIST *fp = NULL;
	char *buff = NULL;

	if (!Audible(notice->target) || !H_Fwdlist(notice->target) || !passes_filter(notice))
	{
		return;
	}

	buff = add_exit_prefix(notice, true);
	fp = fwdlist_get(notice->target);

	if (fp && (fp->count > 0))
	{
		/* The softcode of those who receive the message can change the list */
		int count = fp->count;
		int *recips = XMALLOC(count * sizeof(int), "recips");

		XMEMCPY(recips, fp->data, count * sizeof(int));

		for (int i = 0; i < count; i++)
		{
			if (Good_obj(recips[i]) && (recips[i] != notice->target))
			{
				notify_check(recips[i], notice->sender, MSG_ME | MSG_F_UP | MSG_F_CONTENTS | MSG_S_INSIDE, NULL, buff);
			}
		}

		XFREE(recips);
	}

	XFREE(buff);
}

/**
 * @brief Deliver a message through an exit
 *
 * If the exit can get it, we don't do further checking for whatever is beyond it.
 * Otherwise we have to continue checking.
 *
 * @param notice	Message
 * @param exit		Exit
 * @param msg		Message, with the prefix of the target if it needs one
 */
static void send_through_exit(const NOTICE *notice, dbref exit, const char *msg)
{
	char *buff = add_prefix(exit, notice->target, A_PREFIX, msg, "From a distance,");

	notify_check(Location(exit), notice->sender, MSG_ME | MSG_F_UP | MSG_F_CONTENTS | MSG_S_INSIDE | (can_perceive(notice, exit) ? 0 : notice->herekey), NULL, buff);
	XFREE(buff);
}

/**
 * @brief Deliver a message through the audible exits of the target
 *
 * @param notice Message
 */
static void send_to_exits(const NOTICE *notice)
{
	int count;
	dbref *all = copy_list(Exits(notice->target), &count);

	for (int i = 0; i < count; i++)
	{
		const dbref exit = all[i];

		if (Exits(exit) == notice->target && Audible(exit) && (Location(exit) != notice->target) && check_filter(exit, notice->sender, A_FILTER, notice->msg))
		{
			send_through_exit(notice, exit, notice->msg);
		}
	}

	XFREE(all);
}

/**
 * @brief Deliver a message through the audible exits next to the target
 *
 * The target doesn't have to hear the message in order for us to do this.
 *
 * @param notice Message
 */
static void send_to_neighbor_exits(const NOTICE *notice)
{
	/* From inside, we have to add the prefix string of the container */
	char *prefixed = (notice->key & MSG_S_INSIDE) ? add_exit_prefix(notice, true) : NULL;

	const dbref place = Location(notice->target);
	int count;
	dbref *all = copy_list(Exits(place), &count);

	for (int i = 0; i < count; i++)
	{
		const dbref exit = all[i], recip = Location(exit);

		if (Exits(exit) == place && Good_obj(recip) && Audible(exit) && (recip != notice->targetloc) && (recip != notice->target) && check_filter(exit, notice->sender, A_FILTER, notice->msg))
		{
			send_through_exit(notice, exit, prefixed ? prefixed : notice->msg);
		}
	}

	XFREE(all);
	XFREE(prefixed);
}

/**
 * @brief Deliver a message to the contents of a place, except the target
 *
 * @param notice	Message
 * @param place		Place
 * @param except	Another object that does not receive it, or NOTHING
 * @param flags		Flags to add
 * @param msg		Message, with its prefix
 */
static void send_to_list(const NOTICE *notice, dbref place, dbref except, int flags, const char *msg)
{
	int count;
	dbref *all = copy_list(Contents(place), &count);

	for (int i = 0; i < count; i++)
	{
		if (Location(all[i]) == place && (all[i] != notice->target) && (all[i] != except))
		{
			notify_check(all[i], notice->sender, MSG_ME | MSG_F_DOWN | MSG_S_OUTSIDE | flags | notice->herekey, NULL, msg);
		}
	}

	XFREE(all);
}

/**
 * @brief Deliver a message to the contents of the target
 *
 * @param notice Message
 */
static void send_to_contents(const NOTICE *notice)
{
	/* No prefix if the message doesn't come from outside */
	char *prefixed = (notice->key & MSG_S_OUTSIDE) ? add_prefix(notice->target, notice->sender, A_INPREFIX, notice->msg, "") : NULL;

	send_to_list(notice, notice->target, NOTHING, mushconf.have_pueblo ? (notice->key & MSG_HTML) : 0, prefixed ? prefixed : notice->msg);
	XFREE(prefixed);
}

/**
 * @brief Deliver a message to the neighbors of the target
 *
 * @param notice Message
 */
static void send_to_neighbors(const NOTICE *notice)
{
	char *prefixed = (notice->key & MSG_S_INSIDE) ? add_exit_prefix(notice, false) : NULL;

	send_to_list(notice, notice->targetloc, notice->targetloc, 0, prefixed ? prefixed : notice->msg);
	XFREE(prefixed);
}

/**
 * @brief Deliver a message to the container of the target
 *
 * @param notice Message
 */
static void send_to_container(const NOTICE *notice)
{
	char *prefixed = (notice->key & MSG_S_INSIDE) ? add_exit_prefix(notice, true) : NULL;

	notify_check(notice->targetloc, notice->sender, MSG_ME | MSG_F_UP | MSG_S_INSIDE | notice->herekey, NULL, prefixed ? prefixed : notice->msg);
	XFREE(prefixed);
}

/**
 * @brief Deliver a message to the target, then to those who hear it through the target
 *
 * @param notice Message
 */
static void deliver_message(NOTICE *notice)
{
	dbref target = notice->target;
	int key = notice->key;
	bool listens = false;

	if (notice->will_send && (key & MSG_ME) && isPlayer(target))
	{
		send_to_player(notice);
	}

	if (!isPlayer(target) && !isThing(target) && !isRoom(target))
	{
		return;
	}

	/* In a pipe, the other objects receive the message too */
	if (notice->will_send && mushstate.inpipe && !isPlayer(target))
	{
		raw_notify(target, NULL, notice->msg_ns);
	}

	notice->has_neighbors = Has_location(target);
	notice->targetloc = where_is(target);
	notice->is_audible = Audible(target);

	if (notice->will_send && (key & MSG_ME))
	{
		send_to_puppet_owner(notice);
	}

	/*
	 * The evaluations below start with an empty set of global registers. A call to
	 * save_global_regs() would not empty them.
	 */
	GDATA *preserve = mushstate.rdata;

	mushstate.rdata = NULL;
	listens = hear_message(notice);

	if (notice->will_send && (key & MSG_FWDLIST))
	{
		send_to_forwardlist(notice);
	}

	if (notice->will_send && (key & MSG_INV_EXITS))
	{
		send_to_exits(notice);
	}

	if (notice->has_neighbors && ((key & MSG_NBR_EXITS) || ((key & MSG_NBR_EXITS_A) && notice->is_audible)))
	{
		send_to_neighbor_exits(notice);
	}

	if (notice->will_send && ((key & MSG_INV) || ((key & MSG_INV_L) && (listens || Bouncer(target)) && check_filter(target, notice->sender, A_INFILTER, notice->msg))))
	{
		send_to_contents(notice);
	}

	if (notice->has_neighbors && ((key & MSG_NBR) || ((key & MSG_NBR_A) && notice->is_audible && passes_filter(notice))))
	{
		send_to_neighbors(notice);
	}

	if (notice->has_neighbors && ((key & MSG_LOC) || ((key & MSG_LOC_A) && notice->is_audible && passes_filter(notice))))
	{
		send_to_container(notice);
	}

	/* It should be empty, but empty it just in case */
	free_gdata(mushstate.rdata);
	mushstate.rdata = preserve;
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
	NOTICE notice = {.target = target, .sender = sender, .key = key, .herekey = key & (MSG_SPEECH | MSG_MOVE | MSG_PRESENCE), .targetloc = NOTHING};

	if (!Good_obj(target) || !(notice.msg = format_message(format, ap)))
	{
		return;
	}

	/* An empty message goes nowhere: a prefix or a NOSPOOF header would make a line of it */
	if (!*notice.msg)
	{
		XFREE(notice.msg);
		return;
	}

	mushstate.ntfy_nest_lev++;

	if (mushstate.ntfy_nest_lev < mushconf.ntfy_nest_lim)
	{
		if (key & MSG_ME)
		{
			notice.msg_ns = add_nospoof(target, sender, notice.msg);
		}

		s_Accessed(target);
		notice.will_send = can_perceive(&notice, target);
		deliver_message(&notice);
		XFREE(notice.msg_ns);
	}

	mushstate.ntfy_nest_lev--;
	XFREE(notice.msg);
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

/** @brief Is an object one of these? */
static bool is_in_list(dbref thing, const dbref *list, int count)
{
	for (int i = 0; i < count; i++)
	{
		if (list[i] == thing)
		{
			return true;
		}
	}

	return false;
}

/**
 * @brief Send a message to the contents of a place
 *
 * @param loc    Place
 * @param player Who sends it
 * @param except Those who do not get it
 * @param count  How many
 * @param flags  MSG_* to add
 * @param msg    Text
 */
static void send_to_contents_except(dbref loc, dbref player, const dbref *except, int count, int flags, const char *msg)
{
	int total;
	dbref *all = copy_list(Contents(loc), &total);

	for (int i = 0; i < total; i++)
	{
		/* A message can move the next ones */
		if (Location(all[i]) == loc && !is_in_list(all[i], except, count))
		{
			notify_check(all[i], player, MSG_ME | MSG_F_DOWN | MSG_S_OUTSIDE | flags, NULL, msg);
		}
	}

	XFREE(all);
}

/**
 * @brief Send a message to a place and its contents, except to some objects
 *
 * @param loc    Place
 * @param player Who sends it
 * @param except Who does not get it
 * @param count  How many
 * @param flags  MSG_* to add
 * @param format As printf(), or NULL when the first argument is the text
 * @param ap     Arguments
 */
static void send_to_place_except(dbref loc, dbref player, const dbref *except, int count, int flags, const char *format, va_list ap)
{
	/* The destination of an exit may be HOME, or a variable */
	if (!Good_obj(loc))
	{
		return;
	}

	char *msg = XTEXT(LBUF_SIZE, "msg");
	char *s;

	if ((!format || !*format))
	{
		if ((s = va_arg(ap, char *)) != NULL)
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
		XVSNPRINTF(msg, LBUF_SIZE, format, ap);
	}

	if (!is_in_list(loc, except, count))
	{
		notify_check(loc, player, (MSG_ME_ALL | MSG_F_UP | MSG_S_INSIDE | MSG_NBR_EXITS_A | flags), NULL, msg);
	}

	send_to_contents_except(loc, player, except, count, flags, msg);
	XFREE(msg);
}

/**
 * @brief Send a message to a place and its contents, except to one object
 *
 * @param loc       Place
 * @param player    Who sends it
 * @param exception Who does not get it
 * @param flags     MSG_* to add
 * @param format    As printf(), or NULL when the first argument is the text
 */
void notify_except(dbref loc, dbref player, dbref exception, int flags, const char *format, ...)
{
	va_list ap;

	va_start(ap, format);
	send_to_place_except(loc, player, &exception, 1, flags, format, ap);
	va_end(ap);
}

/**
 * @brief Send a message to a place and its contents, except to two objects
 *
 * @param loc    Place
 * @param player Who sends it
 * @param exc1   Who does not get it
 * @param exc2   Who does not get it either
 * @param flags  MSG_* to add
 * @param format As printf(), or NULL when the first argument is the text
 */
void notify_except2(dbref loc, dbref player, dbref exc1, dbref exc2, int flags, const char *format, ...)
{
	va_list ap;

	va_start(ap, format);
	send_to_place_except(loc, player, (const dbref[]){exc1, exc2}, 2, flags, format, ap);
	va_end(ap);
}

/**
 * @brief Send a message to a place and to its contents, except some objects
 *
 * @param loc     Place
 * @param player  Who does it
 * @param except  Those who do not get it
 * @param count   How many
 * @param flags   MSG_* to add
 * @param message Text
 */
void notify_except_list(dbref loc, dbref player, const dbref *except, int count, int flags, const char *message)
{
	/* The destination of an exit may be HOME, or a variable */
	if (!Good_obj(loc) || !message || !*message)
	{
		return;
	}

	if (!is_in_list(loc, except, count))
	{
		notify_check(loc, player, MSG_ME_ALL | MSG_F_UP | MSG_S_INSIDE | MSG_NBR_EXITS_A | flags, "%s", message);
	}

	send_to_contents_except(loc, player, except, count, flags, message);
}

/**
 * @brief Generate the 'grows ears' and 'loses ears' messages
 *
 * @param thing      Object
 * @param could_hear It heard before
 * @param can_hear   It hears now
 */
void handle_ears(dbref thing, int could_hear, int can_hear)
{
	char *buff, *bp;
	int gender;

	if (could_hear != can_hear)
	{
		bp = buff = XTEXT(LBUF_SIZE, "buff");

		if (isExit(thing))
		{
			safe_exit_name(thing, buff, &bp);
		}
		else
		{
			safe_name(thing, buff, &bp);
		}

		gender = get_gender(thing);
		notify_check(thing, thing, (MSG_ME | MSG_NBR | MSG_LOC | MSG_INV), "%s %s %s listening.", buff, (is_plural_gender(gender) ? "are" : "is"), (can_hear ? "now" : "no longer"));
		XFREE(buff);
	}
}

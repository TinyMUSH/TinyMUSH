/**
 * @file functions_object_locks.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Object-focused built-ins: locks, and what a player can see, find or change
 * @ingroup functions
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
#include <string.h>

/** @brief lock(\<object>[/\<lock>]): text of a lock */
void fun_lock(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	dbref it = NOTHING, aowner = NOTHING;
	int aflags = 0, alen = 0;
	char *tbuf = NULL;
	ATTR *attr = NULL;
	struct boolexp *bexp = NULL;

	/**
	 * Parse the argument into obj + lock
	 *
	 */
	if (!get_obj_and_lock(player, fargs[0], &it, &attr, buff, bufc))
	{
		return;
	}

	/**
	 * Get the attribute and decode it if we can read it
	 *
	 */
	tbuf = atr_get(it, attr->number, &aowner, &aflags, &alen);

	if (Read_attr(player, it, attr, aowner, aflags))
	{
		bexp = boolexp_parse(player, tbuf, 1);
		XFREE(tbuf);
		tbuf = (char *)unparse_boolexp_function(player, bexp);
		boolexp_free(bexp);
		XSAFELBSTR(tbuf, buff, bufc);
		XFREE(tbuf);
	}
	else
	{
		XFREE(tbuf);
	}
}

/**
 * @brief Checks if &lt;actor&gt; would pass the named lock on &lt;object&gt;.
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player DBref of player
 * @param caller Not used
 * @param cause Not used
 * @param fargs Function's arguments
 * @param nfargs Not used
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_elock(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	dbref it = NOTHING, victim = NOTHING, aowner = NOTHING;
	int aflags = 0, alen = 0;
	char *tbuf = NULL;
	ATTR *attr = NULL;
	struct boolexp *bexp = NULL;

	/**
	 * Parse lock supplier into obj + lock
	 *
	 */
	if (!get_obj_and_lock(player, fargs[0], &it, &attr, buff, bufc))
	{
		return;
	}

	/**
	 * Get the victim and ensure we can do it
	 *
	 */
	victim = match_thing(player, fargs[1]);

	if (!Good_obj(victim))
	{
		XSAFENOMATCH(buff, bufc);
	}
	else if (!nearby_or_control(player, victim) && !nearby_or_control(player, it))
	{
		XSAFELBSTR("#-1 TOO FAR AWAY", buff, bufc);
	}
	else
	{
		/* The owner and the flags are only needed for what is not a lock */
		atr_get_info(it, attr->number, &aowner, &aflags);
		tbuf = object_lock(it, attr->number, NULL);

		if ((attr->flags & AF_IS_LOCK) || Read_attr(player, it, attr, aowner, aflags))
		{
			if (Pass_Locks(victim))
			{
				XSAFELBCHR('1', buff, bufc);
			}
			else
			{
				bexp = boolexp_parse(player, tbuf, 1);
				XSAFEBOOL(buff, bufc, boolexp_eval(victim, it, it, bexp));
				boolexp_free(bexp);
			}
		}
		else
		{
			XSAFELBCHR('0', buff, bufc);
		}

		XFREE(tbuf);
	}
}

/**
 * @brief   Checks if &lt;actor&gt; would pass a lock on &lt;locked object&gt; with syntax
 *          &lt;lock string&gt;
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player DBref of player
 * @param caller Not used
 * @param cause Not used
 * @param fargs Function's arguments
 * @param nfargs Not used
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_elockstr(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	dbref locked_obj = match_thing(player, fargs[0]), actor_obj = match_thing(player, fargs[1]);

	if (!Good_obj(locked_obj) || !Good_obj(actor_obj))
	{
		XSAFENOMATCH(buff, bufc);
	}
	else if (!nearby_or_control(player, actor_obj))
	{
		XSAFELBSTR("#-1 TOO FAR AWAY", buff, bufc);
	}
	else if (!Controls(player, locked_obj))
	{
		XSAFENOPERM(buff, bufc);
	}
	else
	{
		BOOLEXP *okey = boolexp_parse(player, fargs[2], 0);

		if (okey == TRUE_BOOLEXP)
		{
			XSAFELBSTR("#-1 INVALID KEY", buff, bufc);
		}
		else if (Pass_Locks(actor_obj))
		{
			XSAFELBCHR('1', buff, bufc);
		}
		else
		{
			XSAFELTOS(buff, bufc, boolexp_eval(actor_obj, locked_obj, locked_obj, okey), LBUF_SIZE);
		}

		boolexp_free(okey);
	}
}

/**
 * @brief testlock(\<key>, \<object>): would this object pass a lock with this key?
 *
 * The lock is on the object that calls: no need to have another one, unlike elockstr().
 */
void fun_testlock(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	dbref victim = match_thing(player, fargs[1]);

	(void)caller;
	(void)nfargs;
	(void)cargs;
	(void)ncargs;

	if (!Good_obj(victim))
	{
		XSAFENOMATCH(buff, bufc);
		return;
	}

	if (!nearby_or_control(player, victim) && !locatable(player, victim, cause))
	{
		XSAFENOPERM(buff, bufc);
		return;
	}

	BOOLEXP *key = boolexp_parse(player, fargs[0], false);

	if (key == TRUE_BOOLEXP)
	{
		XSAFELBSTR("#-1 INVALID KEY", buff, bufc);
		return;
	}

	XSAFEBOOL(buff, bufc, Pass_Locks(victim) || boolexp_eval(victim, player, player, key));
	boolexp_free(key);
}

/** @brief lockfilter(\<key>, \<dbrefs>[, \<delim>]): the objects of a list that would pass a lock with this key */
void fun_lockfilter(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	Delim isep;
	char *list = NULL, *start = *bufc;

	if (!validate_list_args(((FUN *)fargs[-1])->name, buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 2, 3, 3, DELIM_STRING, &isep))
	{
		return;
	}

	BOOLEXP *key = boolexp_parse(player, fargs[0], false);

	if (key == TRUE_BOOLEXP)
	{
		XSAFELBSTR("#-1 INVALID KEY", buff, bufc);
		return;
	}

	list = trim_space_sep(fargs[1], &isep);

	while (list && !Too_Much_CPU())
	{
		char *word = split_token(&list, &isep);
		dbref thing = (*word == NUMBER_TOKEN) ? parse_dbref(word + 1) : NOTHING;

		/* What testlock() refuses is not in the answer */
		if (!Good_obj(thing) || (!nearby_or_control(player, thing) && !locatable(player, thing, cause)))
		{
			continue;
		}

		if (Pass_Locks(thing) || boolexp_eval(thing, player, player, key))
		{
			if (*bufc != start)
			{
				print_separator(&isep, buff, bufc);
			}

			XSAFESPRINTF(buff, bufc, "#%d", thing);
		}
	}

	boolexp_free(key);
}

/*
 * ---------------------------------------------------------------------------
 * fun_xcon:
 */

/**
 * @brief Can X locate Y
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player DBref of player
 * @param caller Not used
 * @param cause Not used
 * @param fargs Function's arguments
 * @param nfargs Not used
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_findable(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	dbref obj = match_thing(player, fargs[0]);
	dbref victim = match_thing(player, fargs[1]);

	if (!Good_obj(obj))
	{
		XSAFELBSTR("#-1 ARG1 NOT FOUND", buff, bufc);
	}
	else if (!Good_obj(victim))
	{
		XSAFELBSTR("#-1 ARG2 NOT FOUND", buff, bufc);
	}
	else
	{
		XSAFEBOOL(buff, bufc, locatable(obj, victim, obj));
	}
}

/**
 * @brief Can X examine Y. If X does not exist, 0 is returned. If Y, the
 *        object, does not exist, 0 is returned. If Y the object exists, but
 *        the optional attribute does not, X's ability to return Y the object
 *        is returned.
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player DBref of player
 * @param caller Not used
 * @param cause Not used
 * @param fargs Function's arguments
 * @param nfargs Not used
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_visible(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	dbref it = match_thing(player, fargs[0]), thing = NOTHING, aowner = NOTHING;
	int aflags = 0, atr = 0;
	ATTR *ap = NULL;

	if (!Good_obj(it))
	{
		XSAFELBCHR('0', buff, bufc);
		return;
	}

	if (parse_attrib(player, fargs[1], &thing, &atr, 1))
	{
		if (atr == NOTHING)
		{
			XSAFEBOOL(buff, bufc, Examinable(it, thing));
		}
		else
		{
			ap = atr_num(atr);
			atr_pget_info(thing, atr, &aowner, &aflags);
			XSAFEBOOL(buff, bufc, See_attr_all(it, thing, ap, aowner, aflags, 1));
		}
		return;
	}

	thing = match_thing(player, fargs[1]);
	int good = Good_obj(thing);
	XSAFEBOOL(buff, bufc, good ? Examinable(it, thing) : 0);
}

/**
 * @brief Returns 1 if player could set &lt;obj&gt;/&lt;attr&gt;.
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player DBref of player
 * @param caller Not used
 * @param cause Not used
 * @param fargs Function's arguments
 * @param nfargs Not used
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_writable(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	dbref it = match_thing(player, fargs[0]), thing = NOTHING, aowner = NOTHING;
	int aflags = 0, atr = 0, retval = 0;
	ATTR *ap = NULL;
	char *s = NULL;

	if (!Good_obj(it))
	{
		XSAFELBCHR('0', buff, bufc);
		return;
	}

	retval = parse_attrib(player, fargs[1], &thing, &atr, 1);

	/**
	 * Possibilities: retval is 0, which means we didn't match a thing.
	 * retval is NOTHING, which means we matched a thing but have a
	 * non-existent attribute. retval is 1; atr is either NOTHING
	 * (non-existent attribute or no permission to see), or a valid attr
	 * number. In the case of NOTHING we can't tell which it is, so must
	 * continue.
	 *
	 */
	if (retval == 0)
	{
		XSAFELBCHR('0', buff, bufc);
		return;
	}

	if ((retval == 1) && (atr != NOTHING))
	{
		ap = atr_num(atr);
		atr_pget_info(thing, atr, &aowner, &aflags);
		XSAFEBOOL(buff, bufc, Set_attr(it, thing, ap, aflags));
		return;
	}

	/**
	 * Non-existent attribute. Go see if it's settable.
	 *
	 */
	if (!fargs[1] || !*fargs[1])
	{
		XSAFELBCHR('0', buff, bufc);
		return;
	}

	if (((s = strchr(fargs[1], '/')) == NULL) || !*s++)
	{
		XSAFELBCHR('0', buff, bufc);
		return;
	}

	atr = mkattr(s);

	if ((atr <= 0) || ((ap = atr_num(atr)) == NULL))
	{
		XSAFELBCHR('0', buff, bufc);
		return;
	}

	atr_pget_info(thing, atr, &aowner, &aflags);
	XSAFEBOOL(buff, bufc, Set_attr(it, thing, ap, aflags));
}

/** @brief Does a key name something that is not an object, as "#-1"? */
static bool has_bad_object(const BOOLEXP *b)
{
	for (; b != TRUE_BOOLEXP && (b->type == BOOLEXP_AND || b->type == BOOLEXP_OR); b = b->sub2)
	{
		if (has_bad_object(b->sub1))
		{
			return true;
		}
	}

	while (b != TRUE_BOOLEXP && b->type != BOOLEXP_CONST)
	{
		if (b->type == BOOLEXP_ATR || b->type == BOOLEXP_EVAL)
		{
			return false; /* Here, sub1 is a text */
		}

		if (b->type == BOOLEXP_AND || b->type == BOOLEXP_OR)
		{
			return has_bad_object(b);
		}

		b = b->sub1;
	}

	return b != TRUE_BOOLEXP && b->thing < 0;
}

/**
 * @brief Read a key, and write it again in another form
 *
 * @param buff     Buffer of the result
 * @param bufc     Where to write next in it
 * @param player   Who does it
 * @param key      Switches
 * @param internal Write it with numbers, not with names
 * @param unparse  Lock
 */
static void convert_key(char *buff, char **bufc, dbref player, const char *key, bool internal, char *(*unparse)(dbref, BOOLEXP *))
{
	if (!*key)
	{
		return;
	}

	BOOLEXP *okey = boolexp_parse(player, key, internal);

	if (okey == TRUE_BOOLEXP || has_bad_object(okey))
	{
		boolexp_free(okey);
		XSAFELBSTR("#-1 I DON'T UNDERSTAND THAT KEY", buff, bufc);
		return;
	}

	char *text = unparse(player, okey);

	boolexp_free(okey);
	XSAFELBSTR(text, buff, bufc);
	XFREE(text);
}

/** @brief lockencode(\<key>): check a key as \@lock does, and write it with dbrefs */
void fun_lockencode(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	convert_key(buff, bufc, player, fargs[0], false, unparse_boolexp_quiet);
}

/** @brief lockdecode(\<encoded key>): write a key as lock() does, with the names of the players */
void fun_lockdecode(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	convert_key(buff, bufc, player, fargs[0], true, unparse_boolexp_function);
}

/**
 * @file object_attr_match.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Matching of $-commands and ^-listens on objects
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

/**
 * @brief Options to compile a regular expression for UTF-8 texts
 *
 * PCRE2 counts codes: a '.' can be a part of a character made of several ones, and \X is what the player sees.
 *
 * @param pattern Regular expression
 * @param text    Text to search, or NULL if it is not known yet
 * @return uint32_t Options to add. None if there are only ASCII characters: it is faster, with the same answer.
 * None either if the pattern is not valid, as in an old file: PCRE2 would refuse it
 */
uint32_t regex_options(const char *pattern, const char *text)
{
	if ((text && utf8_is_ascii(pattern) && utf8_is_ascii(text)) || !utf8_is_valid(pattern))
	{
		return 0;
	}

	/* \C is one byte: it would cut a character */
	return PCRE2_UTF | PCRE2_UCP | PCRE2_MATCH_INVALID_UTF | PCRE2_NEVER_BACKSLASH_C;
}

/*
 * ----------------------------------------------------------------------
 * regexp_match: Load a regular expression match and insert it into
 * registers. PCRE modifications adapted from PennMUSH.
 */

int regexp_match(char *pattern, char *str, int case_opt, char *args[], int nargs)
{
	int i;
	pcre2_code *re;
	pcre2_match_data *match_data;
	int errorcode;
	PCRE2_SIZE erroroffset;
	int subpatterns;

	re = pcre2_compile((PCRE2_SPTR)pattern, PCRE2_ZERO_TERMINATED, case_opt | regex_options(pattern, str), &errorcode, &erroroffset, NULL);
	if (re == NULL)
	{
		/*
		 * This is a matching error. We have an error message in
		 * errptr that we can ignore, since we're doing
		 * command-matching.
		 */
		return 0;
	}

	match_data = pcre2_match_data_create_from_pattern(re, NULL);

	/*
	 * Now we try to match the pattern. The relevant fields will
	 * automatically be filled in by this.
	 */
	if ((subpatterns = pcre2_match(re, (PCRE2_SPTR)str, strlen(str), 0, 0, match_data, NULL)) < 0)
	{
		pcre2_match_data_free(match_data);
		pcre2_code_free(re);
		return 0;
	}

	/*
	 * If we had too many subpatterns for the offsets vector, set the
	 * number to 1/3rd of the size of the offsets vector.
	 */
	if (subpatterns == 0)
	{
		subpatterns = PCRE_MAX_OFFSETS / 3;
	}

	/*
	 * Now we fill in our args vector. Note that in regexp matching, 0 is
	 * the entire string matched, and the parenthesized strings go from 1
	 * to 9. We DO PRESERVE THIS PARADIGM, for consistency with other
	 * languages.
	 */

	for (i = 0; i < nargs; i++)
	{
		args[i] = NULL;
	}

	for (i = 0; i < nargs; i++)
	{
		args[i] = XTEXT(LBUF_SIZE, "args[i]");
		PCRE2_SIZE arglen = LBUF_SIZE;

		if (pcre2_substring_copy_bynumber(match_data, i, (PCRE2_UCHAR *)args[i], &arglen) < 0)
		{
			/*
			 * Match behavior of wild(): clear out null values.
			 */
			XFREE(args[i]);
			args[i] = NULL;
		}
	}

	pcre2_match_data_free(match_data);
	pcre2_code_free(re);
	return 1;
}

/*
 * ----------------------------------------------------------------------
 * atr_match: Check attribute list for wild card matches and queue them.
 */

static int atr_match1(dbref thing, dbref parent, dbref player, char type, char *str, char *raw_str, int check_exclude, int hash_insert)
{
	dbref aowner;
	int match, attr, aflags, alen, i;
	char *buff, *s, *as;
	char *args[NUM_ENV_VARS];
	ATTR *ap;

	/*
	 * See if we can do it.  Silently fail if we can't.
	 */

	if (!could_doit(player, parent, A_LUSE))
	{
		return -1;
	}

	match = 0;
	buff = XTEXT(LBUF_SIZE, "buff");
	atr_push();

	for (attr = atr_head(parent, &as); attr; attr = atr_next(&as))
	{
		ap = atr_num(attr);

		/*
		 * Never check NOPROG attributes.
		 */

		if (!ap || (ap->flags & AF_NOPROG))
		{
			continue;
		}

		/*
		 * If we aren't the bottom level check if we saw this attr
		 * before.  Also exclude it if the attribute type is PRIVATE.
		 */

		if (check_exclude && ((ap->flags & AF_PRIVATE) || nhashfind(ap->number, &mushstate.parent_htab)))
		{
			continue;
		}

		atr_get_str(buff, parent, attr, &aowner, &aflags, &alen);

		/*
		 * Skip if private and on a parent
		 */

		if (check_exclude && (aflags & AF_PRIVATE))
		{
			continue;
		}

		/*
		 * If we aren't the top level remember this attr so we
		 * exclude it from now on.
		 */

		if (hash_insert)
			nhashadd(ap->number, (int *)&attr, &mushstate.parent_htab);

		/*
		 * Check for the leadin character after excluding the attrib
		 * This lets non-command attribs on the child block commands
		 * on the parent.
		 */

		if ((buff[0] != type) || (aflags & AF_NOPROG))
		{
			continue;
		}

		/*
		 * decode it: search for first un escaped :
		 */

		for (s = buff + 1; *s && ((*s != ':') || (*(s - 1) == '\\')); s++)
			;

		if (!*s)
		{
			continue;
		}

		*s++ = 0;

		if ((!(aflags & (AF_REGEXP | AF_RMATCH)) && wild(buff + 1, ((aflags & AF_NOPARSE) ? raw_str : str), args, NUM_ENV_VARS)) || ((aflags & AF_REGEXP) && regexp_match(buff + 1, ((aflags & AF_NOPARSE) ? raw_str : str), ((aflags & AF_CASE) ? 0 : PCRE2_CASELESS), args, NUM_ENV_VARS)) || ((aflags & AF_RMATCH) && register_match(buff + 1, ((aflags & AF_NOPARSE) ? raw_str : str), args, NUM_ENV_VARS)))
		{
			match = 1;

			if (aflags & AF_NOW)
			{
				process_cmdline(thing, player, s, args, NUM_ENV_VARS, NULL);
			}
			else
			{
				cque_wait_que(thing, player, 0, NOTHING, 0, s, args, NUM_ENV_VARS, mushstate.rdata);
			}

			for (i = 0; i < NUM_ENV_VARS; i++)
			{
				if (args[i])
				{
					XFREE(args[i]);
				}
			}
		}
	}

	XFREE(buff);
	atr_pop();
	return (match);
}

int atr_match(dbref thing, dbref player, char type, char *str, char *raw_str, int check_parents)
{
	int match, lev, result, exclude, insert;
	dbref parent;

	/*
	 * If thing is halted, or it doesn't have a COMMANDS flag and we're
	 * we're doing a $-match, don't check it.
	 */

	if (((type == AMATCH_CMD) && !Has_Commands(thing) && mushconf.req_cmds_flag) || Halted(thing))
	{
		return 0;
	}

	/*
	 * If not checking parents, just check the thing
	 */
	match = 0;

	if (!check_parents || Orphan(thing))
	{
		/* A lock that refuses is not a match */
		return atr_match1(thing, thing, player, type, str, raw_str, 0, 0) > 0;
	}

	/*
	 * Check parents, ignoring halted objects
	 */
	exclude = 0;
	insert = 1;
	nhashflush(&mushstate.parent_htab, 0);
	for (lev = 0, parent = thing; (Good_obj(parent) && (lev < mushconf.parent_nest_lim)); parent = Parent(parent), lev++)
	{
		if (!Good_obj(Parent(parent)))
		{
			insert = 0;
		}

		result = atr_match1(thing, parent, player, type, str, raw_str, exclude, insert);

		if (result > 0)
		{
			match = 1;
		}
		else if (result < 0)
		{
			return match;
		}

		exclude = 1;
	}
	return match;
}

/* match a list of things, using the no_command flag */

int list_check(dbref thing, dbref player, char type, char *str, char *raw_str, int check_parent, int *stop_status)
{
	int match;
	match = 0;

	while (thing != NOTHING)
	{
		if ((thing != player) && (atr_match(thing, player, type, str, raw_str, check_parent) > 0))
		{
			match = 1;

			if (Stop_Match(thing))
			{
				*stop_status = 1;
				return match;
			}
		}

		if (thing != Next(thing))
		{
			thing = Next(thing);
		}
		else
		{
			thing = NOTHING; /* make sure we don't
							  * infinite loop */
		}
	}

	return match;
}

int Hearer(dbref thing)
{
	char *as, *buff, *s;
	dbref aowner;
	int attr, aflags, alen;
	ATTR *ap;

	if (mushstate.inpipe && (thing == mushstate.poutobj))
	{
		return 1;
	}

	if (Connected(thing) || Puppet(thing) || H_Listen(thing))
	{
		return 1;
	}

	if (!Monitor(thing))
	{
		return 0;
	}

	buff = XTEXT(LBUF_SIZE, "buff");
	atr_push();

	for (attr = atr_head(thing, &as); attr; attr = atr_next(&as))
	{
		ap = atr_num(attr);

		if (!ap || (ap->flags & AF_NOPROG))
		{
			continue;
		}

		atr_get_str(buff, thing, attr, &aowner, &aflags, &alen);

		/*
		 * Make sure we can execute it
		 */

		if ((buff[0] != AMATCH_LISTEN) || (aflags & AF_NOPROG))
		{
			continue;
		}

		/*
		 * Make sure there's a : in it
		 */

		for (s = buff + 1; *s && (*s != ':'); s++)
			;

		if (*s == ':')
		{
			XFREE(buff);
			atr_pop();
			return 1;
		}
	}

	XFREE(buff);
	atr_pop();
	return 0;
}

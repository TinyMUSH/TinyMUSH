/**
 * @file object_attr_match.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Matching of $-commands and ^-listens on objects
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
 * @brief Options to compile a regular expression for UTF-8 texts
 *
 * PCRE2 counts codes: a '.' can be a part of a character made of several ones, and `\X` is what the player sees.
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

/**
 * @brief Search a text with a regular expression, within a limit
 *
 * Some expressions try so many ways to fit a text, as `(a+)+$`, that one search would hold the game for a
 * long time. All the searches of the server are done here.
 *
 * @param re      Regular expression
 * @param text    Text
 * @param size    Size of the text
 * @param start   Where the search starts
 * @param options Options of pcre2_match()
 * @param match   Gets the result
 * @param limit   REGEX_LIMIT, or REGEX_LIMIT_EACH for a search that is done for each attribute
 * @return As pcre2_match(): less than 0 if nothing was found, or if this takes too long
 */
int regex_search(const pcre2_code *re, const char *text, size_t size, size_t start, uint32_t options, pcre2_match_data *match, uint32_t limit)
{
	static pcre2_match_context *context = NULL;

	if (Too_Much_CPU())
	{
		return PCRE2_ERROR_MATCHLIMIT;
	}

	if (!context)
	{
		context = pcre2_match_context_create(NULL);
	}

	if (context)
	{
		pcre2_set_match_limit(context, limit);
	}

	return pcre2_match(re, (PCRE2_SPTR)text, size, start, options, match, context);
}

/**
 * @brief Load a regular expression match and insert it into registers
 *
 * PCRE modifications adapted from PennMUSH.
 *
 * @param pattern  Pattern
 * @param str      Text
 * @param case_opt PCRE2_CASELESS, or 0
 * @param args     Gets what the parts found
 * @param nargs    How many at most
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
	if ((subpatterns = regex_search(re, str, strlen(str), 0, 0, match_data, REGEX_LIMIT_EACH)) < 0)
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

/**
 * @brief Cut a $-command or a ^-listen after its pattern: at the first ':' that is not escaped
 *
 * @param text Text of the attribute. Its pattern starts at the second character
 * @return What to run, or NULL if this is not a command
 */
char *cut_pattern(char *text)
{
	for (char *s = text + 1; *s; s++)
	{
		if (*s == ':' && *(s - 1) != '\\')
		{
			*s = '\0';
			return s + 1;
		}
	}

	return NULL;
}

/**
 * @brief Compare a text with a pattern, in the way that the flags of its attribute say
 *
 * @param pattern Pattern
 * @param text    Text
 * @param aflags  Flags of the attribute
 * @param args    Gets what the parts found
 */
static bool pattern_matches(char *pattern, char *text, int aflags, char *args[])
{
	return (!(aflags & (AF_REGEXP | AF_RMATCH)) && wild(pattern, text, args, NUM_ENV_VARS)) ||
		   ((aflags & AF_REGEXP) && regexp_match(pattern, text, (aflags & AF_CASE) ? 0 : PCRE2_CASELESS, args, NUM_ENV_VARS)) ||
		   ((aflags & AF_RMATCH) && register_match(pattern, text, args, NUM_ENV_VARS));
}

/**
 * @brief Find the $-commands of an object that match a text, without running them
 *
 * Call it for the object, then for its parents. nhashflush() must empty mushstate.parent_htab before.
 *
 * @param player	Who asks: only the attributes that this object can see are named
 * @param thing		Object, or parent
 * @param text		Command
 * @param is_parent	Is it a parent? What an object below has, and the private attributes, are then ignored
 * @param count		Number of attributes that match
 * @return Their names, to release with XFREE()
 */
char *matching_commands(dbref player, dbref thing, char *text, bool is_parent, int *count)
{
	char *names = XTEXT(LBUF_SIZE, "names"), *end = names, *buff = XTEXT(LBUF_SIZE, "buff"), *as = NULL;

	*count = 0;
	atr_push();

	for (int attr = atr_head(thing, &as); attr; attr = atr_next(&as))
	{
		ATTR *ap = atr_num(attr);
		char *args[NUM_ENV_VARS] = {NULL};
		dbref aowner = NOTHING;
		int aflags = 0, alen = 0;

		if (!ap || (ap->flags & AF_NOPROG) || (is_parent && ((ap->flags & AF_PRIVATE) || nhashfind(ap->number, &mushstate.parent_htab))))
		{
			continue;
		}

		atr_get_str(buff, thing, attr, &aowner, &aflags, &alen);

		if (is_parent && (aflags & AF_PRIVATE))
		{
			continue;
		}

		nhashadd(ap->number, (int *)&mushstate.parent_htab, &mushstate.parent_htab);

		if (buff[0] != AMATCH_CMD || (aflags & AF_NOPROG) || !See_attr(player, thing, ap, aowner, aflags) || !cut_pattern(buff) || !pattern_matches(buff + 1, text, aflags, args))
		{
			continue;
		}

		if ((*count)++)
		{
			XSAFELBCHR(' ', names, &end);
		}

		XSAFELBSTR((char *)ap->name, names, &end);

		for (int i = 0; i < NUM_ENV_VARS; i++)
		{
			XFREE(args[i]);
		}
	}

	atr_pop();
	XFREE(buff);
	return names;
}

/**
 * @brief Look for a command or a listen in the attributes that an object has itself, and run it
 *
 * @param thing         Object that runs it
 * @param parent        Object that has the attributes: the same, or one of its parents
 * @param player        Who speaks
 * @param type          `$` or `^`
 * @param str           Text
 * @param raw_str       Text before its spaces were removed
 * @param check_exclude Leave out what a child already has, or does not inherit
 * @param hash_insert   Remember them, for the next parent
 * @param hook          How to run them, or NULL for the queue
 * @return 1 if something was found, 0 if not, -1 if the object cannot be used
 */
static int atr_match1(dbref thing, dbref parent, dbref player, char type, char *str, char *raw_str, int check_exclude, int hash_insert, const MATCHHOOK *hook)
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

		if (hook && (hook->atr != NOTHING) && (hook->atr != attr))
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

		s = cut_pattern(buff);

		if (!s)
		{
			continue;
		}

		if (pattern_matches(buff + 1, (aflags & AF_NOPARSE) ? raw_str : str, aflags, args))
		{
			match = 1;

			if (hook && !(aflags & AF_NOPARSE))
			{
				hook->evaluate(hook->data, args);
			}

			if ((aflags & AF_NOW) || (hook && hook->now))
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

/**
 * @brief As atr_match(), in the way that \@hook asks
 *
 * @param thing         Object
 * @param player        Who speaks
 * @param type          `$` or `^`
 * @param str           Text
 * @param raw_str       Text before its spaces were removed
 * @param check_parents Also look in the parents
 * @param hook          How to run them, or NULL for the queue
 * @return More than 0 if something was found
 */
static int atr_match_with(dbref thing, dbref player, char type, char *str, char *raw_str, int check_parents, const MATCHHOOK *hook)
{
	int match, lev, result, exclude, insert;
	dbref parent;

	/*
	 * If thing is halted, or it doesn't have a COMMANDS flag and we're
	 * we're doing a $-match, don't check it. A hook names its object: it
	 * does not need the flag.
	 */

	if (((type == AMATCH_CMD) && !hook && !Has_Commands(thing) && mushconf.req_cmds_flag) || Halted(thing))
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
		return atr_match1(thing, thing, player, type, str, raw_str, 0, 0, hook) > 0;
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

		result = atr_match1(thing, parent, player, type, str, raw_str, exclude, insert, hook);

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

/**
 * @brief Look for the commands or the listens of an object that fit a text, and run them
 *
 * @param thing         Object
 * @param player        Who speaks
 * @param type          `$` or `^`
 * @param str           Text
 * @param raw_str       Text before its spaces were removed
 * @param check_parents Also look in the parents
 * @return More than 0 if something was found
 */
int atr_match(dbref thing, dbref player, char type, char *str, char *raw_str, int check_parents)
{
	return atr_match_with(thing, player, type, str, raw_str, check_parents, NULL);
}

/**
 * @brief Run the $-commands of a hook that match a command
 *
 * The locks and the flags of the object count, as for its other $-commands.
 *
 * @param thing Object
 * @param player Who typed the command
 * @param text Command, not evaluated
 * @param hook Which attribute, and how
 * @return bool false if nothing matched: the command does what it always does
 */
bool atr_match_hook(dbref thing, dbref player, char *text, const MATCHHOOK *hook)
{
	return atr_match_with(thing, player, AMATCH_CMD, text, text, 1, hook) > 0;
}

/**
 * @brief Match a list of things, using the no_command flag
 *
 * @param thing        First object of the list
 * @param player       Who speaks
 * @param type         `$` or `^`
 * @param str          Text
 * @param raw_str      Text before its spaces were removed
 * @param check_parent Also look in the parents
 * @param stop_status  Becomes 1 if an object says to stop
 */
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

/**
 * @brief Can this object hear: is it connected, a puppet, or does it listen?
 *
 * @return 1 or 0
 */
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

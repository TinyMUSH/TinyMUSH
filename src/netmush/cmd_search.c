/**
 * @file cmd_search.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Search of the database: \@search, \@mark and search()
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

#include <ctype.h>
#include <string.h>

/**
 * @brief Helper to batch notifications: flush accumulated lines in outbuf
 *
 * @param player Who does it
 * @param outbuf Buffer
 * @param bp     Where to write next in it
 */
static void flush_lines(dbref player, char *outbuf, char **bp)
{
	if (*bp > outbuf)
	{
		**bp = '\0';
		notify(player, outbuf);
		*bp = outbuf;
	}
}

/**
 * @brief Add a complete line to outbuf
 *
 * If there is no room for it, send what is there first.
 *
 * @param player Who does it
 * @param outbuf Buffer
 * @param bp     Where to write next in it
 * @param line   Line
 */
static void add_line(dbref player, char *outbuf, char **bp, char *line)
{
	if (strlen(line) >= (size_t)(LBUF_SIZE - 1 - (*bp - outbuf)))
	{
		flush_lines(player, outbuf, bp);
	}

	XSAFELBSTR(line, outbuf, bp);
}

/** What the restriction of a class of search is */
typedef enum
{
	SEARCH_NAME,   /*!< Start of a name */
	SEARCH_EVAL,   /*!< Expression, with ## for the object */
	SEARCH_UEVAL,  /*!< Object/attribute, with %0 for the object */
	SEARCH_TYPE,   /*!< Type of object */
	SEARCH_FLAGS,  /*!< Letters of flags */
	SEARCH_POWER,  /*!< Power */
	SEARCH_PARENT, /*!< Parent object */
	SEARCH_ZONE    /*!< Zone object */
} SEARCH_KIND;

typedef struct
{
	const char *name;
	SEARCH_KIND kind;
	int type; /*!< Type of the objects to find, or NOTYPE */
} SEARCH_CLASS;

/**
 * @brief The classes of search. A player may shorten a name: the first class
 * that starts with what the player wrote is used, so the order matters.
 */
static const SEARCH_CLASS search_classes[] = {
	{"exits", SEARCH_NAME, TYPE_EXIT},
	{"evaluate", SEARCH_EVAL, NOTYPE},
	{"eplayer", SEARCH_EVAL, TYPE_PLAYER},
	{"eroom", SEARCH_EVAL, TYPE_ROOM},
	{"eobject", SEARCH_EVAL, TYPE_THING},
	{"ething", SEARCH_EVAL, TYPE_THING},
	{"eexit", SEARCH_EVAL, TYPE_EXIT},
	{"flags", SEARCH_FLAGS, NOTYPE},
	{"name", SEARCH_NAME, NOTYPE},
	{"objects", SEARCH_NAME, TYPE_THING},
	{"players", SEARCH_NAME, TYPE_PLAYER},
	{"parent", SEARCH_PARENT, NOTYPE},
	{"power", SEARCH_POWER, NOTYPE},
	{"rooms", SEARCH_NAME, TYPE_ROOM},
	{"type", SEARCH_TYPE, NOTYPE},
	{"things", SEARCH_NAME, TYPE_THING},
	{"ueval", SEARCH_UEVAL, NOTYPE},
	{"uplayer", SEARCH_UEVAL, TYPE_PLAYER},
	{"uroom", SEARCH_UEVAL, TYPE_ROOM},
	{"uobject", SEARCH_UEVAL, TYPE_THING},
	{"uthing", SEARCH_UEVAL, TYPE_THING},
	{"uexit", SEARCH_UEVAL, TYPE_EXIT},
	{"zone", SEARCH_ZONE, NOTYPE},
	{NULL, SEARCH_NAME, NOTYPE}};

/** @brief The types of the class `type`. The order matters here too. */
static const struct
{
	const char *name;
	int type;
	FLAG flags; /*!< Third word of the flags that they have */
} search_types[] = {
	{"rooms", TYPE_ROOM, 0},
	{"exits", TYPE_EXIT, 0},
	{"objects", TYPE_THING, 0},
	{"things", TYPE_THING, 0},
	{"garbage", TYPE_GARBAGE, 0},
	{"players", TYPE_PLAYER, 0},
	{"agents", TYPE_PLAYER, AI_AGENT},
	{NULL, NOTYPE, 0}};

/**
 * @brief Cut `[<player>] [<class>=<restriction>...]` in three parts.
 *
 * @param arg        Text to cut. On return, the restriction
 * @param pname      Name of the player, or an empty text
 * @param searchtype Name of the class, or an empty text
 */
static void _search_split(char **arg, char **pname, char **searchtype)
{
	*pname = parse_to(arg, '=', EV_STRIP_TS);
	*searchtype = (char *)"";

	if (!*pname || !**pname)
	{
		*pname = (char *)"me";
	}
	else
	{
		for (char *t = *pname; *t; t++)
		{
			*t = tolower(*t);
		}
	}

	if (*arg && **arg)
	{
		char *space = strrchr(*pname, ' ');

		if (space)
		{
			*space = '\0';
			*searchtype = space + 1;
		}
		else
		{
			*searchtype = *pname;
			*pname = (char *)"";
		}
	}

	/* If the player name is quoted, strip the quotes */
	size_t len = strlen(*pname);

	if ((len > 1) && (**pname == '"') && ((*pname)[len - 1] == '"'))
	{
		(*pname)[len - 1] = '\0';
		(*pname)++;
	}
}

/**
 * @brief Find the owner of the objects to search.
 *
 * @param player Who does it
 * @param pname  Name, or nothing for the player
 * @param parm   Search
 */
static bool _search_owner(dbref player, char *pname, SEARCH *parm)
{
	if (!*pname)
	{
		parm->s_rst_owner = parm->s_wizard ? ANY_OWNER : player;
		return true;
	}

	if (pname[0] == '#')
	{
		parm->s_rst_owner = parse_dbref(&pname[1]);

		if (!Good_obj(parm->s_rst_owner) || (Typeof(parm->s_rst_owner) != TYPE_PLAYER))
		{
			parm->s_rst_owner = NOTHING;
		}
	}
	else if (strcmp(pname, "me") == 0)
	{
		parm->s_rst_owner = player;
	}
	else
	{
		parm->s_rst_owner = lookup_player(player, pname, 1);
	}

	if (parm->s_rst_owner == NOTHING)
	{
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "%s: No such player", pname);
		return false;
	}

	return true;
}

/**
 * @brief Search a type of object: `type=<name>`.
 *
 * @param player Who does it
 * @param name   Type
 * @param parm   Search
 */
static bool _search_type(dbref player, char *name, SEARCH *parm)
{
	if (!*name)
	{
		return true;
	}

	for (int i = 0; search_types[i].name; i++)
	{
		if (string_prefix(search_types[i].name, name))
		{
			parm->s_rst_type = search_types[i].type;
			parm->s_fset.word3 |= search_types[i].flags;
			return true;
		}
	}

	notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "%s: unknown type", name);
	return false;
}

/**
 * @brief Get the text of a u-function, `<object>/<attribute>`.
 *
 * @param player Who does it
 * @param name   `<object>/<attribute>`
 * @param parm   Search
 */
static bool _search_ufunction(dbref player, char *name, SEARCH *parm)
{
	dbref thing, aowner;
	int attrib, aflags, alen;

	if (parse_attrib(player, name, &thing, &attrib, 0) && (attrib != NOTHING) && atr_num(attrib))
	{
		char *text = atr_pget(thing, attrib, &aowner, &aflags, &alen);

		if (*text)
		{
			parm->s_rst_ufuntxt = text;
			return true;
		}

		XFREE(text);
	}

	notify(player, "No match for u-function.");
	return false;
}

/**
 * @brief Set what to search from the class and its restriction.
 *
 * @param player      DBref of the player
 * @param searchtype  Name of the class, may be shortened. Empty: every object
 * @param restriction What follows the `=`
 * @param any_owner   The player did not write the name of an owner
 * @param parm        Search to fill
 * @return false if the search is wrong. The player is told why
 */
static bool _search_class(dbref player, char *searchtype, char *restriction, bool any_owner, SEARCH *parm)
{
	const SEARCH_CLASS *class = search_classes;

	if (!*searchtype)
	{
		return true;
	}

	while (class->name && !string_prefix(class->name, searchtype))
	{
		class++;
	}

	if (!class->name)
	{
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "%s: unknown class", searchtype);
		return false;
	}

	parm->s_rst_type = class->type;

	switch (class->kind)
	{
	case SEARCH_NAME:
		parm->s_rst_name = restriction;
		any_owner = any_owner && (class->type == TYPE_PLAYER);
		break;

	case SEARCH_EVAL:
		parm->s_rst_eval = restriction;
		return true;

	case SEARCH_UEVAL:
		return _search_ufunction(player, restriction, parm);

	case SEARCH_FLAGS:
		/* This may also set the type */
		return convert_flags(player, restriction, &parm->s_fset, &parm->s_rst_type);

	case SEARCH_POWER:
		return decode_power(player, restriction, &parm->s_pset);

	case SEARCH_TYPE:
		if (!_search_type(player, restriction, parm))
		{
			return false;
		}

		any_owner = any_owner && (parm->s_rst_type == TYPE_PLAYER);
		break;

	case SEARCH_PARENT:
		parm->s_parent = match_controlled(player, restriction);

		if (!Good_obj(parm->s_parent))
		{
			return false;
		}

		break;

	case SEARCH_ZONE:
		parm->s_zone = match_controlled(player, restriction);

		if (!Good_obj(parm->s_zone))
		{
			return false;
		}

		break;
	}

	/* Anyone may see the list of the players, and the children of their own objects */
	if (any_owner)
	{
		parm->s_rst_owner = ANY_OWNER;
	}

	return true;
}

/** @brief Check that the player has the right to do the search, and the money. */
static bool _search_allowed(dbref player, SEARCH *parm)
{
	if (!parm->s_wizard && (parm->s_rst_type != TYPE_PLAYER) && (parm->s_rst_owner != player) && (parm->s_rst_owner != ANY_OWNER))
	{
		notify(player, "You need a search warrant to do that!");
		return false;
	}

	if (!payfor(player, mushconf.searchcost))
	{
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "You don't have enough %s to search. (You need %d)", mushconf.many_coins, mushconf.searchcost);
		return false;
	}

	return true;
}

/**
 * @brief Read the argument of \@search, \@mark and search().
 *
 * @param player    DBref of the player
 * @param searchfor `[<player>] [<class>=<restriction>[,<low>[,<high>]]]`. It is changed, and
 *                  the search uses it: it must stay until search_perform()
 * @param parm      Search to fill. search_perform() frees it
 * @return 1, or 0 if the search is wrong or refused. The player is told why
 */
int search_setup(dbref player, char *searchfor, SEARCH *parm)
{
	char *pname, *searchtype;

	XMEMSET(parm, 0, sizeof(SEARCH));
	parm->s_owner = Owner(player);
	parm->s_wizard = Search(player);
	parm->s_rst_type = NOTYPE;
	parm->s_parent = NOTHING;
	parm->s_zone = NOTHING;
	_search_split(&searchfor, &pname, &searchtype);
	parse_range(&searchfor, &parm->low_bound, &parm->high_bound);

	/* Clamp to valid db range. If low_bound is above high_bound, nothing is found. */
	if (parm->low_bound < 0)
	{
		parm->low_bound = 0;
	}

	if (parm->high_bound >= mushstate.db_top)
	{
		parm->high_bound = mushstate.db_top - 1;
	}

	if (!_search_owner(player, pname, parm) || !_search_class(player, searchtype, searchfor, !*pname, parm))
	{
		return 0;
	}

	if (!_search_allowed(player, parm))
	{
		XFREE(parm->s_rst_ufuntxt);
		return 0;
	}

	return 1;
}

/**
 * @brief Make the list of the objects that a search asks for
 *
 * @param player Who searches
 * @param cause  Object that started everything
 * @param parm   Search
 */
void search_perform(dbref player, dbref cause, SEARCH *parm)
{
	FLAG thing1flags, thing2flags, thing3flags;
	POWER thing1powers, thing2powers;
	dbref thing;
	char *buff, *buff2, *atext, *result, *bp, *str;
	int save_invk_ctr;
	buff = XMALLOC(SBUF_SIZE, "buff");
	save_invk_ctr = mushstate.func_invk_ctr;

	if (parm->s_rst_ufuntxt)
	{
		atext = XMALLOC(LBUF_SIZE, "atext");
	}
	else
	{
		atext = NULL;
	}

	/* Reuse a single result buffer across evaluations to reduce churn */
	result = XMALLOC(LBUF_SIZE, "result");

	for (thing = parm->low_bound; thing <= parm->high_bound; thing++)
	{
		mushstate.func_invk_ctr = save_invk_ctr;

		/*
		 * Check for matching type
		 */

		if ((parm->s_rst_type != NOTYPE) && (parm->s_rst_type != Typeof(thing)))
		{
			continue;
		}

		/*
		 * Check for matching owner
		 */

		if ((parm->s_rst_owner != ANY_OWNER) && (parm->s_rst_owner != Owner(thing)))
		{
			continue;
		}

		/*
		 * Check for matching parent
		 */

		if ((parm->s_parent != NOTHING) && (parm->s_parent != Parent(thing)))
		{
			continue;
		}

		/*
		 * Check for matching zone
		 */

		if ((parm->s_zone != NOTHING) && (parm->s_zone != Zone(thing)))
		{
			continue;
		}

		/*
		 * Check for matching flags
		 */
		thing3flags = Flags3(thing);
		thing2flags = Flags2(thing);
		thing1flags = Flags(thing);

		if ((thing1flags & parm->s_fset.word1) != parm->s_fset.word1)
		{
			continue;
		}

		if ((thing2flags & parm->s_fset.word2) != parm->s_fset.word2)
		{
			continue;
		}

		if ((parm->s_fset.word2 & CONNECTED) && isPlayer(thing) && hidden_from(player, thing))
		{
			continue;
		}

		if ((thing3flags & parm->s_fset.word3) != parm->s_fset.word3)
		{
			continue;
		}

		if ((Module_flags(thing) & parm->s_fset.module) != parm->s_fset.module || (Module_powers(thing) & parm->s_pset.module) != parm->s_pset.module)
		{
			continue;
		}

		/*
		 * Check for matching power
		 */
		thing1powers = Powers(thing);
		thing2powers = Powers2(thing);

		if ((thing1powers & parm->s_pset.word1) != parm->s_pset.word1)
		{
			continue;
		}

		if ((thing2powers & parm->s_pset.word2) != parm->s_pset.word2)
		{
			continue;
		}

		/*
		 * Check for matching name
		 */

		if (parm->s_rst_name != NULL)
		{
			if (!string_prefix((char *)PureName(thing), parm->s_rst_name))
			{
				continue;
			}
		}

		/*
		 * Check for successful evaluation
		 */

		if (parm->s_rst_eval != NULL)
		{
			if (isGarbage(thing))
			{
				continue;
			}

			XSPRINTF(buff, "#%d", thing);
			buff2 = replace_string(BOUND_VAR, buff, parm->s_rst_eval);
			bp = result;
			str = buff2;
			eval_expression_string(result, &bp, player, cause, cause, EV_FCHECK | EV_EVAL | EV_NOTRACE, &str, (char **)NULL, 0);
			XFREE(buff2);

			if (!*result || !xlate(result))
			{
				continue;
			}
		}

		if (parm->s_rst_ufuntxt != NULL)
		{
			if (isGarbage(thing))
			{
				continue;
			}

			XSPRINTF(buff, "#%d", thing);
			bp = result;
			XSTRCPY(atext, parm->s_rst_ufuntxt);
			str = atext;
			eval_expression_string(result, &bp, player, cause, cause, EV_FCHECK | EV_EVAL | EV_NOTRACE, &str, &buff, 1);

			if (!*result || !xlate(result))
			{
				continue;
			}
		}

		/*
		 * It passed everything.  Amazing.
		 */
		olist_add(thing);
	}

	XFREE(buff);

	if (atext)
	{
		XFREE(atext);
	}

	if (parm->s_rst_ufuntxt)
	{
		XFREE(parm->s_rst_ufuntxt);
	}

	XFREE(result);
	mushstate.func_invk_ctr = save_invk_ctr;
}

/**
 * @brief Mark the objects that were found, or remove their mark
 *
 * @param player Who searches
 * @param key    SRCH_MARK or SRCH_UNMARK
 */
static void search_mark(dbref player, int key)
{
	dbref thing;
	int nchanged, is_marked;
	nchanged = 0;

	for (thing = olist_first(); thing != NOTHING; thing = olist_next())
	{
		is_marked = Marked(thing);

		/*
		 * Don't bother checking if marking and already marked * (or
		 * * * * if unmarking and not marked)
		 */

		if (((key == SRCH_MARK) && is_marked) || ((key == SRCH_UNMARK) && !is_marked))
		{
			continue;
		}

		/*
		 * Toggle the mark bit and update the counters
		 */
		if (key == SRCH_MARK)
		{
			Mark(thing);
			nchanged++;
		}
		else
		{
			Unmark(thing);
			nchanged++;
		}
	}

	notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "%d objects %smarked", nchanged, ((key == SRCH_MARK) ? "" : "un"));
	return;
}

/**
 * @brief The commands \@search, \@mark and \@unmark
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    SRCH_*
 * @param arg    Search
 */
void do_search(dbref player, dbref cause, int key, char *arg)
{
	int flag, destitute;
	int rcount, ecount, tcount, pcount, gcount;
	char *buff, *outbuf, *bp, *line, *lp;
	dbref thing, from, to;
	SEARCH searchparm;

	if ((key != SRCH_SEARCH) && (mushconf.control_flags & CF_DBCHECK))
	{
		er_mark_disabled(player);
		return;
	}

	if (!search_setup(player, arg, &searchparm))
	{
		return;
	}

	olist_push();
	search_perform(player, cause, &searchparm);
	destitute = 1;

	/*
	 * If we are doing a @mark command, handle that here.
	 */

	if (key != SRCH_SEARCH)
	{
		search_mark(player, key);
		olist_pop();
		return;
	}

	outbuf = XMALLOC(LBUF_SIZE, "outbuf");
	line = XMALLOC(LBUF_SIZE, "line");
	rcount = ecount = tcount = pcount = gcount = 0;

	/*
	 * room search
	 */
	if (searchparm.s_rst_type == TYPE_ROOM || searchparm.s_rst_type == NOTYPE)
	{
		flag = 1;
		bp = outbuf;

		for (thing = olist_first(); thing != NOTHING; thing = olist_next())
		{
			if (Typeof(thing) != TYPE_ROOM)
			{
				continue;
			}

			if (flag)
			{
				flag = 0;
				destitute = 0;
				notify(player, "ROOMS:");
			}

			lp = line;
			buff = unparse_object(player, thing, 0);
			XSAFELBSTR(buff, line, &lp);
			XSAFELBSTR("\r\n", line, &lp);
			XFREE(buff);
			add_line(player, outbuf, &bp, line);
			rcount++;
		}
		flush_lines(player, outbuf, &bp);
	}

	/*
	 * exit search
	 */
	if (searchparm.s_rst_type == TYPE_EXIT || searchparm.s_rst_type == NOTYPE)
	{
		flag = 1;
		bp = outbuf;

		for (thing = olist_first(); thing != NOTHING; thing = olist_next())
		{
			if (Typeof(thing) != TYPE_EXIT)
			{
				continue;
			}

			if (flag)
			{
				flag = 0;
				destitute = 0;
				notify(player, "EXITS:");
			}

			from = Exits(thing);
			to = Location(thing);

			lp = line;
			buff = unparse_object(player, thing, 0);
			XSAFELBSTR(buff, line, &lp);
			XFREE(buff);
			XSAFELBSTR((char *)" [from ", line, &lp);
			if (from == NOTHING)
			{
				XSAFELBSTR((char *)"NOWHERE", line, &lp);
			}
			else
			{
				buff = unparse_object(player, from, 0);
				XSAFELBSTR(buff, line, &lp);
				XFREE(buff);
			}
			XSAFELBSTR((char *)" to ", line, &lp);
			if (to == NOTHING)
			{
				XSAFELBSTR((char *)"NOWHERE", line, &lp);
			}
			else
			{
				buff = unparse_object(player, to, 0);
				XSAFELBSTR(buff, line, &lp);
				XFREE(buff);
			}
			XSAFELBSTR("]\r\n", line, &lp);
			add_line(player, outbuf, &bp, line);
			ecount++;
		}
		flush_lines(player, outbuf, &bp);
	}

	/*
	 * object search
	 */
	if (searchparm.s_rst_type == TYPE_THING || searchparm.s_rst_type == NOTYPE)
	{
		flag = 1;
		bp = outbuf;

		for (thing = olist_first(); thing != NOTHING; thing = olist_next())
		{
			if (Typeof(thing) != TYPE_THING)
			{
				continue;
			}

			if (flag)
			{
				flag = 0;
				destitute = 0;
				notify(player, "OBJECTS:");
			}

			lp = line;
			buff = unparse_object(player, thing, 0);
			XSAFELBSTR(buff, line, &lp);
			XFREE(buff);
			XSAFELBSTR((char *)" [owner: ", line, &lp);
			buff = unparse_object(player, Owner(thing), 0);
			XSAFELBSTR(buff, line, &lp);
			XFREE(buff);
			XSAFELBSTR("]\r\n", line, &lp);
			add_line(player, outbuf, &bp, line);
			tcount++;
		}
		flush_lines(player, outbuf, &bp);
	}

	/*
	 * garbage search
	 */
	if (searchparm.s_rst_type == TYPE_GARBAGE || searchparm.s_rst_type == NOTYPE)
	{
		flag = 1;
		bp = outbuf;

		for (thing = olist_first(); thing != NOTHING; thing = olist_next())
		{
			if (Typeof(thing) != TYPE_GARBAGE)
			{
				continue;
			}

			if (flag)
			{
				flag = 0;
				destitute = 0;
				notify(player, "GARBAGE:");
			}

			lp = line;
			buff = unparse_object(player, thing, 0);
			XSAFELBSTR(buff, line, &lp);
			XFREE(buff);
			XSAFELBSTR((char *)" [owner: ", line, &lp);
			buff = unparse_object(player, Owner(thing), 0);
			XSAFELBSTR(buff, line, &lp);
			XFREE(buff);
			XSAFELBSTR("]\r\n", line, &lp);
			add_line(player, outbuf, &bp, line);
			gcount++;
		}
		flush_lines(player, outbuf, &bp);
	}

	/*
	 * player search
	 */
	if (searchparm.s_rst_type == TYPE_PLAYER || searchparm.s_rst_type == NOTYPE)
	{
		flag = 1;
		bp = outbuf;

		for (thing = olist_first(); thing != NOTHING; thing = olist_next())
		{
			if (Typeof(thing) != TYPE_PLAYER)
			{
				continue;
			}

			if (flag)
			{
				flag = 0;
				destitute = 0;
				notify(player, "PLAYERS:");
			}

			lp = line;
			buff = unparse_object(player, thing, 0);
			XSAFELBSTR(buff, line, &lp);
			XFREE(buff);

			if (searchparm.s_wizard)
			{
				XSAFELBSTR((char *)" [location: ", line, &lp);
				buff = unparse_object(player, Location(thing), 0);
				XSAFELBSTR(buff, line, &lp);
				XFREE(buff);
				XSAFELBCHR(']', line, &lp);
			}

			XSAFELBSTR("\r\n", line, &lp);
			add_line(player, outbuf, &bp, line);
			pcount++;
		}
		flush_lines(player, outbuf, &bp);
	}

	/*
	 * if nothing found matching search criteria
	 */

	if (destitute)
	{
		notify(player, "Nothing found.");
	}
	else
	{
		XSPRINTF(outbuf, "Found:  Rooms...%d  Exits...%d  Objects...%d  Players...%d  Garbage...%d", rcount, ecount, tcount, pcount, gcount);
		notify(player, outbuf);
	}

	XFREE(line);
	XFREE(outbuf);
	olist_pop();
}

/** @brief Regular \@find command */
void do_find(dbref player, dbref cause, int key, char *name)
{
	dbref i, low_bound, high_bound;
	char *buff;

	if (!payfor(player, mushconf.searchcost))
	{
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "You don't have enough %s.", mushconf.many_coins);
		return;
	}

	parse_range(&name, &low_bound, &high_bound);

	for (i = low_bound; i <= high_bound; i++)
	{
		if ((Typeof(i) != TYPE_EXIT) && Controls(player, i) && (!*name || string_match(PureName(i), name)))
		{
			buff = unparse_object(player, i, 0);
			notify(player, buff);
			XFREE(buff);
		}
	}

	notify(player, "***End of List***");
}

/** @brief \@whereis: tell where a player is, and tell the player who asked */
void do_whereis(dbref player, dbref cause, int key, char *name)
{
	const dbref target = *name ? lookup_player(player, name, 1) : NOTHING;

	if (!Good_obj(target))
	{
		notify(player, *name ? "I don't recognize that player." : "Which player?");
		return;
	}

	const bool found = Has_location(target) && Good_obj(Location(target)) && locatable(player, target, cause) && (!Hidden(target) || See_Hidden(player));

	if (found)
	{
		char *place = unparse_object(player, Location(target), 0);
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "%s is at: %s", Name(target), place);
		XFREE(place);
	}
	else
	{
		notify(player, "That player wishes to have some privacy.");
	}

	if (target != player && !See_All(player))
	{
		notify_check(target, target, MSG_PUP_ALWAYS | MSG_ME, found ? "%s has just located your position." : "%s tried to locate you and failed.", Name(player));
	}
}

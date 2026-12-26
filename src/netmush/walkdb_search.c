/**
 * @file walkdb_search.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Search of the database: @search, @mark and search()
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

#include <ctype.h>
#include <string.h>

/* Helper to batch notifications: flush accumulated lines in outbuf */
static void flush_lines(dbref player, char *outbuf, char **bp)
{
	if (*bp > outbuf)
	{
		**bp = '\0';
		notify(player, outbuf);
		*bp = outbuf;
	}
}

/* Add a complete line to outbuf. If there is no room for it, send what is there first. */
static void add_line(dbref player, char *outbuf, char **bp, char *line)
{
	if (strlen(line) >= (size_t)(LBUF_SIZE - 1 - (*bp - outbuf)))
	{
		flush_lines(player, outbuf, bp);
	}

	XSAFELBSTR(line, outbuf, bp);
}

/*
 * ---------------------------------------------------------------------------
 * * do_search: Walk the db reporting various things (or setting/clearing
 * * mark bits)
 */

int search_setup(dbref player, char *searchfor, SEARCH *parm)
{
	char *pname, *searchtype, *t;
	int err;
	dbref thing, aowner;
	int attrib, aflags, alen;
	ATTR *attr;
	/*
	 * Crack arg into <pname> <type>=<targ>,<low>,<high>
	 */
	pname = parse_to(&searchfor, '=', EV_STRIP_TS);

	if (!pname || !*pname)
	{
		pname = (char *)"me";
	}
	else
		for (t = pname; *t; t++)
		{
			if (isupper(*t))
			{
				*t = tolower(*t);
			}
		}

	if (searchfor && *searchfor)
	{
		searchtype = strrchr(pname, ' ');

		if (searchtype)
		{
			*searchtype++ = '\0';
		}
		else
		{
			searchtype = pname;
			pname = (char *)"";
		}
	}
	else
	{
		searchtype = (char *)"";
	}

	/*
	 * If the player name is quoted, strip the quotes
	 */

	if (*pname == '\"')
	{
		err = strlen(pname) - 1;

		if (err > 0 && pname[err] == '"')
		{
			pname[err] = '\0';
			pname++;
		}
	}

	/*
	 * Strip any range arguments
	 */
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
	/*
	 * set limits on who we search
	 */
	parm->s_owner = Owner(player);
	parm->s_wizard = Search(player);
	parm->s_rst_owner = NOTHING;

	if (!*pname)
	{
		parm->s_rst_owner = parm->s_wizard ? ANY_OWNER : player;
	}
	else if (pname[0] == '#')
	{
		parm->s_rst_owner = parse_dbref(&pname[1]);

		if (!Good_obj(parm->s_rst_owner))
		{
			parm->s_rst_owner = NOTHING;
		}
		else if (Typeof(parm->s_rst_owner) != TYPE_PLAYER)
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
		return 0;
	}

	/*
	 * set limits on what we search for
	 */
	err = 0;
	parm->s_rst_name = NULL;
	parm->s_rst_eval = NULL;
	parm->s_rst_ufuntxt = NULL;
	parm->s_rst_type = NOTYPE;
	parm->s_parent = NOTHING;
	parm->s_zone = NOTHING;
	parm->s_fset.word1 = 0;
	parm->s_fset.word2 = 0;
	parm->s_fset.word3 = 0;
	parm->s_pset.word1 = 0;
	parm->s_pset.word2 = 0;

	switch (searchtype[0])
	{
	case '\0': /*
				* the no class requested class  :)
				*/
		break;

	case 'e':
		if (string_prefix("exits", searchtype))
		{
			parm->s_rst_name = searchfor;
			parm->s_rst_type = TYPE_EXIT;
		}
		else if (string_prefix("evaluate", searchtype))
		{
			parm->s_rst_eval = searchfor;
		}
		else if (string_prefix("eplayer", searchtype))
		{
			parm->s_rst_type = TYPE_PLAYER;
			parm->s_rst_eval = searchfor;
		}
		else if (string_prefix("eroom", searchtype))
		{
			parm->s_rst_type = TYPE_ROOM;
			parm->s_rst_eval = searchfor;
		}
		else if (string_prefix("eobject", searchtype))
		{
			parm->s_rst_type = TYPE_THING;
			parm->s_rst_eval = searchfor;
		}
		else if (string_prefix("ething", searchtype))
		{
			parm->s_rst_type = TYPE_THING;
			parm->s_rst_eval = searchfor;
		}
		else if (string_prefix("eexit", searchtype))
		{
			parm->s_rst_type = TYPE_EXIT;
			parm->s_rst_eval = searchfor;
		}
		else
		{
			err = 1;
		}

		break;

	case 'f':
		if (string_prefix("flags", searchtype))
		{
			/*
			 * convert_flags ignores previous values of flag_mask
			 * * * * * and s_rst_type while setting them
			 */
			if (!convert_flags(player, searchfor, &parm->s_fset, &parm->s_rst_type))
			{
				return 0;
			}
		}
		else
		{
			err = 1;
		}

		break;

	case 'n':
		if (string_prefix("name", searchtype))
		{
			parm->s_rst_name = searchfor;
		}
		else
		{
			err = 1;
		}

		break;

	case 'o':
		if (string_prefix("objects", searchtype))
		{
			parm->s_rst_name = searchfor;
			parm->s_rst_type = TYPE_THING;
		}
		else
		{
			err = 1;
		}

		break;

	case 'p':
		if (string_prefix("players", searchtype))
		{
			parm->s_rst_name = searchfor;
			parm->s_rst_type = TYPE_PLAYER;

			if (!*pname)
			{
				parm->s_rst_owner = ANY_OWNER;
			}
		}
		else if (string_prefix("parent", searchtype))
		{
			parm->s_parent = match_controlled(player, searchfor);

			if (!Good_obj(parm->s_parent))
			{
				return 0;
			}

			if (!*pname)
			{
				parm->s_rst_owner = ANY_OWNER;
			}
		}
		else if (string_prefix("power", searchtype))
		{
			if (!decode_power(player, searchfor, &parm->s_pset))
			{
				return 0;
			}
		}
		else
		{
			err = 1;
		}

		break;

	case 'r':
		if (string_prefix("rooms", searchtype))
		{
			parm->s_rst_name = searchfor;
			parm->s_rst_type = TYPE_ROOM;
		}
		else
		{
			err = 1;
		}

		break;

	case 't':
		if (string_prefix("type", searchtype))
		{
			if (searchfor[0] == '\0')
			{
				break;
			}

			if (string_prefix("rooms", searchfor))
			{
				parm->s_rst_type = TYPE_ROOM;
			}
			else if (string_prefix("exits", searchfor))
			{
				parm->s_rst_type = TYPE_EXIT;
			}
			else if (string_prefix("objects", searchfor))
			{
				parm->s_rst_type = TYPE_THING;
			}
			else if (string_prefix("things", searchfor))
			{
				parm->s_rst_type = TYPE_THING;
			}
			else if (string_prefix("garbage", searchfor))
			{
				parm->s_rst_type = TYPE_GARBAGE;
			}
			else if (string_prefix("players", searchfor))
			{
				parm->s_rst_type = TYPE_PLAYER;

				if (!*pname)
				{
					parm->s_rst_owner = ANY_OWNER;
				}
			}
			else
			{
				notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "%s: unknown type", searchfor);
				return 0;
			}
		}
		else if (string_prefix("things", searchtype))
		{
			parm->s_rst_name = searchfor;
			parm->s_rst_type = TYPE_THING;
		}
		else
		{
			err = 1;
		}

		break;

	case 'u':
		t = NULL;

		if (string_prefix("ueval", searchtype))
		{
			t = searchfor;
		}
		else if (string_prefix("uplayer", searchtype))
		{
			parm->s_rst_type = TYPE_PLAYER;
			t = searchfor;
		}
		else if (string_prefix("uroom", searchtype))
		{
			parm->s_rst_type = TYPE_ROOM;
			t = searchfor;
		}
		else if (string_prefix("uobject", searchtype))
		{
			parm->s_rst_type = TYPE_THING;
			t = searchfor;
		}
		else if (string_prefix("uthing", searchtype))
		{
			parm->s_rst_type = TYPE_THING;
			t = searchfor;
		}
		else if (string_prefix("uexit", searchtype))
		{
			parm->s_rst_type = TYPE_EXIT;
			t = searchfor;
		}
		else
		{
			err = 1;
		}

		if (t)
		{
			if (!parse_attrib(player, t, &thing, &attrib, 0) || (attrib == NOTHING))
			{
				notify(player, "No match for u-function.");
				return 0;
			}

			attr = atr_num(attrib);

			if (!attr)
			{
				notify(player, "No match for u-function.");
				return 0;
			}

			t = atr_pget(thing, attrib, &aowner, &aflags, &alen);

			if (!*t)
			{
				XFREE(t);
				notify(player, "No match for u-function.");
				return 0;
			}

			parm->s_rst_ufuntxt = t;
		}

		break;

	case 'z':
		if (string_prefix("zone", searchtype))
		{
			parm->s_zone = match_controlled(player, searchfor);

			if (!Good_obj(parm->s_zone))
			{
				return 0;
			}

			if (!*pname)
			{
				parm->s_rst_owner = ANY_OWNER;
			}
		}
		else
		{
			err = 1;
		}

		break;

	default:
		err = 1;
	}

	if (err)
	{
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "%s: unknown class", searchtype);
		return 0;
	}

	/*
	 * Make sure player is authorized to do the search
	 */

	if (!parm->s_wizard && (parm->s_rst_type != TYPE_PLAYER) && (parm->s_rst_owner != player) && (parm->s_rst_owner != ANY_OWNER))
	{
		notify(player, "You need a search warrant to do that!");
		XFREE(parm->s_rst_ufuntxt);
		return 0;
	}

	/*
	 * make sure player has money to do the search
	 */

	if (!payfor(player, mushconf.searchcost))
	{
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "You don't have enough %s to search. (You need %d)", mushconf.many_coins, mushconf.searchcost);
		XFREE(parm->s_rst_ufuntxt);
		return 0;
	}

	return 1;
}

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

		if ((thing3flags & parm->s_fset.word3) != parm->s_fset.word3)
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

void search_mark(dbref player, int key)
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

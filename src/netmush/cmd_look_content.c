/**
 * @file cmd_look_content.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Score, inventory, entrances, and look helper functions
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
 * @brief Show an attribute of an object to a player
 *
 * @param player Who looks
 * @param thing  Object
 * @param what   Attribute
 * @return 1 if there is something to show, 0 if not
 */
int did_attr(dbref player, dbref thing, int what)
{
	/*
	 * If the attribute exists, get it, notify the player, return 1.
	 * If not, return 0.
	 */
	char *buff;
	buff = master_attr(player, thing, what, NULL, 0, NULL);

	if (buff)
	{
		notify(player, buff);
		XFREE(buff);
		return 1;
	}

	return 0;
}

/**
 * @brief Show the exits of a place
 *
 * @param player    Who looks
 * @param loc       Place
 * @param exit_name Title of the list
 */
void look_exits(dbref player, dbref loc, const char *exit_name)
{
	dbref thing = NOTHING, parent = NOTHING;
	char *buff = NULL, *e = NULL, *buff1 = NULL, *e1 = NULL, *buf = NULL, *command = NULL;
	TEXT_LINKS links = {0};
	bool linked = wants_links(player);
	int foundany = 0, lev = 0, isdark = 0;

	/*
	 * make sure location has exits
	 */

	if (!Good_obj(loc) || !Has_exits(loc))
	{
		return;
	}

	/*
	 * exit_name must be valid for notification
	 */
	if (!exit_name)
	{
		return;
	}

	/*
	 * Check to see if we're formatting exits in a player-specified way.
	 */

	if (did_attr(player, loc, A_LEXITS_FMT))
	{
		return;
	}

	/*
	 * make sure there is at least one visible exit
	 */
	foundany = 0;
	isdark = Darkened(player, loc);

	for (lev = 0, parent = loc; (Good_obj(parent) && (lev < mushconf.parent_nest_lim)); parent = Parent(parent), lev++)
	{
		if (!Has_exits(parent))
		{
			continue;
		}

		for (thing = Exits(parent); (thing != NOTHING) && (Next(thing) != thing); thing = Next(thing))
		{
			if (Can_See_Exit(player, thing, isdark))
			{
				foundany = 1;
				break;
			}
		}

		if (foundany)
		{
			break;
		}
	}

	if (!foundany)
	{
		return;
	}

	/*
	 * Display the list of exit names
	 */
	notify(player, exit_name);
	buff = XMALLOC(LBUF_SIZE, "buff");
	if (!buff)
	{
		return;
	}
	e = buff;
	buff1 = XMALLOC(LBUF_SIZE, "buff1");
	if (!buff1)
	{
		XFREE(buff);
		return;
	}
	e1 = buff1;

	for (lev = 0, parent = loc; (Good_obj(parent) && (lev < mushconf.parent_nest_lim)); parent = Parent(parent), lev++)
	{
		if (Transparent(loc))
		{
			for (thing = Exits(parent); (thing != NOTHING) && (Next(thing) != thing); thing = Next(thing))
			{
				if (Can_See_Exit(player, thing, isdark))
				{
					const char *where = "elsewhere";

					e = buff;
					safe_exit_name(thing, buff, &e);
					*e = '\0';

					if (linked)
					{
						buf = ansi_strip_ansi(buff);
						command = link_command("goto", thing, NULL, buf);
						add_link(&links, 0, (size_t)(e - buff), command);
						XFREE(command);
						XFREE(buf);
					}

					if (Location(thing) == NOTHING)
					{
						where = "nowhere";
					}
					else if (Location(thing) == AMBIGUOUS)
					{
						where = "somewhere";
					}
					else if (Location(thing) == HOME)
					{
						where = "home";
					}
					else if (Good_obj(Location(thing)))
					{
						where = "to ";
					}

					XSAFELBSTR(" leads ", buff, &e);
					XSAFELBSTR(where, buff, &e);

					if (Good_obj(Location(thing)))
					{
						XSAFELBSTR(Name(Location(thing)), buff, &e);
					}

					XSAFELBCHR('.', buff, &e);
					*e = '\0';
					notify_links(player, buff, &links);
				}
			}
		}
		else
		{
			for (thing = Exits(parent); (thing != NOTHING) && (Next(thing) != thing); thing = Next(thing))
			{
				if (Can_See_Exit(player, thing, isdark))
				{
					if (e != buff)
						XSAFESTRCAT(buff, &e, "  ", LBUF_SIZE);

					if (Html(player) && (mushconf.have_pueblo == 1))
					{
						e1 = buff1;
						safe_exit_name(thing, buff1, &e1);
						buf = ansi_strip_ansi(buff1);
						command = link_command("goto", thing, NULL, buf);
						XSAFELBSTR((char *)"<a xch_cmd=\"", buff, &e);
						html_escape(command, buff, &e);
						XFREE(command);
						XFREE(buf);
						XSAFELBSTR((char *)"\">", buff, &e);
						/*
						 * XXX The exit name needs to be HTML escaped.
						 */
						html_escape(buff1, buff, &e);
						XSAFELBSTR((char *)"</a>", buff, &e);
					}
					else
					{
						/*
						 * Append this exit to the list
						 */
						size_t start = (size_t)(e - buff);

						safe_exit_name(thing, buff, &e);
						*e = '\0';

						if (linked)
						{
							buf = ansi_strip_ansi(buff + start);
							command = link_command("goto", thing, NULL, buf);
							add_link(&links, start, (size_t)(e - buff), command);
							XFREE(command);
							XFREE(buf);
						}
					}
				}
			}
		}
	}

	if (!(Transparent(loc)))
	{
		*e = '\0';
		if (mushconf.have_pueblo == 1 && Html(player))
		{
			XSAFELBSTR("\r\n", buff, &e);
			*e = '\0';
			notify_html(player, buff);
		}
		else
		{
			notify_links(player, buff, &links);
		}
	}

	if (buff)
		XFREE(buff);
	if (buff1)
		XFREE(buff1);
}

/**
 * @brief Show the contents of a place or of an object
 *
 * @param player        Who looks
 * @param loc           Place
 * @param contents_name Title of the list
 * @param style         CONTENTS_*
 */
void look_contents(dbref player, dbref loc, const char *contents_name, int style)
{
	dbref thing = NOTHING, can_see_loc = NOTHING;
	char *buff = NULL, *html_buff = NULL, *html_cp = NULL;
	TEXT_LINKS links = {0};
	bool linked = wants_links(player);

	/*
	 * Validate input parameters
	 */
	if (!Good_obj(loc) || !contents_name)
	{
		return;
	}

	/*
	 * Check if we're formatting contents in a player-specified way.
	 */

	if (did_attr(player, loc, A_LCON_FMT))
	{
		return;
	}

	if (mushconf.have_pueblo == 1)
	{
		html_buff = XTEXT(LBUF_SIZE, "html_cp");
		if (!html_buff)
		{
			return;
		}
		html_cp = html_buff;
	}

	/*
	 * check to see if he can see the location
	 */
	can_see_loc = Sees_Always(player, loc);
	/*
	 * check to see if there is anything there
	 */
	for (thing = Contents(loc); (thing != NOTHING) && (Next(thing) != thing); thing = Next(thing))
	{
		if (Can_See(player, thing, can_see_loc))
		{
			/*
			 * something exists!  show him everything
			 */
			notify(player, contents_name);
			for (thing = Contents(loc); (thing != NOTHING) && (Next(thing) != thing); thing = Next(thing))
			{
				if (Can_See(player, thing, can_see_loc))
				{
					buff = unparse_object(player, thing, 1);
					if (!buff)
					{
						continue;
					}
					html_cp = html_buff;
					char *command = NULL;

					if (linked || Html(player))
					{
						/* The holder first: PureName() can give the same place in memory twice */
						char *holder = (style == CONTENTS_NESTED) ? XSTRDUP(PureName(Location(thing)), "holder") : NULL;

						command = link_command("look", thing, holder, (style == CONTENTS_REMOTE) ? NULL : PureName(thing));
						XFREE(holder);
					}

					if (Html(player) && (mushconf.have_pueblo == 1))
					{
						XSAFELBSTR("<a xch_cmd=\"", html_buff, &html_cp);
						html_escape(command, html_buff, &html_cp);
						XSAFELBSTR("\">", html_buff, &html_cp);
						html_escape(buff, html_buff, &html_cp);
						XSAFELBSTR("</a>\r\n", html_buff, &html_cp);
						*html_cp = 0;
						notify_html(player, html_buff);
					}
					else
					{
						if (linked)
						{
							add_link(&links, 0, strlen(buff), command);
						}

						notify_links(player, buff, &links);
					}

					XFREE(command);
					XFREE(buff);
				}
			}
			break; /* we're done */
		}
	}

	if (html_buff)
	{
		XFREE(html_buff);
	}
}

/** @brief The command `score`: money of the player */
void do_score(dbref player, dbref cause, int key)
{
	notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "You have %d %s.", Pennies(player), (Pennies(player) == 1) ? mushconf.one_coin : mushconf.many_coins);
}

/** @brief The command `inventory`: what the player carries */
void do_inventory(dbref player, dbref cause, int key)
{
	char *buff = NULL, *e = NULL;
	dbref thing;

	if (Contents(player) == NOTHING)
	{
		notify(player, "You aren't carrying anything.");
	}
	else
	{
		notify(player, "You are carrying:");
		for (thing = Contents(player); (thing != NOTHING) && (Next(thing) != thing); thing = Next(thing))
		{
			buff = unparse_object(player, thing, 1);
			if (buff)
			{
				notify(player, buff);
				XFREE(buff);
			}
		}
	}

	if (Exits(player) != NOTHING)
	{
		notify(player, "Exits:");
		buff = XMALLOC(LBUF_SIZE, "buff");
		if (buff)
		{
			e = buff;
			for (thing = Exits(player); (thing != NOTHING) && (Next(thing) != thing); thing = Next(thing))
			{
				if (e != buff && e && *e)
				{
					if ((e - buff + 2) < LBUF_SIZE)
					{
						XSAFESTRNCAT(buff, &e, (char *)"  ", 2, LBUF_SIZE);
					}
				}

				safe_exit_name(thing, buff, &e);
			}
			if (e && buff)
			{
				*e = '\0';
			}
			notify(player, buff);
			XFREE(buff);
		}
	}

	do_score(player, player, 0);
}

/**
 * @brief The command \@entrances: what leads to an object
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    Not used
 * @param name   Object, with the first and the last number to look at
 */
void do_entrances(dbref player, dbref cause, int key, char *name)
{
	dbref thing = NOTHING, i = NOTHING, j = NOTHING;
	char *exit = NULL, *message = NULL;
	int control_thing = 0, count = 0, low_bound = 0, high_bound = 0;
	FWDLIST *fp = NULL;
	PROPDIR *pp = NULL;
	parse_range(&name, &low_bound, &high_bound);

	if (!name || !*name)
	{
		if (Has_location(player))
		{
			thing = Location(player);
		}
		else
		{
			thing = player;
		}

		if (!Good_obj(thing))
		{
			return;
		}
	}
	else
	{
		init_match(player, name, NOTYPE);
		match_everything(MAT_EXIT_PARENTS);
		thing = noisy_match_result();

		if (!Good_obj(thing))
		{
			return;
		}
	}

	if (!payfor(player, mushconf.searchcost))
	{
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "You don't have enough %s.", mushconf.many_coins);
		return;
	}

	message = XMALLOC(LBUF_SIZE, "message");
	control_thing = Examinable(player, thing);
	count = 0;

	for (i = low_bound; i <= high_bound; i++)
	{
		if (control_thing || Examinable(player, i))
		{
			switch (Typeof(i))
			{
			case TYPE_EXIT:
				if (Location(i) == thing)
				{
					exit = unparse_object(player, Exits(i), 0);
					notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%s (%s)", exit, Name(i));
					XFREE(exit);
					count++;
				}

				break;

			case TYPE_ROOM:
				if (Dropto(i) == thing)
				{
					exit = unparse_object(player, i, 0);
					notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%s [dropto]", exit);
					XFREE(exit);
					count++;
				}

				break;

			case TYPE_THING:
			case TYPE_PLAYER:
				if (Home(i) == thing)
				{
					exit = unparse_object(player, i, 0);
					notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%s [home]", exit);
					XFREE(exit);
					count++;
				}

				break;
			}

			/*
			 * Check for parents
			 */

			if (Parent(i) == thing)
			{
				exit = unparse_object(player, i, 0);
				notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%s [parent]", exit);
				XFREE(exit);
				count++;
			}

			/*
			 * Check for propdir
			 */

			if (H_Propdir(i))
			{
				pp = propdir_get(i);

				if (!pp)
				{
					continue;
				}

				for (j = 0; j < pp->count; j++)
				{
					if (pp->data[j] != thing)
					{
						continue;
					}

					exit = unparse_object(player, i, 0);
					notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%s [propdir]", exit);
					XFREE(exit);
					count++;
				}
			}

			/*
			 * Check for forwarding
			 */

			if (H_Fwdlist(i))
			{
				fp = fwdlist_get(i);

				if (!fp)
				{
					continue;
				}

				for (j = 0; j < fp->count; j++)
				{
					if (fp->data[j] != thing)
					{
						continue;
					}

					exit = unparse_object(player, i, 0);
					notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%s [forward]", exit);
					XFREE(exit);
					count++;
				}
			}
		}
	}

	if (message)
	{
		XFREE(message);
	}
	notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%d entrance%s found.", count, (count == 1) ? "" : "s");
}


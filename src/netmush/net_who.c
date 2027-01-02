/**
 * @file net_who.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Who is online: WHO, DOING, SESSION, INFO and the matching functions
 * @ingroup net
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
#include "ansi.h"

#include <stdbool.h>
#include <ctype.h>
#include <string.h>

#define WHO_SITE 56/**
 * @brief Write a time in the long form: `2d 03:04` or `03:04`
 *
 * @param dt Time in seconds
 * @return Text, to free with XFREE()
 */
static char *time_format_1(time_t dt)
{
	// Removed: register struct tm *delta;
	char *buf = XMALLOC(MBUF_SIZE, "buf");

	if (dt < 0)
	{
		dt = 0;
	}

	struct tm delta;
	gmtime_r(&dt, &delta);

	if (delta.tm_yday > 0)
	{
		XSPRINTF(buf, "%dd %02d:%02d", delta.tm_yday, delta.tm_hour, delta.tm_min);
	}
	else
	{
		XSPRINTF(buf, "%02d:%02d", delta.tm_hour, delta.tm_min);
	}

	return buf;
}

/**
 * @brief Write a time in the short form: `2d`, `3h`, `4m` or `5s`
 *
 * @param dt Time in seconds
 * @return Text, to free with XFREE()
 */
static char *time_format_2(time_t dt)
{
	char *buf = XMALLOC(MBUF_SIZE, "buf");

	if (dt < 0)
	{
		dt = 0;
	}

	struct tm delta;
	gmtime_r(&dt, &delta);

	if (delta.tm_yday > 0)
	{
		XSPRINTF(buf, "%dd", delta.tm_yday);
	}
	else if (delta.tm_hour > 0)
	{
		XSPRINTF(buf, "%dh", delta.tm_hour);
	}
	else if (delta.tm_min > 0)
	{
		XSPRINTF(buf, "%dm", delta.tm_min);
	}
	else
	{
		XSPRINTF(buf, "%ds", delta.tm_sec);
	}

	return buf;
}

/**
 * @brief Find a connection that is logged in: the one of a port, or the last one that a player used
 *
 * @param target   Player
 * @param port_num Number of a connection, or -1
 * @return NULL if there is none
 */
DESC *fetch_connection(dbref target, int port_num)
{
	DESC *found = NULL;

	if (port_num >= 0)
	{
		for (DESC *d = descriptor_list; d; d = d->next)
		{
			if ((d->flags & DS_CONNECTED) && d->descriptor == port_num)
			{
				return d;
			}
		}

		return NULL;
	}

	for (DESC *d = (DESC *)nhashfind((int)target, &mushstate.desc_htab); d; d = d->hashnext)
	{
		if (found == NULL || d->last_time > found->last_time)
		{
			found = d;
		}
	}

	return found;
}

/**
 * @brief Seconds since something happened to a connection
 *
 * The server reads the clock once per second. Until then, something new is in the future, and the difference is -1:
 * for conn() and idle(), this means that the player is not connected.
 */
static int seconds_since(time_t moment)
{
	return (moment < mushstate.now) ? (int)(mushstate.now - moment) : 0;
}

/**
 * @brief Shortest time since a player typed something
 *
 * @param target   Player
 * @param port_num Number of a connection, or -1 for all those of the player
 * @return Seconds, or -1 if they are not connected
 */
int fetch_idle(dbref target, int port_num)
{
	DESC *d;
	int result, idletime;
	result = -1;

	if (port_num < 0)
	{
		for (d = (DESC *)nhashfind((int)target, &mushstate.desc_htab); d; d = d->hashnext)
		{
			idletime = seconds_since(d->last_time);

			if ((result == -1) || (idletime < result))
			{
				result = idletime;
			}
		}
	}
	else
	{
		DESC *dnext;
		for (d = descriptor_list, dnext = ((d != NULL) ? d->next : NULL); d; d = dnext, dnext = ((dnext != NULL) ? dnext->next : NULL))
			if (d->flags & DS_CONNECTED)
			{
				if (d->descriptor == port_num)
				{
					idletime = seconds_since(d->last_time);

					if ((result == -1) || (idletime < result))
					{
						result = idletime;
					}

					return result;
				}
			}
	}

	return result;
}

/**
 * @brief Longest time since a player connected
 *
 * @param target   Player
 * @param port_num Number of a connection, or -1 for all those of the player
 * @return Seconds, or -1 if they are not connected
 */
int fetch_connect(dbref target, int port_num)
{
	DESC *d;
	int result, conntime;
	result = -1;

	if (port_num < 0)
	{
		for (d = (DESC *)nhashfind((int)target, &mushstate.desc_htab); d; d = d->hashnext)
		{
			conntime = seconds_since(d->connected_at);

			if (conntime > result)
			{
				result = conntime;
			}
		}
	}
	else
	{
		DESC *dnext;
		for (d = descriptor_list, dnext = ((d != NULL) ? d->next : NULL); d; d = dnext, dnext = ((dnext != NULL) ? dnext->next : NULL))
			if (d->flags & DS_CONNECTED)
			{
				if (d->descriptor == port_num)
				{
					conntime = seconds_since(d->connected_at);

					if (conntime > result)
					{
						result = conntime;
					}

					return result;
				}
			}
	}

	return result;
}

/**
 * @brief Name of a player, cut for the columns of WHO
 *
 * @param player Player
 * @return Name, to free with XFREE()
 */
static char *trimmed_name(dbref player)
{
	const int NAME_TRIM_LEN = 16;
	const char *name = Name(player);

	return XASPRINTF("cbuff", "%.*s", (int)utf8_fit(name, NAME_TRIM_LEN), name);
}

/**
 * @brief Where a player comes from, for WHO
 *
 * The end of a long name is cut. An IPv6 address without its end would be another one: if the screen has
 * no room for it, its network takes its place, as a site rule needs it.
 *
 * @param d     Connection
 * @param width Columns of the screen
 */
static char *shown_site(const DESC *d, int width)
{
	char *site = d->username[0] ? XASPRINTF("site", "%s@%s", d->username, d->addr) : XSTRDUP(d->addr, "site");
	int most = (mushconf.site_chars > 0) ? mushconf.site_chars : 0;
	struct in6_addr address;

	if ((int)strlen(site) <= most)
	{
		return site;
	}

	if (address_read(d->addr, &address) && !address_is_ipv4(&address))
	{
		if ((int)strlen(site) > width - WHO_SITE)
		{
			char network[INET6_ADDRSTRLEN];

			address = address_visitor(&address);
			address_text(&address, network);
			XFREE(site);
			site = XASPRINTF("site", "%s/64", network);
		}
	}
	else
	{
		site[most] = '\0';
	}

	return site;
}

/**
 * @brief Show who is online: WHO, DOING and SESSION
 *
 * @param e     Connection that asks
 * @param match Start of the names to show, or nothing for all
 * @param key   CMD_WHO, CMD_DOING or CMD_SESSION
 */
void dump_users(DESC *e, char *match, int key)
{
	DESC *d;
	int count;
	char *buf, *fp, *sp;
	char *flist = XMALLOC(8, "flist");
	char *slist = XMALLOC(8, "slist");
	char *s;
	dbref room_it;

	while (match && *match && isspace(*match))
	{
		match++;
	}

	if (!match || !*match)
	{
		match = NULL;
	}

	if (mushconf.have_pueblo == 1)
	{
		if ((e->flags & DS_PUEBLOCLIENT) && (Html(e->player)))
		{
			queue_string(e, NULL, "<pre>");
		}
	}

	buf = XMALLOC(MBUF_SIZE, "buf");

	if (key == CMD_SESSION)
	{
		queue_rawstring(e, NULL, "                               ");
		queue_rawstring(e, NULL, "     Characters Input----  Characters Output---\r\n");
	}

	queue_rawstring(e, NULL, "Player Name        On For Idle ");

	if (key == CMD_SESSION)
	{
		queue_rawstring(e, NULL, "Port Pend  Lost     Total  Pend  Lost     Total\r\n");
	}
	else if ((e->flags & DS_CONNECTED) && (Wizard_Who(e->player)) && (key == CMD_WHO))
	{
		queue_rawstring(e, NULL, "  Room    Cmds Via       Host\r\n");
	}
	else
	{
		if (Wizard_Who(e->player) || See_Hidden(e->player))
		{
			queue_string(e, NULL, "  ");
		}
		else
		{
			queue_string(e, NULL, " ");
		}

		queue_string(e, NULL, mushstate.doing_hdr);
		queue_string(e, NULL, "\r\n");
	}

	count = 0;
	DESC *dnext;

	for (d = descriptor_list, dnext = ((d != NULL) ? d->next : NULL); d; d = dnext, dnext = ((dnext != NULL) ? dnext->next : NULL))
		if (d->flags & DS_CONNECTED)
		{
			if (!Hidden(d->player) || ((e->flags & DS_CONNECTED) && See_Hidden(e->player)))
			{
				count++;

				if (match && !(string_prefix(Name(d->player), match)))
				{
					continue;
				}

				if ((key == CMD_SESSION) && !(Wizard_Who(e->player) && (e->flags & DS_CONNECTED)) && (d->player != e->player))
				{
					continue;
				}

				/*
				 * Get choice flags for wizards
				 */
				fp = flist;
				sp = slist;

				if ((e->flags & DS_CONNECTED) && Wizard_Who(e->player))
				{
					if (Hidden(d->player))
					{
						if (d->flags & DS_AUTODARK)
						{
							*fp++ = 'd';
						}
						else
						{
							*fp++ = 'D';
						}
					}

					if (!Findable(d->player))
					{
						*fp++ = 'U';
					}
					else
					{
						room_it = where_room(d->player);

						if (Good_obj(room_it))
						{
							if (Hideout(room_it))
							{
								*fp++ = 'u';
							}
						}
						else
						{
							*fp++ = 'u';
						}
					}

					if (Suspect(d->player))
					{
						*fp++ = '+';
					}

					if (d->host_info & H_FORBIDDEN)
					{
						*sp++ = 'F';
					}

					if (d->host_info & H_REGISTRATION)
					{
						*sp++ = 'R';
					}

					if (d->host_info & H_SUSPECT)
					{
						*sp++ = '+';
					}

					if (d->host_info & H_GUEST)
					{
						*sp++ = 'G';
					}
				}
				else if ((e->flags & DS_CONNECTED) && See_Hidden(e->player))
				{
					if (Hidden(d->player))
					{
						if (d->flags & DS_AUTODARK)
						{
							*fp++ = 'd';
						}
						else
						{
							*fp++ = 'D';
						}
					}
				}

				*fp = '\0';
				*sp = '\0';

				if ((e->flags & DS_CONNECTED) && Wizard_Who(e->player) && (key == CMD_WHO))
				{
					char *site = shown_site(d, e->width);
					char *trn = trimmed_name(d->player);
					char *tf1 = time_format_1(mushstate.now - d->connected_at);
					char *tf2 = time_format_2(mushstate.now - d->last_time);
					XSPRINTF(buf, "%-*s%9s %4s%-3s#%-6d%5d %-6.6s%3s %s\r\n", FIELD(trn, 16), tf1, tf2, flist, Location(d->player), d->command_count, d->handler->name, slist, site);
					XFREE(tf2);
					XFREE(tf1);
					XFREE(trn);
					XFREE(site);
				}
				else if (key == CMD_SESSION)
				{
					char *trn = trimmed_name(d->player);
					char *tf1 = time_format_1(mushstate.now - d->connected_at);
					char *tf2 = time_format_2(mushstate.now - d->last_time);
					XSPRINTF(buf, "%-*s%9s %4s%5d%5d%6lld%10lld%6d%6lld%10lld\r\n", FIELD(trn, 16), tf1, tf2, d->descriptor, d->input_size, d->input_lost, d->input_tot, d->output_size, d->output_lost, d->output_tot);
					XFREE(tf1);
					XFREE(tf2);
					XFREE(trn);
				}
				else if (Wizard_Who(e->player) || See_Hidden(e->player))
				{
					char *trn = trimmed_name(d->player);
					char *tf1 = time_format_1(mushstate.now - d->connected_at);
					char *tf2 = time_format_2(mushstate.now - d->last_time);
					char *doing_str = NULL;
					ColorType ct = resolve_color_type(e->player, e->player);
					if(d->doing != NULL) {
						doing_str = convert_mush_to_ansi(d->doing, ct);
					}
					XSPRINTF(buf, "%-*s%9s %4s%-3s%s\r\n", FIELD(trn, 16), tf1, tf2, flist, doing_str != NULL ? doing_str : "");
					XFREE(tf1);
					XFREE(tf2);
					XFREE(trn);
					XFREE(doing_str);
				}
				else
				{
					char *trn = trimmed_name(d->player);
					char *tf1 = time_format_1(mushstate.now - d->connected_at);
					char *tf2 = time_format_2(mushstate.now - d->last_time);
					char *doing_str = NULL;
					ColorType ct = resolve_color_type(e->player, e->player);
					if(d->doing != NULL) {
						doing_str = convert_mush_to_ansi(d->doing, ct);
					}
					XSPRINTF(buf, "%-*s%9s %4s  %s\r\n", FIELD(trn, 16), tf1, tf2, doing_str != NULL ? doing_str : "");
					XFREE(tf1);
					XFREE(tf2);
					XFREE(trn);
					XFREE(doing_str);
				}

				/* A line that is too long was cut: keep its end of line */
				size_t len = strlen(buf);

				if ((len >= 2) && (buf[len - 1] != '\n'))
				{
					buf[len - 2] = '\r';
					buf[len - 1] = '\n';
				}

				queue_string(e, NULL, buf);
			}
		}
	/*
	 * sometimes I like the ternary operator....
	 */
	s = XASPRINTF("s", "%d", mushconf.max_players);
	XSPRINTF(buf, "%d Player%slogged in, %d record, %s maximum.\r\n", count, (count == 1) ? " " : "s ", mushstate.record_players, (mushconf.max_players == -1) ? "no" : s);
	XFREE(s);
	queue_rawstring(e, NULL, buf);

	if (mushconf.have_pueblo == 1)
	{
		if ((e->flags & DS_PUEBLOCLIENT) && (Html(e->player)))
		{
			queue_string(e, NULL, "</pre>");
		}
	}

	XFREE(slist);
	XFREE(flist);
	XFREE(buf);
}

/** @brief Count the players connected that somebody can see */
static int count_visible(DESC *viewer)
{
	int count = 0;

	for (DESC *d = descriptor_list; d; d = d->next)
	{
		if ((d->flags & DS_CONNECTED) && (!Hidden(d->player) || (viewer && (viewer->flags & DS_CONNECTED) && See_Hidden(viewer->player))))
		{
			count++;
		}
	}

	return count;
}

/**
 * @brief Answer to INFO: name of the game, uptime, number of players
 *
 * @param call_by Connection that asks
 */
void dump_info(DESC *call_by)
{
	LINKEDLIST *llp;
	queue_rawstring(call_by, NULL, "### Begin INFO 1\r\n");
	queue_rawstring(call_by, "Name: %s\r\n", mushconf.mush_name);
	char uptime_buf[26];
	struct tm tm_buf;
	localtime_r(&mushstate.start_time, &tm_buf);
	strftime(uptime_buf, sizeof(uptime_buf), "%a %b %e %H:%M:%S %Y", &tm_buf);
	queue_rawstring(call_by, "Uptime: %s\r\n", uptime_buf);
	queue_rawstring(call_by, "Connected: %d\r\n", count_visible(call_by));
	queue_rawstring(call_by, "Size: %d\r\n", mushstate.db_top);
	queue_rawstring(call_by, "Version: %d.%d.%d.%d-%d\r\n", mushstate.version.major, mushstate.version.minor, mushstate.version.patch, mushstate.version.tweak, (int)mushstate.version.status);

	for (llp = mushconf.infotext_list; llp != NULL; llp = llp->next)
	{
		queue_rawstring(call_by, "%s: %s\r\n", llp->name, llp->value);
	}

	queue_rawstring(call_by, NULL, "### End INFO\r\n");
}

/** @brief Add a value to the description of the game, without the bytes that separate them */
static void add_description(char *buff, char **bufc, const char *name, const char *value)
{
	XSAFELBCHR(1, buff, bufc);

	for (; *name; name++)
	{
		if (isprint((unsigned char)*name) && (unsigned char)*name < 128)
		{
			XSAFELBCHR((*name == '_') ? ' ' : (char)toupper((unsigned char)*name), buff, bufc);
		}
	}

	XSAFELBCHR(2, buff, bufc);

	for (; *value; value++)
	{
		/* 255 has a meaning for Telnet, and no text in UTF-8 has it */
		if ((unsigned char)*value >= ' ' && (unsigned char)*value < 255 && *value != 127)
		{
			XSAFELBCHR(*value, buff, bufc);
		}
	}
}

/** @brief Tell if the configuration has a line info_text with this name */
static bool has_info_text(const char *name)
{
	for (LINKEDLIST *llp = mushconf.infotext_list; llp; llp = llp->next)
	{
		if (!strcasecmp(llp->name, name))
		{
			return true;
		}
	}

	return false;
}

/**
 * @brief Describe the game for the lists of games, as INFO does for the players: Mud Server Status Protocol
 *
 * @return char* Text for VALUE_STATUS, for XFREE()
 */
char *describe_game(void)
{
	char *buff = XMALLOC(LBUF_SIZE, "buff"), *bufc = buff, codebase[MBUF_SIZE], number[SBUF_SIZE];
	const struct
	{
		const char *name;
		const char *value;
	} known[] = {{"CODEBASE", codebase}, {"FAMILY", "TinyMUD"}, {"GMCP", "1"}, {"ANSI", "1"}, {"XTERM_256_COLORS", "1"}, {"XTERM_TRUE_COLORS", "1"}, {"UTF-8", (mushconf.charset == CHARSET_UTF8) ? "1" : "0"}, {"PUEBLO", mushconf.have_pueblo ? "1" : "0"}};

	XSNPRINTF(codebase, sizeof(codebase), "TinyMUSH %d.%d", mushstate.version.major, mushstate.version.minor);
	add_description(buff, &bufc, "NAME", mushconf.mush_name);
	XSNPRINTF(number, sizeof(number), "%d", count_visible(NULL));
	add_description(buff, &bufc, "PLAYERS", number);
	XSNPRINTF(number, sizeof(number), "%lld", (long long)mushstate.start_time);
	add_description(buff, &bufc, "UPTIME", number);
	XSNPRINTF(number, sizeof(number), "%d", mushconf.port);
	add_description(buff, &bufc, "PORT", number);

	if (mushconf.tls_port > 0)
	{
		XSNPRINTF(number, sizeof(number), "%d", mushconf.tls_port);
		add_description(buff, &bufc, "SSL", number);
	}

	for (size_t i = 0; i < sizeof(known) / sizeof(known[0]); i++)
	{
		if (!has_info_text(known[i].name))
		{
			add_description(buff, &bufc, known[i].name, known[i].value);
		}
	}

	/* A line that is cut would not end well: stop before */
	for (LINKEDLIST *llp = mushconf.infotext_list; llp; llp = llp->next)
	{
		if (strcasecmp(llp->name, "NAME") && strcasecmp(llp->name, "PLAYERS") && strcasecmp(llp->name, "UPTIME") && strcasecmp(llp->name, "PORT") && (strcasecmp(llp->name, "SSL") || mushconf.tls_port <= 0) && (size_t)(bufc - buff) + strlen(llp->name) + strlen(llp->value) + 2 < LBUF_SIZE)
		{
			add_description(buff, &bufc, llp->name, llp->value);
		}
	}

	*bufc = '\0';
	return buff;
}

/**
 * @brief Sanitize a doing string for display in WHO reports.
 *
 * This function processes a doing string by converting ANSI escape sequences
 * to MUSH codes, replacing non-printable characters with spaces, collapsing
 * multiple consecutive spaces into a single space, and trimming leading and
 * trailing spaces. This ensures the string is safe and clean for display.
 *
 * Idea from R'nice\@TinyTIM.
 *
 * @param arg The input doing string to sanitize. Can be NULL.
 * @param name The name tag used for memory allocation with XSTRDUP.
 * @return A newly allocated sanitized string. The caller is responsible for freeing it.
 */
char *sane_doing(char *arg, char *name)
{
	char *result;

	if (arg == NULL) {
		return XSTRDUP("", name);
	}

	// First, convert ANSI escape sequences to MUSH codes
	char *mush_str = ansi_to_mushcode(arg);

	// Replace non-printable characters with spaces
	char *p = mush_str;
	while (*p) {
		/* The bytes after ASCII are parts of characters */
		if (!(*p & 0x80) && !isprint(*p)) {
			*p = ' ';
		}
		p++;
	}

	// Collapse multiple spaces and trim leading/trailing spaces
	char *cleaned = XMALLOC(strlen(mush_str) + 1, "cleaned");
	char *out = cleaned;
	int in_space = 0;

	p = mush_str;
	// Skip leading spaces
	while (*p && *p == ' ') p++;

	while (*p) {
		if (*p == ' ') {
			if (!in_space) {
				*out++ = ' ';
				in_space = 1;
			}
		} else {
			*out++ = *p;
			in_space = 0;
		}
		p++;
	}

	// Remove trailing space
	if (out > cleaned && *(out - 1) == ' ') {
		out--;
	}
	*out = '\0';

	XFREE(mush_str);
	result = XSTRDUP(cleaned, name);
	XFREE(cleaned);

	return result;
}

/**
 * @brief The command \@doing
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    DOING_*
 * @param arg    Text to show in WHO
 */
void do_doing(dbref player, dbref cause, int key, char *arg)
{
	DESC *d;
	int foundany;

	if (key & DOING_HEADER)
	{
		if (!(Can_Poll(player)))
		{
			notify(player, NOPERM_MESSAGE);
			return;
		}

		if (mushstate.doing_hdr != NULL)
		{
			XFREE(mushstate.doing_hdr);
		}

		if (!arg || !*arg)
		{
			mushstate.doing_hdr = sane_doing("Doing", "mushstate.doing_hdr");
		}
		else
		{
			mushstate.doing_hdr = sane_doing(arg, "mushstate.doing_hdr");
		}

		if (!Quiet(player) && !(key & DOING_QUIET))
		{
			notify(player, "Set.");
		}
	}
	else if (key & DOING_POLL)
	{
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Poll: %s", mushstate.doing_hdr);
	}
	else
	{
		foundany = 0;
		for (d = (DESC *)nhashfind((int)player, &mushstate.desc_htab); d; d = d->hashnext)
		{
			if (d->doing != NULL)
			{
				XFREE(d->doing);
			}

			d->doing = sane_doing(arg, "doing");
			foundany = 1;
		}

		if (foundany)
		{
			if (!Quiet(player) && !(key & DOING_QUIET))
			{
				notify(player, "Set.");
			}
		}
		else
		{
			notify(player, "Not connected.");
		}
	}
}

/** @brief Make a list of connected user numbers for the LWHO function */
void make_ulist(dbref player, char *buff, char **bufc)
{
	char *cp;
	DESC *d, *dnext;
	cp = *bufc;

	for (d = descriptor_list, dnext = ((d != NULL) ? d->next : NULL); d; d = dnext, dnext = ((dnext != NULL) ? dnext->next : NULL))
		if (d->flags & DS_CONNECTED)
		{
			if (!See_Hidden(player) && Hidden(d->player))
			{
				continue;
			}

			if (cp != *bufc)
			{
				XSAFELBCHR(' ', buff, bufc);
			}

			XSAFELBCHR('#', buff, bufc);
			XSAFELTOS(buff, bufc, d->player, LBUF_SIZE);
		}
}

/** @brief Make a list of ports for PORTS() */
void make_portlist(dbref player, dbref target, char *buff, char **bufc)
{
	DESC *d, *dnext;
	char *s = XMALLOC(MBUF_SIZE, "s");
	int i = 0;

	for (d = descriptor_list, dnext = ((d != NULL) ? d->next : NULL); d; d = dnext, dnext = ((dnext != NULL) ? dnext->next : NULL))
		if (d->flags & DS_CONNECTED)
		{
			if ((target == NOTHING) || (d->player == target))
			{
				XSNPRINTF(s, MBUF_SIZE, "%d ", d->descriptor);
				XSAFELBSTR(s, buff, bufc);
				i = 1;
			}
		}

	if (i)
	{
		(*bufc)--;
	}

	**bufc = '\0';
	XFREE(s);
}

/**
 * @brief Return information about a port, for SESSION()
 *
 * List of numbers: command_count input_tot output_tot
 *
 * @param player   Who does it
 * @param target   Player
 * @param port_num Number of a connection, or -1
 * @param buff     Buffer of the result
 * @param bufc     Where to write next in it
 */
void make_sessioninfo(dbref player, dbref target, int port_num, char *buff, char **bufc)
{
	DESC *d, *dnext;
	char *s = XMALLOC(MBUF_SIZE, "s");

	for (d = descriptor_list, dnext = ((d != NULL) ? d->next : NULL); d; d = dnext, dnext = ((dnext != NULL) ? dnext->next : NULL))
		if (d->flags & DS_CONNECTED)
		{
			if ((d->descriptor == port_num) || (d->player == target))
			{
				if (Wizard_Who(player) || Controls(player, d->player))
				{
					XSNPRINTF(s, MBUF_SIZE, "%d %lld %lld", d->command_count, d->input_tot, d->output_tot);
					XSAFELBSTR(s, buff, bufc);
					XFREE(s);
					return;
				}
				else
				{
					notify_quiet(player, NOPERM_MESSAGE);
					XSAFELBSTR((char *)"-1 -1 -1", buff, bufc);
					XFREE(s);
					return;
				}
			}
		}
	/*
	 * Not found, return error.
	 */
	XSAFELBSTR((char *)"-1 -1 -1", buff, bufc);
	XFREE(s);
}

/**
 * @brief Return the DOING string of a player
 *
 * @param target   Player
 * @param port_num Number of a connection, or -1
 */
char *get_doing(dbref target, int port_num)
{
	DESC *d;

	if (port_num < 0)
	{
		for (d = (DESC *)nhashfind((int)target, &mushstate.desc_htab); d; d = d->hashnext)
		{
			return d->doing;
		}
	}
	else
	{
		DESC *dnext;
		for (d = descriptor_list, dnext = ((d != NULL) ? d->next : NULL); d; d = dnext, dnext = ((dnext != NULL) ? dnext->next : NULL))
			if (d->flags & DS_CONNECTED)
			{
				if (d->descriptor == port_num)
				{
					return d->doing;
				}
			}
	}

	return NULL;
}

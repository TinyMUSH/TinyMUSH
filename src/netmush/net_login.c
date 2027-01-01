/**
 * @file net_login.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Login screen, and announcements of connections and disconnections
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
#include "slaves/messages.h"

#include <stdbool.h>
#include <ctype.h>
#include <string.h>
#include <arpa/inet.h>

/**
 * @brief Show the login screen that suits the protocol of the client
 *
 * @param d Connection
 */
void welcome_user(DESC *d)
{
	const int protocol = d->handler->login_page;

	/* Pueblo uses Telnet: the clients of these protocols are never Pueblo */
	if (mushconf.have_pueblo == 1 && protocol != LOGIN_PAGE_SSH && protocol != LOGIN_PAGE_WEB && protocol != LOGIN_PAGE_AGENT)
	{
		queue_rawstring(d, "%s\r\n\r\n", mushconf.pueblo_version);
	}

	const int page = (d->host_info & H_REGISTRATION) ? FC_CONN_REG : FC_CONN;

	fcache_dump(d, page);
	login_page_dump(d, page);
}

/**
 * @brief Cut a line of the login screen into words
 *
 * @param msg     Line
 * @param command First word
 * @param user    Second word, or a name between quotes
 * @param pass    The rest
 */
void parse_connect(const char *msg, char *command, char *user, char *pass)
{
	char *p;

	if (strlen(msg) > MBUF_SIZE)
	{
		*command = '\0';
		*user = '\0';
		*pass = '\0';
		return;
	}

	while (*msg && isascii(*msg) && isspace(*msg))
	{
		msg++;
	}

	p = command;

	while (*msg && !(isascii(*msg) && isspace(*msg)))
	{
		*p++ = *msg++;
	}

	*p = '\0';

	while (*msg && isascii(*msg) && isspace(*msg))
	{
		msg++;
	}

	p = user;
	char *user_end = user + LBUF_SIZE - 1;

	if (mushconf.name_spaces && (*msg == '\"'))
	{
		for (; *msg && (*msg == '\"' || isspace(*msg)); msg++)
			;

		while (*msg && *msg != '\"' && p < user_end)
		{
			while (*msg && !isspace(*msg) && (*msg != '\"') && p < user_end)
			{
				*p++ = *msg++;
			}

			if (*msg == '\"')
			{
				break;
			}

			while (*msg && isspace(*msg))
			{
				msg++;
			}

			if (*msg && (*msg != '\"') && p < user_end)
			{
				*p++ = ' ';
			}
		}

		for (; *msg && *msg == '\"'; msg++)
			;
	}
	else
		while (*msg && !(isascii(*msg) && isspace(*msg)) && p < user_end)
		{
			*p++ = *msg++;
		}

	*p = '\0';

	while (*msg && isascii(*msg) && isspace(*msg))
	{
		msg++;
	}

	p = pass;
	char *pass_end = pass + LBUF_SIZE - 1;

	while (*msg && !(isascii(*msg) && isspace(*msg)) && p < pass_end)
	{
		*p++ = *msg++;
	}

	*p = '\0';
}

/** @brief Free the three parts of a login. The password can be in the name, when the quotes or the command are wrong */
static void free_login(char *command, char *user, char *password)
{
	free_secret(command);
	free_secret(user);
	free_secret(password);
}

/**
 * @brief Read a line of the login screen, as parse_connect(). After "cn \<name>", the line is the password
 *
 * After "create \<name>", it is one only if the same was typed before: until then, the command is empty.
 *
 * @param d       Connection
 * @param msg     Line
 * @param command Gets the first word
 * @param user    Gets the name
 * @param pass    Gets the password
 */
void read_login(DESC *d, const char *msg, char *command, char *user, char *pass)
{
	if (d->login_name == NULL)
	{
		parse_connect(msg, command, user, pass);
		return;
	}

	char *password = trim_spaces((char *)msg);

	if (d->login_kind == LOGIN_KIND_CREATE)
	{
		XSTRCPY(command, (d->login_first && !strcmp(d->login_first, password)) ? "create" : "");
	}
	else
	{
		XSTRCPY(command, (d->login_kind == LOGIN_KIND_DARK) ? "cd" : "connect");
	}

	XSTRCPY(user, d->login_name);
	XSTRCPY(pass, password);
	free_secret(password);
}

/**
 * @brief Start a login whose password comes in the next line, with "cn \<name>" or "cnd \<name>"
 *
 * @param d   Connection
 * @param msg Line typed. A name can have spaces, with or without quotes
 * @return false if there is nothing to ask: the login goes on without a password
 */
static bool ask_password(DESC *d, const char *msg)
{
	char *text = trim_spaces((char *)msg), *name = text + strcspn(text, " \t"), *end = text + strlen(text);

	d->login_kind = (name - text == 3) ? LOGIN_KIND_DARK : LOGIN_KIND_CONNECT;

	while (isspace((unsigned char)*name) || *name == '"')
	{
		name++;
	}

	while (end > name && (isspace((unsigned char)end[-1]) || end[-1] == '"'))
	{
		*--end = '\0';
	}

	if (!*name)
	{
		queue_string(d, NULL, "Type \"cn <name>\". The game then asks for your password.\r\n");
		free_secret(text);
		return true;
	}

	d->login_name = XSTRDUP(name, "d->login_name");
	free_secret(text);

	if (Good_obj(mushconf.guest_char) && string_prefix(d->login_name, mushconf.guest_basename))
	{
		return false;
	}

	session_hide(d, true);
	session_prompt(d, "Password: ");
	return true;
}

/** @brief Tell if a line of the login screen is "cn \<name>" or "cnd \<name>" */
static bool is_hidden_login(const char *msg)
{
	size_t length = 0;

	while (isspace((unsigned char)*msg))
	{
		msg++;
	}

	length = strcspn(msg, " \t");
	return (length == 2 && !strncasecmp(msg, "cn", 2)) || (length == 3 && !strncasecmp(msg, "cnd", 3));
}

/** @brief Tell if a quote is missing in a line: the name can then have the password at its end */
static bool quote_is_missing(const char *msg)
{
	bool missing = false;

	for (; *msg; msg++)
	{
		missing ^= *msg == '"';
	}

	return missing;
}

/**
 * @brief Length of the part of a name that the log can show
 *
 * Somebody who types "cn \<name> \<password>", as with "connect", or who forgets a quote, must not have a password in the log.
 *
 * @param user   Name typed
 * @param unsure true if the end of the name can be a password
 * @return Length: all the name, or its first word if no player has this name
 */
static size_t shown_name(char *user, bool unsure)
{
	return (unsure && lookup_player(NOTHING, user, 0) == NOTHING) ? strcspn(user, " ") : strlen(user);
}

/**
 * @brief Start the creation of a character whose password comes in the next two lines, with "create \<name>"
 *
 * @param d   Connection
 * @param msg Line typed
 * @return false if it is something else, or if the creation can be refused now, without a password
 */
static bool ask_new_password(DESC *d, const char *msg)
{
	/* This address cannot create a character now: check_connect() says why */
	if (create_wait(&d->address) > 0)
	{
		return false;
	}

	char *command = XMALLOC(LBUF_SIZE, "command"), *user = XMALLOC(LBUF_SIZE, "user"), *password = XMALLOC(LBUF_SIZE, "password");

	parse_connect(msg, command, user, password);

	bool asks = !strncmp(command, "cr", 2) && *user && !*password && !quote_is_missing(msg) && (mushconf.control_flags & CF_LOGIN) && !(d->host_info & H_REGISTRATION) &&
				lookup_player(NOTHING, user, 0) == NOTHING && ok_player_name(user) && badname_check(user);

	if (asks)
	{
		d->login_name = XSTRDUP(user, "d->login_name");
		d->login_kind = LOGIN_KIND_CREATE;
		session_hide(d, true);
		session_prompt(d, "Password: ");
	}

	free_login(command, user, password);
	return asks;
}

/**
 * @brief Read a password of a new character: the first one, or one that is not the same as the first
 *
 * @param d   Connection
 * @param msg Line typed
 * @return false if the same password was typed twice: the character can be created
 */
static bool new_password_again(DESC *d, const char *msg)
{
	char *password = trim_spaces((char *)msg);
	const char *question = "Password: ";
	bool same = d->login_first && !strcmp(d->login_first, password);

	if (!same)
	{
		if (d->login_first)
		{
			queue_string(d, NULL, "The two passwords are not the same. Type a password again, or an empty line to cancel.\r\n");
			login_forget_first(d);
		}
		else if (!ok_password(password, NOTHING))
		{
			queue_string(d, NULL, mushconf.safer_passwords ? "This password is refused. It needs a capital letter, a lowercase letter, and a digit or a symbol, without spaces.\r\n"
														   : "This password is refused: it has a space or a character that is not allowed.\r\n");
		}
		else
		{
			d->login_first = XSTRDUP(password, "d->login_first");
			question = "Same password again: ";
		}

		session_hide(d, true);
		session_prompt(d, question);
	}

	free_secret(password);
	return !same;
}

/**
 * @brief Run an attribute of a player, and the same of the master room, of the zone and of their objects, with the player as enactor
 *
 * @param player Who does it
 * @param loc    Place of the player
 * @param attr   Attribute
 * @param argv   Arguments
 * @param argn   Number of arguments
 */
static void run_global_attr(dbref player, dbref loc, int attr, char *argv[], int argn)
{
	dbref aowner, obj, zone;
	int aflags, alen;
	char *buf;

	buf = atr_pget(player, attr, &aowner, &aflags, &alen);

	if (*buf)
	{
		cque_wait_que(player, player, 0, NOTHING, 0, buf, argv, argn, NULL);
	}

	XFREE(buf);

	if (Good_obj(mushconf.master_room) && mushconf.use_global_aconn)
	{
		buf = atr_pget(mushconf.master_room, attr, &aowner, &aflags, &alen);

		if (*buf)
			cque_wait_que(mushconf.master_room, player, 0, NOTHING, 0, buf, argv, argn, NULL);

		XFREE(buf);
		dbref master_contents = Contents(mushconf.master_room);
		if (!Good_obj(master_contents))
		{
			master_contents = NOTHING;
		}
		for (obj = master_contents; (obj != NOTHING) && (Next(obj) != obj); obj = Next(obj))
		{
			if (!mushconf.global_aconn_uselocks || could_doit(player, obj, A_LUSE))
			{
				buf = atr_pget(obj, attr, &aowner, &aflags, &alen);

				if (*buf)
				{
					cque_wait_que(obj, player, 0, NOTHING, 0, buf, argv, argn, NULL);
				}

				XFREE(buf);
			}
		}
	}

	/*
	 * do the zone of the player's location's possible a(dis)connect
	 */
	if (mushconf.have_zones && ((zone = Zone(loc)) != NOTHING) && Good_obj(zone))
	{
		dbref zone_contents = NOTHING;
		switch (Typeof(zone))
		{
		case TYPE_THING:
			buf = atr_pget(zone, attr, &aowner, &aflags, &alen);

			if (*buf)
			{
				cque_wait_que(zone, player, 0, NOTHING, 0, buf, argv, argn, NULL);
			}

			XFREE(buf);
			break;

		case TYPE_ROOM:
			/*
			 * check every object in the room for a (dis)connect
			 * * action
			 */
			zone_contents = Contents(zone);

			if (!Good_obj(zone_contents))
			{
				zone_contents = NOTHING;
			}

			for (obj = zone_contents; (obj != NOTHING) && (Next(obj) != obj); obj = Next(obj))
			{
				buf = atr_pget(obj, attr, &aowner, &aflags, &alen);

				if (*buf)
				{
					cque_wait_que(obj, player, 0, NOTHING, 0, buf, argv, argn, NULL);
				}

				XFREE(buf);
			}
			break;

		default:
			buf = log_getname(player);
			log_write(LOG_PROBLEMS, "OBJ", "DAMAG", "Invalid zone #%d for %s has bad type %d", zone, buf, Typeof(zone));
			XFREE(buf);
		}
	}
}

/**
 * @brief Run the ACONNECT or the ADISCONNECT of a player, of the master room and of the zones
 *
 * @param d      Connection
 * @param player Player
 * @param loc    Place of the player
 * @param reason Why they disconnect, or how they connect
 * @param num    Number of connections of the player
 * @param attr   A_ACONNECT or A_ADISCONNECT
 */
static void announce_connattr(DESC *d, dbref player, dbref loc, const char *reason, int num, int attr)
{
	int argn;
	char *argv[7];
	/*
	 * Pass session information on the stack:
	 * *   %0 - reason message
	 * *   %1 - current number of connections
	 * *   %2 - connect time
	 * *   %3 - last input
	 * *   %4 - number of commands entered
	 * *   %5 - bytes input
	 * *   %6 - bytes output
	 */
	argv[0] = (char *)reason;
	argv[1] = XMALLOC(SBUF_SIZE, "argv[1]");
	XSPRINTF(argv[1], "%d", num);

	if (attr == A_ADISCONNECT)
	{
		argn = 7;
		argv[2] = XMALLOC(SBUF_SIZE, "argv[2]");
		argv[3] = XMALLOC(SBUF_SIZE, "argv[3]");
		argv[4] = XMALLOC(SBUF_SIZE, "argv[4]");
		argv[5] = XMALLOC(SBUF_SIZE, "argv[5]");
		argv[6] = XMALLOC(SBUF_SIZE, "argv[6]");
		XSPRINTF(argv[2], "%ld", (long)d->connected_at);
		XSPRINTF(argv[3], "%ld", (long)d->last_time);
		XSPRINTF(argv[4], "%d", d->command_count);
		XSPRINTF(argv[5], "%lld", d->input_tot);
		XSPRINTF(argv[6], "%lld", d->output_tot);
	}
	else
	{
		argn = 2;
	}

	run_global_attr(player, loc, attr, argv, argn);
	XFREE(argv[1]);

	if (attr == A_ADISCONNECT)
	{
		XFREE(argv[2]);
		XFREE(argv[3]);
		XFREE(argv[4]);
		XFREE(argv[5]);
		XFREE(argv[6]);
	}
}

/**
 * @brief Give the data of a client to the softcode: \@aclientdata
 *
 * @param d    Connection
 * @param data Data
 */
static void run_client_data(DESC *d, const char *data)
{
	size_t size = strcspn(data, " ");
	char *argv[2] = {XASPRINTF("argv[0]", "%.*s", (int)size, data), XSTRDUP(data + size + strspn(data + size, " "), "argv[1]")};

	run_global_attr(d->player, Location(d->player), A_ACLIENTDATA, argv, 2);
	XFREE(argv[0]);
	XFREE(argv[1]);
}

/**
 * @brief Use the data that a client sent (GMCP): a name, then a space and a JSON text, or nothing
 *
 * What is not valid is ignored. The clients tell what they can do as soon as they are connected: keep it until
 * the login. After it, each one counts as a command in the quota of the connection.
 *
 * @param d    Connection
 * @param data Data
 * @return false if they are not valid, or too many
 */
bool read_client_data(DESC *d, const char *data)
{
	const char *json = data + strspn(data, DATA_NAME_CHARACTERS);
	char *plain = NULL;
	bool used = false;

	if (json == data || json - data >= SBUF_SIZE || (*json && *json != ' ') || strchr(data, 0x7F) || !utf8_is_valid(data))
	{
		return false;
	}

	json += strspn(json, " ");

	if (*json && !json_is_valid(json))
	{
		return false;
	}

	/* A game in the legacy mode has no such characters, and the others only take those that a player can type */
	if (!utf8_is_ascii(data) && (mushconf.charset != CHARSET_UTF8 || !utf8_is_clean(data)))
	{
		data = plain = json_to_ascii(data);
	}

	if (strlen(data) >= LBUF_SIZE)
	{
		XFREE(plain);
		return false;
	}

	if (d->flags & DS_CONNECTED)
	{
		if (d->quota > 0)
		{
			d->quota--;
			used = true;
			run_client_data(d, data);
		}
	}
	else if ((d->client_data ? strlen(d->client_data) : 0) + strlen(data) < MAX_CLIENT_DATA)
	{
		char *before = d->client_data;

		d->client_data = XASPRINTF("d->client_data", "%s%s\n", before ? before : "", data);
		XFREE(before);
		used = true;
	}

	XFREE(plain);
	return used;
}

/**
 * @brief Tell everybody that a player connects, and do what goes with it
 *
 * @param player Player
 * @param d      Connection
 * @param reason How they connect
 */
static void announce_connect(dbref player, DESC *d, const char *reason)
{
	dbref loc = NOTHING, aowner = NOTHING, temp = NOTHING;
	int aflags = 0, alen = 0, num = 0, key = 0, count = 0;
	char *buf = NULL;
	DESC *dtemp = NULL, *dtemp_next = NULL;
	desc_addhash(d);
	history_connect(d);

	for (dtemp = descriptor_list, dtemp_next = ((dtemp != NULL) ? dtemp->next : NULL); dtemp; dtemp = dtemp_next, dtemp_next = ((dtemp_next != NULL) ? dtemp_next->next : NULL))
		if (dtemp->flags & DS_CONNECTED)
		{
			count++;
		}

	if (mushstate.record_players < count)
	{
		mushstate.record_players = count;
	}

	buf = atr_pget(player, A_TIMEOUT, &aowner, &aflags, &alen);
	d->timeout = (int)strtol(buf, (char **)NULL, 10);

	if (d->timeout <= 0)
	{
		d->timeout = mushconf.idle_timeout;
	}

	XFREE(buf);
	loc = Location(player);
	s_Connected(player);

	if (mushconf.have_pueblo == 1)
	{
		if (d->flags & DS_PUEBLOCLIENT)
		{
			s_Html(player);
		}
	}

	if (mushconf.motd_msg)
	{
		if (mushconf.ansi_colors)
		{
			raw_notify(player, "\r\n%sMOTD:%s %s\r\n", C_ANSI_BOLD_SEQ, C_ANSI_NORMAL_SEQ, mushconf.motd_msg);
		}
		else
		{
			raw_notify(player, "\r\nMOTD: %s\r\n", mushconf.motd_msg);
		}
	}

	if (Wizard(player))
	{
		if (mushconf.wizmotd_msg)
		{
			if (mushconf.ansi_colors)
			{
				raw_notify(player, "\r\n%sWIZMOTD:%s %s\r\n", C_ANSI_BOLD_SEQ, C_ANSI_NORMAL_SEQ, mushconf.wizmotd_msg);
			}
			else
			{
				raw_notify(player, "\r\nWIZMOTD: %s\r\n", mushconf.wizmotd_msg);
			}
		}

		if (!(mushconf.control_flags & CF_LOGIN))
		{
			raw_notify(player, NULL, "*** Logins are disabled.");
		}
	}

	buf = atr_get(player, A_LPAGE, &aowner, &aflags, &alen);

	if (*buf)
	{
		raw_notify(player, NULL, "REMINDER: Your PAGE LOCK is set. You may be unable to receive some pages.");
	}

	if (Dark(player))
	{
		raw_notify(player, NULL, "REMINDER: You are set DARK.");
	}

	num = 0;
	for (dtemp = (DESC *)nhashfind((int)player, &mushstate.desc_htab); dtemp; dtemp = dtemp->hashnext)
	{
		num++;
	}
	/*
	 * Reset vacation flag
	 */
	s_Flags2(player, Flags2(player) & ~VACATION);

	if (num < 2)
	{
		XSPRINTF(buf, "%s has connected.", Name(player));

		if (Hidden(player))
		{
			raw_broadcast(WATCHER | FLAG_WORD2, (char *)"GAME: %s has DARK-connected.", Name(player));
		}
		else
		{
			raw_broadcast(WATCHER | FLAG_WORD2, (char *)"GAME: %s has connected.", Name(player));
		}
	}
	else
	{
		XSPRINTF(buf, "%s has reconnected.", Name(player));
		raw_broadcast(WATCHER | FLAG_WORD2, (char *)"GAME: %s has reconnected.", Name(player));
	}

	key = MSG_INV;

	if ((loc != NOTHING) && !(Hidden(player) && Can_Hide(player)))
	{
		key |= (MSG_NBR | MSG_NBR_EXITS | MSG_LOC | MSG_FWDLIST);
	}

	temp = mushstate.curr_enactor;
	mushstate.curr_enactor = player;
	notify_check(player, player, key, NULL, buf);
	XFREE(buf);

	for (MODULE *cam__mp = mushstate.modules_list; cam__mp != NULL; cam__mp = cam__mp->next)
	{
		if (cam__mp->announce_connect)
		{
			(*(cam__mp->announce_connect))(player, reason, num);
		}
	}

	if (Suspect(player))
	{
		raw_broadcast(WIZARD, (char *)"[Suspect] %s has connected.", Name(player));
	}

	if (d->host_info & H_SUSPECT)
	{
		raw_broadcast(WIZARD, (char *)"[Suspect site: %s] %s has connected.", d->addr, Name(player));
	}

	announce_connattr(d, player, loc, reason, num, A_ACONNECT);
	run_event(player, "PLAYER`CONNECT", "#%d\n%d\n%d", player, num, d->descriptor);

	/* They stay for the next login of this connection, after LOGOUT */
	for (const char *data = d->client_data; data && *data; data = strchr(data, '\n') + 1)
	{
		char *line = XASPRINTF("line", "%.*s", (int)strcspn(data, "\n"), data);

		run_client_data(d, line);
		XFREE(line);
	}

	char conn_time_buf[26];
	struct tm conn_time_tm;
	localtime_r(&mushstate.now, &conn_time_tm);
	strftime(conn_time_buf, sizeof(conn_time_buf), "%a %b %e %H:%M:%S %Y", &conn_time_tm);
	record_login(player, 1, conn_time_buf, d->addr, d->username);

	dbref player_loc = Location(player);
	if (!Good_obj(player_loc))
	{
		player_loc = mushconf.start_room;
	}

	if (mushconf.have_pueblo == 1)
	{
		look_in(player, player_loc, (LK_SHOWEXIT | LK_OBEYTERSE | LK_SHOWVRML));
	}
	else
	{
		look_in(player, player_loc, (LK_SHOWEXIT | LK_OBEYTERSE));
	}

	mushstate.curr_enactor = temp;
}

/**
 * @brief Tell everybody that a player disconnects, and do what goes with it
 *
 * @param player Player
 * @param d      Connection
 * @param reason Why they disconnect
 */
void announce_disconnect(dbref player, DESC *d, const char *reason)
{
	dbref loc, temp;
	int num, key;
	char *buf, address[INET6_ADDRSTRLEN];
	const time_t now = time(NULL);
	DESC *dtemp;

	address_text(&d->address, address);
	history_disconnect(d, reason);

	if (Suspect(player))
	{
		raw_broadcast(WIZARD, (char *)"[Suspect] %s has disconnected.", Name(player));
	}

	if (d->host_info & H_SUSPECT)
	{
		raw_broadcast(WIZARD, (char *)"[Suspect site: %s] %s has disconnected.", d->addr, Name(d->player));
	}

	loc = Location(player);
	num = -1;
	for (dtemp = (DESC *)nhashfind((int)player, &mushstate.desc_htab); dtemp; dtemp = dtemp->hashnext)
	{
		num++;
	}
	temp = mushstate.curr_enactor;
	mushstate.curr_enactor = player;

	if (num < 1)
	{
		buf = XMALLOC(MBUF_SIZE, "buf");
		XSPRINTF(buf, "%s has disconnected.", Name(player));
		key = MSG_INV;

		if ((loc != NOTHING) && !(Hidden(player) && Can_Hide(player)))
			key |= (MSG_NBR | MSG_NBR_EXITS | MSG_LOC | MSG_FWDLIST);

		notify_check(player, player, key, NULL, buf);
		XFREE(buf);
		raw_broadcast(WATCHER | FLAG_WORD2, (char *)"GAME: %s has disconnected.", Name(player));
		/*
		 * Must reset flags before we do module stuff.
		 */
		c_Connected(player);

		if (mushconf.have_pueblo == 1)
		{
			c_Html(player);
		}
	}
	else
	{
		buf = XMALLOC(MBUF_SIZE, "buf");
		XSPRINTF(buf, "%s has partially disconnected.", Name(player));
		key = MSG_INV;

		if ((loc != NOTHING) && !(Hidden(player) && Can_Hide(player)))
			key |= (MSG_NBR | MSG_NBR_EXITS | MSG_LOC | MSG_FWDLIST);

		notify_check(player, player, key, NULL, buf);
		raw_broadcast(WATCHER | FLAG_WORD2, (char *)"GAME: %s has partially disconnected.", Name(player));
		XFREE(buf);
	}

	for (MODULE *cam__mp = mushstate.modules_list; cam__mp != NULL; cam__mp = cam__mp->next)
	{
		if (cam__mp->announce_disconnect)
		{
			(*(cam__mp->announce_disconnect))(player, reason, num);
		}
	}

	announce_connattr(d, player, loc, reason, num, A_ADISCONNECT);
	run_event(player, "PLAYER`DISCONNECT", "#%d\n%d\n%d\n%s\n%s\n%d\n%ld\n%ld\n%lld/%lld/%d", player, num, Hidden(player) ? 1 : 0, reason, address, d->descriptor, (long)(now - d->connected_at), (long)(now - d->last_time), d->input_tot, d->output_tot, d->command_count);

	if (num < 1)
	{
		if (d->flags & DS_AUTODARK)
		{
			s_Flags(d->player, Flags(d->player) & ~DARK);
			d->flags &= ~DS_AUTODARK;
		}

		if (Guest(player))
		{
			s_Flags(player, Flags(player) | DARK);
		}
	}

	mushstate.curr_enactor = temp;
	desc_delhash(d);
}

/**
 * @brief Close all the connections of a player
 *
 * @param player  Player
 * @param message Text to send them before, or NULL
 * @return Number of connections closed
 */
int boot_off(dbref player, char *message)
{
	DESC *d = NULL, *dnext = NULL;
	int count = 0;

	if (!Good_obj(player))
	{
		return 0;
	}

	for (d = (DESC *)nhashfind((int)player, &mushstate.desc_htab), dnext = ((d != NULL) ? d->hashnext : NULL); d; d = dnext, dnext = ((dnext != NULL) ? dnext->hashnext : NULL))
	{
		if (message && *message)
		{
			queue_rawstring(d, NULL, message);
			queue_write(d, "\r\n", 2);
		}

		bsd_conn_shutdown(d, R_BOOT);
		count++;
	}
	return count;
}

/**
 * @brief Close the connection that has this number
 *
 * @param port    Number of the connection, as in WHO for the wizards
 * @param no_god  Do not close one of #1
 * @param message Text to send before, or NULL
 * @return Number of connections closed
 */
int boot_by_port(int port, int no_god, char *message)
{
	DESC *d, *dnext;
	int count;
	count = 0;

	for (d = descriptor_list, dnext = ((d != NULL) ? d->next : NULL); d; d = dnext, dnext = ((dnext != NULL) ? dnext->next : NULL))
	{
		if ((d->descriptor == port) && (!no_god || !God(d->player)))
		{
			if (message && *message)
			{
				queue_rawstring(d, NULL, message);
				queue_write(d, "\r\n", 2);
			}

			bsd_conn_shutdown(d, R_BOOT);
			count++;
		}
	}
	return count;
}

/**
 * @brief Refuse a login: write it in the log, tell the client, and close the connection
 *
 * @param logcode           First code of the line of the log
 * @param logtype           What was refused
 * @param logreason         Why
 * @param d                 Connection
 * @param disconnect_reason R_*
 * @param player            Player, or NOTHING
 * @param filecache         FC_* text to show
 * @param motd_msg          Message of \@motd to show, or NULL
 * @param command           Buffer to free
 * @param user              Buffer to free
 * @param password          Buffer to free
 */
static void failconn(const char *logcode, const char *logtype, const char *logreason, DESC *d, int disconnect_reason, dbref player, int filecache, char *motd_msg, char *command, char *user, char *password)
{
	char *name;

	if (player != NOTHING)
	{
		name = log_getname(player);
		log_write(LOG_LOGIN | LOG_SECURITY, logcode, "RJCT", "[%d/%s] %s rejected to %s (%s)", d->descriptor, d->addr, logtype, name, logreason);
		XFREE(name);
	}
	else
	{
		log_write(LOG_LOGIN | LOG_SECURITY, logcode, "RJCT", "[%d/%s] %s rejected to %s (%s)", d->descriptor, d->addr, logtype, user, logreason);
	}

	fcache_dump(d, filecache);

	/* These messages do not exist by default */
	if (motd_msg && *motd_msg)
	{
		queue_string(d, NULL, motd_msg);
		queue_write(d, "\r\n", 2);
	}

	free_login(command, user, password);
	bsd_conn_shutdown(d, disconnect_reason);
}

static const char *connect_fail = "Either that player does not exist, or has a different password.\r\n";
static const char *create_fail = "Either there is already a player with that name, or that name is illegal.\r\n";

/**
 * @brief Answer a connection program that waits for a login
 *
 * @param d        Connection
 * @param accepted The player is connected
 */
static void answer_login(DESC *d, bool accepted)
{
	if (d->login_asked && !(d->flags & DS_CLOSED))
	{
		d->login_asked = false;
		d->handler->login(d, accepted);
	}
}

/**
 * @brief Run a line of the login screen: connect, create, or a line that is not known
 *
 * @param d   Connection
 * @param msg Line
 * @return false if the connection was closed
 */
int check_connect(DESC *d, char *msg)
{
	char *command, *user, *password, *buff, *cmdsave, *name;
	dbref player, aowner;
	int aflags, alen, nplayers, reason;
	int wait = 0;
	DESC *d2;
	char *p, *lname, *pname;
	/* The key is checked again now: it could be removed since */
	char *key = d->login_key;
	bool asked = d->login_name != NULL && !key;
	d->login_key = NULL;
	cmdsave = mushstate.debug_cmd;
	mushstate.debug_cmd = (char *)"< check_connect >";
	/*
	 * Hide the password length from SESSION
	 */
	d->input_tot -= (strlen(msg) + 1);

	if (asked)
	{
		session_hide(d, false);
	}

	bool canceled = asked && !msg[strspn(msg, " \t")];

	if (canceled || (asked && d->login_kind == LOGIN_KIND_CREATE && new_password_again(d, msg)) ||
		(!asked && !key && (is_hidden_login(msg) ? ask_password(d, msg) : ask_new_password(d, msg))))
	{
		if (canceled)
		{
			queue_string(d, NULL, (d->login_kind == LOGIN_KIND_CREATE) ? "No password: no character was created.\r\n" : "No password: login canceled.\r\n");
			free_secret(d->login_name);
			d->login_name = NULL;
			login_forget_first(d);
			answer_login(d, false);
		}

		XFREE(mushstate.debug_cmd);
		mushstate.debug_cmd = cmdsave;
		return 1;
	}
	/*
	 * Crack the command apart
	 */
	command = XMALLOC(LBUF_SIZE, "command");
	user = XMALLOC(LBUF_SIZE, "user");
	password = XMALLOC(LBUF_SIZE, "password");
	/* A guest needs no password */
	read_login(d, (d->login_name && !asked) ? "" : msg, command, user, password);
	bool by_key = key != NULL;
	dbref owner = by_key ? find_ssh_key(user, key) : NOTHING;
	XFREE(key);
	free_secret(d->login_name);
	d->login_name = NULL;
	login_forget_first(d);

	if (!strncmp(command, "co", 2) || !strncmp(command, "cd", 2))
	{
		bool is_guest = !by_key && string_prefix(user, mushconf.guest_basename) && Good_obj(mushconf.guest_char) && (mushconf.control_flags & CF_LOGIN);

		if (is_guest)
		{
			if ((p = make_guest(d)) == NULL)
			{
				queue_string(d, NULL, "All guests are tied up, please try again later.\r\n");
				free_login(command, user, password);
				XFREE(mushstate.debug_cmd);
				mushstate.debug_cmd = cmdsave;
				return 0;
			}

			XSTRCPY(user, p);
			XSTRCPY(password, mushconf.guest_password);
		}

		/*
		 * See if this connection would exceed the max #players
		 */

		if (mushconf.max_players < 0)
		{
			nplayers = mushconf.max_players - 1;
		}
		else
		{
			nplayers = 0;
			DESC *d2next;

			for (d2 = descriptor_list, d2next = ((d2 != NULL) ? d2->next : NULL); d2; d2 = d2next, d2next = ((d2next != NULL) ? d2next->next : NULL))
				if (d2->flags & DS_CONNECTED)
					nplayers++;
		}

		char login_addr[INET6_ADDRSTRLEN];
		address_text(&d->address, login_addr);
		/* The answer must not tell if the password is right: do not look at it */
		wait = (by_key || is_guest) ? 0 : login_wait(&d->address);
		player = by_key ? owner : wait ? NOTHING : connect_player(user, password, d->addr, d->username, login_addr);

		if (by_key && player != NOTHING)
		{
			log_in_player(player, login_addr);
		}

		if (player == NOTHING)
		{
			/*
			 * Not a player, or wrong password
			 */
			if (wait)
			{
				char *text = XASPRINTF("text", "Too many wrong passwords from your address. Try again in %d second%s.\r\n", wait, (wait == 1) ? "" : "s");

				queue_rawstring(d, NULL, text);
				XFREE(text);
			}
			else
			{
				queue_rawstring(d, NULL, connect_fail);

				int count = (by_key || is_guest) ? 0 : login_failed(&d->address);

				/* Not after the limit, and never the name: somebody can type a password there */
				run_event(NOTHING, "SOCKET`LOGINFAIL", "%d\n%s\n%d\n%s\n#%d", d->descriptor, login_addr, count, by_key ? "invalid key" : "invalid password", lookup_player(NOTHING, user, 0));
			}

			size_t shown = shown_name(user, asked || quote_is_missing(msg));

			log_write(LOG_LOGIN | LOG_SECURITY, "CON", "BAD", "[%d/%s] Failed connect to '%.*s%s'%s", d->descriptor, d->addr, (int)shown, user, user[shown] ? " ***" : "", wait ? " (too many wrong passwords)" : "");
			user[3800] = '\0';

			if (--(d->retries_left) <= 0)
			{
				free_login(command, user, password);
				bsd_conn_shutdown(d, R_BADLOGIN);
				XFREE(mushstate.debug_cmd);
				mushstate.debug_cmd = cmdsave;
				return 0;
			}

			/* Not after the last one: the client would ask for another password before it sees the end */
			answer_login(d, false);
		}
		else if (Going(player))
		{
			/* Only after the right password: the others must not know it */
			run_event(NOTHING, "SOCKET`LOGINFAIL", "%d\n%s\n0\ndestroyed\n#%d", d->descriptor, login_addr, player);
			queue_rawstring(d, NULL, "This character is being destroyed.\r\n");
			pname = log_getname(player);
			log_write(LOG_LOGIN | LOG_SECURITY, "CON", "BAD", "[%d/%s] %s is refused: destroyed", d->descriptor, d->addr, pname);
			XFREE(pname);
			answer_login(d, false);
		}
		else if ((d->handler && d->handler->accept) ? !d->handler->accept(d, player) : Agent(player))
		{
			run_event(NOTHING, "SOCKET`LOGINFAIL", "%d\n%s\n0\nrefused for this kind of connection\n#%d", d->descriptor, login_addr, player);

			if (!d->handler || !d->handler->accept)
			{
				queue_rawstring(d, NULL, "An AI plays this character: only its program can use it.\r\n");
			}

			pname = log_getname(player);
			log_write(LOG_LOGIN | LOG_SECURITY, "CON", "BAD", "[%d/%s] %s is refused for this kind of connection", d->descriptor, d->addr, pname);
			XFREE(pname);
			answer_login(d, false);
		}
		else if (((mushconf.control_flags & CF_LOGIN) && (nplayers < mushconf.max_players)) || WizRoy(player) || God(player))
		{
			if (Guest(player))
			{
				reason = R_GUEST;
			}
			else if (!strncmp(command, "cd", 2) && (Wizard(player) || God(player)))
			{
				s_Flags(player, Flags(player) | DARK);
				reason = R_DARK;
			}
			else
			{
				reason = R_CONNECT;
			}

			/*
			 * First make sure we don't have a guest from a bad host.
			 */

			if (Guest(player) && (d->host_info & H_GUEST))
			{
				failconn("CON", "Connect", "Guest Site Forbidden", d, R_GAMEDOWN, player, FC_CONN_SITE, mushconf.downmotd_msg, command, user, password);
				XFREE(mushstate.debug_cmd);
				mushstate.debug_cmd = cmdsave;
				return 0;
			}

			/*
			 * Logins are enabled, or wiz or god
			 */
			pname = log_getname(player);

			if ((mushconf.log_info & LOGOPT_LOC) && Has_location(player))
			{
				lname = log_getname(Location(player));
				log_write(LOG_LOGIN, "CON", "LOGIN", "[%d/%s] %s in %s %s %s", d->descriptor, d->addr, pname, lname, bsd_conn_reason_string(reason), user);
				XFREE(lname);
			}
			else
			{
				log_write(LOG_LOGIN, "CON", "LOGIN", "[%d/%s] %s %s %s", d->descriptor, d->addr, pname, bsd_conn_reason_string(reason), user);
			}

			XFREE(pname);
			d->flags |= DS_CONNECTED;
			d->connected_at = time(NULL);
			d->player = player;
			answer_login(d, true);
			/*
			 * Check to see if the player is currently running
			 * * an @program. If so, drop the new descriptor into
			 * * it.
			 */
			for (d2 = (DESC *)nhashfind((int)player, &mushstate.desc_htab); d2; d2 = d2->hashnext)
			{
				if (d2->program_data != NULL)
				{
					d->program_data = d2->program_data;
					break;
				}
			}

			/*
			 * Give the player the MOTD file and the settable
			 * * MOTD message(s). Use raw notifies so the
			 * * player doesn't try to match on the text.
			 */

			if (Guest(player))
			{
				fcache_dump(d, FC_CONN_GUEST);
			}
			else
			{
				buff = atr_get(player, A_LAST, &aowner, &aflags, &alen);

				if (!*buff)
				{
					fcache_dump(d, FC_CREA_NEW);
				}
				else
				{
					fcache_dump(d, FC_MOTD);
				}

				if (Wizard(player))
				{
					fcache_dump(d, FC_WIZMOTD);
				}

				XFREE(buff);
			}

			announce_connect(player, d, bsd_conn_message_string(reason));

			/*
			 * If stuck in an @prog, show the prompt
			 */

			if (d->program_data != NULL)
			{
				session_prompt(d, "> ");
			}
		}
		else if (!(mushconf.control_flags & CF_LOGIN))
		{
			failconn("CON", "Connect", "Logins Disabled", d, R_GAMEDOWN, player, FC_CONN_DOWN, mushconf.downmotd_msg, command, user, password);
			XFREE(mushstate.debug_cmd);
			mushstate.debug_cmd = cmdsave;
			return 0;
		}
		else
		{
			failconn("CON", "Connect", "Game Full", d, R_GAMEFULL, player, FC_CONN_FULL, mushconf.fullmotd_msg, command, user, password);
			XFREE(mushstate.debug_cmd);
			mushstate.debug_cmd = cmdsave;
			return 0;
		}
	}
	else if (!strncmp(command, "cr", 2))
	{
		size_t shown = shown_name(user, quote_is_missing(msg));

		reason = R_CREATE;

		/*
		 * Enforce game down
		 */

		if (!(mushconf.control_flags & CF_LOGIN))
		{
			failconn("CRE", "Create", "Logins Disabled", d, R_GAMEDOWN, NOTHING, FC_CONN_DOWN, mushconf.downmotd_msg, command, user, password);
			XFREE(mushstate.debug_cmd);
			mushstate.debug_cmd = cmdsave;
			return 0;
		}

		/*
		 * Enforce max #players
		 */

		if (mushconf.max_players < 0)
		{
			nplayers = mushconf.max_players - 1;
		}
		else
		{
			nplayers = 0;
			DESC *d2next;

			for (d2 = descriptor_list, d2next = ((d2 != NULL) ? d2->next : NULL); d2; d2 = d2next, d2next = ((d2next != NULL) ? d2next->next : NULL))
				if (d2->flags & DS_CONNECTED)
					nplayers++;
		}

		if (nplayers >= mushconf.max_players)
		{
			/*
			 * Too many players on, reject the attempt
			 */
			failconn("CRE", "Create", "Game Full", d, R_GAMEFULL, NOTHING, FC_CONN_FULL, mushconf.fullmotd_msg, command, user, password);
			XFREE(mushstate.debug_cmd);
			mushstate.debug_cmd = cmdsave;
			return 0;
		}

		if (d->host_info & H_REGISTRATION)
		{
			fcache_dump(d, FC_CREA_REG);
		}
		else if ((wait = create_wait(&d->address)) > 0)
		{
			char *text = XASPRINTF("text", "Too many new characters from your address. Try again in %d second%s.\r\n", wait, (wait == 1) ? "" : "s");

			queue_rawstring(d, NULL, text);
			XFREE(text);
			log_write(LOG_SECURITY | LOG_PCREATES, "CON", "BAD", "[%d/%s] Create of '%.*s%s' refused (too many new characters)", d->descriptor, d->addr, (int)shown, user, user[shown] ? " ***" : "");
		}
		else
		{
			player = create_player(user, password, NOTHING, 0, 0);

			if (player == NOTHING)
			{
				queue_rawstring(d, NULL, create_fail);
				log_write(LOG_SECURITY | LOG_PCREATES, "CON", "BAD", "[%d/%s] Create of '%.*s%s' failed", d->descriptor, d->addr, (int)shown, user, user[shown] ? " ***" : "");
			}
			else
			{
				create_done(&d->address);
				name = log_getname(player);
				log_write(LOG_LOGIN | LOG_PCREATES, "CON", "CREA", "[%d/%s] %s %s", d->descriptor, d->addr, bsd_conn_reason_string(reason), name);
				XFREE(name);
				move_object(player, (Good_loc(mushconf.start_room) ? mushconf.start_room : 0));
				d->flags |= DS_CONNECTED;
				d->connected_at = time(NULL);
				d->player = player;
				fcache_dump(d, FC_CREA_NEW);
				run_event(NOTHING, "PLAYER`CREATE", "#%d\n%s\ncreate\n%d", player, Name(player), d->descriptor);
				announce_connect(player, d, bsd_conn_message_string(R_CREATE));
			}
		}
	}
	else
	{
		welcome_user(d);
		char *text = log_login_text(msg);

		log_write(LOG_LOGIN | LOG_SECURITY, "CON", "BAD", "[%d/%s] Failed connect: '%s'", d->descriptor, d->addr, text);
		XFREE(text);
		msg[150] = '\0';
	}

	free_login(command, user, password);
	XFREE(mushstate.debug_cmd);
	mushstate.debug_cmd = cmdsave;
	return 1;
}

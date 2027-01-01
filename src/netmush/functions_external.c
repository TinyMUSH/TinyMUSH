/**
 * @file functions_external.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Built-in functions that rely on external processes, sockets, or system calls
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
#include "slaves/messages.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <stdbool.h>
#include <ctype.h>
#include <string.h>

/**
 * @brief Parse port number or player name with visibility checks.
 *
 * @param viewer DBref of player doing the lookup
 * @param arg Argument string (port number or player name)
 * @param target Output: resolved player dbref (or NOTHING)
 * @param port Output: port number (or NOTHING)
 */
static void parse_port_or_player(dbref viewer, char *arg, dbref *target, int *port)
{
	*target = NOTHING;
	*port = NOTHING;

	if (is_integer(arg))
	{
		*port = (int)strtol(arg, (char **)NULL, 10);
	}
	else
	{
		*target = lookup_player(viewer, arg, 1);
		if (Good_obj(*target) && Can_Hide(*target) && Hidden(*target) && !See_Hidden(viewer))
		{
			*target = NOTHING;
		}
	}
}

/**
 * @brief Return a MUSH config parameter.
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player DBref of player
 * @param caller Not used
 * @param cause Not used
 * @param fargs Functions arguments
 * @param nfargs Not used
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_config(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	cf_display(player, fargs[0], buff, bufc);
}

/**
 * @brief Return list of connected users.
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player DBref of player
 * @param caller Not used
 * @param cause Not used
 * @param fargs Not used
 * @param nfargs Not used
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_lwho(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	make_ulist(player, buff, bufc);
}

/**
 * @brief Returns a list of ports for a user.
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player DBref of player
 * @param caller Not used
 * @param cause Not used
 * @param fargs Function arguments
 * @param nfargs Number of function arguments
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_ports(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	dbref target = NOTHING;

	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 0, 1, buff, bufc))
	{
		return;
	}

	if (fargs[0] && *fargs[0])
	{
		target = lookup_player(player, fargs[0], 1);

		if (!Good_obj(target) || !Connected(target))
		{
			return;
		}

		make_portlist(player, target, buff, bufc);
	}
	else
	{
		make_portlist(player, NOTHING, buff, bufc);
	}
}

/**
 * @brief Returns a user's doing.
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player DBref of player
 * @param caller Not used
 * @param cause Not used
 * @param fargs Function arguments
 * @param nfargs Not used
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_doing(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	dbref target;
	int port;
	char *str = NULL;

	parse_port_or_player(player, fargs[0], &target, &port);

	if ((port < 0) && (target == NOTHING))
	{
		return;
	}

	str = get_doing(target, port);

	if (str)
	{
		XSAFELBSTR(str, buff, bufc);
	}
}

/**
 * @brief Return seconds idle or connected (IDLE, CONN).
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player DBref of player
 * @param caller Not used
 * @param cause Not used
 * @param fargs Function arguments
 * @param nfargs Not used
 * @param cargs Not used
 * @param ncargs Not used
 */
void handle_conninfo(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	dbref target;
	int port;

	parse_port_or_player(player, fargs[0], &target, &port);

	if ((port < 0) && (target == NOTHING))
	{
		XSAFESTRNCAT(buff, bufc, (char *)"-1", 2, LBUF_SIZE);
		return;
	}

	XSAFELTOS(buff, bufc, Is_Func(CONNINFO_IDLE) ? fetch_idle(target, port) : fetch_connect(target, port), LBUF_SIZE);
}

/**
 * @brief Return the size of the screen of a player (WIDTH, HEIGHT).
 *
 * Without an answer of the client, it is the second argument, or 78 columns and 24 lines.
 */
void handle_screen_size(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	bool width = Is_Func(SCREEN_WIDTH);
	dbref target;
	int port, size = 0;

	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 1, 2, buff, bufc))
	{
		return;
	}

	parse_port_or_player(player, fargs[0], &target, &port);

	if (port >= 0 || target != NOTHING)
	{
		DESC *d = fetch_connection(target, port);

		size = d ? (width ? d->width : d->height) : 0;
	}

	if (size > 0)
	{
		XSAFELTOS(buff, bufc, size, LBUF_SIZE);
	}
	else if (nfargs > 1)
	{
		XSAFELBSTR(fargs[1], buff, bufc);
	}
	else
	{
		XSAFELBSTR(width ? "78" : "24", buff, bufc);
	}
}

/**
 * @brief Return the name of the client of a player, then what it can do.
 */
void fun_terminfo(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	static const struct
	{
		int value;
		const char *name;
	} colors[] = {{TERMINAL_ANSI, " ansi"}, {TERMINAL_256, " xterm256"}, {TERMINAL_TRUECOLOR, " truecolor"}, {TERMINAL_SCREEN_READER, " screenreader"}, {TERMINAL_LINKS, " links"}};
	dbref target;
	int port;
	DESC *d = NULL;

	parse_port_or_player(player, fargs[0], &target, &port);

	if (port >= 0 || target != NOTHING)
	{
		d = fetch_connection(target, port);
	}

	if (d == NULL)
	{
		XSAFELBSTR("#-1 NOT CONNECTED", buff, bufc);
		return;
	}

	if (!Wizard_Who(player) && !Controls(player, d->player))
	{
		XSAFENOPERM(buff, bufc);
		return;
	}

	XSAFELBSTR(d->terminal_name ? d->terminal_name : "unknown", buff, bufc);

	for (size_t i = 0; i < sizeof(colors) / sizeof(colors[0]); i++)
	{
		if (d->terminal_colors & colors[i].value)
		{
			XSAFELBSTR(colors[i].name, buff, bufc);
		}
	}

	if (d->flags & DS_DATA)
	{
		XSAFELBSTR(" gmcp", buff, bufc);
	}

	if (d->handler->encrypted)
	{
		XSAFELBCHR(' ', buff, bufc);
		XSAFELBSTR(d->handler->encrypted, buff, bufc);
	}
}

/** @brief oob(\<players>, \<name>[, \<JSON text>]): send data to the clients of players (GMCP). Returns how many get it */
void fun_oob(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	char *json = NULL, *data = NULL, *next = NULL;
	int count = 0;
	bool refused = false;
	size_t size = 0;

	(void)caller;
	(void)cause;

	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 2, 3, buff, bufc) || !check_command(player, "@pemit", buff, bufc, cargs, ncargs))
	{
		return;
	}

	size = strlen(fargs[1]);

	if (!size || size >= SBUF_SIZE || strspn(fargs[1], DATA_NAME_CHARACTERS) != size)
	{
		XSAFELBSTR("#-1 INVALID NAME", buff, bufc);
		return;
	}

	json = ansi_strip_ansi((nfargs > 2) ? fargs[2] : "");

	if (*json && !json_is_valid(json))
	{
		XSAFELBSTR("#-1 INVALID JSON", buff, bufc);
		XFREE(json);
		return;
	}

	/* In JSON, these are only between two parts */
	for (char *at = json; (at = strpbrk(at, "\r\n\t")) != NULL; at++)
	{
		*at = ' ';
	}

	data = XASPRINTF("data", "%s%s%s", fargs[1], *json ? " " : "", json);

	for (char *name = strtok_r(fargs[0], " ", &next); name; name = strtok_r(NULL, " ", &next))
	{
		dbref target = lookup_player(player, name, 1);

		if (!Good_obj(target))
		{
			continue;
		}

		if (target != player && !Controls(player, target))
		{
			refused = true;
			continue;
		}

		count += send_client_data(target, data);
	}

	if (refused && !count)
	{
		XSAFENOPERM(buff, bufc);
	}
	else
	{
		XSAFELTOS(buff, bufc, count, LBUF_SIZE);
	}

	XFREE(json);
	XFREE(data);
}

/**
 * @brief Return session info about a port.
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player DBref of player
 * @param caller Not used
 * @param cause Not used
 * @param fargs Function arguments
 * @param nfargs Not used
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_session(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	dbref target;
	int port;

	parse_port_or_player(player, fargs[0], &target, &port);

	if ((port < 0) && (target == NOTHING))
	{
		XSAFELBSTR((char *)"-1 -1 -1", buff, bufc);
		return;
	}

	make_sessioninfo(player, target, port, buff, bufc);
}

/**
 * @brief Returns the dbref or #1- of an object in a \@program.
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player DBref of player
 * @param caller Not used
 * @param cause Not used
 * @param fargs Function arguments
 * @param nfargs Not used
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_programmer(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	dbref target = lookup_player(player, fargs[0], 1);

	if (!Good_obj(target) || !Connected(target) || !Examinable(player, target))
	{
		XSAFENOTHING(buff, bufc);
		return;
	}

	XSAFELBCHR('#', buff, bufc);
	XSAFELTOS(buff, bufc, get_programmer(target), LBUF_SIZE);
}

#define SEARCH_COST 50 /*!< Functions that a search in a help file counts for, more than itself */

/** @brief Find the command that shows a help file, or tell the error and return NULL */
static CMDENT *find_help_command(char *buff, char **bufc, dbref player, const char *name, char *cargs[], int ncargs)
{
	char *lower = XSTRDUP(name, "lower");

	for (char *at = lower; *at; at++)
	{
		*at = (char)tolower((unsigned char)*at);
	}

	CMDENT *cmdp = *lower ? (CMDENT *)hashfind(lower, &mushstate.command_htab) : NULL;

	XFREE(lower);

	if (!cmdp || cmdp->info.one_arg != do_help)
	{
		XSAFELBSTR("#-1 NOT FOUND", buff, bufc);
		return NULL;
	}

	if (!check_cmd_access(player, cmdp, cargs, ncargs))
	{
		XSAFENOPERM(buff, bufc);
		return NULL;
	}

	return cmdp;
}

/**
 * @brief Read an entry from a helpfile.
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player DBref of player
 * @param caller Not used
 * @param cause Not used
 * @param fargs Function arguments
 * @param nfargs Not used
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_helptext(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	CMDENT *cmdp = find_help_command(buff, bufc, player, fargs[0], cargs, ncargs);

	if (cmdp)
	{
		help_helper(player, (cmdp->extra & ~HELP_RAWHELP), (cmdp->extra & HELP_RAWHELP) ? 0 : 1, fargs[1], buff, bufc);
	}
}

/**
 * @brief textsearch(&lt;help command&gt;, &lt;pattern&gt;[, &lt;separator&gt;]): the topics of a help file that have a text
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player DBref of player
 * @param caller Not used
 * @param cause Not used
 * @param fargs Function arguments
 * @param nfargs Not used
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_textsearch(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 2, 3, buff, bufc))
	{
		return;
	}

	CMDENT *cmdp = find_help_command(buff, bufc, player, fargs[0], cargs, ncargs);

	if (cmdp && !*fargs[1])
	{
		XSAFELBSTR("#-1 NOTHING TO SEARCH", buff, bufc);
	}
	else if (cmdp)
	{
		/* It reads the whole file: a command can only do some of them */
		mushstate.func_invk_ctr += SEARCH_COST;
		help_search(cmdp->extra & ~HELP_RAWHELP, fargs[1], (nfargs > 2) ? fargs[2] : " ", buff, bufc);
	}
}

/**
 * @brief Pueblo HTML-related functions.
 *
 */

/**
 * @brief Escape HTML
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player DBref of player
 * @param caller Not used
 * @param cause Not used
 * @param fargs Function arguments
 * @param nfargs Not used
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_html_escape(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	html_escape(fargs[0], buff, bufc);
}

/**
 * @brief Un-escape HTML
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player DBref of player
 * @param caller Not used
 * @param cause Not used
 * @param fargs Function arguments
 * @param nfargs Not used
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_html_unescape(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	const char *msg_orig = NULL;
	int ret = 0;

	for (msg_orig = fargs[0]; msg_orig && *msg_orig && !ret; msg_orig++)
	{
		switch (*msg_orig)
		{
		case '&':
			if (!strncmp(msg_orig, "&quot;", 6))
			{
				ret = XSAFELBCHR('\"', buff, bufc);
				msg_orig += 5;
			}
			else if (!strncmp(msg_orig, "&lt;", 4))
			{
				ret = XSAFELBCHR('<', buff, bufc);
				msg_orig += 3;
			}
			else if (!strncmp(msg_orig, "&gt;", 4))
			{
				ret = XSAFELBCHR('>', buff, bufc);
				msg_orig += 3;
			}
			else if (!strncmp(msg_orig, "&amp;", 5))
			{
				ret = XSAFELBCHR('&', buff, bufc);
				msg_orig += 4;
			}
			else
			{
				ret = XSAFELBCHR('&', buff, bufc);
			}

			break;

		default:
			ret = XSAFELBCHR(*msg_orig, buff, bufc);
			break;
		}
	}
}

/**
 * @brief Check if a characters should be converted to %&lt;hex&gt;
 *
 * @param ch Character to check
 * @return true Convert to hex
 * @return false Keep as is.
 */
static bool escaped_chars(unsigned char ch)
{
	switch (ch)
	{
	case '<':
	case '>':
	case '#':
	case '%':
	case '{':
	case '}':
	case '|':
	case '\\':
	case '^':
	case '~':
	case '[':
	case ']':
	case '\'':
	case ';':
	case '/':
	case '?':
	case ':':
	case '@':
	case '=':
	case '&':
	case '\"':
	case '+':
		return true;
	}
	return false;
}

/**
 * @brief Escape URL
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player DBref of player
 * @param caller Not used
 * @param cause Not used
 * @param fargs Function arguments
 * @param nfargs Not used
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_url_escape(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{

	const char *msg_orig = NULL;
	const bool percent = Is_Func(URL_PERCENT);
	char *plain = percent ? ansi_strip_ansi(fargs[0] ? fargs[0] : "") : NULL; /* The codes of the colors have no place in an address */
	int ret = 0;
	char *tbuf = XMALLOC(SBUF_SIZE, "tbuf");

	for (msg_orig = percent ? plain : fargs[0]; msg_orig && *msg_orig && !ret; msg_orig++)
	{
		if (percent ? ((*msg_orig & 0x80) || (!isalnum((unsigned char)*msg_orig) && !strchr("-._~", *msg_orig))) : (escaped_chars(*msg_orig) || (*msg_orig & 0x80)))
		{
			XSPRINTF(tbuf, "%%%02X", (unsigned char)*msg_orig);
			ret = XSAFELBSTR(tbuf, buff, bufc);
		}
		else if (*msg_orig == ' ')
		{
			ret = XSAFELBCHR('+', buff, bufc);
		}
		else
		{
			ret = XSAFELBCHR(*msg_orig, buff, bufc);
		}
	}
	XFREE(plain);
	XFREE(tbuf);
}

/**
 * @brief Un-escape URL
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player DBref of player
 * @param caller Not used
 * @param cause Not used
 * @param fargs Function arguments
 * @param nfargs Not used
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_url_unescape(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	const char *msg_orig;
	int ret = 0;
	unsigned int tempchar = 0;
	char *start = *bufc;
	char *tbuf = XMALLOC(SBUF_SIZE, "tbuf");

	for (msg_orig = fargs[0]; msg_orig && *msg_orig && !ret;)
	{
		switch (*msg_orig)
		{
		case '+':
			ret = XSAFELBCHR(Is_Func(URL_PERCENT) ? '+' : ' ', buff, bufc);
			msg_orig++;
			break;

		case '%':
			XSTRNCPY(tbuf, msg_orig + 1, 2);
			tbuf[2] = '\0';

			if ((sscanf(tbuf, "%x", &tempchar) == 1) && (tempchar > 0x1F) && (tempchar != 0x7F) && (tempchar < 0x80 || mushconf.charset == CHARSET_UTF8))
			{
				ret = XSAFELBCHR((char)tempchar, buff, bufc);
			}

			if (*msg_orig)
			{
				/**
				 * Skip the '%'
				 *
				 */
				msg_orig++;
			}

			if (*msg_orig)
			{
				/**
				 * Skip the 1st hex character.
				 *
				 */
				msg_orig++;
			}

			if (*msg_orig)
			{
				/**
				 * Skip the 2nd hex character.
				 *
				 */
				msg_orig++;
			}

			break;

		default:
			ret = XSAFELBCHR(*msg_orig, buff, bufc);
			msg_orig++;
			break;
		}
	}

	/* Bytes can come one by one, and mean nothing together */
	if (mushconf.charset == CHARSET_UTF8)
	{
		**bufc = '\0';
		*bufc = start + utf8_clean(start, LBUF_SIZE - (start - buff), false);
	}

	XFREE(tbuf);
}

/** @brief motd(): the message of the day of \@motd */
void fun_motd(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	XSAFELBSTR(mushconf.motd_msg, buff, bufc);
}

/** @brief poll(): the text over the last column of WHO */
void fun_poll(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	XSAFELBSTR(mushstate.doing_hdr, buff, bufc);
}

/** @brief An address of the internet, IPv4 or IPv6 */
typedef struct
{
	unsigned char bytes[sizeof(struct in6_addr)];
	int family;
	int bits; /*!< Size of the address, or 0 if the text is not one */
} NET_ADDRESS;

/**
 * @brief Read an address, IPv4 or IPv6
 *
 * @return Address. Its size is 0 if the text is not valid
 */
static NET_ADDRESS read_address(const char *text)
{
	NET_ADDRESS address = {.family = strchr(text, ':') ? AF_INET6 : AF_INET};

	if (inet_pton(address.family, text, address.bytes) == 1)
	{
		address.bits = (address.family == AF_INET6) ? 128 : 32;
	}

	return address;
}

/** @brief subnetmatch(&lt;address&gt;, &lt;network&gt;/&lt;bits&gt;) or (&lt;address&gt;, &lt;network&gt;, &lt;mask&gt;): tell if an address is in a network */
void fun_subnetmatch(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 2, 3, buff, bufc))
	{
		return;
	}

	char *slash = (nfargs == 2) ? strchr(fargs[1], '/') : NULL;

	if (nfargs == 2 && !slash)
	{
		XSAFELBSTR("#-1 INVALID CIDR NOTATION", buff, bufc);
		return;
	}

	if (slash)
	{
		*slash++ = '\0';
	}

	const NET_ADDRESS address = read_address(fargs[0]), network = read_address(fargs[1]);
	NET_ADDRESS mask = {0};

	if (!address.bits || !network.bits)
	{
		XSAFELBSTR(address.bits ? "#-1 INVALID NETWORK ADDRESS" : "#-1 INVALID IP ADDRESS", buff, bufc);
		return;
	}

	if (slash)
	{
		const long bits = is_integer(slash) ? strtol(slash, NULL, 10) : -1;

		if (bits < 0 || bits > network.bits)
		{
			XSAFELBSTR("#-1 INVALID PREFIX LENGTH", buff, bufc);
			return;
		}

		for (long i = 0; i < bits; i++)
		{
			mask.bytes[i / 8] |= (unsigned char)(0x80 >> (i % 8));
		}
	}
	else
	{
		mask = read_address(fargs[2]);

		if (!mask.bits || mask.family != network.family)
		{
			XSAFELBSTR("#-1 INVALID NETMASK", buff, bufc);
			return;
		}
	}

	bool same = address.family == network.family;

	for (int i = 0; same && i < network.bits / 8; i++)
	{
		same = !((address.bytes[i] ^ network.bytes[i]) & mask.bytes[i]);
	}

	XSAFEBOOL(buff, bufc, same);
}

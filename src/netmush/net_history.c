/**
 * @file net_history.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief History of the connections: connlog(), addrlog(), \@connlog, \@addrlog
 * @ingroup net
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 * With connection_log, the server keeps the address and the times of each connection for
 * connection_log_days days. They are in memory, and in \<dbhome>/\<name>.connlog. Each event adds a line
 * to this file, and the server writes it again without the old lines when it starts, then as they expire:
 *
 *   +CONNLOG 1 \<next number>
 *   C \<number> \<player> \<time> \<address or -> \<host>    A player connects
 *   D \<number> \<time> \<reason>                          This connection ends
 *   X \<player>                                          This player is destroyed or a toad: the dbref can be used again
 *
 * The backups and the flatfiles do not have this file, so that they do not keep addresses for longer.
 */

#include "config.h"

#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"

#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define HISTORY_MAGIC "+CONNLOG 1 "
#define HISTORY_MAX 100000	   /*!< Connections to keep. After that, the oldest ones go before their time */
#define HISTORY_CHECK 3600	   /*!< Seconds between two searches for the old connections */
#define HISTORY_SHOWN 10	   /*!< Connections that the functions give by default */
#define HISTORY_SHOWN_MAX 100 /*!< Connections that they can give */

#define HISTORY_NUMBER_MAX 1000000000 /*!< No game has so many connections: this number is damaged */
#define HOST_SIZE 64		   /*!< Longest name of a computer, more than in DESC */

/** A connection */
typedef struct connection
{
	long number;
	dbref player; /*!< NOTHING if the player is destroyed */
	time_t start;
	time_t end; /*!< 0 if it is not finished */
	char address[INET6_ADDRSTRLEN];
	char host[HOST_SIZE];
	char reason[SBUF_SIZE];
} CONNECTION;

static CONNECTION **history = NULL; /*!< From the oldest to the last */
static int history_count = 0;
static int history_room = 0;
static long history_next = 1; /*!< Number of the next connection */

/** @brief Path of the file. The caller frees it */
static char *history_path(const char *suffix)
{
	return XASPRINTF("path", "%s/%s.connlog%s", mushconf.dbhome, mushconf.mush_shortname, suffix);
}

/** @brief Time before which a finished connection is forgotten */
static time_t oldest_end(void)
{
	return time(NULL) - (time_t)((mushconf.connection_log_days > 0) ? mushconf.connection_log_days : 0) * 86400;
}

/**
 * @brief Copy a word that comes from the outside: a separator of the file or of the functions becomes '?'
 *
 * @param to   Buffer
 * @param size Its size
 * @param from Word
 */
static void copy_word(char *to, size_t size, const char *from)
{
	size_t length = 0;

	for (; from[length] && length < size - 1; length++)
	{
		const unsigned char c = from[length];
		to[length] = (c <= ' ' || c >= 127 || c == '|') ? '?' : c;
	}

	to[length] = '\0';
}

/**
 * @brief Add a connection at the end of the history
 *
 * @param number  Number of the connection
 * @param player  Who does it
 * @param start   When it started
 * @param address Address
 * @param host    Name of the address
 */
static CONNECTION *history_append(long number, dbref player, time_t start, const char *address, const char *host)
{
	if (history_count >= history_room)
	{
		history_room = history_room ? history_room * 2 : 64;
		history = XREALLOC(history, history_room * sizeof(CONNECTION *), "history");
	}

	CONNECTION *added = XCALLOC(1, sizeof(CONNECTION), "added");
	added->number = number;
	added->player = player;
	added->start = start;
	copy_word(added->address, sizeof(added->address), address);
	copy_word(added->host, sizeof(added->host), host);
	history[history_count++] = added;
	return added;
}

/** @brief Remove the connections that ended too long ago, and those over the limit. Return how many */
static int history_prune(void)
{
	const time_t oldest = oldest_end();
	int kept = 0, over = history_count - HISTORY_MAX;

	for (int i = 0; i < history_count; i++)
	{
		if (history[i]->end && (history[i]->end < oldest || over > 0))
		{
			over--;
			XFREE(history[i]);
		}
		else
		{
			history[kept++] = history[i];
		}
	}

	const int removed = history_count - kept;
	history_count = kept;
	return removed;
}

/**
 * @brief Write one connection, and its end
 *
 * @param f File
 * @param c Connection
 */
static void write_connection(FILE *f, const CONNECTION *c)
{
	fprintf(f, "C %ld %d %lld %s %s\n", c->number, c->player, (long long)c->start, c->address, c->host);

	if (c->end)
	{
		fprintf(f, "D %ld %lld %s\n", c->number, (long long)c->end, c->reason);
	}
}

/** @brief Write the whole file again. The previous one is only replaced by a complete one */
static void history_write(void)
{
	char *path = history_path(""), *newpath = history_path(".new");
	const int fd = open(newpath, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
	FILE *f = (fd >= 0) ? fdopen(fd, "w") : NULL;
	bool ok = f != NULL;

	if (f)
	{
		fprintf(f, HISTORY_MAGIC "%ld\n", history_next);

		for (int i = 0; i < history_count; i++)
		{
			write_connection(f, history[i]);
		}

		ok = fflush(f) == 0 && !ferror(f) && fsync(fd) == 0;
		ok = fclose(f) == 0 && ok;
	}
	else if (fd >= 0)
	{
		close(fd);
	}

	if (!ok || rename(newpath, path) != 0)
	{
		log_perror("NET", "FAIL", "Writing the history of the connections", path);
		unlink(newpath);
	}

	XFREE(newpath);
	XFREE(path);
}

/** @brief Add a line at the end of the file */
static void history_line(const char *line)
{
	static bool failed = false;
	char *path = history_path("");
	const int fd = open(path, O_WRONLY | O_APPEND | O_CLOEXEC);
	const size_t size = strlen(line);

	if (fd < 0 && errno == ENOENT)
	{
		history_write(); /* The first connection: it has everything, this line too */
	}
	else if (fd < 0 || write(fd, line, size) != (ssize_t)size)
	{
		if (!failed)
		{
			log_perror("NET", "FAIL", "Writing the history of the connections", path);
		}

		failed = true;
	}
	else
	{
		failed = false;
	}

	if (fd >= 0)
	{
		close(fd);
	}

	XFREE(path);
}

/** @brief Find a connection that is not finished */
static CONNECTION *find_open(const DESC *d)
{
	char text[INET6_ADDRSTRLEN], address[INET6_ADDRSTRLEN];
	address_text(&d->address, text);
	copy_word(address, sizeof(address), *text ? text : "-");

	for (int i = history_count - 1; i >= 0; i--)
	{
		if (!history[i]->end && history[i]->player == d->player && history[i]->start == d->connected_at && !strcmp(history[i]->address, address))
		{
			return history[i];
		}
	}

	return NULL;
}

/**
 * @brief Note the end of a connection, in memory
 *
 * @param c      Connection
 * @param end    When
 * @param reason Why
 */
static void end_connection(CONNECTION *c, time_t end, const char *reason)
{
	c->end = end;
	copy_word(c->reason, sizeof(c->reason), reason);
}

/** @brief A player is now connected */
void history_connect(const DESC *d)
{
	if (!mushconf.connection_log)
	{
		return;
	}

	char address[INET6_ADDRSTRLEN];
	address_text(&d->address, address);

	const CONNECTION *c = history_append(history_next++, d->player, d->connected_at, *address ? address : "-", *d->addr ? d->addr : "-");
	char *line = XASPRINTF("line", "C %ld %d %lld %s %s\n", c->number, c->player, (long long)c->start, c->address, c->host);
	history_line(line);
	XFREE(line);
}

/**
 * @brief The connection of a player ends. It is noted even if connection_log is now off
 *
 * @param d      Connection
 * @param reason Why
 */
void history_disconnect(const DESC *d, const char *reason)
{
	CONNECTION *c = find_open(d);

	if (c)
	{
		end_connection(c, time(NULL), reason);
		char *line = XASPRINTF("line", "D %ld %lld %s\n", c->number, (long long)c->end, c->reason);
		history_line(line);
		XFREE(line);
	}
}

/** @brief This dbref is no longer this player: who gets it next must not read this history */
void history_forget(dbref player)
{
	bool found = false;

	for (int i = 0; i < history_count; i++)
	{
		if (history[i]->player == player)
		{
			history[i]->player = NOTHING;
			found = true;
		}
	}

	if (found)
	{
		char *line = XASPRINTF("line", "X %d\n", player);
		history_line(line);
		XFREE(line);
	}
}

/** @brief Remove the old connections, once per hour */
void history_do_second(void)
{
	static time_t next = 0;

	if (mushstate.now >= next)
	{
		next = mushstate.now + HISTORY_CHECK;

		if (history_count && history_prune())
		{
			history_write();
		}
	}
}

/** @brief Read one line of the file. Return false if it is damaged */
static bool history_read_line(const char *line)
{
	char address[INET6_ADDRSTRLEN], host[HOST_SIZE], reason[SBUF_SIZE];
	long number = 0;
	long long when = 0;
	int player = NOTHING;

	if (sscanf(line, "C %ld %d %lld %45s %63s", &number, &player, &when, address, host) == 5)
	{
		if (number < 1 || number > HISTORY_NUMBER_MAX || when < 1 || (history_count && number <= history[history_count - 1]->number))
		{
			return false;
		}

		history_append(number, player, when, address, host);
		history_next = (number >= history_next) ? number + 1 : history_next;
		return true;
	}

	if (sscanf(line, "D %ld %lld %63s", &number, &when, reason) == 3)
	{
		for (int i = history_count - 1; i >= 0 && when > 0 && history[i]->number >= number; i--)
		{
			if (history[i]->number == number)
			{
				end_connection(history[i], when, reason);
				return true;
			}
		}

		return false;
	}

	if (sscanf(line, "X %d", &player) == 1)
	{
		for (int i = 0; i < history_count; i++)
		{
			history[i]->player = (history[i]->player == player) ? NOTHING : history[i]->player;
		}

		return true;
	}

	return false;
}

/**
 * @brief Read the file, when the server starts
 *
 * After a restart, the players are already connected again. The other connections that have no end were
 * lost with the previous server.
 */
void history_load(void)
{
	char *path = history_path("");
	FILE *f = fopen(path, "r");
	char line[MBUF_SIZE];
	int damaged = 0;

	if (!f)
	{
		if (errno != ENOENT)
		{
			log_perror("NET", "FAIL", "Reading the history of the connections", path);
		}

		XFREE(path);
		return;
	}

	if (!fgets(line, sizeof(line), f) || sscanf(line, HISTORY_MAGIC "%ld", &history_next) != 1 || history_next < 1 || history_next > HISTORY_NUMBER_MAX)
	{
		history_next = 1;
		damaged++;
	}

	while (fgets(line, sizeof(line), f))
	{
		damaged += !strchr(line, '\n') || !history_read_line(line);
	}

	fclose(f);

	if (damaged)
	{
		log_write(LOG_ALWAYS, "NET", "FAIL", "%s is damaged: %d lines are ignored", path, damaged);
	}

	XFREE(path);

	for (int i = 0; i < history_count; i++)
	{
		bool open = history[i]->end != 0;

		for (const DESC *d = descriptor_list; d && !open; d = d->next)
		{
			open = (d->flags & DS_CONNECTED) && d->player == history[i]->player && d->connected_at == history[i]->start;
		}

		if (!open)
		{
			end_connection(history[i], time(NULL), "lost");
		}
	}

	history_prune();
	history_write();
}

/** @brief How many connections to give: \<limit>, or 10 without it */
static int history_limit(const char *limit)
{
	const long left = (limit && *limit) ? strtol(limit, NULL, 10) : HISTORY_SHOWN;

	return (left < 1) ? 1 : (left > HISTORY_SHOWN_MAX) ? HISTORY_SHOWN_MAX : (int)left;
}

/** @brief The patterns of TinyMUX are those of SQL: % and _ are also accepted */
static void history_pattern(char *pattern)
{
	for (char *c = pattern; *c; c++)
	{
		*c = (*c == '%') ? '*' : (*c == '_') ? '?' : *c;
	}
}

/**
 * @brief Find the previous connection that matches. Either those of a player, or a pattern of address
 *
 * The connections older than the player are those of somebody else, who had this dbref in another database.
 *
 * @param from Look before this one: history_count to begin with the last connection. Set to the one found
 * @param player  Who asks
 * @param pattern Pattern of the addresses, or NULL
 */
static const CONNECTION *history_find(int *from, dbref player, char *pattern)
{
	const time_t oldest = oldest_end();

	while (--*from >= 0)
	{
		CONNECTION *c = history[*from];

		if (c->end && c->end < oldest)
		{
			continue;
		}

		if (pattern ? quick_wild(pattern, c->address) || quick_wild(pattern, c->host) : c->player == player && c->start >= CreateTime(player))
		{
			return c;
		}
	}

	return NULL;
}

/**
 * @brief Write the connections that match, for the functions
 *
 * @param buff    Buffer of the result
 * @param bufc    Where to write next in it
 * @param player  Who does it
 * @param pattern Pattern
 * @param limit   How many, or from which date
 */
static void history_show(char *buff, char **bufc, dbref player, char *pattern, const char *limit)
{
	const CONNECTION *c;
	const char *separator = "";
	int from = history_count;

	for (int left = history_limit(limit); left > 0 && (c = history_find(&from, player, pattern)) != NULL; left--)
	{
		XSAFESPRINTF(buff, bufc, "%s%ld|#%d|%lld|%lld|%s|%s|%s", separator, c->number, c->player, (long long)c->start, (long long)c->end, c->host, c->address, c->reason);
		separator = "\r\n";
	}
}

/**
 * @brief Show the connections that match, for the commands
 *
 * @param player  Who does it
 * @param target  Object
 * @param pattern Pattern
 * @param limit   How many, or from which date
 */
static void history_list(dbref player, dbref target, char *pattern, const char *limit)
{
	const CONNECTION *c;
	int from = history_count, shown = 0;

	for (int left = history_limit(limit); left > 0 && (c = history_find(&from, target, pattern)) != NULL; left--)
	{
		char start[SBUF_SIZE] = "?", lasted[SBUF_SIZE] = "still on";
		struct tm tm;

		if (localtime_r(&c->start, &tm))
		{
			strftime(start, sizeof(start), "%Y-%m-%d %H:%M:%S", &tm);
		}

		if (c->end)
		{
			const long long minutes = (c->end > c->start) ? (long long)(c->end - c->start) / 60 : 0;
			snprintf(lasted, sizeof(lasted), "%lldd %02lld:%02lld", minutes / 1440, minutes / 60 % 24, minutes % 60);
		}

		if (!shown++)
		{
			notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%-19s  %-10s  %-9s  %s", "Connected", "Lasted", "Ended by", pattern ? "From, player" : "From");
		}

		char *who = !pattern ? XSTRDUP("", "who") : Good_obj(c->player) ? XASPRINTF("who", "  %s(#%d)", PureName(c->player), c->player) : XSTRDUP("  (destroyed)", "who");
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%-19s  %-10s  %-9s  %s%s%s%s", start, lasted, c->reason, c->address, strcmp(c->host, c->address) ? "  " : "", strcmp(c->host, c->address) ? c->host : "", who);
		XFREE(who);
	}

	if (!shown)
	{
		notify(player, "No connections found.");
	}
}

/** @brief Can this player read the history of the target? */
static bool history_allowed(dbref player, dbref target)
{
	return target == player || Wizard(player);
}

/**
 * @brief \@connlog [\<player>][=\<limit>]: the last connections of a player
 *
 * @param player Who does it
 * @param cause  Object that started everything
 * @param key    Switches
 * @param name   Player, or nothing
 * @param limit  How many, or from which date
 */
void do_connlog(dbref player, dbref cause, int key, char *name, char *limit)
{
	const dbref target = *name ? lookup_player(player, name, 1) : player;

	if (!Good_obj(target) || !isPlayer(target))
	{
		notify(player, "I couldn't find that player.");
	}
	else if (!history_allowed(player, target))
	{
		notify(player, NOPERM_MESSAGE);
	}
	else if (!mushconf.connection_log)
	{
		notify(player, "This game does not keep a history of the connections.");
	}
	else
	{
		history_list(player, target, NULL, limit);
	}
}

/**
 * @brief \@addrlog \<pattern>[=\<limit>]: the last connections from some addresses. For the wizards
 *
 * @param player  Who does it
 * @param cause   Object that started everything
 * @param key     Switches
 * @param pattern Pattern of the addresses
 * @param limit   How many, or from which date
 */
void do_addrlog(dbref player, dbref cause, int key, char *pattern, char *limit)
{
	if (!*pattern)
	{
		notify(player, "Which address? You can use * and ?.");
	}
	else if (!mushconf.connection_log)
	{
		notify(player, "This game does not keep a history of the connections.");
	}
	else
	{
		history_pattern(pattern);
		history_list(player, NOTHING, pattern, limit);
	}
}

/** @brief connlog(\<player>[, \<limit>]): the last connections of a player, for this player and the wizards */
void fun_connlog(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 1, 2, buff, bufc))
	{
		return;
	}

	const dbref target = lookup_player(player, fargs[0], 1);

	if (!Good_obj(target) || !isPlayer(target))
	{
		XSAFENOMATCH(buff, bufc);
	}
	else if (!history_allowed(player, target))
	{
		XSAFENOPERM(buff, bufc);
	}
	else if (!mushconf.connection_log)
	{
		XSAFELBSTR("#-1 CONNECTION LOG IS OFF", buff, bufc);
	}
	else
	{
		history_show(buff, bufc, target, NULL, (nfargs > 1) ? fargs[1] : NULL);
	}
}

/** @brief addrlog(\<pattern>[, \<limit>]): the last connections from some addresses, for the wizards */
void fun_addrlog(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 1, 2, buff, bufc))
	{
		return;
	}

	if (!Wizard(player))
	{
		XSAFENOPERM(buff, bufc);
	}
	else if (!mushconf.connection_log)
	{
		XSAFELBSTR("#-1 CONNECTION LOG IS OFF", buff, bufc);
	}
	else
	{
		history_pattern(fargs[0]);
		history_show(buff, bufc, NOTHING, fargs[0], (nfargs > 1) ? fargs[1] : NULL);
	}
}

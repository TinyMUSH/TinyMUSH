/**
 * @file net_site_list.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Files of addresses to refuse, or to restrict: forbid_site_file, register_site_file, guest_site_file
 * @ingroup net
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 * An idea from RhostMUSH and its \@blacklist. A public list can have a hundred thousand addresses: they are not
 * rules in a list to read from its start, but sorted ranges where the server finds an address at once.
 *
 * A file has an address or a network on each line, as 192.0.2.7, 198.51.100.0/24 or 2001:db8::/32. What
 * follows a space, a # or a ; is a comment.
 */

#include "config.h"

#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"

#include <ctype.h>
#include <errno.h>
#include <netinet/in.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LIST_MAX 1000000 /*!< Lines with an address in a file. The rest is ignored */
#define LINES_SHOWN 5	 /*!< Wrong lines to write in the log */

/** Addresses that follow each other */
typedef struct
{
	struct in6_addr first;
	struct in6_addr last;
} RANGE;

/** A file, and what it has */
typedef struct
{
	const char *const *file; /*!< Its name, in the configuration */
	const char *parameter;	 /*!< Name of this parameter */
	const char *status;		 /*!< What it does, for \@list site_information */
	int flag;				 /*!< H_* */
	RANGE *ranges;			 /*!< Sorted, without any address twice */
	int count;
} SITE_LIST;

static SITE_LIST lists[] = {
	{(const char *const *)&mushconf.forbid_site_file, "forbid_site_file", "Forbidden", H_FORBIDDEN, NULL, 0},
	{(const char *const *)&mushconf.register_site_file, "register_site_file", "Registration", H_REGISTRATION, NULL, 0},
	{(const char *const *)&mushconf.guest_site_file, "guest_site_file", "NoGuest", H_GUEST, NULL, 0}};

#define LISTS (sizeof(lists) / sizeof(*lists))

/** @brief Order of two ranges, for qsort() */
static int compare_ranges(const void *a, const void *b)
{
	const int first = memcmp(&((const RANGE *)a)->first, &((const RANGE *)b)->first, sizeof(struct in6_addr));

	return first ? first : memcmp(&((const RANGE *)a)->last, &((const RANGE *)b)->last, sizeof(struct in6_addr));
}

/**
 * @brief Read a line of a file
 *
 * @param text  Address, or network
 * @param range Gets it
 * @return false if it is not one. A network with all the addresses is refused: it is an error, or a trap
 */
static bool read_range(char *text, RANGE *range)
{
	char *slash = strchr(text, '/'), *end = NULL;

	if (slash)
	{
		*slash++ = '\0';
	}

	if (!address_read(text, &range->first) || (address_is_ipv4(&range->first) && strchr(text, ':')))
	{
		return false;
	}

	const int most = address_is_ipv4(&range->first) ? 32 : 128;
	const long bits = slash ? (isdigit((unsigned char)*slash) ? strtol(slash, &end, 10) : 0) : most;

	if (bits < 1 || bits > most || (end && *end))
	{
		return false;
	}

	const struct in6_addr mask = address_prefix((int)bits + 128 - most);

	range->first = address_mask(&range->first, &mask);

	for (int i = 0; i < 16; i++)
	{
		range->last.s6_addr[i] = range->first.s6_addr[i] | (unsigned char)~mask.s6_addr[i];
	}

	return true;
}

/**
 * @brief Read a file
 *
 * @param player Who asked for it, or NOTHING when the server starts
 * @param list   List to replace. It does not change if the file cannot be read
 */
static void load_list(dbref player, SITE_LIST *list)
{
	const char *name = *list->file ? *list->file : "";
	RANGE *ranges = NULL;
	int count = 0, room = 0, kept = 0, number = 0, wrong = 0;
	char line[256];

	if (!*name)
	{
		XFREE(list->ranges);
		list->count = 0;
		return;
	}

	FILE *f = fopen(name, "r");

	if (!f)
	{
		cf_log(player, "NET", "SITE", (char *)list->parameter, "Cannot read %s: %s", name, safe_strerror(errno));
		return;
	}

	while (fgets(line, sizeof(line), f) && count < LIST_MAX)
	{
		char *start = line + strspn(line, " \t\r\n");
		const bool complete = strchr(line, '\n') != NULL;

		number++;

		/* The rest of a long line is a comment */
		for (int c = 0; !complete && c != '\n' && c != EOF;)
		{
			c = getc(f);
		}

		start[strcspn(start, " \t\r\n#;,")] = '\0';

		if (!*start)
		{
			continue;
		}

		if (count >= room)
		{
			room = room ? room * 2 : 256;
			ranges = XREALLOC(ranges, room * sizeof(RANGE), "ranges");
		}

		if (read_range(start, &ranges[count]))
		{
			count++;
		}
		else if (wrong++ < LINES_SHOWN)
		{
			cf_log(player, "NET", "SITE", (char *)list->parameter, "%s, line %d: this is not an address", name, number);
		}
	}

	const bool damaged = ferror(f) != 0;

	fclose(f);

	if (damaged)
	{
		cf_log(player, "NET", "SITE", (char *)list->parameter, "Cannot read %s", name);
		XFREE(ranges);
		return;
	}

	if (count)
	{
		qsort(ranges, count, sizeof(RANGE), compare_ranges);
	}

	/* A range that starts in the one before is a part of it */
	for (int i = 0; i < count; i++)
	{
		if (kept && memcmp(&ranges[i].first, &ranges[kept - 1].last, sizeof(struct in6_addr)) <= 0)
		{
			if (memcmp(&ranges[i].last, &ranges[kept - 1].last, sizeof(struct in6_addr)) > 0)
			{
				ranges[kept - 1].last = ranges[i].last;
			}
		}
		else
		{
			ranges[kept++] = ranges[i];
		}
	}

	XFREE(list->ranges);
	list->ranges = ranges;
	list->count = kept;
	log_write(LOG_STARTUP | LOG_NET, "NET", "SITE", "%s: %d addresses or networks in %s%s", list->parameter, kept, name, wrong ? ", with wrong lines" : "");
}

/** @brief Read the files again. The connections that are open stay */
void site_lists_load(dbref player)
{
	for (size_t i = 0; i < LISTS; i++)
	{
		load_list(player, &lists[i]);
	}
}

/**
 * @brief What the files say of an address
 *
 * Never of 127.0.0.1 and ::1: public lists have 127.0.0.0/8, and the web server of the game is often there.
 *
 * @return H_* flags
 */
int site_lists_check(const struct in6_addr *address)
{
	int flags = 0;

	if (IN6_IS_ADDR_LOOPBACK(address) || (address_is_ipv4(address) && !memcmp(address->s6_addr + IPV4_START, &(struct in_addr){htonl(INADDR_LOOPBACK)}, sizeof(struct in_addr))))
	{
		return 0;
	}

	for (size_t i = 0; i < LISTS; i++)
	{
		int low = 0, high = lists[i].count;

		/* The last range that starts before the address, or with it */
		while (low < high)
		{
			const int middle = low + (high - low) / 2;

			if (memcmp(&lists[i].ranges[middle].first, address, sizeof(*address)) <= 0)
			{
				low = middle + 1;
			}
			else
			{
				high = middle;
			}
		}

		if (low > 0 && memcmp(address, &lists[i].ranges[low - 1].last, sizeof(*address)) <= 0)
		{
			flags |= lists[i].flag;
		}
	}

	return flags;
}

/** @brief Show the files, for \@list site_information */
void site_lists_show(dbref player)
{
	for (size_t i = 0; i < LISTS; i++)
	{
		if (*lists[i].file && **lists[i].file)
		{
			notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%-19s %d addresses or networks in %s", lists[i].status, lists[i].count, *lists[i].file);
		}
	}
}

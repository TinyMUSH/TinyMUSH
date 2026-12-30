/**
 * @file net_dns.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Names of the hosts of the players: the requests to netmush-dns, and its answers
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

#include <arpa/inet.h>
#include <netinet/in.h>
#include <string.h>

#define DNS_MAX_REQUESTS 512 /*!< Addresses that can wait. Beyond, they keep their number */

/** @brief An address to look up */
typedef struct dns_entry
{
	struct dns_entry *next;
	struct in6_addr ip;
} DNS_ENTRY;

static DNS_ENTRY *requests = NULL;
static bool asked = false; /*!< The slave is looking up the first one */

/** @brief Send the first address that waits, if the slave does nothing */
static void send_next(void)
{
	char address[INET6_ADDRSTRLEN] = "";

	if (!asked && requests && slave_runs(DNS_SLAVE))
	{
		asked = true; /* Before: if the slave stopped, dns_stopped() changes it */
		address_text(&requests->ip, address);
		slave_send(DNS_SLAVE, VALUE_ADDRESS, address);
	}
}

/** @brief The slave answered for the first address, or will not */
static void remove_request(void)
{
	DNS_ENTRY *entry = requests;

	requests = entry->next;
	asked = false;
	XFREE(entry);
}

/** @brief Ask for the name of an address. Never waits: the sessions get it later, if there is one */
void bsd_dns_request(const struct in6_addr *ip)
{
	DNS_ENTRY **last = &requests;
	int count = 0;

	/* One request is enough for all the connections of an address */
	while (*last && !address_equal(&(*last)->ip, ip))
	{
		last = &(*last)->next;
		count++;
	}

	if (!*last && count < DNS_MAX_REQUESTS)
	{
		*last = XMALLOC(sizeof(DNS_ENTRY), "dns_entry");
		(*last)->ip = *ip;
		send_next();
	}
}

/** @brief Number of addresses that wait */
int dns_waiting(void)
{
	int count = 0;

	for (DNS_ENTRY *entry = requests; entry; entry = entry->next)
	{
		count++;
	}

	return count;
}

/** @brief netmush-dns started */
void dns_ready(void)
{
	send_next();
}

/** @brief netmush-dns stopped. Its address keeps its number: it can be what stopped it. The others wait for the next one */
void dns_stopped(void)
{
	if (asked)
	{
		remove_request();
	}
}

/**
 * @brief Give its name to the sessions of an address
 *
 * @param ip       Address
 * @param hostname Its name
 */
static void set_host_name(const struct in6_addr *ip, const char *hostname)
{
	for (DESC *d = descriptor_list; d; d = d->next)
	{
		struct in6_addr address;

		/* Once resolved, addr is a name: it must not get the name of another host */
		if (!address_read(d->addr, &address) || !address_equal(ip, &address))
		{
			continue;
		}

		if (d->player != 0)
		{
			if (d->username[0])
			{
				char *s = XASPRINTF("s", "%s@%s", d->username, hostname);
				atr_add_raw(d->player, A_LASTSITE, s);
				XFREE(s);
			}
			else
			{
				atr_add_raw(d->player, A_LASTSITE, (char *)hostname);
			}
		}

		XSTRNCPY(d->addr, hostname, 50);
		d->addr[50] = '\0';
	}
}

/** @brief netmush-dns found a name, or an empty text */
void dns_answer(const char *name __attribute__((unused)), const char *value)
{
	if (!asked)
	{
		return;
	}

	if (*value && mushconf.use_hostname)
	{
		set_host_name(&requests->ip, value);
	}

	remove_request();
	send_next();
}

/** @brief Start netmush-dns again, for example if it waits for a server that does not answer */
void do_startslave(dbref player __attribute__((unused)), dbref cause __attribute__((unused)), int key __attribute__((unused)))
{
	slave_restart(DNS_SLAVE);
}

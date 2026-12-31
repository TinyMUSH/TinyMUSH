/**
 * @file net_site.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Site rules: permit_site, forbid_site and the other lists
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

#include <stdbool.h>
#include <string.h>
#include <arpa/inet.h>

/**
 * @brief Check for site flags in a site list
 *
 * The first entry that matches decides if the site is permitted, needs a registration or is forbidden (or for the
 * other list, if it is suspect). guest_site is another question: it is added to the answer, unless a permit_site
 * matched before it. The files of addresses are for those that no rule decides.
 *
 * @param host      Address
 * @param site_list Rules
 */
int site_check(const struct in6_addr *host, SITE *site_list)
{
	SITE *this;
	int flag = 0;
	bool decided = false, permitted = false;

	for (this = site_list; this; this = this->next)
	{
		const struct in6_addr network = address_mask(host, &this->mask);

		/* ::/0 has the IPv4 addresses too, as they are kept: it is only for IPv6 */
		if (!this->everybody && (address_is_ipv4(host) != address_is_ipv4(&this->address) || !address_equal(&network, &this->address)))
		{
			continue;
		}

		if (this->flag == H_GUEST)
		{
			flag |= H_GUEST;
		}
		else if (!decided)
		{
			flag |= this->flag;
			decided = true;

			if (this->flag == 0)
			{
				permitted = true;
				break;
			}
		}
	}

	/* The rules come first: a permit_site is an exception to the files */
	if (site_list == mushstate.access_list && !permitted)
	{
		const int files = site_lists_check(host);

		flag |= decided ? files & H_GUEST : files;
	}

	return flag;
}

/**
 * @brief Name of the rule of a list of sites
 *
 * @param strtype S_SUSPECT or S_ACCESS
 * @param flag    H_*
 * @return Name
 */
static const char *stat_string(int strtype, int flag)
{
	const char *str;

	switch (strtype)
	{
	case S_SUSPECT:
		if (flag)
		{
			str = "Suspected";
		}
		else
		{
			str = "Trusted";
		}

		break;

	case S_ACCESS:
		switch (flag)
		{
		case H_FORBIDDEN:
			str = "Forbidden";
			break;

		case H_REGISTRATION:
			str = "Registration";
			break;

		case H_GUEST:
			str = "NoGuest";
			break;

		case 0:
			str = "Unrestricted";
			break;

		default:
			str = "Strange";
		}

		break;

	default:
		str = "Strange";
	}

	return str;
}

/** @brief Number of bits of a mask, or -1 if they do not follow each other */
static int mask_bits(const struct in6_addr *mask)
{
	int bits = 0;

	while (bits < 128 && mask->s6_addr[bits / 8] & (0x80 >> bits % 8))
	{
		bits++;
	}

	const struct in6_addr prefix = address_prefix(bits);

	return address_equal(mask, &prefix) ? bits : -1;
}

/**
 * @brief Width of the longest address in a list, to align the columns
 *
 * @param site_list Rules
 * @param width     Width of the other lists
 */
static int address_width(const SITE *site_list, int width)
{
	for (const SITE *this = site_list; this; this = this->next)
	{
		char address[INET6_ADDRSTRLEN];

		address_text(&this->address, address);
		width = ((int)strlen(address) > width) ? (int)strlen(address) : width;
	}

	return width;
}

/**
 * @brief Show a list of sites
 *
 * @param player     Who asks
 * @param site_list  List
 * @param header_txt Name of the list
 * @param stat_type  S_SUSPECT or S_ACCESS
 * @param width      Width of the column of the addresses
 * @param header     Show the titles first
 * @param footer     Show a line at the end
 */
static void list_sites(dbref player, SITE *site_list, const char *header_txt, int stat_type, int width, bool header, bool footer)
{
	if (header)
	{
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%-19s %-*s %-19s %s", "Type", width, "IP Prefix", "Mask", "Status");
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "------------------- %.*s ------------------- -------------------", width, "----------------------------------------------");
	}

	for (SITE *this = site_list; this; this = this->next)
	{
		const char *str = stat_string(stat_type, this->flag);
		const int bits = mask_bits(&this->mask);
		char address[INET6_ADDRSTRLEN], mask[INET6_ADDRSTRLEN];

		address_text(&this->address, address);

		if (bits >= 0)
		{
			notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%-19.19s %-*s /%-19d %s", header_txt, width, address, address_is_ipv4(&this->address) ? bits - 96 : bits, str);
		}
		else
		{
			/* A mask that is not a number of bits, only for IPv4 */
			inet_ntop(AF_INET, this->mask.s6_addr + IPV4_START, mask, sizeof(mask));
			notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%-17s %-17s %s", address, mask, str);
		}
	}

	if (footer)
	{
		notify(player, "-------------------------------------------------------------------------------");
	}
}

/** @brief List information about specially-marked sites */
void list_siteinfo(dbref player)
{
	const int width = address_width(mushstate.suspect_list, address_width(mushstate.access_list, 19));

	list_sites(player, mushstate.access_list, "Site Access", S_ACCESS, width, true, false);
	list_sites(player, mushstate.suspect_list, "Suspected Sites", S_SUSPECT, width, false, true);
	site_lists_show(player);
}

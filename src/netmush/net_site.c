/**
 * @file net_site.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Site rules: permit_site, forbid_site and the other lists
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

#include <stdbool.h>
#include <string.h>
#include <arpa/inet.h>

/* ---------------------------------------------------------------------------
 * site_check: Check for site flags in a site list.
 *
 * The first entry that matches decides if the site is permitted, needs a
 * registration or is forbidden (or for the other list, if it is suspect).
 * guest_site is another question: it is added to the answer, unless a
 * permit_site matched before it.
 */

int site_check(struct in_addr host, SITE *site_list)
{
	SITE *this;
	int flag = 0;
	bool decided = false;

	for (this = site_list; this; this = this->next)
	{
		if ((host.s_addr & this->mask.s_addr) != this->address.s_addr)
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
				break;
			}
		}
	}

	return flag;
}

/* --------------------------------------------------------------------------
 * list_sites: Display information in a site list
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

static unsigned int mask_to_prefix(unsigned int mask_num)
{
	unsigned int i, result, tmp;

	/*
	 * The number of bits in the mask is equal to the number of left
	 * * shifts before it becomes zero. Binary search for that number.
	 */

	for (i = 16, result = 0; i && mask_num; i >>= 1)
		if ((tmp = (mask_num << i)))
		{
			result |= i;
			mask_num = tmp;
		}

	if (mask_num)
	{
		result++;
	}

	return result;
}

static void list_sites(dbref player, SITE *site_list, const char *header_txt, int stat_type, bool header, bool footer)
{
	char *buff, *str, *maskaddr;
	SITE *this;
	unsigned int bits;
	buff = XMALLOC(MBUF_SIZE, "buff");

	if (header)
	{
		notify(player, "Type                IP Prefix           Mask                Status");
		notify(player, "------------------- ------------------- ------------------- -------------------");
	}

	for (this = site_list; this; this = this->next)
	{
		str = (char *)stat_string(stat_type, this->flag);
		bits = mask_to_prefix(ntohl(this->mask.s_addr));

		/*
		 * special-case 0, can't shift by 32
		 */
		if ((bits == 0 && htonl(0) == this->mask.s_addr) || htonl(0xFFFFFFFFU << (32 - bits)) == this->mask.s_addr)
		{
			char cidr_addr[INET_ADDRSTRLEN];
			inet_ntop(AF_INET, &this->address, cidr_addr, sizeof(cidr_addr));
			XSPRINTF(buff, "%-19.19s %-19.19s /%-19d %s", header_txt, cidr_addr, bits, str);
		}
		else
		{
			/*
			 * Deal with bizarre stuff not along CIDRized boundaries.
			 */
			char mask_addr[INET_ADDRSTRLEN];
			char site_addr[INET_ADDRSTRLEN];
			inet_ntop(AF_INET, &this->mask, mask_addr, sizeof(mask_addr));
			inet_ntop(AF_INET, &this->address, site_addr, sizeof(site_addr));
			XSPRINTF(buff, "%-17s %-17s %s", site_addr, mask_addr, str);
		}

		notify(player, buff);
	}

	if (footer)
	{
		notify(player, "-------------------------------------------------------------------------------");
	}

	XFREE(buff);
}

/* ---------------------------------------------------------------------------
 * list_siteinfo: List information about specially-marked sites.
 */

void list_siteinfo(dbref player)
{
	list_sites(player, mushstate.access_list, "Site Access", S_ACCESS, true, false);
	list_sites(player, mushstate.suspect_list, "Suspected Sites", S_SUSPECT, false, true);
}

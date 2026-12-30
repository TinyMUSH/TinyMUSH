/**
 * @file net_address.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Addresses of the clients, IPv4 and IPv6
 * @ingroup net
 * @version 4.0
 *
 * All of them are kept as IPv6. An IPv4 address is then ::ffff:1.2.3.4, as the system gives it on a port
 * that accepts both, but everybody sees and types 1.2.3.4. The address :: is the one of a session that does
 * not come from the network.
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

#include <arpa/inet.h>
#include <string.h>

/** @brief Tell if an address is IPv4 */
bool address_is_ipv4(const struct in6_addr *address)
{
	return IN6_IS_ADDR_V4MAPPED(address);
}

/**
 * @brief Read an address typed as 1.2.3.4 or 2001:db8::1
 *
 * @param text    Text
 * @param address Gets the address
 */
bool address_read(const char *text, struct in6_addr *address)
{
	struct in_addr ipv4;

	if (inet_pton(AF_INET, text, &ipv4) == 1)
	{
		memset(address, 0, sizeof(*address));
		memset(address->s6_addr + 10, 0xff, 2);
		memcpy(address->s6_addr + IPV4_START, &ipv4, sizeof(ipv4));
		return true;
	}

	return inet_pton(AF_INET6, text, address) == 1;
}

/**
 * @brief Write an address as a player reads it
 *
 * @param address Address
 * @param text    Gets the text
 */
void address_text(const struct in6_addr *address, char text[INET6_ADDRSTRLEN])
{
	if (address_is_ipv4(address))
	{
		inet_ntop(AF_INET, address->s6_addr + IPV4_START, text, INET6_ADDRSTRLEN);
	}
	else
	{
		inet_ntop(AF_INET6, address, text, INET6_ADDRSTRLEN);
	}
}

/**
 * @brief Tell if two addresses are the same
 *
 * @param a Address
 * @param b The other one
 */
bool address_equal(const struct in6_addr *a, const struct in6_addr *b)
{
	return !memcmp(a, b, sizeof(*a));
}

/**
 * @brief Only keep the bits of an address that a mask has
 *
 * @param address Address
 * @param mask    Mask
 */
struct in6_addr address_mask(const struct in6_addr *address, const struct in6_addr *mask)
{
	struct in6_addr result;

	for (size_t i = 0; i < sizeof(result.s6_addr); i++)
	{
		result.s6_addr[i] = address->s6_addr[i] & mask->s6_addr[i];
	}

	return result;
}

/** @brief Mask of a number of bits, from 0 to 128 */
struct in6_addr address_prefix(int bits)
{
	struct in6_addr mask;

	for (int i = 0; i < (int)sizeof(mask.s6_addr); i++, bits -= 8)
	{
		mask.s6_addr[i] = (bits >= 8) ? 0xff : (bits > 0) ? (unsigned char)(0xff << (8 - bits)) : 0;
	}

	return mask;
}

/** @brief What the limits count as one visitor: an IPv4 address, or an IPv6 network of 64 bits, where a client can take any address */
struct in6_addr address_visitor(const struct in6_addr *address)
{
	const struct in6_addr mask = address_prefix(address_is_ipv4(address) ? 128 : 64);

	return address_mask(address, &mask);
}

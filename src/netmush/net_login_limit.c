/**
 * @file net_login_limit.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Limit the wrong passwords and the new characters of each address
 * @ingroup net
 * @version 4.0
 *
 * retry_limit closes a connection, but nothing stops a program that connects again. Here, each address can have
 * login_fail_limit wrong passwords in login_fail_period seconds, on all its connections. Each one is then
 * forgotten little by little, so nobody waits for the whole period.
 *
 * Only the addresses are counted, never the characters: otherwise, anybody could keep a player out of the game.
 * A login that works erases nothing: otherwise, the owner of a character could try the passwords of the others.
 *
 * The idea and the names of these settings come from TinyMUX, by Brazilofmux.
 *
 * create_limit and create_limit_period do the same for the characters made at the login screen, an idea from
 * RhostMUSH, where the limit is for the whole game.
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

#include <time.h>

/* The tables never grow: nobody can fill the memory with addresses */
#define MAX_LIMITED 512

/** What an address did */
typedef struct
{
	struct in6_addr address; /*!< See address_visitor() */
	double count;			 /*!< What is not forgotten yet, 0 if the place is free */
	double updated;			 /*!< When count was right, in seconds */
} LIMITED;

/** Something that each address can only do so many times */
typedef struct
{
	const int *limit;  /*!< How many times. 0: no limit */
	const int *period; /*!< Seconds to forget them all */
	LIMITED places[MAX_LIMITED];
} LIMITER;

static LIMITER failures = {.limit = &mushconf.login_fail_limit, .period = &mushconf.login_fail_period};
static LIMITER creations = {.limit = &mushconf.create_limit, .period = &mushconf.create_limit_period};

/** @brief Clock in seconds, which nobody can change */
static double clock_seconds(void)
{
	struct timespec now;

	clock_gettime(CLOCK_MONOTONIC, &now);
	return (double)now.tv_sec + (double)now.tv_nsec / 1e9;
}

/** @brief Is there a limit in this game? */
static bool is_limited(const LIMITER *limiter)
{
	return *limiter->limit > 0 && *limiter->period > 0;
}

/** @brief Seconds to forget one time */
static double time_to_forget(const LIMITER *limiter)
{
	return (double)*limiter->period / *limiter->limit;
}

/** @brief Forget what is old enough, then find an address. Returns NULL if nothing is counted for it */
static LIMITED *find_limited(LIMITER *limiter, const struct in6_addr *address)
{
	LIMITED *found = NULL;
	double now = clock_seconds(), forget = time_to_forget(limiter);

	for (LIMITED *place = limiter->places; place < limiter->places + MAX_LIMITED; place++)
	{
		if (place->count <= 0)
		{
			continue;
		}

		place->count -= (now - place->updated) / forget;
		place->updated = now;

		if (place->count <= 0)
		{
			place->count = 0;
		}
		else if (address_equal(&place->address, address))
		{
			found = place;
		}
	}

	return found;
}

/** @brief How long must this address wait before it can try again? Seconds, 0 if it can now */
static int limiter_wait(LIMITER *limiter, const struct in6_addr *address)
{
	if (!is_limited(limiter))
	{
		return 0;
	}

	const struct in6_addr visitor = address_visitor(address);
	const LIMITED *found = find_limited(limiter, &visitor);
	double extra = found ? found->count + 1 - *limiter->limit : 0;

	return (extra > 0) ? (int)(extra * time_to_forget(limiter)) + 1 : 0;
}

/** @brief Count one more time for this address. Returns how many it has now, 0 if there is no limit */
static int limiter_count(LIMITER *limiter, const struct in6_addr *address)
{
	if (!is_limited(limiter))
	{
		return 0;
	}

	const struct in6_addr visitor = address_visitor(address);
	LIMITED *found = find_limited(limiter, &visitor);

	if (!found)
	{
		/* A free place, or the one of the address with the smallest count */
		found = limiter->places;

		for (LIMITED *place = limiter->places; place < limiter->places + MAX_LIMITED; place++)
		{
			if (place->count < found->count)
			{
				found = place;
			}
		}

		found->address = visitor;
		found->count = 0;
		found->updated = clock_seconds();
	}

	found->count++;
	return (int)(found->count + 0.5);
}

/**
 * @brief How long must this address wait before it can try a password?
 *
 * @return Seconds, 0 if it can now
 */
int login_wait(const struct in6_addr *address)
{
	return limiter_wait(&failures, address);
}

/** @brief Count a wrong password. Returns how many this address has now, 0 if there is no limit */
int login_failed(const struct in6_addr *address)
{
	return limiter_count(&failures, address);
}

/**
 * @brief How long must this address wait before it can create a character?
 *
 * @return Seconds, 0 if it can now, or if this is not the network
 */
int create_wait(const struct in6_addr *address)
{
	return IN6_IS_ADDR_UNSPECIFIED(address) ? 0 : limiter_wait(&creations, address);
}

/** @brief Count a new character */
void create_done(const struct in6_addr *address)
{
	if (!IN6_IS_ADDR_UNSPECIFIED(address))
	{
		limiter_count(&creations, address);
	}
}

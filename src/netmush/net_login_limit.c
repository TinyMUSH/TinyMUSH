/**
 * @file net_login_limit.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Limit the wrong passwords of each address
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
 * The idea and the names of the settings come from TinyMUX, by Brazilofmux.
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

/* The table never grows: nobody can fill the memory with addresses */
#define MAX_LOGIN_FAILURES 512

typedef struct login_failures
{
	struct in6_addr address; /*!< See address_visitor() */
	double count;			 /*!< Wrong passwords that are not forgotten yet, 0 if the place is free */
	double updated;			 /*!< When count was right, in seconds */
} LOGIN_FAILURES;

static LOGIN_FAILURES failures[MAX_LOGIN_FAILURES];

/** @brief Clock in seconds, which nobody can change */
static double clock_seconds(void)
{
	struct timespec now;

	clock_gettime(CLOCK_MONOTONIC, &now);
	return (double)now.tv_sec + (double)now.tv_nsec / 1e9;
}

/** @brief Is there a limit for the wrong passwords in this game? */
static bool is_limited(void)
{
	return mushconf.login_fail_limit > 0 && mushconf.login_fail_period > 0;
}

/** @brief Seconds to forget one wrong password */
static double time_to_forget(void)
{
	return (double)mushconf.login_fail_period / mushconf.login_fail_limit;
}

/** @brief Forget what is old enough, then find an address. Returns NULL if it has no wrong password */
static LOGIN_FAILURES *find_failures(const struct in6_addr *address)
{
	LOGIN_FAILURES *found = NULL;
	double now = clock_seconds(), forget = time_to_forget();

	for (LOGIN_FAILURES *place = failures; place < failures + MAX_LOGIN_FAILURES; place++)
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

/**
 * @brief How long must this address wait before it can try a password?
 *
 * @return Seconds, 0 if it can now
 */
int login_wait(const struct in6_addr *address)
{
	if (!is_limited())
	{
		return 0;
	}

	const struct in6_addr visitor = address_visitor(address);
	const LOGIN_FAILURES *found = find_failures(&visitor);
	double extra = found ? found->count + 1 - mushconf.login_fail_limit : 0;

	return (extra > 0) ? (int)(extra * time_to_forget()) + 1 : 0;
}

/** @brief Count a wrong password. Returns how many this address has now, 0 if there is no limit */
int login_failed(const struct in6_addr *address)
{
	if (!is_limited())
	{
		return 0;
	}

	const struct in6_addr visitor = address_visitor(address);
	LOGIN_FAILURES *found = find_failures(&visitor);

	if (!found)
	{
		/* A free place, or the one of the address with the fewest wrong passwords */
		found = failures;

		for (LOGIN_FAILURES *place = failures; place < failures + MAX_LOGIN_FAILURES; place++)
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

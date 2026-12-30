/**
 * @file core_random.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Random numbers: all come from the system, so nobody can guess the next one from the ones before
 * @ingroup core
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

#include <stdlib.h>
#include <unistd.h>

#ifdef __APPLE__
#include <sys/random.h>
#endif

/**
 * @brief Fill a memory with random bytes
 *
 * @param data Destination
 * @param size Number of bytes, 256 at most
 * @return false if the system cannot give them
 */
bool random_bytes(void *data, size_t size)
{
	return getentropy(data, size) == 0;
}

/** @brief A random number. The system gives them by groups: one call for each number would be slow */
uint64_t random_number(void)
{
	static uint64_t numbers[32];
	static size_t left = 0;

	if (left == 0)
	{
		if (!random_bytes(numbers, sizeof(numbers)))
		{
			/* It worked when the server started, see main() */
			log_write(LOG_ALWAYS, "RND", "FAIL", "The system no longer gives random numbers.");
			abort();
		}

		left = sizeof(numbers) / sizeof(numbers[0]);
	}

	return numbers[--left];
}

/**
 * @brief Random number between two others, included. Each one has the same chance
 *
 * @param low Lowest number
 * @param high Highest number
 * @return uint64_t Random number, or low if high is not higher
 */
uint64_t random_range(uint64_t low, uint64_t high)
{
	uint64_t count, first, number;

	if (high <= low)
	{
		return low;
	}

	count = high - low + 1;

	if (count == 0)
	{
		/* All the numbers of 64 bits */
		return random_number();
	}

	/* The first ones are left out, so that the count of the others is a multiple of what we want */
	first = -count % count;

	do
	{
		number = random_number();
	} while (number < first);

	return low + number % count;
}

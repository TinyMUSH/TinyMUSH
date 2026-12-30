/**
 * @file core_events.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Events of the game, such as a connection or a backup, given to the softcode of one object
 * @ingroup core
 * @version 4.0
 *
 * The parameter event_handler names the object. Each event is an attribute of it, with the names of PennMUSH.
 * It goes in the queue: the server never waits for the softcode.
 *
 * @copyright Copyright (C) 1989-2026 TinyMUSH development team.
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

#include <stdarg.h>
#include <string.h>

/**
 * @brief Run the attribute of an event, if there is one
 *
 * Never give what a visitor typed at the login: it can hold a password.
 *
 * @param cause  Who did it, or NOTHING for the game itself
 * @param name   Name of the attribute
 * @param format Values for %0, %1... as for printf(), with a line for each one
 */
void run_event(dbref cause, const char *name, const char *format, ...)
{
	const dbref handler = mushconf.event_handler;
	char *args[NUM_ENV_VARS] = {NULL}, *text = NULL, *values = NULL;
	int count = 0, aflags = 0, alen = 0;
	dbref aowner = NOTHING;
	ATTR *attr = NULL;
	va_list ap;

	/* What the object does itself is not an event: it could go on forever */
	if (mushstate.standalone || !Good_obj(handler) || Going(handler) || mushstate.queue_player == handler || !(attr = atr_str((char *)name)))
	{
		return;
	}

	text = atr_pget(handler, attr->number, &aowner, &aflags, &alen);

	if (*text && !(aflags & AF_NOPROG))
	{
		values = XMALLOC(LBUF_SIZE, "values");
		va_start(ap, format);
		XVSNPRINTF(values, LBUF_SIZE, format, ap);
		va_end(ap);

		for (char *next = values; next && count < NUM_ENV_VARS; count++)
		{
			args[count] = next;
			next = strchr(next, '\n');

			if (next)
			{
				*next++ = '\0';
			}
		}

		cque_wait_que(handler, Good_obj(cause) ? cause : handler, 0, NOTHING, 0, text, args, count, NULL);
		XFREE(values);
	}

	XFREE(text);
}

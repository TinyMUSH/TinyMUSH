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

#include <stdarg.h>
#include <string.h>

/**
 * @brief Queue an attribute of an object, with the values of an event
 *
 * @param object Object that has the attribute
 * @param cause  Who did it, or NOTHING for the game itself
 * @param name   Name of the attribute
 * @param format Values for %0, %1... as for vprintf(), with a line for each one
 * @param ap     Arguments of the format
 */
static void queue_event(dbref object, dbref cause, const char *name, const char *format, va_list ap)
{
	char *args[NUM_ENV_VARS] = {NULL}, *text = NULL, *values = NULL;
	int count = 0, aflags = 0, alen = 0;
	dbref aowner = NOTHING;
	ATTR *attr = NULL;

	if (mushstate.standalone || !Good_obj(object) || Going(object) || !(attr = atr_str((char *)name)))
	{
		return;
	}

	text = atr_pget(object, attr->number, &aowner, &aflags, &alen);

	if (*text && !(aflags & AF_NOPROG))
	{
		values = XMALLOC(LBUF_SIZE, "values");
		XVSNPRINTF(values, LBUF_SIZE, format, ap);

		for (char *next = values; next && count < NUM_ENV_VARS; count++)
		{
			args[count] = next;
			next = strchr(next, '\n');

			if (next)
			{
				*next++ = '\0';
			}
		}

		cque_wait_que(object, Good_obj(cause) ? cause : object, 0, NOTHING, 0, text, args, count, NULL);
		XFREE(values);
	}

	XFREE(text);
}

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
	va_list ap;

	/* What the object does itself is not an event: it could go on forever */
	if (mushstate.queue_player != mushconf.event_handler)
	{
		va_start(ap, format);
		queue_event(mushconf.event_handler, cause, name, format, ap);
		va_end(ap);
	}
}

/**
 * @brief Tell an object that something happened to it, for the modules
 *
 * @param object Object that has the attribute
 * @param cause  Who did it, or NOTHING for the game itself
 * @param name   Name of the attribute
 * @param format Values for %0, %1... as for printf(), with a line for each one
 */
void run_object_event(dbref object, dbref cause, const char *name, const char *format, ...)
{
	va_list ap;

	va_start(ap, format);
	queue_event(object, cause, name, format, ap);
	va_end(ap);
}

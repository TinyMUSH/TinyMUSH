/**
 * @file functions_misc_zone.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Time zones of the functions about time
 * @ingroup functions
 * @version 4.0
 *
 * The C library only knows one time zone: that of the server, or of the TZ variable. A function changes this
 * variable, writes its date, and puts it back. Nothing else runs in between, and no thread reads the time.
 *
 * The ideas and the names come from TinyMUX, PennMUSH and RhostMUSH.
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

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* Where every system that we know keeps the zones */
#define ZONE_DIRECTORY "/usr/share/zoneinfo"

/* The longest name of the public list has 32 characters */
#define ZONE_SIZE 64

/* Farthest zone from UTC, in hours */
#define ZONE_HOURS 24

static char *server_zone = NULL; /*!< TZ of the server while a function uses another one, NULL if it had none */
static bool is_changed = false;	 /*!< A function uses another zone */

/** @brief Is there a file for this zone? The name comes from the players: it must not leave the directory */
static bool is_zone_file(const char *name)
{
	char path[sizeof(ZONE_DIRECTORY) + ZONE_SIZE + 1], magic[4] = "";

	if (!isalpha((unsigned char)*name) || strlen(name) >= ZONE_SIZE || strspn(name, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_+-/") != strlen(name))
	{
		return false;
	}

	snprintf(path, sizeof(path), "%s/%s", ZONE_DIRECTORY, name);

	FILE *file = fopen(path, "rb");

	if (!file)
	{
		return false;
	}

	const bool is_zone = fread(magic, 1, sizeof(magic), file) == sizeof(magic) && !memcmp(magic, "TZif", sizeof(magic));

	fclose(file);
	return is_zone;
}

/**
 * @brief Write a zone as the TZ variable wants it
 *
 * @param zone utc, a number of hours, or a name such as America/Montreal
 * @param tz   Buffer of ZONE_SIZE bytes
 * @return false if there is no such zone
 */
static bool zone_to_tz(const char *zone, char *tz)
{
	char *end = NULL;

	if (!strcasecmp(zone, "utc") || !strcasecmp(zone, "gmt"))
	{
		snprintf(tz, ZONE_SIZE, "UTC0");
		return true;
	}

	if (isdigit((unsigned char)*zone) || ((*zone == '-' || *zone == '+') && isdigit((unsigned char)zone[1])))
	{
		const double hours = strtod(zone, &end);

		if (*end || !(fabs(hours) <= ZONE_HOURS))
		{
			return false;
		}

		/* The sign of TZ is the opposite one: it is what to add to have UTC */
		const int minutes = (int)lround(fabs(hours) * 60);

		snprintf(tz, ZONE_SIZE, "<%c%02d%02d>%c%d:%02d", hours < 0 ? '-' : '+', minutes / 60, minutes % 60, hours < 0 ? '+' : '-', minutes / 60, minutes % 60);
		return true;
	}

	if (!is_zone_file(zone))
	{
		return false;
	}

	snprintf(tz, ZONE_SIZE, "%s", zone);
	return true;
}

/** @brief Copy a zone without the spaces around it. Returns false if it is too long */
static bool trim_zone(const char *zone, char *text)
{
	while (isspace((unsigned char)*zone))
	{
		zone++;
	}

	size_t size = strlen(zone);

	while (size && isspace((unsigned char)zone[size - 1]))
	{
		size--;
	}

	if (size >= ZONE_SIZE)
	{
		return false;
	}

	memcpy(text, zone, size);
	text[size] = '\0';
	return true;
}

/** @brief Is this the name of a time zone? */
bool zone_is_valid(const char *zone)
{
	char text[ZONE_SIZE], tz[ZONE_SIZE];

	return trim_zone(zone, text) && *text && (!strcasecmp(text, "local") || zone_to_tz(text, tz));
}

/**
 * @brief Use the time zone that a function received, until zone_restore()
 *
 * An object stands for the zone of its TZ attribute. Without this attribute, or if the player cannot read it, this
 * is the zone of the server.
 *
 * @param player Who runs the function
 * @param zone   Argument of the function. NULL, empty or "local": the zone of the server
 * @return false if there is no such zone. The zone of the server is then still in use.
 */
bool zone_use(dbref player, const char *zone)
{
	char text[ZONE_SIZE], tz[ZONE_SIZE];

	if (!zone)
	{
		return true;
	}

	if (*zone == '#' || *zone == '*' || !strcasecmp(zone, "me"))
	{
		const dbref thing = match_thing(player, (char *)zone);
		ATTR *ap = atr_str("TZ");
		dbref aowner = NOTHING;
		int aflags = 0, alen = 0;
		bool is_right = true;

		if (!Good_obj(thing))
		{
			return false;
		}

		*text = '\0';

		if (ap)
		{
			char *value = atr_pget(thing, ap->number, &aowner, &aflags, &alen);

			if (*value && See_attr(player, thing, ap, aowner, aflags))
			{
				is_right = trim_zone(value, text);
			}

			XFREE(value);
		}

		if (!is_right)
		{
			return false;
		}
	}
	else if (!trim_zone(zone, text))
	{
		return false;
	}

	if (!*text || !strcasecmp(text, "local"))
	{
		return true;
	}

	if (!zone_to_tz(text, tz))
	{
		return false;
	}

	const char *before = getenv("TZ");

	server_zone = before ? XSTRDUP(before, "server_zone") : NULL;
	is_changed = true;
	setenv("TZ", tz, 1);
	tzset();
	return true;
}

/** @brief Put back the time zone of the server, after zone_use() */
void zone_restore(void)
{
	if (!is_changed)
	{
		return;
	}

	if (server_zone)
	{
		setenv("TZ", server_zone, 1);
		XFREE(server_zone);
	}
	else
	{
		unsetenv("TZ");
	}

	is_changed = false;
	tzset();
}

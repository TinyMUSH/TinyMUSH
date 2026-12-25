/**
 * @file db_upgrade.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Conversion of the databases of TinyMUSH 2.2, TinyMUX and older versions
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

extern int g_format; /*!< Format of the flatfile, set by db_read_flatfile() */

/**
 * @brief Fix up attribute numbers from foreign muds
 *
 * @param attrnum	attribute numbers
 * @return int
 */
int unscramble_attrnum(int attrnum)
{
	switch (g_format)
	{
	case F_MUSH:
		/**
		 * TinyMUSH 2.2:  Deal with different attribute numbers.
		 *
		 */
		switch (attrnum)
		{
		case 208:
			return A_NEWOBJS;
			break;
		case 209:
			return A_LCON_FMT;
			break;
		case 210:
			return A_LEXITS_FMT;
			break;
		case 211:
			return A_PROGCMD;
			break;
		default:
			return attrnum;
		}
	default:
		return attrnum;
	}
}

/**
 * @brief Convert foreign flags to MUSH format.
 *
 * @param flags1		Flag
 * @param flags2		Flag
 * @param flags3		Flag
 * @param thing			DBref of thing
 * @param db_format		DB Format
 * @param db_version	DB Version
 */
void upgrade_flags(FLAG *flags1, FLAG *flags2, FLAG *flags3, dbref thing, int db_format, int db_version)
{
	FLAG f1 = *flags1, f2 = *flags2, f3 = *flags3;
	FLAG newf1 = 0, newf2 = 0, newf3 = 0;

	if ((db_format == F_MUSH) && (db_version >= 3))
	{
		newf1 = f1;
		newf2 = f2;
		newf3 = 0;

		/**
		 * TinyMUSH 2.2 to 3.0 flag conversion
		 *
		 */
		if (newf1 & ROYALTY)
		{
			newf1 &= ~ROYALTY;
			newf2 |= CONTROL_OK;
		}

		if (newf2 & HAS_COMMANDS)
		{
			newf2 &= ~HAS_COMMANDS;
			newf2 |= NOBLEED;
		}

		if (newf2 & AUDITORIUM)
		{
			newf2 &= ~AUDITORIUM;
			newf2 |= ZONE_PARENT;
		}

		if (newf2 & ANSI)
		{
			newf2 &= ~ANSI;
			newf2 |= STOP_MATCH;
		}

		if (newf2 & HEAD_FLAG)
		{
			newf2 &= ~HEAD_FLAG;
			newf2 |= HAS_COMMANDS;
		}

		if (newf2 & FIXED)
		{
			newf2 &= ~FIXED;
			newf2 |= BOUNCE;
		}

		if (newf2 & STAFF)
		{
			newf2 &= ~STAFF;
			newf2 |= HTML;
		}

		if (newf2 & HAS_DAILY)
		{
			/**
			 * This is the unimplemented TICKLER flag.
			 *
			 */
			newf2 &= ~HAS_DAILY;
		}

		if (newf2 & GAGGED)
		{
			newf2 &= ~GAGGED;
			newf2 |= ANSI;
		}

		if (newf2 & WATCHER)
		{
			newf2 &= ~WATCHER;
			s_Powers(thing, Powers(thing) | POW_BUILDER);
		}
	}
	else if (db_format == F_MUX)
	{
		/**
		 * TinyMUX to 3.0 flag conversion
		 *
		 */
		newf1 = f1;
		newf2 = f2;
		newf3 = f3;

		if (newf2 & ZONE_PARENT)
		{
			/**
			 * This used to be an object set NO_COMMAND. We unset the flag.
			 *
			 */
			newf2 &= ~ZONE_PARENT;
		}
		else
		{
			/**
			 * And if it wasn't NO_COMMAND, then it should be COMMANDS.
			 *
			 */
			newf2 |= HAS_COMMANDS;
		}

		if (newf2 & WATCHER)
		{
			/**
			 * This used to be the COMPRESS flag, which didn't do anything.
			 *
			 */
			newf2 &= ~WATCHER;
		}

		if ((newf1 & MONITOR) && ((newf1 & TYPE_MASK) == TYPE_PLAYER))
		{
			/**
			 * Players set MONITOR should be set WATCHER as well.
			 *
			 */
			newf2 |= WATCHER;
		}
	}
	else if (db_format == F_TINYMUSH)
	{
		/**
		 * Native TinyMUSH 3.0 database. The only thing we have to do is
		 * clear the redirection flag, as nothing is ever redirected at startup.
		 *
		 */
		newf1 = f1;
		newf2 = f2;
		newf3 = f3 & ~HAS_REDIRECT;
	}

	newf2 = newf2 & ~FLOATING; /*!< this flag is now obsolete */
	*flags1 = newf1;
	*flags2 = newf2;
	*flags3 = newf3;
	return;
}

/**
 * @brief Fix things up for Exits-From-Objects
 *
 */
void efo_convert(void)
{
	int i = 0;
	dbref link = NOTHING;

	for (i = 0; i < mushstate.db_top; i++)
	{
		switch (Typeof(i))
		{
		case TYPE_PLAYER:
		case TYPE_THING:
			/**
			 * swap Exits and Link
			 *
			 */
			link = Link(i);
			s_Link(i, Exits(i));
			s_Exits(i, link);
			break;
		}
	}
}

/**
 * @brief Convert MUX-style zones to 3.0-style zones.
 *
 */
void fix_mux_zones(void)
{
	/**
	 * For all objects in the database where Zone(thing) != NOTHING, set
	 * the CONTROL_OK flag on them.
	 *
	 * For all objects in the database that are ZMOs (that have other objects
	 * zoned to them), copy the EnterLock of those objects to the ControlLock.
	 *
	 */
	int *zmarks;
	char *astr;
	zmarks = (int *)XCALLOC(mushstate.db_top, sizeof(int), "zmarks");
	for (int i = 0; i < mushstate.db_top; i++)
	{
		if (Zone(i) != NOTHING)
		{
			s_Flags2(i, Flags2(i) | CONTROL_OK);
			zmarks[Zone(i)] = 1;
		}
	}

	for (int i = 0; i < mushstate.db_top; i++)
	{
		if (zmarks[i])
		{
			astr = atr_get_raw(i, A_LENTER);

			if (astr)
			{
				atr_add_raw(i, A_LCONTROL, astr);
				XFREE(astr);
			}
		}
	}
	XFREE(zmarks);
}

/**
 * @brief Explode standard quotas into typed quotas
 *
 */
void fix_typed_quotas(void)
{
	/**
	 * If we have a pre-2.2 or MUX database, only the QUOTA and RQUOTA
	 * attributes  exist. For simplicity's sake, we assume that players will
	 * have the  same quotas for all types, equal to the current value. This
	* is  going to produce incorrect values for RQUOTA; this is easily fixed
	* by a \@quota/fix done from within-game.
	 *
	 * If we have a early beta 2.2 release, we have quotas which are spread
	 * out over ten attributes. We're going to have to grab those, make the
	 * new quotas, and then delete the old attributes.
	 *
	 */
	char *qbuf_raw = NULL, *rqbuf_raw = NULL;
	const char *qbuf = NULL;
	const char *rqbuf = NULL;
	char *s = XMALLOC(LBUF_SIZE, "s");

	for (int i = 0; i < mushstate.db_top; i++)
	{
		if (isPlayer(i))
		{
			qbuf_raw = atr_get_raw(i, A_QUOTA);
			rqbuf_raw = atr_get_raw(i, A_RQUOTA);

			qbuf = (qbuf_raw && *qbuf_raw) ? qbuf_raw : "1";
			rqbuf = (rqbuf_raw && *rqbuf_raw) ? rqbuf_raw : "0";

			XSNPRINTF(s, LBUF_SIZE, "%s %s %s %s %s", qbuf, qbuf, qbuf, qbuf, qbuf);
			atr_add_raw(i, A_QUOTA, s);
			XSNPRINTF(s, LBUF_SIZE, "%s %s %s %s %s", rqbuf, rqbuf, rqbuf, rqbuf, rqbuf);
			atr_add_raw(i, A_RQUOTA, s);

			if (qbuf_raw)
			{
				XFREE(qbuf_raw);
				qbuf_raw = NULL;
			}

			if (rqbuf_raw)
			{
				XFREE(rqbuf_raw);
				rqbuf_raw = NULL;
			}
		}
	}
	XFREE(s);
}

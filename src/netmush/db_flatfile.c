/**
 * @file db_flatfile.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Flatfiles: reading and writing the whole database as text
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
#include <ctype.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include <limits.h>
#include <time.h>

int g_version;
int g_format;
int g_flags;
int *used_attrs_table;

/* A number of object or attribute that skips more than this many is damaged */
#define MAX_NUMBER_GAP 1000000

/**
 * @brief Check a number of the flatfile, before a table grows to hold it
 *
 * @param number	Number read
 * @param first		Lowest number allowed
 * @param next		First number not used yet
 * @return true if the number can be used
 */
static bool valid_number(int number, int first, int next)
{
	return number >= first && (long)number - next <= MAX_NUMBER_GAP;
}

/**
 * @brief Check the number of an attribute, and keep the next free one above it
 *
 * @param number	Number read
 * @return true if the number can be used
 */
static bool valid_attribute(int number)
{
	if (!valid_number(number, 1, mushstate.attr_next))
	{
		log_write_raw(1, "\nInvalid attribute number %d\n", number);
		return false;
	}

	if (number >= mushstate.attr_next)
	{
		mushstate.attr_next = number + 1;
	}

	return true;
}

/**
 * @brief Read attribute list from flat file.
 *
 * @param f				File
 * @param i				DBref
 * @param new_strings	New string
 * @return false if the file ends before the list, or if the number of an attribute is invalid
 */
bool get_list(FILE *f, dbref i, int new_strings)
{
	dbref atr = NOTHING;
	int c = 0;
	char *buff = NULL;
	bool loopend = false;

	while (!loopend)
	{
		switch (c = getc(f))
		{
		case '>':
			/**
			 * read # then string
			 *
			 */
			if (mushstate.standalone)
			{
				atr = unscramble_attrnum(getref(f));
			}
			else
			{
				atr = getref(f);
			}

			if (atr > 0)
			{
				if (!valid_attribute(atr))
				{
					return false;
				}

				/**
				 * Store the attr
				 *
				 */
				buff = getstring(f, new_strings);
				atr_add_raw(i, atr, buff);
				XFREE(buff);
			}
			else
			{
				/**
				 * Silently discard
				 *
				 */
				XFREE(getstring(f, new_strings));
			}

			break;

		case '\n':
			/**
			 * ignore newlines. They're due to v(r).
			 *
			 */
			break;

		case '<':
			/**
			 * end of list
			 *
			 */
			c = getc(f);

			if (c != '\n')
			{
				ungetc(c, f);
				log_write_raw(1, "No line feed on object %d\n", i);
			}
			loopend = true;
			break;

		case EOF:
			log_write_raw(1, "\nUnexpected end of file in the attributes of object #%d\n", i);
			return false;

		default:
			/**
			 * We've found a bad spot.  I hope things aren't too bad.
			 *
			 */
			log_write_raw(1, "Bad character '%c' when getting attributes on object %d\n", c, i);

			XFREE(getstring(f, new_strings));
		}
	}

	return true;
}

/**
 * @brief Read a flatfile
 *
 * @param f				File
 * @param db_format		DB Format
 * @param db_version	DB Version
 * @param db_flags		DB Flags
 * @return dbref
 */
dbref db_read_flatfile(FILE *f, int *db_format, int *db_version, int *db_flags)
{
	dbref i = NOTHING, anum = NOTHING;
	char ch = 0;
	char *tstr = NULL, *s = NULL;
	int header_gotten = 0, size_gotten = 0, nextattr_gotten = 0;
	int read_attribs = 1, read_name = 1, read_zone = 0, read_link = 0, read_key = 1, read_parent = 0;
	int read_extflags = 0, read_3flags = 0, read_money = 1, read_timestamps = 0, read_createtime = 0, read_new_strings = 0;
	int read_powers = 0;
	int has_typed_quotas = 0, has_visual_attrs = 0;
	int deduce_version = 1, deduce_name = 1, deduce_zone = 1;
	int aflags = 0, f1 = 0, f2 = 0, f3 = 0;
	BOOLEXP *tempbool = NULL;
	time_t tmptime = 0L;
	struct timeval obj_time;

	g_format = F_UNKNOWN;
	g_version = 0;
	g_flags = 0;

	if (mushstate.standalone)
	{
		log_write_raw(1, "Reading ");
	}

	db_free();

	for (i = 0;; i++)
	{
		if (mushstate.standalone && !(i % 100))
		{
			log_write_raw(1, ".");
		}

		switch (ch = getc(f))
		{
		case '-':
			/**
			 * Misc tag
			 *
			 */
			switch (ch = getc(f))
			{
			case 'R':
				/**
				 * Record number of players
				 *
				 */
				mushstate.record_players = getref(f);
				break;

			default:
				XFREE(getstring(f, 0));
			}

			break;

		case '+':
			/**
			 * MUX and MUSH header, 2nd char selects type
			 *
			 */
			ch = getc(f);

			if ((ch == 'V') || (ch == 'X') || (ch == 'T'))
			{
				/**
				 * The following things are common across 2.x, MUX, and 3.0.
				 *
				 */
				if (header_gotten)
				{
					if (mushstate.standalone)
					{
						log_write_raw(1, "\nDuplicate MUSH version header entry at object %d, ignored.\n", i);
					}

					if (tstr)
					{
						XFREE(tstr);
					}
					tstr = getstring(f, 0);
					break;
				}

				header_gotten = 1;
				deduce_version = 0;
				g_version = getref(f);

				/**
				 * Otherwise extract feature flags
				 *
				 */
				if (g_version & V_GDBM)
				{
					read_attribs = 0;
					read_name = !(g_version & V_ATRNAME);
				}

				read_zone = (g_version & V_ZONE);
				read_link = (g_version & V_LINK);
				read_key = !(g_version & V_ATRKEY);
				read_parent = (g_version & V_PARENT);
				read_money = !(g_version & V_ATRMONEY);
				read_extflags = (g_version & V_XFLAGS);
				has_typed_quotas = (g_version & V_TQUOTAS);
				read_timestamps = (g_version & V_TIMESTAMPS);
				has_visual_attrs = (g_version & V_VISUALATTRS);
				read_createtime = (g_version & V_CREATETIME);
				g_flags = g_version & ~V_MASK;
				deduce_name = 0;
				deduce_version = 0;
				deduce_zone = 0;
			}

			/**
			 * More generic switch.
			 *
			 */
			switch (ch)
			{
			case 'T':
				/**
				 * 3.0 VERSION
				 *
				 */
				g_format = F_TINYMUSH;
				read_3flags = (g_version & V_3FLAGS);
				read_powers = (g_version & V_POWERS);
				read_new_strings = (g_version & V_QUOTED);
				g_version &= V_MASK;
				break;

			case 'V':
				/**
				 * 2.0 VERSION
				 *
				 */
				g_format = F_MUSH;
				g_version &= V_MASK;
				break;

			case 'X':
				/**
				 * MUX VERSION
				 *
				 */
				g_format = F_MUX;
				read_3flags = (g_version & V_3FLAGS);
				read_powers = (g_version & V_POWERS);
				read_new_strings = (g_version & V_QUOTED);
				g_version &= V_MASK;
				break;

			case 'S':
				/**
				 * SIZE
				 *
				 */
				if (size_gotten)
				{
					if (mushstate.standalone)
					{
						log_write_raw(1, "\nDuplicate size entry at object %d, ignored.\n", i);
					}

					if (tstr)
					{
						XFREE(tstr);
					}
					tstr = getstring(f, 0);
				}
				else
				{
					/**
					 * Only a hint, to allocate the database at once
					 *
					 */
					anum = getref(f);

					if (valid_number(anum, 0, 0))
					{
						mushstate.min_size = anum;
					}
				}

				size_gotten = 1;
				break;

			case 'A':
				/**
				 * USER-NAMED ATTRIBUTE
				 *
				 */
				anum = getref(f);

				if (tstr)
				{
					XFREE(tstr);
				}
				tstr = getstring(f, read_new_strings);
				s = tstr;

				if (!valid_attribute(anum))
				{
					XFREE(tstr);
					return -1;
				}

				if (isdigit((unsigned char)*s))
				{
					aflags = (int)strtoul(s, &s, 10);

					if (*s == ':')
					{
						s++;
					}

					if (!has_visual_attrs)
					{
						/**
						 * If not AF_ODARK, is AF_VISUAL. Strip AF_ODARK.
						 *
						 */
						if (aflags & AF_ODARK)
						{
							aflags &= ~AF_ODARK;
						}
						else
						{
							aflags |= AF_VISUAL;
						}
					}
				}
				else
				{
					aflags = mushconf.vattr_flags;
				}

				vattr_define(s, anum, aflags);
				break;

			case 'F':
				/**
				 * OPEN USER ATTRIBUTE SLOT
				 *
				 */
				anum = getref(f);
				break;

			case 'N':
				/**
				 * NEXT ATTR TO ALLOC WHEN NO FREELIST
				 *
				 */
				if (nextattr_gotten)
				{
					if (mushstate.standalone)
					{
						log_write_raw(1, "\nDuplicate next free vattr entry at object %d, ignored.\n", i);
					}

					if (tstr)
					{
						XFREE(tstr);
					}
					tstr = getstring(f, 0);
				}
				else
				{
					anum = getref(f);
					nextattr_gotten = 1;

					if (valid_number(anum, mushstate.attr_next, mushstate.attr_next))
					{
						mushstate.attr_next = anum;
					}
					else
					{
						log_write_raw(1, "\nInvalid next attribute number %d, ignored.\n", anum);
					}
				}

				break;

			default:
				if (mushstate.standalone)
				{
					log_write_raw(1, "\nUnexpected character '%c' in MUSH header near object #%d, ignored.\n", ch, i);
				}

				if (tstr)
				{
					XFREE(tstr);
				}
				tstr = getstring(f, 0);
			}

			break;

		case '!':
			/**
			 * MUX and MUSH entries
			 *
			 */
			if (deduce_version)
			{
				g_format = F_TINYMUSH;
				g_version = 1;
				deduce_name = 0;
				deduce_zone = 0;
				deduce_version = 0;
			}
			else if (deduce_zone)
			{
				deduce_zone = 0;
				read_zone = 0;
			}

			i = getref(f);

			if (!valid_number(i, 0, mushstate.db_top))
			{
				log_write_raw(1, "\nInvalid object number %d\n", i);
				return -1;
			}

			db_grow(i + 1);

			if (mushconf.lag_check_clk)
			{
				obj_time.tv_sec = obj_time.tv_usec = 0;
				db[i].cpu_time_used.tv_sec = obj_time.tv_sec;
				db[i].cpu_time_used.tv_usec = obj_time.tv_usec;
			}

			s_StackCount(i, 0);
			s_VarsCount(i, 0);
			s_StructCount(i, 0);
			s_InstanceCount(i, 0);

			if (read_name)
			{
				if (tstr)
				{
					XFREE(tstr);
				}
				tstr = getstring(f, read_new_strings);

				if (deduce_name)
				{
					if (isdigit(*tstr))
					{
						char *endptr = NULL;
						long val = 0;

						read_name = 0;

						errno = 0;
						val = strtol(tstr, &endptr, 10);

						if (errno == ERANGE || val > INT_MAX || val < INT_MIN || endptr == tstr || *endptr != '\0')
						{
							log_write_raw(1, "\nInvalid location of object #%d\n", i);
							XFREE(tstr);
							return -1;
						}

						s_Location(i, (int)val);
					}
					else
					{
						s_Name(i, (char *)tstr);
						s_Location(i, getref(f));
					}

					deduce_name = 0;
				}
				else
				{
					s_Name(i, (char *)tstr);
					s_Location(i, getref(f));
				}
			}
			else
			{
				s_Location(i, getref(f));
			}

			if (read_zone)
			{
				s_Zone(i, getref(f));
			}

			/**
			 * CONTENTS and EXITS
			 *
			 */
			s_Contents(i, getref(f));

			/**
			 * EXITS
			 *
			 */
			s_Exits(i, getref(f));

			/**
			 * LINK
			 *
			 */
			if (read_link)
			{
				s_Link(i, getref(f));
			}
			else
			{
				s_Link(i, NOTHING);
			}

			/**
			 * NEXT
			 *
			 */
			s_Next(i, getref(f));

			/**
			 * LOCK
			 *
			 */
			if (read_key)
			{
				if (!getboolexp(f, &tempbool))
				{
					log_write_raw(1, "\nInvalid lock on object #%d\n", i);
					XFREE(tstr);
					return -1;
				}

				s = unparse_boolexp_quiet(1, tempbool);
				atr_add_raw(i, A_LOCK, s);
				XFREE(s);
				boolexp_free(tempbool);
			}

			/**
			 * OWNER
			 *
			 */
			s_Owner(i, getref(f));

			/**
			 * PARENT
			 *
			 */
			if (read_parent)
			{
				s_Parent(i, getref(f));
			}
			else
			{
				s_Parent(i, NOTHING);
			}

			/**
			 * PENNIES
			 *
			 */
			if (read_money)
			{
				s_Pennies(i, getref(f));
			}

			/**
			 * FLAGS
			 *
			 */
			f1 = getref(f);

			if (read_extflags)
			{
				f2 = getref(f);
			}
			else
			{
				f2 = 0;
			}

			if (read_3flags)
			{
				f3 = getref(f);
			}
			else
			{
				f3 = 0;
			}

			upgrade_flags(&f1, &f2, &f3, i, g_format, g_version);
			s_Flags(i, f1);
			s_Flags2(i, f2);
			s_Flags3(i, f3);

			if (read_powers)
			{
				f1 = getref(f);
				f2 = getref(f);
				s_Powers(i, f1);
				s_Powers2(i, f2);
			}

			if (read_timestamps)
			{
				tmptime = (time_t)getlong(f);
				s_AccessTime(i, tmptime);
				tmptime = (time_t)getlong(f);
				s_ModTime(i, tmptime);
			}
			else
			{
				AccessTime(i) = ModTime(i) = time(NULL);
			}

			if (read_createtime)
			{
				tmptime = (time_t)getlong(f);
				s_CreateTime(i, tmptime);
			}
			else
			{
				s_CreateTime(i, AccessTime(i));
			}

			/**
			 * ATTRIBUTES
			 *
			 */
			if (read_attribs && !get_list(f, i, read_new_strings))
			{
				XFREE(tstr);
				return -1;
			}

			/**
			 * check to see if it's a player
			 *
			 */
			if (Typeof(i) == TYPE_PLAYER)
			{
				c_Connected(i);
			}

			break;

		case '*':
			/**
			 * EOF marker
			 *
			 */
			if (tstr)
			{
				XFREE(tstr);
			}
			tstr = getstring(f, 0);

			if (strcmp(tstr, "**END OF DUMP***"))
			{
				if (mushstate.standalone)
				{
					log_write_raw(1, "\nBad EOF marker at object #%d\n", i);
				}

				XFREE(tstr);
				return -1;
			}
			else
			{
				if (mushstate.standalone)
				{
					log_write_raw(1, "\n");
				}

				XFREE(tstr);
				*db_version = g_version;
				*db_format = g_format;
				*db_flags = g_flags;

				if (!has_typed_quotas)
				{
					fix_typed_quotas();
				}

				if (g_format == F_MUX)
				{
					fix_mux_zones();
				}

				return mushstate.db_top;
			}

		default:
			if (mushstate.standalone)
			{
				log_write_raw(1, "\nIllegal character '%c' near object #%d\n", ch, i);
			}

			return -1;
		}
		if (tstr)
		{
			XFREE(tstr);
			tstr = NULL;
		}
	}
}

/**
 * @brief Write an object to a DB
 *
 * @param f			File
 * @param i			DBref of object
 * @param db_format	DB Format
 * @param flags		Flags
 * @param n_atrt	Number of attributes
 * @return int
 */
int db_write_object_out(FILE *f, dbref i, int db_format, int flags, int *n_atrt)
{
	ATTR *a = NULL;
	char *got = NULL, *as = NULL;
	dbref aowner = NOTHING;
	int ca = 0, aflags = 0, alen = 0, save = 0, j = 0, changed = 0;
	BOOLEXP *tempbool = NULL;

	if (Going(i))
	{
		return (0);
	}

	fprintf(f, "!%d\n", i);

	if (!(flags & V_ATRNAME))
	{
		putstring(f, Name(i));
	}

	putref(f, Location(i));

	if (flags & V_ZONE)
	{
		putref(f, Zone(i));
	}

	putref(f, Contents(i));
	putref(f, Exits(i));

	if (flags & V_LINK)
	{
		putref(f, Link(i));
	}

	putref(f, Next(i));

	if (!(flags & V_ATRKEY))
	{
		got = atr_get(i, A_LOCK, &aowner, &aflags, &alen);
		tempbool = boolexp_parse(GOD, got, 1);
		XFREE(got);
		putboolexp(f, tempbool);

		if (tempbool)
		{
			boolexp_free(tempbool);
		}
	}

	putref(f, Owner(i));

	if (flags & V_PARENT)
	{
		putref(f, Parent(i));
	}

	if (!(flags & V_ATRMONEY))
	{
		putref(f, Pennies(i));
	}

	putref(f, Flags(i));

	if (flags & V_XFLAGS)
	{
		putref(f, Flags2(i));
	}

	if (flags & V_3FLAGS)
	{
		putref(f, Flags3(i));
	}

	if (flags & V_POWERS)
	{
		putref(f, Powers(i));
		putref(f, Powers2(i));
	}

	if (flags & V_TIMESTAMPS)
	{
		putlong(f, AccessTime(i));
		putlong(f, ModTime(i));
	}

	if (flags & V_CREATETIME)
	{
		putlong(f, CreateTime(i));
	}

	/**
	 * write the attribute list
	 *
	 */
	changed = 0;

	for (ca = atr_head(i, &as); ca; ca = atr_next(&as))
	{
		save = 0;

		if (!mushstate.standalone)
		{
			a = atr_num(ca);

			if (a)
			{
				j = a->number;
			}
			else
			{
				j = -1;
			}
		}
		else
		{
			j = ca;
		}

		if (j > 0)
		{
			switch (j)
			{
			case A_NAME:
				if (flags & V_ATRNAME)
				{
					save = 1;
				}

				break;

			case A_LOCK:
				if (flags & V_ATRKEY)
				{
					save = 1;
				}

				break;

			case A_LIST:
			case A_MONEY:
				break;

			default:
				save = 1;
			}
		}

		if (save)
		{
			got = atr_get_raw(i, j);

			if (used_attrs_table != NULL)
			{
				fprintf(f, ">%d\n", used_attrs_table[j]);

				if (used_attrs_table[j] != j)
				{
					changed = 1;
					*n_atrt += 1;
				}
			}
			else
			{
				fprintf(f, ">%d\n", j);
			}

			putstring(f, got);

			if (got)
			{
				XFREE(got);
			}
		}
	}

	fprintf(f, "<\n");
	return (changed);
}

/**
 * @brief Write a db to Flat File
 *
 * @param f			File
 * @param format	Format of the flatfile
 * @param version	Version of the flatfile
 * @return dbref
 */
dbref db_write_flatfile(FILE *f, int format, int version)
{
	dbref i = NOTHING;
	int flags = 0;
	VATTR *vp = NULL;
	int n = 0, end = 0, ca = 0, n_oldtotal = 0, n_deleted = 0, n_renumbered = 0;
	int n_objt = 0, n_atrt = 0, anxt = 0, dbclean = (version & V_DBCLEAN) ? 1 : 0;
	int *old_attrs_table = NULL;
	char *as = NULL;

	al_store();
	version &= ~V_DBCLEAN;

	switch (format)
	{
	case F_TINYMUSH:
		flags = version;
		break;

	default:
		log_write_raw(1, "Can only write TinyMUSH 3 format.\n");
		return -1;
	}

	if (mushstate.standalone)
	{
		log_write_raw(1, "Writing ");
	}

	/**
	 * Attribute cleaning, if standalone.
	 *
	 */
	if (mushstate.standalone && dbclean)
	{
		/**
		 * The objects may have attributes that are not defined
		 *
		 */
		anum_extend(mushstate.attr_next);
		used_attrs_table = (int *)XCALLOC(mushstate.attr_next, sizeof(int), "used_attrs_table");
		old_attrs_table = (int *)XCALLOC(mushstate.attr_next, sizeof(int), "old_attrs_table");
		n_oldtotal = mushstate.attr_next;
		n_deleted = n_renumbered = n_objt = n_atrt = 0;

		/**
		 * Non-user defined attributes are always considered used.
		 *
		 */
		for (n = 0; n < A_USER_START; n++)
		{
			used_attrs_table[n] = n;
		}

		/**
		 * Walk the database. Mark all the attribute numbers in use.
		 *
		 */
		atr_push();
		for (i = 0; i < mushstate.db_top; i++)
		{
			for (ca = atr_head(i, &as); ca; ca = atr_next(&as))
			{
				used_attrs_table[ca] = old_attrs_table[ca] = ca;
			}
		}
		atr_pop();

		/**
		 * Count up how many attributes we're deleting.
		 *
		 */
		vp = vattr_first();

		while (vp)
		{
			if (used_attrs_table[vp->number] == 0)
			{
				n_deleted++;
			}

			vp = vattr_next(vp);
		}

		/**
		 * Walk the table we've created of used statuses. When we find
		 * free slots, walk backwards to the first used slot at the end of the
		 * table. Write the number of the free slot into that used slot. Keep
		 * a mapping of what things used to be.
		 *
		 */
		for (n = A_USER_START, end = mushstate.attr_next - 1; (n < mushstate.attr_next) && (n < end); n++)
		{
			if (used_attrs_table[n] == 0)
			{
				while ((end > n) && (used_attrs_table[end] == 0))
				{
					end--;
				}

				if (end > n)
				{
					old_attrs_table[n] = end;
					used_attrs_table[end] = used_attrs_table[n] = n;
					end--;
				}
			}
		}

		/**
		 * Count up our renumbers.
		 *
		 */
		for (n = A_USER_START; n < mushstate.attr_next; n++)
		{
			if ((used_attrs_table[n] != n) && (used_attrs_table[n] != 0))
			{
				vp = (VATTR *)anum_get(n);

				if (vp)
				{
					n_renumbered++;
				}
			}
		}

		/**
		 * The new end of the attribute table is the first thing
		 * we've renumbered.
		 *
		 */
		for (anxt = A_USER_START; ((anxt < mushstate.attr_next) && (anxt == used_attrs_table[anxt])); anxt++)
			;
	}
	else
	{
		used_attrs_table = NULL;
		anxt = mushstate.attr_next;
	}

	/**
	 * Write database information. TinyMUSH 2 wrote '+V', MUX wrote '+X',
	 * 3.0 writes '+T'.
	 *
	 */
	fprintf(f, "+T%d\n+S%d\n+N%d\n", flags, mushstate.db_top, anxt);
	fprintf(f, "-R%d\n", mushstate.record_players);

	/**
	 * Dump user-named attribute info
	 *
	 */
	if (mushstate.standalone && dbclean)
	{
		for (i = A_USER_START; i < anxt; i++)
		{
			if (used_attrs_table[i] == 0)
			{
				continue;
			}

			vp = (VATTR *)anum_get(old_attrs_table[i]);

			if (vp)
			{
				if (!(vp->flags & AF_DELETED))
				{
					fprintf(f, "+A%d\n\"%d:%s\"\n", i, vp->flags, vp->name);
				}
			}
		}
	}
	else
	{
		vp = vattr_first();

		while (vp != NULL)
		{
			if (!(vp->flags & AF_DELETED))
			{
				fprintf(f, "+A%d\n\"%d:%s\"\n", vp->number, vp->flags, vp->name);
			}

			vp = vattr_next(vp);
		}
	}

	/**
	 * Dump object and attribute info
	 *
	 */
	n_objt = n_atrt = 0;
	for (i = 0; i < mushstate.db_top; i++)
	{
		if (mushstate.standalone && !(i % 100))
		{
			log_write_raw(1, ".");
		}

		n_objt += db_write_object_out(f, i, format, flags, &n_atrt);
	}
	fputs("***END OF DUMP***\n", f);
	fflush(f);

	if (mushstate.standalone)
	{
		log_write_raw(1, "\n");

		if (dbclean)
		{
			if (n_objt)
			{
				log_write_raw(1, "Cleaned %d attributes (now %d): %d deleted, %d renumbered (%d objects and %d individual attrs touched).\n", n_oldtotal, anxt, n_deleted, n_renumbered, n_objt, n_atrt);
			}
			else if (n_deleted || n_renumbered)
			{
				log_write_raw(1, "Cleaned %d attributes (now %d): %d deleted, %d renumbered (no objects touched).\n", n_oldtotal, anxt, n_deleted, n_renumbered);
			}

			XFREE(used_attrs_table);
			XFREE(old_attrs_table);
		}
	}

	return (mushstate.db_top);
}

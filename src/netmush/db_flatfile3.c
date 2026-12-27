/**
 * @file db_flatfile3.c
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
bool valid_number(int number, int first, int next)
{
	return number >= first && (long)number - next <= MAX_NUMBER_GAP;
}

/**
 * @brief Check the number of an attribute, and keep the next free one above it
 *
 * @param number	Number read
 * @return true if the number can be used
 */
bool valid_attribute(int number)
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
 * @brief What the header of a flatfile says about its content
 *
 * The defaults are those of the oldest format, which has no header.
 */
typedef struct
{
	bool header;		/*!< The version was read */
	bool size;			/*!< The number of objects was read */
	bool next_attr;		/*!< The next attribute number was read */
	bool attribs;		/*!< The objects have their attributes */
	bool name;			/*!< Name of the object */
	bool zone;			/*!< Zone */
	bool link;			/*!< Link */
	bool key;			/*!< Lock */
	bool parent;		/*!< Parent */
	bool money;			/*!< Money */
	bool flags2;		/*!< Second word of flags */
	bool flags3;		/*!< Third word of flags */
	bool powers;		/*!< Two words of powers */
	bool timestamps;	/*!< Dates of last access and change */
	bool createtime;	/*!< Date of creation */
	bool quoted;		/*!< The texts are between quotes */
	bool typed_quotas;	/*!< One quota by type of object */
	bool visual_attrs;	/*!< The attributes have the flag visual, and not dark */
} FLATFILE_CONTENT;

/**
 * @brief Skip a line of the header, with a message
 *
 * @param f		File
 * @param what	What is there twice
 * @param i		Current object
 */
static void skip_duplicate(FILE *f, const char *what, dbref i)
{
	if (mushstate.standalone)
	{
		log_write_raw(1, "\nDuplicate %s entry at object %d, ignored.\n", what, i);
	}

	XFREE(getstring(f, 0));
}

/**
 * @brief Read the version of a flatfile, and what it contains
 *
 * @param f			File
 * @param content	Receives the content
 * @param letter	T for TinyMUSH 3 and 4, V for TinyMUSH 2, X for TinyMUX
 */
static void read_version(FILE *f, FLATFILE_CONTENT *content, char letter)
{
	int version = getref(f);

	content->header = true;

	if (version & V_GDBM)
	{
		content->attribs = false;
		content->name = !(version & V_ATRNAME);
	}

	content->zone = version & V_ZONE;
	content->link = version & V_LINK;
	content->key = !(version & V_ATRKEY);
	content->parent = version & V_PARENT;
	content->money = !(version & V_ATRMONEY);
	content->flags2 = version & V_XFLAGS;
	content->typed_quotas = version & V_TQUOTAS;
	content->timestamps = version & V_TIMESTAMPS;
	content->visual_attrs = version & V_VISUALATTRS;
	content->createtime = version & V_CREATETIME;

	if (letter != 'V')
	{
		content->flags3 = version & V_3FLAGS;
		content->powers = version & V_POWERS;
		content->quoted = version & V_QUOTED;
	}

	g_format = (letter == 'T') ? F_TINYMUSH : (letter == 'V') ? F_MUSH : F_MUX;
	g_flags = version & ~V_MASK;
	g_version = version & V_MASK;
}

/**
 * @brief Read the number of objects: only a hint, to allocate the database at once
 *
 * @param f File
 */
static void read_size(FILE *f)
{
	int size = getref(f);

	if (valid_number(size, 0, 0))
	{
		mushstate.min_size = size;
	}
}

/**
 * @brief Read the number of the next attribute to define
 *
 * @param f File
 */
static void read_next_attribute(FILE *f)
{
	int next = getref(f);

	if (valid_number(next, mushstate.attr_next, mushstate.attr_next))
	{
		mushstate.attr_next = next;
	}
	else
	{
		log_write_raw(1, "\nInvalid next attribute number %d, ignored.\n", next);
	}
}

/**
 * @brief Read the definition of an attribute: its number, then [flags:]name
 *
 * @param f			File
 * @param content	Content of the file
 * @return false if the number is invalid
 */
static bool read_attribute_definition(FILE *f, const FLATFILE_CONTENT *content)
{
	int number = getref(f), aflags = mushconf.vattr_flags;
	char *text = getstring(f, content->quoted), *name = text;

	if (!valid_attribute(number))
	{
		XFREE(text);
		return false;
	}

	if (isdigit((unsigned char)*name))
	{
		aflags = (int)strtoul(name, &name, 10);

		if (*name == ':')
		{
			name++;
		}

		if (!content->visual_attrs)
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

	vattr_define(name, number, aflags);
	XFREE(text);
	return true;
}

/**
 * @brief Read an entry of the header, after its '+'
 *
 * @param f			File
 * @param content	Content of the file
 * @param i			Current object, for the messages
 * @return false if the file must be refused
 */
static bool read_header(FILE *f, FLATFILE_CONTENT *content, dbref i)
{
	char letter = getc(f);

	switch (letter)
	{
	case 'T':
	case 'V':
	case 'X':
		if (content->header)
		{
			skip_duplicate(f, "MUSH version header", i);
		}
		else
		{
			read_version(f, content, letter);
		}

		break;

	case 'S':
		if (content->size)
		{
			skip_duplicate(f, "size", i);
		}
		else
		{
			read_size(f);
		}

		content->size = true;
		break;

	case 'A':
		return read_attribute_definition(f, content);

	case 'F':
		/**
		 * Free attribute number, not used anymore
		 *
		 */
		getref(f);
		break;

	case 'N':
		if (content->next_attr)
		{
			skip_duplicate(f, "next free vattr", i);
		}
		else
		{
			read_next_attribute(f);
		}

		content->next_attr = true;
		break;

	default:
		if (mushstate.standalone)
		{
			log_write_raw(1, "\nUnexpected character '%c' in MUSH header near object #%d, ignored.\n", letter, i);
		}

		XFREE(getstring(f, 0));
	}

	return true;
}

/**
 * @brief Read the flags and powers of an object
 *
 * @param f			File
 * @param content	Content of the file
 * @param i			Object
 */
static void read_flags(FILE *f, const FLATFILE_CONTENT *content, dbref i)
{
	int f1 = getref(f);
	int f2 = content->flags2 ? getref(f) : 0;
	int f3 = content->flags3 ? getref(f) : 0;

	upgrade_flags(&f1, &f2, &f3, i, g_format, g_version);
	s_Flags(i, f1);
	s_Flags2(i, f2);
	s_Flags3(i, f3);

	if (content->powers)
	{
		f1 = getref(f);
		f2 = getref(f);
		s_Powers(i, f1);
		s_Powers2(i, f2);
	}
}

/**
 * @brief Read the dates of an object, or set them to now
 *
 * @param f			File
 * @param content	Content of the file
 * @param i			Object
 */
static void read_dates(FILE *f, const FLATFILE_CONTENT *content, dbref i)
{
	time_t date = 0;

	if (content->timestamps)
	{
		date = (time_t)getlong(f);
		s_AccessTime(i, date);
		date = (time_t)getlong(f);
		s_ModTime(i, date);
	}
	else
	{
		AccessTime(i) = ModTime(i) = time(NULL);
	}

	date = content->createtime ? (time_t)getlong(f) : AccessTime(i);
	s_CreateTime(i, date);
}

/**
 * @brief Read an object, after its '!'
 *
 * @param f			File
 * @param content	Content of the file
 * @param object	Receives the number of the object
 * @return false if the file must be refused
 */
static bool read_object(FILE *f, const FLATFILE_CONTENT *content, dbref *object)
{
	dbref i = getref(f), ref = NOTHING;

	*object = i;

	if (!valid_number(i, 0, mushstate.db_top))
	{
		log_write_raw(1, "\nInvalid object number %d\n", i);
		return false;
	}

	db_grow(i + 1);

	if (mushconf.lag_check_clk)
	{
		db[i].cpu_time_used.tv_sec = db[i].cpu_time_used.tv_usec = 0;
	}

	s_StackCount(i, 0);
	s_VarsCount(i, 0);
	s_StructCount(i, 0);
	s_InstanceCount(i, 0);

	if (content->name)
	{
		char *name = getstring(f, content->quoted);

		s_Name(i, name);
		XFREE(name);
	}

	ref = getref(f);
	s_Location(i, ref);

	if (content->zone)
	{
		ref = getref(f);
		s_Zone(i, ref);
	}

	ref = getref(f);
	s_Contents(i, ref);
	ref = getref(f);
	s_Exits(i, ref);
	ref = content->link ? getref(f) : NOTHING;
	s_Link(i, ref);
	ref = getref(f);
	s_Next(i, ref);

	if (content->key)
	{
		BOOLEXP *lock = NULL;
		char *text = NULL;

		if (!getboolexp(f, &lock))
		{
			log_write_raw(1, "\nInvalid lock on object #%d\n", i);
			return false;
		}

		text = unparse_boolexp_quiet(1, lock);
		atr_add_raw(i, A_LOCK, text);
		XFREE(text);
		boolexp_free(lock);
	}

	ref = getref(f);
	s_Owner(i, ref);
	ref = content->parent ? getref(f) : NOTHING;
	s_Parent(i, ref);

	if (content->money)
	{
		int money = getref(f);

		s_Pennies(i, money);
	}

	read_flags(f, content, i);
	read_dates(f, content, i);

	if (content->attribs && !get_list(f, i, content->quoted))
	{
		return false;
	}

	if (Typeof(i) == TYPE_PLAYER)
	{
		c_Connected(i);
	}

	return true;
}

/**
 * @brief Check the last line of a flatfile, after its first '*'
 *
 * @param f File
 * @param i Current object, for the message
 * @return false if the line is wrong
 */
static bool read_end(FILE *f, dbref i)
{
	char *text = getstring(f, 0);
	bool good = !strcmp(text, "**END OF DUMP***");

	XFREE(text);

	if (mushstate.standalone)
	{
		if (good)
		{
			log_write_raw(1, "\n");
		}
		else
		{
			log_write_raw(1, "\nBad EOF marker at object #%d\n", i);
		}
	}

	return good;
}

/**
 * @brief Tell if a flatfile is complete, before anything is replaced by its content
 *
 * @param f File. The next read starts at its beginning.
 * @return false if it is not complete, damaged, or not a flatfile
 */
bool db_flatfile_complete(FILE *f)
{
	static const char dump_end[] = "***END OF DUMP***";
	char tail[sizeof(dump_end) + 1];
	size_t got = 0;

	if (flat4_detect(f))
	{
		return flat4_check(f);
	}

	/* The last line, with or without its end */
	if (fseek(f, 0, SEEK_END) == 0 && ftell(f) >= (long)sizeof(dump_end))
	{
		fseek(f, -(long)sizeof(dump_end), SEEK_END);
		got = fread(tail, 1, sizeof(dump_end), f);
	}

	tail[got] = '\0';
	rewind(f);
	return strstr(tail, dump_end) != NULL;
}

/**
 * @brief Read a flatfile
 *
 * @param f				File
 * @param db_format		DB Format
 * @param db_version	DB Version
 * @param db_flags		DB Flags
 * @return Number of objects, or -1 if the file must be refused
 */
dbref db_read_flatfile(FILE *f, int *db_format, int *db_version, int *db_flags)
{
	FLATFILE_CONTENT content = {.attribs = true, .name = true, .key = true, .money = true};
	char ch = 0;

	g_format = F_UNKNOWN;
	g_version = 0;
	g_flags = 0;

	if (mushstate.standalone)
	{
		log_write_raw(1, "Reading ");
	}

	db_free();

	if (flat4_detect(f))
	{
		*db_format = g_format = F_TINYMUSH4;
		*db_version = g_version = 1;
		*db_flags = g_flags = UNLOAD_OUTFLAGS;
		return flat4_read(f);
	}

	for (dbref i = 0;; i++)
	{
		if (mushstate.standalone && !(i % 100))
		{
			log_write_raw(1, ".");
		}

		switch (ch = getc(f))
		{
		case '-':
			if (getc(f) == 'R')
			{
				mushstate.record_players = getref(f);
			}
			else
			{
				XFREE(getstring(f, 0));
			}

			break;

		case '+':
			if (!read_header(f, &content, i))
			{
				return -1;
			}

			break;

		case '!':
			if (g_format == F_UNKNOWN)
			{
				g_format = F_TINYMUSH;
				g_version = 1;
			}

			if (!read_object(f, &content, &i))
			{
				return -1;
			}

			break;

		case '*':
			if (!read_end(f, i))
			{
				return -1;
			}

			*db_version = g_version;
			*db_format = g_format;
			*db_flags = g_flags;

			if (!content.typed_quotas)
			{
				fix_typed_quotas();
			}

			if (g_format == F_MUX)
			{
				fix_mux_zones();
			}

			return mushstate.db_top;

		default:
			if (mushstate.standalone)
			{
				log_write_raw(1, "\nIllegal character '%c' near object #%d\n", ch, i);
			}

			return -1;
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
 * @brief Result of the cleaning of the attributes
 */
typedef struct
{
	int *old_table;	 /*!< Number in the database, for each number in the file */
	int total;		 /*!< Attributes before the cleaning */
	int deleted;	 /*!< Attributes that no object uses */
	int renumbered;	 /*!< Attributes that take a free number */
	int next;		 /*!< Next free number in the file */
} CLEANING;

/**
 * @brief Find the attributes that no object has, and give their numbers to others. Sets used_attrs_table.
 *
 * @param c Result
 */
static void clean_attributes(CLEANING *c)
{
	VATTR *vp = NULL;
	char *as = NULL;
	int n = 0, end = 0, ca = 0;

	/**
	 * The objects may have attributes that are not defined
	 *
	 */
	anum_extend(mushstate.attr_next);
	used_attrs_table = (int *)XCALLOC(mushstate.attr_next, sizeof(int), "used_attrs_table");
	c->old_table = (int *)XCALLOC(mushstate.attr_next, sizeof(int), "old_table");
	c->total = mushstate.attr_next;
	c->deleted = c->renumbered = 0;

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
	for (dbref i = 0; i < mushstate.db_top; i++)
	{
		for (ca = atr_head(i, &as); ca; ca = atr_next(&as))
		{
			used_attrs_table[ca] = c->old_table[ca] = ca;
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
			c->deleted++;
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
				c->old_table[n] = end;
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
				c->renumbered++;
			}
		}
	}

	/**
	 * The new end of the attribute table is the first thing
	 * we've renumbered.
	 *
	 */
	for (c->next = A_USER_START; ((c->next < mushstate.attr_next) && (c->next == used_attrs_table[c->next])); c->next++)
		;
}

/**
 * @brief Write the database as a flatfile of TinyMUSH 3
 *
 * @param f			File
 * @param flags		Content of the file
 * @param cleaning	Numbers of the attributes
 * @param n_atrt	Receives the number of attributes that changed their number
 * @return Number of objects with such attributes
 */
static int write_flatfile3(FILE *f, int flags, const CLEANING *cleaning, int *n_atrt)
{
	VATTR *vp = NULL;
	dbref i = NOTHING;
	int n_objt = 0;

	/**
	 * Write database information. TinyMUSH 2 wrote '+V', MUX wrote '+X',
	 * 3.0 writes '+T'.
	 *
	 */
	fprintf(f, "+T%d\n+S%d\n+N%d\n", flags, mushstate.db_top, cleaning->next);
	fprintf(f, "-R%d\n", mushstate.record_players);

	/**
	 * Dump user-named attribute info
	 *
	 */
	if (cleaning->old_table)
	{
		for (i = A_USER_START; i < cleaning->next; i++)
		{
			if (used_attrs_table[i] == 0)
			{
				continue;
			}

			vp = (VATTR *)anum_get(cleaning->old_table[i]);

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
	for (i = 0; i < mushstate.db_top; i++)
	{
		if (mushstate.standalone && !(i % 100))
		{
			log_write_raw(1, ".");
		}

		n_objt += db_write_object_out(f, i, F_TINYMUSH, flags, n_atrt);
	}
	fputs("***END OF DUMP***\n", f);
	return n_objt;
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
	int flags = 0;
	CLEANING cleaning = {0};
	int n_objt = 0, n_atrt = 0, dbclean = (version & V_DBCLEAN) ? 1 : 0;

	al_store();
	version &= ~V_DBCLEAN;

	switch (format)
	{
	case F_TINYMUSH:
	case F_TINYMUSH4:
		flags = version;
		break;

	default:
		log_write_raw(1, "Can only write the formats of TinyMUSH 3 and 4.\n");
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
		clean_attributes(&cleaning);
	}
	else
	{
		used_attrs_table = NULL;
		cleaning.next = mushstate.attr_next;
	}

	if (format == F_TINYMUSH4)
	{
		flat4_write(f, cleaning.next, cleaning.old_table);
	}
	else
	{
		n_objt = write_flatfile3(f, flags, &cleaning, &n_atrt);
	}

	fflush(f);

	if (mushstate.standalone)
	{
		log_write_raw(1, "\n");

		if (dbclean)
		{
			if (n_objt)
			{
				log_write_raw(1, "Cleaned %d attributes (now %d): %d deleted, %d renumbered (%d objects and %d individual attrs touched).\n", cleaning.total, cleaning.next, cleaning.deleted, cleaning.renumbered, n_objt, n_atrt);
			}
			else if (cleaning.deleted || cleaning.renumbered)
			{
				log_write_raw(1, "Cleaned %d attributes (now %d): %d deleted, %d renumbered%s.\n", cleaning.total, cleaning.next, cleaning.deleted, cleaning.renumbered, (format == F_TINYMUSH) ? " (no objects touched)" : "");
			}

			XFREE(used_attrs_table);
			XFREE(cleaning.old_table);
		}
	}

	return (mushstate.db_top);
}

/**
 * @file db_flatfile.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Flatfiles: the whole database as text. Choice of the format, and work common to all of them
 * @ingroup db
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

#include <ctype.h>
#include <fcntl.h>
#include <stdbool.h>
#include <unistd.h>

#include <stdlib.h>
#include <string.h>

int *used_attrs_table; /*!< Number in the file for each attribute of the database, or NULL */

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
		set_next_attribute(number + 1);
	}

	return true;
}

/**
 * @brief Change the number of the next attribute. The table has a place for all the numbers before it.
 *
 * @param next Number of the next attribute
 */
void set_next_attribute(int next)
{
	mushstate.attr_next = next;
	anum_extend(next);
}

/**
 * @brief Write the flatfile of the game. The file that exists is only replaced by a complete one.
 *
 * @param path File
 * @return false if it cannot be written, which is in the log
 */
bool db_flatfile_save(const char *path)
{
	char *newname = XASPRINTF("newname", "%s.new", path);
	FILE *f = tf_fopen(newname, O_WRONLY | O_CREAT | O_TRUNC);
	bool ok = false;

	if (f != NULL)
	{
		ok = db_write_flatfile(f, F_TINYMUSH4, UNLOAD_VERSION | UNLOAD_OUTFLAGS) >= 0 && fflush(f) == 0 && !ferror(f) && fsync(fileno(f)) == 0;
		ok = ok && rename(newname, path) == 0;
	}

	if (!ok)
	{
		log_perror("DMP", "FAIL", "Writing flatfile", path);
		unlink(newname);
	}

	if (f != NULL)
	{
		tf_fclose(f);
	}

	XFREE(newname);
	return ok;
}

/**
 * @brief Tell if a flatfile is complete, before anything is replaced by its content
 *
 * @param f File. The next read starts at its beginning.
 * @return false if it is not complete, damaged, or not a flatfile
 */
bool db_flatfile_complete(FILE *f)
{
	return flat4_detect(f) ? flat4_check(f) : flat3_check(f);
}

/**
 * @brief Is this a flatfile of RhostMUSH?
 *
 * It starts like those of TinyMUSH 2, but each object has more fields. The last one is a list of zones, that ends with
 * -1. In TinyMUSH 2, the last field is a word of flags, which is never -1.
 *
 * @param f File, read again from its beginning after this
 * @return true if RhostMUSH wrote it
 */
static bool rhost_flatfile(FILE *f)
{
	char line[SBUF_SIZE] = "", previous[SBUF_SIZE] = "";
	bool whole = true, found = false;
	int fields = -1; /* Lines since the first object: its name is not a field */

	rewind(f);

	while (fgets(line, sizeof(line), f))
	{
		bool start = whole; /* A long line comes in several parts */

		whole = strchr(line, '\n') != NULL;

		if (!start)
		{
			continue;
		}

		if (fields >= 0)
		{
			fields++;
		}
		else if (line[0] == '!' && isdigit((unsigned char)line[1]))
		{
			fields = 0;
		}

		if (fields > 1 && (!strcmp(line, "<\n") || (line[0] == '>' && isdigit((unsigned char)line[1]))))
		{
			found = !strcmp(previous, "-1\n");
			break;
		}

		memcpy(previous, line, sizeof(previous));
	}

	rewind(f);
	return found;
}

/**
 * @brief Find the flatfiles of the other servers, that would be refused later or, worse, loaded with errors
 *
 * TinyMUX 2 gives other meanings to some attributes, flags and powers. The versions 1 and 2 of its format can also come
 * from the TinyMUX 1 that we know: they are read as before. Since PennMUSH 1.7.7, its files have labels.
 *
 * @param f File, read again from its beginning after this
 * @return const char* Name of the server that wrote it, or NULL
 */
static const char *foreign_flatfile(FILE *f)
{
	char start[SBUF_SIZE] = "";
	const char *server = NULL, *next = NULL;

	rewind(f);
	start[fread(start, 1, sizeof(start) - 1, f)] = '\0';
	rewind(f);
	next = strchr(start, '\n');

	if (!strncmp(start, "+X", 2) && (strtol(start + 2, NULL, 10) & V_MASK) > 2)
	{
		server = "TinyMUX";
	}
	else if (!strncmp(start, "+V", 2) && next && (!strncmp(next + 1, "dbversion ", 10) || !strncmp(next + 1, "savedtime ", 10) || !strncmp(next + 1, "+FLAGS", 6)))
	{
		server = "PennMUSH";
	}
	else if (!strncmp(start, "+V", 2) && (strtol(start + 2, NULL, 10) & V_XFLAGS) && rhost_flatfile(f))
	{
		server = "RhostMUSH";
	}

	return server;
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
	if (mushstate.standalone)
	{
		log_write_raw(1, "Reading ");
	}

	const char *foreign = foreign_flatfile(f);

	if (foreign)
	{
		log_write_raw(1, "This flatfile is from %s. Convert it first with scripts/import_flatfile.py: see docs/CONVERTING.md.\n", foreign);
		return -1;
	}

	db_free();

	if (flat4_detect(f))
	{
		*db_format = F_TINYMUSH4;
		*db_version = 1;
		*db_flags = UNLOAD_OUTFLAGS;
		return flat4_read(f);
	}

	return flat3_read(f, db_format, db_version, db_flags);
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
	 * After a crash, the objects may have attributes that the table does not know
	 *
	 */
	atr_push();
	for (dbref i = 0; i < mushstate.db_top; i++)
	{
		for (ca = atr_head(i, &as); ca; ca = atr_next(&as))
		{
			valid_attribute(ca);
		}
	}
	atr_pop();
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
			if (ca > 0 && ca < mushstate.attr_next)
			{
				used_attrs_table[ca] = c->old_table[ca] = ca;
			}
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
		n_objt = flat3_write(f, flags, cleaning.next, cleaning.old_table, &n_atrt);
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

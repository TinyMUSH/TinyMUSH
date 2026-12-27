/**
 * @file db_convert.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Parts of dbconvert and recover that do not depend on the database backend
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

#include <errno.h>
#include <string.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>

/*
 * ---------------------------------------------------------------------------
 * info: display info about the file being read or written.
 */

void info(int fmt, int flags, int ver)
{
	const char *cp;

	switch (fmt)
	{
	case F_TINYMUSH4:
		cp = "TinyMUSH-4";
		break;

	case F_TINYMUSH:
		cp = "TinyMUSH-3";
		break;

	case F_MUX:
		cp = "TinyMUX";
		break;

	case F_MUSH:
		cp = "TinyMUSH";
		break;

	case F_MUSE:
		cp = "TinyMUSE";
		break;

	case F_MUD:
		cp = "TinyMUD";
		break;

	case F_MUCK:
		cp = "TinyMUCK";
		break;

	default:
		cp = "*unknown*";
		break;
	}

	log_write_raw(1, "%s version %d:", cp, ver);

	if (flags & V_ZONE)
	{
		log_write_raw(1, " Zone");
	}

	if (flags & V_LINK)
	{
		log_write_raw(1, " Link");
	}

	if (flags & V_GDBM)
	{
		log_write_raw(1, " GDBM");
	}

	if (flags & V_ATRNAME)
	{
		log_write_raw(1, " AtrName");
	}

	if (flags & V_ATRKEY)
	{
		if ((fmt == F_MUSH) && (ver == 2))
		{
			log_write_raw(1, " ExtLocks");
		}
		else
		{
			log_write_raw(1, " AtrKey");
		}
	}

	if (flags & V_PARENT)
	{
		log_write_raw(1, " Parent");
	}

	if (flags & V_COMM)
	{
		log_write_raw(1, " Comm");
	}

	if (flags & V_ATRMONEY)
	{
		log_write_raw(1, " AtrMoney");
	}

	if (flags & V_XFLAGS)
	{
		log_write_raw(1, " ExtFlags");
	}

	if (flags & V_3FLAGS)
	{
		log_write_raw(1, " MoreFlags");
	}

	if (flags & V_POWERS)
	{
		log_write_raw(1, " Powers");
	}

	if (flags & V_QUOTED)
	{
		log_write_raw(1, " QuotedStr");
	}

	if (flags & V_TQUOTAS)
	{
		log_write_raw(1, " TypedQuotas");
	}

	if (flags & V_TIMESTAMPS)
	{
		log_write_raw(1, " Timestamps");
	}

	if (flags & V_VISUALATTRS)
	{
		log_write_raw(1, " VisualAttrs");
	}

	if (flags & V_CREATETIME)
	{
		log_write_raw(1, " CreateTime");
	}

	log_write_raw(1, "\n");
}

/**
 * @brief dbconvert: remove a database created for a conversion
 */
void dbconvert_remove(char *path)
{
#ifdef USE_LMDB
	static const char *names[] = {"data.mdb", "lock.mdb", NULL};

	for (int i = 0; names[i] != NULL; i++)
	{
		char *file = XASPRINTF("file", "%s/%s", path, names[i]);
		unlink(file);
		XFREE(file);
	}

	rmdir(path);
#else
	unlink(path);
#endif
}

/**
 * @brief dbconvert: read the database, or a flatfile from the standard input
 *        if this database does not exist yet.
 *
 * @param name     Name of the database
 * @param path     File or directory of this database
 * @param format   Format of what was read
 * @param version  Version of what was read
 * @param flags    Flags of what was read
 * @return true if the database was created
 */
bool dbconvert_read(char *name, char *path, int *format, int *version, int *flags)
{
	char buff[LBUF_SIZE + 1];
	struct stat st;
	bool create = (stat(path, &st) != 0);
	size_t got = 0;
	FILE *input = NULL;

	if (create)
	{
		/*
		 * Check the flatfile before anything is created. An empty database
		 * must not be mistaken for a successful conversion.
		 */
		log_write_raw(1, "Database %s does not exist, reading a flatfile from the standard input.\n", path);

		if (isatty(fileno(stdin)) || (input = tmpfile()) == NULL)
		{
			log_write_raw(1, "No flatfile to read.\n");
			exit(EXIT_FAILURE);
		}

		while ((got = fread(buff, 1, LBUF_SIZE, stdin)) > 0)
		{
			if (fwrite(buff, 1, got, input) != got)
			{
				log_write_raw(1, "Can't copy the flatfile.\n");
				exit(EXIT_FAILURE);
			}
		}

		if (!db_flatfile_complete(input))
		{
			log_write_raw(1, "The flatfile is incomplete or not a flatfile.\n");
			exit(EXIT_FAILURE);
		}
	}

	if (init_database(name) < 0)
	{
		log_write_raw(1, "Can't open database file\n");
		exit(EXIT_FAILURE);
	}

	db_lock();

	if (create)
	{
		if (db_read_flatfile(input, format, version, flags) < 0)
		{
			log_write_raw(1, "Can't read the flatfile.\n");
			dddb_close();
			dbconvert_remove(path);
			exit(EXIT_FAILURE);
		}

		fclose(input);
	}
	else
	{
		if (db_read() < 0)
		{
			log_write_raw(1, "Can't read the database %s.\n", path);
			exit(EXIT_FAILURE);
		}

		call_all_modules_nocache("db_read");
		*format = F_TINYMUSH;
		*version = OUTPUT_VERSION;
		*flags = OUTPUT_FLAGS;
	}

	return create;
}

/**
 * @brief dbconvert: find the files of the modules, once the configuration is read
 *
 * They are in the directory of the database. The one of the configuration can belong to another game.
 *
 * @param name Name of the database, on the command line
 */
void dbconvert_find_modules(const char *name)
{
	const char *slash = strrchr(name, '/');

	XFREE(mushconf.dbhome);
	mushconf.dbhome = slash ? XASPRINTF("mushconf.dbhome", "%.*s", slash > name ? (int)(slash - name) : 1, name) : XSTRDUP(".", "mushconf.dbhome");

	if (!mushconf.mush_shortname)
	{
		mushconf.mush_shortname = XSTRDUP(DEFAULT_SHORTNAME, "mushconf.mush_shortname");
	}
}

/**
 * @brief dbconvert: write a flatfile
 *
 * @param file    Path of the flatfile, or NULL for the standard output
 * @param format  Format of the flatfile
 * @param version Version and content of the flatfile
 * @param modules The modules in db/ belong to this database
 * @return false after an error
 */
bool dbconvert_write(char *file, int format, int version, bool modules)
{
	FILE *f = NULL;
	bool ok = false;

	if (!file)
	{
		db_write_flatfile(stdout, format, version);

		for (MODULE *mp = mushstate.modules_list; modules && mp != NULL; mp = mp->next)
		{
			if (mp->dump_database)
			{
				log_write_raw(1, "The data of module %s is not in this flatfile. To write it too, use --file.\n", mp->modname);
			}
		}

		return true;
	}

	/* It has passwords: not readable by others */
	f = tf_fopen(file, O_WRONLY | O_CREAT | O_EXCL);

	if (!f)
	{
		log_write_raw(1, "Can't write %s: %s\n", file, strerror(errno));
		return false;
	}

	ok = db_write_flatfile(f, format, version) >= 0 && fflush(f) == 0 && !ferror(f) && fsync(fileno(f)) == 0;
	tf_fclose(f);

	if (!ok)
	{
		log_write_raw(1, "Can't write %s\n", file);
		unlink(file);
		return false;
	}

	return !modules || db_module_flat_export(file);
}

void recover_flatfile(char *flat)
{
	int db_ver, db_format, db_flags, setflags, clrflags;
	MODULE *mp;
	void (*modfunc)(FILE *);
	FILE *f;
	char *s, *s1;
	int saved_standalone;
	vattr_init();

	if (init_database(mushconf.db_file) < 0)
	{
		log_write_raw(1, "Can't open database file\n");
		exit(EXIT_FAILURE);
	}

	/*
	 * Set standalone mode to prevent individual attribute syncing during flatfile load.
	 * Attributes will be synced in bulk at the end via db_sync_attributes().
	 */
	saved_standalone = mushstate.standalone;
	mushstate.standalone = 1;

	db_lock();
	f = fopen(flat, "r");

	/*
	 * Stop before anything is written, or we would replace the current
	 * database with an incomplete one.
	 */
	if (f == NULL || db_read_flatfile(f, &db_format, &db_ver, &db_flags) < 0)
	{
		log_write(LOG_ALWAYS, "INI", "FATAL", "Couldn't read flatfile: %s", flat);
		exit(EXIT_FAILURE);
	}

	fclose(f);
	/*
	 * Call modules to load their flatfiles
	 */
	s1 = XMALLOC(MBUF_SIZE, "s1");

	for (mp = mushstate.modules_list; mp != NULL; mp = mp->next)
	{
		XSNPRINTF(s1, MBUF_SIZE, "mod_%s_%s", mp->modname, "db_read_flatfile");

		if ((modfunc = (void (*)(FILE *))dlsym(mp->handle, s1)) != NULL)
		{
			s = XASPRINTF("s", "%s/%s_mod_%s.db", mushconf.dbhome, mushconf.mush_shortname, mp->modname);
			f = db_module_flatfile(s, 0);

			if (f)
			{
				(*modfunc)(f);
				tf_fclose(f);
			}

			XFREE(s);
		}
	}

	XFREE(s1);
	db_ver = OUTPUT_VERSION;
	setflags = OUTPUT_FLAGS;
	clrflags = 0xffffffff;
	db_flags = (db_flags & ~clrflags) | setflags;
	db_write();
	/*
	 * Call all modules to write to backend database
	 */
	call_all_modules_nocache("db_write");
	db_unlock();
	/*
	 * Restore standalone mode before syncing attributes
	 */
	mushstate.standalone = saved_standalone;
	db_sync_attributes();
	dddb_close();
}

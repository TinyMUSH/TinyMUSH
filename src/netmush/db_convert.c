/**
 * @file db_convert.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief The dbconvert program, and the parts of recover that do not depend on the database backend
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
#include "db_storage.h"

#include <errno.h>
#include <getopt.h>
#include <libgen.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>

/* What the backends name differently */
#ifdef USE_LMDB
#define BACKEND_NAME "LMDB"
#define BACKEND_OPTION "lmdb"
#define BACKEND_SUFFIX ".lmdb"
#define BACKEND_FILE_OPTION "dbdir"
#define BACKEND_FILE_HELP "-D, --dbdir=<path>        database directory"
#else
#define BACKEND_NAME "GDBM"
#define BACKEND_OPTION "gdbm"
#define BACKEND_SUFFIX ""
#define BACKEND_FILE_OPTION "dbfile"
#define BACKEND_FILE_HELP "-D, --dbfile=<filename>   database file"
#endif

/**
 * @brief Display info about the file being read or written
 *
 * @param fmt   F_*
 * @param flags V_* and others
 * @param ver   Version of the format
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
		ok = db_write_flatfile(stdout, format, version) >= 0 && fflush(stdout) == 0 && !ferror(stdout);

		if (!ok)
		{
			log_write_raw(1, "Can't write the flatfile: %s\n", strerror(errno));
		}

		for (MODULE *mp = mushstate.modules_list; modules && mp != NULL; mp = mp->next)
		{
			if (mp->dump_database)
			{
				log_write_raw(1, "The data of module %s is not in this flatfile. To write it too, use --file.\n", mp->modname);
			}
		}

		return ok;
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

/** @brief Show the options of the program `dbconvert` */
void usage_dbconvert(void)
{
	fprintf(stderr, "  -f, --config=<filename>   config file\n");
	fprintf(stderr, "  -C, --check               perform consistency check\n");
	fprintf(stderr, "  " BACKEND_FILE_HELP "\n");
	fprintf(stderr, "  -q, --cleanattr           with --tm3, keep the names of attributes that are not used\n");
	fprintf(stderr, "  -G, --" BACKEND_OPTION "                write in " BACKEND_NAME " format (default)\n");
	fprintf(stderr, "  -g, --flat                write in flat text format\n");
	fprintf(stderr, "  -F, --file=<filename>     write a flatfile to this file, and the modules next to it\n");
	fprintf(stderr, "  -3, --tm3                 with --flat or --file, write the format of TinyMUSH 3\n");
	fprintf(stderr, "  -K, --keyattr             store keys as object attributes\n");
	fprintf(stderr, "  -k, --keyhdr              store keys in object header\n");
	fprintf(stderr, "  -L, --links               include link information\n");
	fprintf(stderr, "  -l, --nolinks             don't include link information\n");
	fprintf(stderr, "  -M, --maps                include attribute maps\n");
	fprintf(stderr, "  -m, --nomaps              don't include attribute maps\n");
	fprintf(stderr, "  -N, --nameattr            store names as object attributes\n");
	fprintf(stderr, "  -H, --namehdr             store names in object header\n");
	fprintf(stderr, "  -P, --parents             include parent information\n");
	fprintf(stderr, "  -p, --noparents           don't include parent information\n");
	fprintf(stderr, "  -W, --write               write database to output\n");
	fprintf(stderr, "  -w, --nowrite             don't write database\n");
	fprintf(stderr, "  -X, --mindb               create minimal database\n");
	fprintf(stderr, "  -x, --minflat             create minimal flat file\n");
	fprintf(stderr, "  -Z, --zones               include zone information\n");
	fprintf(stderr, "  -z, --nozones             don't include zone information\n");
	fprintf(stderr, "  -o, --output=<number>     set output version number\n\n");
}

/**
 * @brief Convert between a database and flat text formats. Does not return.
 *
 * @param argc Number of arguments
 * @param argv Arguments
 */
int dbconvert(int argc, char *argv[])
{
	int ver;
	int db_ver, db_format, db_flags, do_check, do_write;
	int c, dbclean, flat_format, errflg = 0;
	int setflags, clrflags;
	char *opt_conf = (char *)DEFAULT_CONFIG_FILE;
	char *opt_datadir = (char *)DEFAULT_DATABASE_HOME;
	char *opt_dbfile = (char *)DEFAULT_CONFIG_FILE;
	char *s, *s1, *path, *opt_file = NULL;
	bool created, written = true;
	FILE *f;
	MODULE *mp;
	void (*modfunc)(FILE *);
	int option_index = 0;
	int do_output_db = 1;  /* Default to the database */

	struct option long_options[] = {
		{"config", required_argument, 0, 'f'},
		{"check", no_argument, 0, 'C'},
		{"data", required_argument, 0, 'd'},
		{BACKEND_FILE_OPTION, required_argument, 0, 'D'},
		{"cleanattr", no_argument, 0, 'q'},
		{BACKEND_OPTION, no_argument, 0, 'G'},
		{"flat", no_argument, 0, 'g'},
		{"tm3", no_argument, 0, '3'},
		{"file", required_argument, 0, 'F'},
		{"keyattr", no_argument, 0, 'K'},
		{"keyhdr", no_argument, 0, 'k'},
		{"links", no_argument, 0, 'L'},
		{"nolinks", no_argument, 0, 'l'},
		{"maps", no_argument, 0, 'M'},
		{"nomaps", no_argument, 0, 'm'},
		{"nameattr", no_argument, 0, 'N'},
		{"namehdr", no_argument, 0, 'H'},
		{"parents", no_argument, 0, 'P'},
		{"noparents", no_argument, 0, 'p'},
		{"write", no_argument, 0, 'W'},
		{"nowrite", no_argument, 0, 'w'},
		{"mindb", no_argument, 0, 'X'},
		{"minflat", no_argument, 0, 'x'},
		{"zones", no_argument, 0, 'Z'},
		{"nozones", no_argument, 0, 'z'},
		{"output", required_argument, 0, 'o'},
		{"help", no_argument, 0, '?'},
		{0, 0, 0, 0}};

	logfile_init(NULL);

	/* Initialize conversion parameters */
	ver = do_check = 0;
	do_write = 1;
	flat_format = F_TINYMUSH4;
	dbclean = V_DBCLEAN;
	setflags = 0;
	clrflags = 0;

	while ((c = getopt_long(argc, argv, "f:Cd:D:q3GgKkLlMmNHPpWwXxZzo:F:?", long_options, &option_index)) != -1)
	{
		switch (c)
		{
		case 'f':
			opt_conf = optarg;
			break;

		case 'd':
			opt_datadir = optarg;
			break;

		case 'D':
			opt_dbfile = optarg;
			break;

		case 'C':
			do_check = 1;
			break;

		case 'q':
			dbclean = 0;
			break;

		case 'G':
			do_output_db = 1;
			break;

		case 'F':
			opt_file = optarg;
			do_output_db = 0;
			break;

		case '3':
			flat_format = F_TINYMUSH;
			break;

		case 'g':
			do_output_db = 0;
			break;

		case 'K':
			setflags |= V_ATRNAME;
			clrflags &= ~V_ATRNAME;
			break;

		case 'k':
			clrflags |= V_ATRNAME;
			setflags &= ~V_ATRNAME;
			break;

		case 'L':
			setflags |= V_LINK;
			clrflags &= ~V_LINK;
			break;

		case 'l':
			clrflags |= V_LINK;
			setflags &= ~V_LINK;
			break;

		case 'M':
			setflags |= V_ATRKEY;
			clrflags &= ~V_ATRKEY;
			break;

		case 'm':
			clrflags |= V_ATRKEY;
			setflags &= ~V_ATRKEY;
			break;

		case 'N':
			setflags |= V_ATRNAME;
			clrflags &= ~V_ATRNAME;
			break;

		case 'H':
			clrflags |= V_ATRNAME;
			setflags &= ~V_ATRNAME;
			break;

		case 'P':
			setflags |= V_PARENT;
			clrflags &= ~V_PARENT;
			break;

		case 'p':
			clrflags |= V_PARENT;
			setflags &= ~V_PARENT;
			break;

		case 'W':
			do_write = 1;
			break;

		case 'w':
			do_write = 0;
			break;

		case 'X':
			dbclean = V_DBCLEAN;
			break;

		case 'x':
			dbclean = 0;
			break;

		case 'Z':
			setflags |= V_ZONE;
			clrflags &= ~V_ZONE;
			break;

		case 'z':
			clrflags |= V_ZONE;
			setflags &= ~V_ZONE;
			break;

		case 'o':
			ver = (int)strtol(optarg, NULL, 10);

			if (ver < 1 || ver > V_MASK)
			{
				fprintf(stderr, "The version number must be between 1 and %d.\n", V_MASK);
				errflg++;
			}

			break;

		default:
			errflg++;
		}
	}

	if (errflg || optind >= argc)
	{
		usage(basename(argv[0]), 1);
		exit(EXIT_FAILURE);
	}

	mushconf.dbhome = XSTRDUP(opt_datadir, "argv");
	mushconf.db_file = XSTRDUP(opt_dbfile, "argv");
	cf_init();
	mushstate.standalone = 1;
	cf_read(opt_conf);
	mushstate.initializing = 0;
	dbconvert_find_modules(argv[optind]);

	if (opt_file && (path = db_module_flat_exists(opt_file)) != NULL)
	{
		log_write_raw(1, "%s already exists. Choose a directory without flatfiles.\n", path);
		exit(EXIT_FAILURE);
	}

	vattr_init();

	path = XASPRINTF("path", "%s" BACKEND_SUFFIX, argv[optind]);
	created = dbconvert_read(argv[optind], path, &db_format, &db_ver, &db_flags);

	/* Apply conversion flags from command line */
	db_flags = (db_flags & ~clrflags) | setflags;

	log_write_raw(1, "Input: ");
	info(db_format, db_flags, db_ver);

	if (do_check)
	{
		do_dbck(NOTHING, NOTHING, DBCK_FULL);
	}

	if (do_write)
	{
		if (ver != 0)
		{
			db_ver = ver;
		}
		else
		{
			db_ver = 3;
		}

		log_write_raw(1, "Output: ");

		if (do_output_db)
		{
			/* Write to the database */
			info(F_TINYMUSH, db_flags, db_ver);
			db_write();
			db_lock();
			call_all_modules_nocache("db_write");
			db_unlock();
		}
		else
		{
			/* Write to flat text file */
			info(flat_format, UNLOAD_OUTFLAGS, flat_format == F_TINYMUSH4 ? 1 : db_ver);
			written = dbconvert_write(opt_file, flat_format, db_ver | UNLOAD_OUTFLAGS | dbclean, !created);
			
			/* Call all modules to write to flatfile */
			s1 = XMALLOC(MBUF_SIZE, "s1");

			for (mp = mushstate.modules_list; mp != NULL; mp = mp->next)
			{
				XSNPRINTF(s1, MBUF_SIZE, "mod_%s_%s", mp->modname, "db_write_flatfile");

				if ((modfunc = (void (*)(FILE *))dlsym(mp->handle, s1)) != NULL)
				{
					s = XASPRINTF("s", "%s/%s_mod_%s.db", mushconf.dbhome, mushconf.mush_shortname, mp->modname);
					f = db_module_flatfile(s, 1);

					if (f)
					{
						(*modfunc)(f);
						tf_fclose(f);
					}

					XFREE(s);
				}
			}

			XFREE(s1);
		}
	}

	db_unlock();
	db_sync_attributes();
	dddb_close();

	if (created && (!do_write || !do_output_db))
	{
		/* Only used to convert a flatfile to another one */
		dbconvert_remove(path);
	}

	XFREE(path);
	exit(written ? EXIT_SUCCESS : EXIT_FAILURE);
}

/**
 * @brief Replace the database with a flatfile when the server starts
 *
 * @param flat Flatfile
 */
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

	/* The attributes that are not in the flatfile must not stay on its objects */
	if (dddb_clear() != 0)
	{
		log_write(LOG_ALWAYS, "INI", "FATAL", "Couldn't delete the old database: %s", mushconf.db_file);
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

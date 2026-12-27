/**
 * @file db_backend_gdbm.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief GDBM database backend implementation and recovery tools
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
#include "db_storage.h"

#include <stdbool.h>
#include <limits.h>
#include <dirent.h>
#include <dlfcn.h>
#include <errno.h>
#include <getopt.h>
#include <gdbm.h>
#include <libgen.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

/* GDBM-specific state */
static char *gdbm_dbfile = DEFAULT_DBMCHUNKFILE;
static int gdbm_db_initted = 0;
static GDBM_FILE gdbm_dbp = (GDBM_FILE)0;

static void mushgdbm_error_handler(const char *msg)
{
    log_write(LOG_ALWAYS, "DB", "ERROR", "GDBM error: %s", msg);
}

static void gdbm_setsync(int flag)
{
    if (gdbm_setopt(gdbm_dbp, GDBM_SYNCMODE, &flag, sizeof(int)) == -1)
    {
        log_write(LOG_ALWAYS, "DB", "WARN", "gdbm_setsync: cannot set GDBM_SYNCMODE to %d on %s. GDBM Error %s", flag, gdbm_dbfile, gdbm_strerror(gdbm_errno));
    }
    else
    {
        log_write(LOG_ALWAYS, "DB", "INFO", "GDBM: set GDBM_SYNCMODE to %d on %s.", flag, gdbm_dbfile);
    }
}

static int gdbm_optimize(void)
{
    int rc;
    log_write(LOG_ALWAYS, "DB", "INFO", "GDBM: optimizing %s", gdbm_dbfile);

    db_lock();
    rc = gdbm_reorganize(gdbm_dbp);
    if (rc == 0) {
        (void)gdbm_sync(gdbm_dbp);
    }
    db_unlock();
    
    return rc;
}

/**
 * @brief Explain how to restore a database that GDBM refuses to open after a write error
 *
 * @param path Path of the database
 */
static void gdbm_explain_damage(const char *path)
{
    log_write(LOG_ALWAYS, "DB", "FATAL", "%s was damaged by a write error, for example a full disk.", path);

    if (!mushstate.standalone)
    {
        log_write(LOG_ALWAYS, "DB", "FATAL", "1. Correct the cause: free disk space, disk quota or network drive.");
        log_write(LOG_ALWAYS, "DB", "FATAL", "2. Set the damaged file aside: mv %s %s.damaged", path, path);
        log_write(LOG_ALWAYS, "DB", "FATAL", "3. Recover it: ./recover -i %s.damaged -o %s", path, path);
        log_write(LOG_ALWAYS, "DB", "FATAL", "4. Start again: ./netmush");
        log_write(LOG_ALWAYS, "DB", "FATAL", "If something is missing, load the last backup. The changes made after it are lost.");
        log_write(LOG_ALWAYS, "DB", "FATAL", "Extract %s.FLAT from the last archive of %s, then: ./netmush --load-flatfile %s.FLAT", mushconf.db_file, mushconf.bakhome, mushconf.db_file);
    }
}

static int gdbm_init(void)
{
    char *tmpfile;
    int i;

    if (!mushstate.standalone)
    {
        tmpfile = XASPRINTF("tmpfile", "%s/%s", mushconf.dbhome, gdbm_dbfile);
    }
    else
    {
        tmpfile = XSTRDUP(gdbm_dbfile, "tmpfile");
    }

    log_write(LOG_ALWAYS, "DB", "INFO", "GDBM: opening %s", tmpfile);

    if ((gdbm_dbp = gdbm_open(tmpfile, mushstate.db_block_size, GDBM_WRCREAT | GDBM_SYNC | GDBM_NOLOCK, 0600, mushgdbm_error_handler)) == (GDBM_FILE)0)
    {
        log_write(LOG_ALWAYS, "DB", "WARN", "gdbm_init: cannot open %s. GDBM Error %s", tmpfile, gdbm_strerror(gdbm_errno));
        XFREE(tmpfile);
        return (1);
    }

    if (gdbm_needs_recovery(gdbm_dbp))
    {
        gdbm_explain_damage(tmpfile);
        XFREE(tmpfile);
        return (1);
    }
    XFREE(tmpfile);

    /* Set cache size */
    i = mushstate.standalone ? 400 : 2;
    if (gdbm_setopt(gdbm_dbp, GDBM_CACHESIZE, &i, sizeof(int)) == -1)
    {
        log_write(LOG_ALWAYS, "DB", "WARN", "gdbm_init: cannot set cache size to %d on %s. GDBM Error %s", i, gdbm_dbfile, gdbm_strerror(gdbm_errno));
        return (1);
    }

    /* Set GDBM to manage a global free space table */
    i = 1;
    if (gdbm_setopt(gdbm_dbp, GDBM_CENTFREE, &i, sizeof(int)) == -1)
    {
        log_write(LOG_ALWAYS, "DB", "WARN", "gdbm_init: cannot set GDBM_CENTFREE to %d on %s. GDBM Error %s", i, gdbm_dbfile, gdbm_strerror(gdbm_errno));
        return (1);
    }

    /* Set GDBM to coalesce free blocks */
    i = 1;
    if (gdbm_setopt(gdbm_dbp, GDBM_COALESCEBLKS, &i, sizeof(int)) == -1)
    {
        log_write(LOG_ALWAYS, "DB", "WARN", "gdbm_init: cannot set GDBM_COALESCEBLKS to %d on %s. GDBM Error %s", i, gdbm_dbfile, gdbm_strerror(gdbm_errno));
        return (1);
    }

    /* If standalone, run non-synchronous */
    if (mushstate.standalone)
    {
        gdbm_setsync(0);
    }

    mushstate.dbm_fd = gdbm_fdesc(gdbm_dbp);
    gdbm_db_initted = 1;
    return (0);
}

static int gdbm_setfile(char *fil)
{
    char *xp;

    if (gdbm_db_initted)
    {
        return (1);
    }

    xp = XSTRDUP(fil, "xp");
    if (xp == (char *)0)
    {
        return (1);
    }

    gdbm_dbfile = xp;
    return (0);
}

static bool mushgdbm_close(void)
{
    log_write(LOG_ALWAYS, "DB", "INFO", "GDBM: closing %s", gdbm_dbfile);

    if (gdbm_dbp != (GDBM_FILE)0)
    {
        if (gdbm_sync(gdbm_dbp) == -1)
        {
            log_write(LOG_ALWAYS, "DB", "WARN", "mushgdbm_close: gdbm_sync error on %s. GDBM Error %s", gdbm_dbfile, gdbm_strerror(gdbm_errno));
            return false;
        }
        gdbm_close(gdbm_dbp);
        gdbm_dbp = (GDBM_FILE)0;
    }

    gdbm_db_initted = 0;
    return true;
}

static UDB_DATA gdbm_get(UDB_DATA gamekey, unsigned int type)
{
    UDB_DATA gamedata;
    datum dat;
    datum key;
    char *s;
    size_t keylen;

    if (!gdbm_db_initted || !gamekey.dptr || gamekey.dsize < 0)
    {
        gamedata.dptr = NULL;
        gamedata.dsize = 0;
        return gamedata;
    }

    keylen = (size_t)gamekey.dsize + sizeof(unsigned int);
    if (keylen > INT_MAX)
    {
        gamedata.dptr = NULL;
        gamedata.dsize = 0;
        return gamedata;
    }

    /* Construct composite key */
    s = key.dptr = (char *)XMALLOC(keylen, "key.dptr");
    XMEMCPY((void *)s, gamekey.dptr, gamekey.dsize);
    s += gamekey.dsize;
    XMEMCPY((void *)s, (void *)&type, sizeof(unsigned int));
    key.dsize = (int)keylen;
    
    dat = gdbm_fetch(gdbm_dbp, key);
    gamedata.dptr = dat.dptr;
    gamedata.dsize = dat.dsize;
    XFREE(key.dptr);
    return gamedata;
}

static int gdbm_put(UDB_DATA gamekey, UDB_DATA gamedata, unsigned int type)
{
    datum dat;
    datum key;
    char *s;
    size_t keylen;

    if (!gdbm_db_initted || !gamekey.dptr || gamekey.dsize < 0)
    {
        return (1);
    }

    keylen = (size_t)gamekey.dsize + sizeof(unsigned int);
    if (keylen > INT_MAX)
    {
        return (1);
    }

    /* Construct composite key */
    s = key.dptr = (char *)XMALLOC(keylen, "key.dptr");
    XMEMCPY((void *)s, gamekey.dptr, gamekey.dsize);
    s += gamekey.dsize;
    XMEMCPY((void *)s, (void *)&type, sizeof(unsigned int));
    key.dsize = (int)keylen;
    
    dat.dptr = gamedata.dptr;
    dat.dsize = gamedata.dsize;

    if (gdbm_store(gdbm_dbp, key, dat, GDBM_REPLACE))
    {
        log_write(LOG_ALWAYS, "DB", "WARN", "gdbm_put: gdbm_store failed. GDBM Error %s", gdbm_strerror(gdbm_errno));
        XFREE(key.dptr);
        return (1);
    }

    XFREE(key.dptr);
    return (0);
}

static int gdbm_del(UDB_DATA gamekey, unsigned int type)
{
    datum dat;
    datum key;
    char *s;
    size_t keylen;

    if (!gdbm_db_initted || !gamekey.dptr || gamekey.dsize < 0)
    {
        return (-1);
    }

    keylen = (size_t)gamekey.dsize + sizeof(unsigned int);
    if (keylen > INT_MAX)
    {
        return (1);
    }

    /* Construct composite key */
    s = key.dptr = (char *)XMALLOC(keylen, "key.dptr");
    XMEMCPY((void *)s, gamekey.dptr, gamekey.dsize);
    s += gamekey.dsize;
    XMEMCPY((void *)s, (void *)&type, sizeof(unsigned int));
    key.dsize = (int)keylen;
    
    dat = gdbm_fetch(gdbm_dbp, key);
    if (dat.dptr == NULL)
    {
        XFREE(key.dptr);
        return (0);
    }
    XFREE(dat.dptr);

    if (gdbm_delete(gdbm_dbp, key))
    {
        log_write(LOG_ALWAYS, "DB", "WARN", "gdbm_del: gdbm_delete failed. GDBM Error %s", gdbm_strerror(gdbm_errno));
        XFREE(key.dptr);
        return (1);
    }

    XFREE(key.dptr);
    return (0);
}

/* GDBM backend structure */
db_backend_t gdbm_backend = {
    .name = "GDBM",
    .setsync = gdbm_setsync,
    .init = gdbm_init,
    .setfile = gdbm_setfile,
    .close = mushgdbm_close,
    .optimize = gdbm_optimize,
    .get = gdbm_get,
    .put = gdbm_put,
    .del = gdbm_del,
    .private_data = NULL
};

#ifdef USE_GDBM

void usage_dbconvert(void)
{
    fprintf(stderr, "  -f, --config=<filename>   config file\n");
    fprintf(stderr, "  -C, --check               perform consistency check\n");
    fprintf(stderr, "  -d, --data=<path>         data directory\n");
    fprintf(stderr, "  -D, --dbfile=<filename>   database file\n");
    fprintf(stderr, "  -q, --cleanattr           clean attribute table\n");
    fprintf(stderr, "  -G, --gdbm                write in GDBM format (default)\n");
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

void usage_dbrecover(void)
{
    fprintf(stderr, "  -i, --input               dbm file to recover, it is not changed\n");
    fprintf(stderr, "  -o, --output              recovered db file, it must not exist\n\n");
}

/*
 * GDBM-specific dbconvert implementation
 * Converts between GDBM database and flat text formats.
 * GDBM creates single-file databases (e.g., game.gdbm)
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
    int do_output_gdbm = 1;  /* Default to GDBM output */

    struct option long_options[] = {
        {"config", required_argument, 0, 'f'},
        {"check", no_argument, 0, 'C'},
        {"data", required_argument, 0, 'd'},
        {"dbfile", required_argument, 0, 'D'},
        {"cleanattr", no_argument, 0, 'q'},
        {"gdbm", no_argument, 0, 'G'},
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

    while ((c = getopt_long(argc, argv, "f:Cd:D:q3gGKkLlMmNHPpWwXxZzo:F:?", long_options, &option_index)) != -1)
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
            do_output_gdbm = 1;
            break;

        case 'F':
            opt_file = optarg;
            do_output_gdbm = 0;
            break;

        case '3':
            flat_format = F_TINYMUSH;
            break;

        case 'g':
            do_output_gdbm = 0;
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

    path = XASPRINTF("path", "%s", argv[optind]);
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

        if (do_output_gdbm)
        {
            /* Write to GDBM database */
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

    if (created && (!do_write || !do_output_gdbm))
    {
        /* Only used to convert a flatfile to another one */
        dbconvert_remove(path);
    }

    XFREE(path);
    exit(written ? EXIT_SUCCESS : EXIT_FAILURE);
}

/*
 * GDBM Database Recovery Functions
 * (Formerly db_gdbm_recover.c)
 */

/* The dbm hash bucket element contains the full 31 bit hash value, the
   "pointer" to the key and data (stored together) with their sizes.  It also
   has a small part of the actual key value.  It is used to verify the first
   part of the key has the correct value without having to read the actual
   key. */

#define SMALL 4

typedef struct
{
	char start_tag[4];
	int hash_value;		   /* The complete 31 bit value. */
	char key_start[SMALL]; /* Up to the first SMALL bytes of the
							* key.  */
	off_t data_pointer;	   /* The file address of the key record.
							* The data record directly follows
							* the key.  */
	int key_size;		   /* Size of key data in the file. */
	int data_size;		   /* Size of associated data in the
							* file. */
} bucket_element;

void gdbm_panic(const char *mesg)
{
	fprintf(stderr, "GDBM panic: %s\n", mesg);
}

static char *recover_directory = NULL; /* Temporary directory of recover_with_library() */

/**
 * @brief Remove the temporary directory. GDBM also leaves its own files there when it fails.
 */
static void recover_cleanup(void)
{
	DIR *dir = recover_directory ? opendir(recover_directory) : NULL;

	if (dir)
	{
		struct dirent *entry;

		while ((entry = readdir(dir)) != NULL)
		{
			unlinkat(dirfd(dir), entry->d_name, 0); /* Refuses . and .. */
		}

		closedir(dir);
		rmdir(recover_directory);
	}
}

/**
 * @brief Tell that nothing was recovered, clean up and exit
 *
 * @param reason What failed
 */
static void recover_failed(const char *reason)
{
	fprintf(stderr, "Nothing could be recovered: %s.\n", reason);
	recover_cleanup();
	exit(EXIT_FAILURE);
}

/**
 * @brief Report a record that gdbm_recover() cannot read
 */
static void recover_warning(void *data __attribute__((unused)), const char *fmt, ...)
{
	va_list ap;

	fprintf(stderr, "Warning: ");
	va_start(ap, fmt);
	vfprintf(stderr, fmt, ap);
	va_end(ap);
	fprintf(stderr, "\n");
}

/**
 * @brief Copy a file. Exits if it cannot.
 */
static void recover_copy(const char *infile, const char *outfile)
{
	char buffer[65536];
	size_t size;
	FILE *in = fopen(infile, "rb");
	FILE *out = in ? fopen(outfile, "wb") : NULL;

	if (!in || !out)
	{
		recover_failed(safe_strerror(errno));
	}

	while ((size = fread(buffer, 1, sizeof(buffer), in)) > 0)
	{
		if (fwrite(buffer, 1, size, out) != size)
		{
			recover_failed(safe_strerror(errno));
		}
	}

	if (ferror(in) || fclose(out) != 0)
	{
		recover_failed(safe_strerror(errno));
	}

	fclose(in);
}

/**
 * @brief Recover a database with the GDBM library, on a copy of it. Exits if nothing can be recovered.
 *
 * The work is done in a temporary directory: the output file only appears when it is complete.
 *
 * @param infile Damaged database, not changed
 * @param outfile Recovered database
 * @return Number of records recovered
 */
static unsigned long recover_with_library(const char *infile, const char *outfile)
{
	gdbm_recovery recovery = {0};
	recovery.errfun = recover_warning;
	recover_directory = XASPRINTF("recover_directory", "%s.XXXXXX", outfile);

	if (!mkdtemp(recover_directory))
	{
		fprintf(stderr, "Fatal error: Cannot create %s: %s\n", recover_directory, safe_strerror(errno));
		exit(EXIT_FAILURE);
	}

	char *copy = XASPRINTF("copy", "%s/copy.db", recover_directory);
	recover_copy(infile, copy);

	/* If the file is too damaged, GDBM calls recover_failed() */
	GDBM_FILE dbp = gdbm_open(copy, 0, GDBM_WRITER, 0600, recover_failed);

	if (!dbp)
	{
		recover_failed(gdbm_strerror(gdbm_errno));
	}

	if (gdbm_recover(dbp, &recovery, GDBM_RCVR_ERRFUN | GDBM_RCVR_FORCE) != 0)
	{
		recover_failed(gdbm_db_strerror(dbp));
	}

	if (recovery.recovered_keys == 0)
	{
		recover_failed("no readable record");
	}

	if (gdbm_close(dbp) != 0)
	{
		recover_failed(gdbm_strerror(gdbm_errno));
	}

	if (rename(copy, outfile) != 0)
	{
		recover_failed(safe_strerror(errno));
	}

	recover_cleanup();
	XFREE(copy);
	XFREE(recover_directory);

	if (recovery.failed_keys || recovery.failed_buckets)
	{
		fprintf(stderr, "Warning: %lu records and %lu groups of records are lost.\n", (unsigned long)recovery.failed_keys, (unsigned long)recovery.failed_buckets);
	}

	return (unsigned long)recovery.recovered_keys;
}

/**
 * @brief Recover the records of a damaged database in a new file
 *
 * The databases of TinyMUSH 3 come from a modified GDBM, which marks each
 * record: they are searched first. The others are recovered by the library.
 */
int dbrecover(int argc, char *argv[])
{
	datum key, dat;
	FILE *f = NULL; /* Initialize to NULL for safety */
	size_t numbytes;
	off_t filesize;
	long filepos;
	struct stat buf;
	bucket_element be;
	int c;
	char cp;
	char *infile, *outfile;
	int errflg = 0;
	int option_index = 0;
	unsigned long records_recovered = 0; /* Progress counter */
	struct option long_options[] = {
		{"input", required_argument, 0, 'i'},
		{"output", required_argument, 0, 'o'},
		{"help", no_argument, 0, '?'},
		{0, 0, 0, 0}};
	infile = outfile = NULL;
	GDBM_FILE dbp = (GDBM_FILE)0;

	/* Initialize datum pointers to NULL for safety */
	key.dptr = NULL;
	key.dsize = 0;
	dat.dptr = NULL;
	dat.dsize = 0;

	while ((c = getopt_long(argc, argv, "i:o:?", long_options, &option_index)) != -1)
	{
		switch (c)
		{
		case 'i':
			if (!optarg)
			{
				fprintf(stderr, "Error: -i/--input requires an argument.\n");
				errflg++;
				break;
			}
			infile = optarg;
			break;

		case 'o':
			if (!optarg)
			{
				fprintf(stderr, "Error: -o/--output requires an argument.\n");
				errflg++;
				break;
			}
			outfile = optarg;
			break;

		default:
			errflg++;
		}
	}

	if (errflg || !infile || !outfile)
	{
		char *progname = (argc > 0 && argv[0]) ? basename(argv[0]) : (char *)"dbrecover";
		usage(progname ? progname : (char *)"dbrecover", 2);
		exit(EXIT_FAILURE);
	}

	/* Ensure input and output files are different to avoid corruption */
	if (strcmp(infile, outfile) == 0)
	{
		fprintf(stderr, "Fatal error: Input and output files must be different.\n");
		exit(EXIT_FAILURE);
	}

	if (access(outfile, F_OK) == 0)
	{
		fprintf(stderr, "Fatal error: Output file (%s) already exists.\n", outfile);
		exit(EXIT_FAILURE);
	}

	/*
	 * Get input file size first (before opening output database)
	 */
	if (stat(infile, &buf))
	{
		char errbuf[256];
		int err = errno;
		if (strerror_r(err, errbuf, sizeof(errbuf)) != 0)
		{
			snprintf(errbuf, sizeof(errbuf), "Unknown error %d", err);
		}
		fprintf(stderr, "Fatal error in stat (%s): %s\n", infile, errbuf);
		exit(EXIT_FAILURE);
	}

	filesize = buf.st_size;

	/* Validate filesize is reasonable */
	if (filesize <= 0)
	{
		fprintf(stderr, "Input file (%s) is empty or invalid (size: %lld).\n", infile, (long long)filesize);
		exit(EXIT_FAILURE);
	}

	if (filesize > (off_t)(1024LL * 1024LL * 1024LL * 10LL)) /* Max 10GB */
	{
		fprintf(stderr, "Input file (%s) is too large (size: %lld, max: 10GB).\n", infile, (long long)filesize);
		exit(EXIT_FAILURE);
	}

	/*
	 * Open output database
	 */
	if ((dbp = gdbm_open(outfile, 8192, GDBM_WRCREAT, 0600, gdbm_panic)) == NULL)
	{
		if (gdbm_errno)
		{
			fprintf(stderr, "Fatal error in gdbm_open (%s): %s\n", outfile, gdbm_strerror(gdbm_errno));
		}
		else
		{
			char errbuf[256];
			int err = errno;
			if (strerror_r(err, errbuf, sizeof(errbuf)) != 0)
			{
				snprintf(errbuf, sizeof(errbuf), "Unknown error %d", err);
			}
			fprintf(stderr, "Fatal error in gdbm_open (%s): %s\n", outfile, errbuf);
		}
		exit(EXIT_FAILURE);
	}
	f = fopen(infile, "rb"); /* Binary mode for portability */

	if (!f)
	{
		char errbuf[256];
		int err = errno;
		if (strerror_r(err, errbuf, sizeof(errbuf)) != 0)
		{
			snprintf(errbuf, sizeof(errbuf), "Unknown error %d", err);
		}
		fprintf(stderr, "Fatal error opening input file (%s): %s\n", infile, errbuf);
		gdbm_close(dbp);
		exit(EXIT_FAILURE);
	}

	while (fread((void *)&cp, 1, 1, f) != 0)
	{
		/*
		 * Quick and dirty scan for 'T' marker
		 */
		if (cp == 'T')
		{
			filepos = ftell(f);
			if (filepos == -1L || filepos < 0)
			{
				fprintf(stderr, "Fatal error: ftell() failed or returned invalid position.\n");
				fclose(f);
				gdbm_close(dbp);
				exit(EXIT_FAILURE);
			}

			/*
			 * Rewind one byte
			 */
			if (fseek(f, -1, SEEK_CUR) != 0)
			{
				fprintf(stderr, "Fatal error: fseek() failed at position %ld.\n", filepos);
				fclose(f);
				gdbm_close(dbp);
				exit(EXIT_FAILURE);
			}

			/* Clear bucket_element to avoid uninitialized data */
			memset(&be, 0, sizeof(bucket_element));

			/* Read bucket_element and check for both error and EOF */
			if (fread(&be, sizeof(bucket_element), 1, f) != 1)
			{
				if (feof(f))
				{
					/* EOF reached - not an error, just continue scanning */
					break;
				}
				fprintf(stderr, "Fatal error reading bucket_element at file position %ld.\n", filepos);
				fclose(f);
				gdbm_close(dbp);
				exit(EXIT_FAILURE);
			}

			/*
			 * Check the tag to make sure it's correct, and
			 * * make sure the pointer and sizes are sane
			 */

			/*
			 * Validate: tag matches, sizes are positive and reasonable,
			 * pointer is within file bounds, and total allocation is sane
			 */
			if (memcmp(be.start_tag, "TM3S", 4) == 0 &&
				be.data_pointer >= 0 &&
				be.data_pointer < filesize &&
				be.key_size > 0 && be.key_size <= INT_MAX &&
				be.data_size > 0 && be.data_size <= INT_MAX &&
				be.key_size < filesize &&
				be.data_size < filesize &&
				be.key_size < (1024 * 1024 * 100) &&  /* Max 100MB per key */
				be.data_size < (1024 * 1024 * 100) && /* Max 100MB per data */
				/* Ensure data_pointer + key_size + data_size doesn't overflow or exceed file */
				be.data_pointer <= (filesize - be.key_size - be.data_size))
			{
				filepos = ftell(f);
				if (filepos == -1L || filepos < 0)
				{
					fprintf(stderr, "Fatal error: ftell() failed before seeking to data.\n");
					fclose(f);
					gdbm_close(dbp);
					exit(EXIT_FAILURE);
				}

				/* Validate filepos is within file bounds */
				if (filepos >= filesize)
				{
					fprintf(stderr, "Warning: File position %ld exceeds file size %lld, skipping entry.\n", filepos, (long long)filesize);
					continue;
				}

				/*
				 * Seek to where the data begins
				 */
				if (fseek(f, be.data_pointer, SEEK_SET) != 0)
				{
					fprintf(stderr, "Fatal error: fseek() to data_pointer %lld failed.\n", (long long)be.data_pointer);
					fclose(f);
					gdbm_close(dbp);
					exit(EXIT_FAILURE);
				}
				key.dptr = (char *)XMALLOC(be.key_size, "key.dptr");
				key.dsize = be.key_size;
				dat.dptr = (char *)XMALLOC(be.data_size, "dat.dptr");
				dat.dsize = be.data_size;

				/* Read key data and verify exact size */
				if ((numbytes = fread(key.dptr, 1, key.dsize, f)) != (size_t)key.dsize)
				{
					fprintf(stderr, "Fatal error reading key at file position %ld (read %zu, expected %d).\n", filepos, numbytes, key.dsize);
					XFREE(key.dptr);
					key.dptr = NULL;
					XFREE(dat.dptr);
					dat.dptr = NULL;
					fclose(f);
					gdbm_close(dbp);
					exit(EXIT_FAILURE);
				}

				/* Read data and verify exact size */
				if ((numbytes = fread(dat.dptr, 1, dat.dsize, f)) != (size_t)dat.dsize)
				{
					fprintf(stderr, "Fatal error reading data at file position %ld (read %zu, expected %d).\n", filepos, numbytes, dat.dsize);
					XFREE(key.dptr);
					key.dptr = NULL;
					XFREE(dat.dptr);
					dat.dptr = NULL;
					fclose(f);
					gdbm_close(dbp);
					exit(EXIT_FAILURE);
				}

				/* Try to insert first to detect duplicates */
				int store_result = gdbm_store(dbp, key, dat, GDBM_INSERT);
				if (store_result != 0)
				{
					if (store_result == 1)
					{
						/* Key already exists - replace it with warning */
						fprintf(stderr, "Warning: Duplicate key found at position %ld, replacing...\n", filepos);
						store_result = gdbm_store(dbp, key, dat, GDBM_REPLACE);
					}
					if (store_result != 0)
					{
						if (gdbm_errno)
						{
							fprintf(stderr, "Fatal error in gdbm_store (%s): %s\n", outfile, gdbm_strerror(gdbm_errno));
						}
						else
						{
							char errbuf[256];
							int err = errno;
							if (strerror_r(err, errbuf, sizeof(errbuf)) != 0)
							{
								snprintf(errbuf, sizeof(errbuf), "Unknown error %d", err);
							}
							fprintf(stderr, "Fatal error in gdbm_store (%s): %s\n", outfile, errbuf);
						}
						XFREE(key.dptr);
						key.dptr = NULL;
						XFREE(dat.dptr);
						dat.dptr = NULL;
						fclose(f);
						gdbm_close(dbp);
						exit(EXIT_FAILURE);
					}
				}

				/* Increment recovery counter with overflow check */
				if (records_recovered < ULONG_MAX)
				{
					records_recovered++;
				}
				else
				{
					fprintf(stderr, "Warning: Record counter overflow (reached ULONG_MAX).\n");
				}

				/* Print progress every 1000 records */
				if (records_recovered % 1000 == 0)
				{
					fprintf(stderr, "Progress: %lu records recovered...\n", records_recovered);
				}

				XFREE(key.dptr);
				key.dptr = NULL;
				XFREE(dat.dptr);
				dat.dptr = NULL;
				/*
				 * Seek back to where we left off
				 */
				if (fseek(f, filepos, SEEK_SET) != 0)
				{
					fprintf(stderr, "Fatal error: fseek() back to position %ld failed.\n", filepos);
					fclose(f);
					gdbm_close(dbp);
					exit(EXIT_FAILURE);
				}
			}
			else
			{
				/*
				 * Seek back to one byte after we started
				 * * and continue
				 */
				if (fseek(f, filepos, SEEK_SET) != 0)
				{
					fprintf(stderr, "Fatal error: fseek() back to position %ld failed.\n", filepos);
					fclose(f);
					gdbm_close(dbp);
					exit(EXIT_FAILURE);
				}
			}
		}
	}

	/* Check if loop ended due to error vs normal EOF */
	if (ferror(f))
	{
		fprintf(stderr, "Fatal error: I/O error occurred while reading input file.\n");
		fclose(f);
		gdbm_close(dbp);
		exit(EXIT_FAILURE);
	}

	fclose(f);

	/* Sync database to ensure all data is written to disk */
	if (gdbm_sync(dbp) != 0)
	{
		if (gdbm_errno)
		{
			fprintf(stderr, "Warning: gdbm_sync failed (%s): %s\n", outfile, gdbm_strerror(gdbm_errno));
		}
		else
		{
			fprintf(stderr, "Warning: gdbm_sync failed (%s).\n", outfile);
		}
	}

	gdbm_close(dbp);

	if (records_recovered == 0)
	{
		unlink(outfile); /* Still empty */
		records_recovered = recover_with_library(infile, outfile);
	}

	/* Print final summary */
	fprintf(stderr, "Recovery complete: %lu records successfully recovered.\n", records_recovered);
	exit(EXIT_SUCCESS);
}

#endif /* USE_GDBM */

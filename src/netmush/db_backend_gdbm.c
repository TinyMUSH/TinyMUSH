/**
 * @file db_backend_gdbm.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief GDBM database backend implementation and recovery tools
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

#include <stdbool.h>
#include <limits.h>
#include <dirent.h>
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
static char *gdbm_replaced = NULL;

/** @brief Write a fatal error of GDBM in the log */
static void mushgdbm_error_handler(const char *msg)
{
    log_write(LOG_ALWAYS, "DB", "ERROR", "GDBM error: %s", msg);
}

/**
 * @brief Choose if each write waits for the disk
 *
 * @param flag 1 to wait, 0 not to
 */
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

/**
 * @brief Make the file smaller, by writing it again
 *
 * @return 0 if it worked
 */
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

/**
 * @brief Open the database, or create it
 *
 * @return 0 if it worked
 */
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

    if (gdbm_replaced)
    {
        XFREE(tmpfile);
        tmpfile = XASPRINTF("tmpfile", "%s.new", gdbm_replaced);
    }

    log_write(LOG_ALWAYS, "DB", "INFO", "GDBM: opening %s", tmpfile);

    if ((gdbm_dbp = gdbm_open(tmpfile, mushstate.db_block_size, (gdbm_replaced ? GDBM_NEWDB : GDBM_WRCREAT) | GDBM_SYNC | GDBM_NOLOCK, 0600, mushgdbm_error_handler)) == (GDBM_FILE)0)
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

/**
 * @brief Choose the file, before gdbm_init()
 *
 * @param fil File
 * @return 0 if it worked, 1 if the database is already open
 */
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

/**
 * @brief Write what is left, and close the database
 *
 * @return false if something could not be written
 */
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

/**
 * @brief Go on in a new file
 *
 * The old one stays until the commit: nothing is lost if the new content cannot be loaded.
 */
static int gdbm_clear(void)
{
    if (!gdbm_db_initted || gdbm_replaced || !mushgdbm_close())
    {
        return 1;
    }

    gdbm_replaced = mushstate.standalone ? XSTRDUP(gdbm_dbfile, "gdbm_replaced") : XASPRINTF("gdbm_replaced", "%s/%s", mushconf.dbhome, gdbm_dbfile);
    return gdbm_init();
}

/**
 * @brief Put in place the file started by gdbm_clear(), if there is one
 *
 * @return 0 if it worked
 */
static int gdbm_commit(void)
{
    char *newname = NULL;
    int rc = 0;

    if (!gdbm_replaced)
    {
        return 0;
    }

    newname = XASPRINTF("newname", "%s.new", gdbm_replaced);

    if (gdbm_sync(gdbm_dbp) != 0 || rename(newname, gdbm_replaced) != 0)
    {
        log_write(LOG_ALWAYS, "DB", "FAIL", "gdbm_commit: %s cannot replace %s", newname, gdbm_replaced);
        rc = 1;
    }
    else
    {
        XFREE(gdbm_replaced);
        gdbm_replaced = NULL;
    }

    XFREE(newname);
    return rc;
}

/**
 * @brief Read a record
 *
 * @param gamekey Key
 * @param type    DBTYPE_*: each type has its own keys
 * @return The record, to free with XFREE(), or a NULL pointer
 */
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

/**
 * @brief Write a record
 *
 * @param gamekey  Key
 * @param gamedata Record
 * @param type     DBTYPE_*
 * @return 0 if it worked
 */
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

/**
 * @brief Delete a record
 *
 * @param gamekey Key
 * @param type    DBTYPE_*
 * @return 0 if it worked
 */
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
    .clear = gdbm_clear,
    .commit = gdbm_commit,
    .close = mushgdbm_close,
    .optimize = gdbm_optimize,
    .get = gdbm_get,
    .put = gdbm_put,
    .del = gdbm_del,
    .private_data = NULL
};

#ifdef USE_GDBM

/** @brief Show the options of the program `recover` */
void usage_dbrecover(void)
{
    fprintf(stderr, "  -i, --input               dbm file to recover, it is not changed\n");
    fprintf(stderr, "  -o, --output              recovered db file, it must not exist\n\n");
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

/** @brief Write a fatal error of GDBM for the program `recover` */
static void gdbm_panic(const char *mesg)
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
static _Noreturn void recover_failed(const char *reason)
{
	fprintf(stderr, "Nothing could be recovered: %s.\n", reason);
	recover_cleanup();
	exit(EXIT_FAILURE);
}

/**
 * @brief Report a record that gdbm_recover() cannot read
 *
 * @param data Not used
 * @param fmt  As printf()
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
 *
 * @param infile  File
 * @param outfile Its copy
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
		int err = errno;
		fprintf(stderr, "Fatal error in stat (%s): %s\n", infile, safe_strerror(err));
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
			int err = errno;
			fprintf(stderr, "Fatal error in gdbm_open (%s): %s\n", outfile, safe_strerror(err));
		}
		exit(EXIT_FAILURE);
	}
	f = fopen(infile, "rb"); /* Binary mode for portability */

	if (!f)
	{
		int err = errno;
		fprintf(stderr, "Fatal error opening input file (%s): %s\n", infile, safe_strerror(err));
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
							int err = errno;
							fprintf(stderr, "Fatal error in gdbm_store (%s): %s\n", outfile, safe_strerror(err));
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

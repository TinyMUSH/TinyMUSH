/**
 * @file db_module.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Files of the modules: opening, safe replacement, copy of a damaged file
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
#include <fcntl.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>

/**
 * @brief Open a file pointer for a module to use when writing a flatfile
 *
 * @param filename	Filename
 * @param wrflag	Open for write or read access.
 * @return FILE*
 */
FILE *db_module_flatfile(char *filename, bool wrflag)
{
	FILE *f = NULL;

	if (wrflag)
	{
		f = tf_fopen(filename, O_WRONLY | O_CREAT | O_TRUNC);
		log_write(LOG_ALWAYS, "DMP", "DUMP", "Writing db: %s", filename);
	}
	else
	{
		f = tf_fopen(filename, O_RDONLY);
		log_write(LOG_ALWAYS, "INI", "LOAD", "Loading db: %s", filename);
	}

	if (f != NULL)
	{
		return f;
	}
	else
	{
		log_perror("DMP", "FAIL", "Opening flatfile", filename);
		return NULL;
	}
}

/**
 * @brief Write the file of a module. The previous file is only replaced once
 *        the new one is complete: a server stopped in the middle of the write
 *        must not leave a truncated file.
 *
 * @param mp     Module
 * @param writer Function of the module which writes the file
 */
void db_module_write(MODULE *mp, void (*writer)(FILE *))
{
	char *filename = XASPRINTF("filename", "%s/%s_mod_%s.db", mushconf.dbhome, mushconf.mush_shortname, mp->modname);
	char *newname = XASPRINTF("newname", "%s.new", filename);
	FILE *f = db_module_flatfile(newname, true);

	if (f != NULL)
	{
		bool ok = false;

		(*writer)(f);
		ok = (fflush(f) == 0) && !ferror(f) && (fsync(fileno(f)) == 0);
		tf_fclose(f);

		if (!ok || rename(newname, filename) < 0)
		{
			log_perror("DMP", "FAIL", "Writing module file", filename);
			unlink(newname);
		}
	}

	XFREE(newname);
	XFREE(filename);
}

/**
 * @brief Keep a copy of the damaged file of a module, because the next dump
 *        replaces it with what could be read.
 *
 * @param modname Name of the module
 */
void db_module_keep_damaged(const char *modname)
{
	char *filename = XASPRINTF("filename", "%s/%s_mod_%s.db", mushconf.dbhome, mushconf.mush_shortname, modname);
	char *copyname = XASPRINTF("copyname", "%s.damaged.%ld", filename, (long)time(NULL));
	char *buff = XMALLOC(LBUF_SIZE, "buff");
	FILE *in = fopen(filename, "r"), *out = in ? fopen(copyname, "w") : NULL;
	size_t got = 0;
	bool ok = (out != NULL);

	while (ok && (got = fread(buff, 1, LBUF_SIZE, in)) > 0)
	{
		ok = (fwrite(buff, 1, got, out) == got);
	}

	if (out != NULL && fclose(out) != 0)
	{
		ok = false;
	}

	if (in != NULL)
	{
		fclose(in);
	}

	if (ok)
	{
		log_write(LOG_ALWAYS, "INI", "DAMAG", "%s is damaged: what could be read is loaded, and the file is kept as %s", filename, copyname);
	}
	else
	{
		log_perror("INI", "FAIL", "Keeping a copy of damaged file", filename);
	}

	XFREE(buff);
	XFREE(copyname);
	XFREE(filename);
}

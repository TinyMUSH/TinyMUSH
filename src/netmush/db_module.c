/**
 * @file db_module.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Files of the modules: opening, safe replacement, copy of a damaged file, flatfiles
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

#include <stdbool.h>
#include <stdint.h>
#include <dirent.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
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

	mp->saved_known = false; /* db_module_save_changes() does not know what is in this file */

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
 * @brief Replace the file of a module, without a message in the log if it works
 *
 * @param mp   Module
 * @param data Content of the file
 * @param size Size of the content
 * @return false after an error: the previous file is still there
 */
static bool replace_file(const MODULE *mp, const char *data, size_t size)
{
	char *filename = XASPRINTF("filename", "%s/%s_mod_%s.db", mushconf.dbhome, mushconf.mush_shortname, mp->modname);
	char *newname = XASPRINTF("newname", "%s.save", filename);
	int fd = open(newname, O_WRONLY | O_CREAT | O_TRUNC, 0600);
	size_t done = 0;
	bool ok = (fd >= 0);

	while (ok && done < size)
	{
		ssize_t wrote = write(fd, data + done, size - done);

		if (wrote > 0)
		{
			done += wrote;
		}
		else
		{
			ok = (wrote < 0 && errno == EINTR);
		}
	}

	ok = ok && fsync(fd) == 0;

	if (fd >= 0 && close(fd) != 0)
	{
		ok = false;
	}

	if (!ok || rename(newname, filename) != 0)
	{
		log_perror("DMP", "FAIL", "Writing module file", filename);
		unlink(newname);
		ok = false;
	}

	XFREE(newname);
	XFREE(filename);
	return ok;
}

#define LONGEST_SAVE_WAIT 60 /*!< Seconds between two saves of the modules, unless the configuration asks for more */

/**
 * @brief Write the files of the modules whose data changed. Called often, between two commands.
 *
 * The modules do not say when their data changes: the server asks for all of
 * it, and compares its checksum. The time between two calls grows with the
 * time that this takes, so that a big game does not often wait for it. It has a
 * limit: a disk that is slow once must not leave the next changes without a save.
 */
void db_module_save_changes(void)
{
	static double next = 0;
	static int epoch = 0;
	struct timespec clock;
	double start = 0, wait = 0;
	bool failed = false;

	clock_gettime(CLOCK_MONOTONIC, &clock);
	start = clock.tv_sec + clock.tv_nsec / 1e9;

	/* A process that dumps the database writes the same files */
	if (start < next || mushstate.dumping)
	{
		return;
	}

	for (MODULE *mp = mushstate.modules_list; mp != NULL; mp = mp->next)
	{
		char *data = NULL;
		size_t size = 0;
		FILE *f = mp->dump_database ? open_memstream(&data, &size) : NULL;
		bool ok = false;
		unsigned int crc = 0;

		if (f == NULL)
		{
			continue;
		}

		(*mp->dump_database)(f);
		ok = !ferror(f);
		ok = (fclose(f) == 0) && ok;
		crc = ok ? crc32_add(0, data, size) : 0;

		if (ok && !mp->saved_once)
		{
			/* What was just loaded. If the file could not be read, it is not replaced before a change */
			mp->saved_once = mp->saved_known = true;
			mp->saved_crc = crc;
		}
		else if (ok && (!mp->saved_known || mp->saved_crc != crc || epoch != mushstate.epoch))
		{
			mp->saved_known = replace_file(mp, data, size);
			mp->saved_crc = crc;
			failed = failed || !mp->saved_known;
		}

		free(data);
	}

	epoch = mushstate.epoch;
	clock_gettime(CLOCK_MONOTONIC, &clock);
	next = clock.tv_sec + clock.tv_nsec / 1e9;
	wait = (next - start) * 100;
	wait = (wait < LONGEST_SAVE_WAIT) ? wait : LONGEST_SAVE_WAIT;
	wait = (wait > mushconf.db_commit_interval) ? wait : mushconf.db_commit_interval;
	wait = (failed && wait < LONGEST_SAVE_WAIT) ? LONGEST_SAVE_WAIT : wait;
	next += (wait > 1) ? wait : 1;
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

/*
 * Flatfile of a module: a header in ASCII with one "name value" per line, the
 * file of the module as it is in db/, and a last line with the size and the
 * CRC-32 of all that precedes it. The header names the flatfile of the game
 * written at the same time, because mail and channels contain object numbers.
 *
 * +TINYMUSH-MODULE 1
 * module mail
 * ...
 * +DATA
 * (content)
 * +END 1234 89abcdef
 */
#define FLAT_MAGIC "+TINYMUSH-MODULE "
#define FLAT_FORMAT 1

typedef struct
{
	long long start; /*!< First byte of the content */
	long long end;	 /*!< First byte after it */
	long long game_size;
	uint32_t game_crc;
} FLAT_INFO;

/**
 * @brief Compute the CRC-32 of the first bytes of a file
 *
 * @param f    File
 * @param size Number of bytes, or -1 for the whole file
 * @param crc  Result
 * @return Number of bytes read, or -1 after an error
 */
static long long file_crc(FILE *f, long long size, uint32_t *crc)
{
	char *buff = XMALLOC(LBUF_SIZE, "buff");
	long long done = 0;
	size_t got = 0;
	uint32_t value = 0;

	rewind(f);

	while ((size < 0 || done < size) && (got = fread(buff, 1, (size < 0 || size - done > LBUF_SIZE) ? LBUF_SIZE : (size_t)(size - done), f)) > 0)
	{
		value = crc32_add(value, buff, got);
		done += got;
	}

	*crc = value;
	XFREE(buff);
	return ferror(f) ? -1 : done;
}

/**
 * @brief Open a file to read it. A device or a pipe, which can have no end, is refused.
 */
static FILE *open_regular(const char *path)
{
	/* Without O_NONBLOCK, opening a pipe waits for its other end */
	int fd = open(path, O_RDONLY | O_NONBLOCK);
	struct stat st;
	FILE *f = NULL;

	if (fd < 0)
	{
		return NULL;
	}

	if (fstat(fd, &st) == 0 && S_ISREG(st.st_mode))
	{
		f = fdopen(fd, "rb");
	}
	else
	{
		errno = EINVAL;
	}

	if (f == NULL)
	{
		int error = errno;

		close(fd);
		errno = error;
	}

	return f;
}

/**
 * @brief Compute the size and the CRC-32 of a file
 *
 * @param path Path of the file
 * @param crc  Result
 * @return Size, or -1 if the file cannot be read
 */
static long long path_crc(const char *path, uint32_t *crc)
{
	FILE *f = open_regular(path);
	long long size = -1;

	if (f != NULL)
	{
		size = file_crc(f, -1, crc);
		fclose(f);
	}

	return size;
}

/**
 * @brief Path of the flatfile of a module, in the directory of the flatfile of the game
 *
 * @param mp       Module
 * @param gamefile Flatfile of the game
 */
static char *flat_path(const MODULE *mp, const char *gamefile)
{
	const char *slash = strrchr(gamefile, '/');
	int len = slash ? (int)(slash - gamefile) : 1;

	return XASPRINTF("path", "%.*s/%s_mod_%s.FLAT", len, slash ? gamefile : ".", mushconf.mush_shortname, mp->modname);
}

/**
 * @brief Write the header of the flatfile of a module
 *
 * @param f         File
 * @param mp        Module
 * @param game_size Size of the flatfile of the game
 * @param game_crc  Its CRC-32
 * @return Place of the name of the character set
 */
static long write_flat_header(FILE *f, MODULE *mp, long long game_size, uint32_t game_crc)
{
	char *symbol = XASPRINTF("symbol", "mod_%s_version", mp->modname);
	MODVER *version = (MODVER *)dlsym(mp->handle, symbol);
	char date[32];
	time_t now = time(NULL);
	struct tm utc;

	gmtime_r(&now, &utc);
	strftime(date, sizeof(date), "%Y-%m-%dT%H:%M:%SZ", &utc);
	fprintf(f, "%s%d\n", FLAT_MAGIC, FLAT_FORMAT);
	fprintf(f, "module %s\n", mp->modname);
	fprintf(f, "module-version %s\n", (version && version->version) ? version->version : "unknown");
	fprintf(f, "server %s\n", mushstate.version.versioninfo);
	fprintf(f, "date %s\n", date);
	fprintf(f, "charset ");

	const long charset_at = ftell(f);

	fprintf(f, "%s\n", FLAT_LEGACY);
	fprintf(f, "objects %d\n", mushstate.db_top);
	fprintf(f, "game-flatfile %lld %08x\n", game_size, (unsigned int)game_crc);
	fprintf(f, "+DATA\n");
	XFREE(symbol);
	return charset_at;
}

/** @brief Tell if this server reads this character set, from the header of a flatfile */
bool flat_charset_known(const char *name)
{
	size_t size = strcspn(name, " ");

	return (size == strlen(FLAT_LEGACY) && !strncmp(name, FLAT_LEGACY, size)) || (size == strcspn(FLAT_UTF8, " ") && !strncmp(name, FLAT_UTF8, size));
}

/**
 * @brief Change the character set in the header, if a file has other characters than those of ASCII
 *
 * @param f          File, written so far
 * @param path       Its path
 * @param charset_at Place of the name of the character set
 * @return false after an error
 */
static bool mark_charset(FILE *f, const char *path, long charset_at)
{
	char *buff = XMALLOC(LBUF_SIZE, "buff");
	FILE *in = (fflush(f) == 0) ? open_regular(path) : NULL;
	bool utf8 = false, ok = (in != NULL);
	size_t got = 0;

	while (ok && !utf8 && (got = fread(buff, 1, LBUF_SIZE, in)) > 0)
	{
		for (size_t i = 0; i < got; i++)
		{
			utf8 = utf8 || (buff[i] & 0x80);
		}
	}

	if (utf8)
	{
		ok = fseek(f, charset_at, SEEK_SET) == 0 && fputs(FLAT_UTF8, f) >= 0 && fseek(f, 0, SEEK_END) == 0;
	}

	if (in)
	{
		fclose(in);
	}

	XFREE(buff);
	return ok;
}

/**
 * @brief Copy a whole file at the end of another
 *
 * @param path File
 * @param out  File to complete
 */
static bool copy_content(const char *path, FILE *out)
{
	char *buff = XMALLOC(LBUF_SIZE, "buff");
	FILE *in = open_regular(path);
	size_t got = 0;
	bool ok = (in != NULL);

	while (ok && (got = fread(buff, 1, LBUF_SIZE, in)) > 0)
	{
		ok = fwrite(buff, 1, got, out) == got;
	}

	if (in != NULL)
	{
		ok = ok && !ferror(in);
		fclose(in);
	}

	XFREE(buff);
	return ok;
}

/**
 * @brief Write the flatfile of a module
 *
 * @param mp       Module
 * @param gamefile Path of the flatfile of the game
 * @param source   File of the module to copy, or NULL to ask the module for its data
 * @return Path of the file, or NULL after an error. The caller frees it.
 */
static char *write_flat(MODULE *mp, const char *gamefile, const char *source)
{
	char *path = flat_path(mp, gamefile);
	char *newname = XASPRINTF("newname", "%s.new", path);
	uint32_t crc = 0, game_crc = 0;
	long long size = -1, game_size = path_crc(gamefile, &game_crc);
	FILE *f = (game_size < 0) ? NULL : db_module_flatfile(newname, true);
	bool ok = false;

	if (f != NULL)
	{
		const long charset_at = write_flat_header(f, mp, game_size, game_crc);

		if (source)
		{
			ok = copy_content(source, f);
		}
		else
		{
			(*mp->dump_database)(f);
			ok = true;
		}

		if (ok && mark_charset(f, newname, charset_at) && fflush(f) == 0 && !ferror(f) && (size = path_crc(newname, &crc)) >= 0)
		{
			fprintf(f, "+END %lld %08x\n", size, (unsigned int)crc);
			ok = (fflush(f) == 0) && !ferror(f) && (fsync(fileno(f)) == 0);
		}
		else
		{
			ok = false;
		}

		tf_fclose(f);
	}

	if (!ok || rename(newname, path) < 0)
	{
		log_perror("DMP", "FAIL", "Writing module flatfile", path);
		unlink(newname);
		XFREE(path);
		path = NULL;
	}

	XFREE(newname);
	return path;
}

/**
 * @brief Write the flatfile of a module, next to the flatfile of the game that was just written
 *
 * @param mp       Module
 * @param gamefile Path of the flatfile of the game
 * @return Path of the file, or NULL after an error. The caller frees it.
 */
char *db_module_flat_write(MODULE *mp, const char *gamefile)
{
	return write_flat(mp, gamefile, NULL);
}

/**
 * @brief Write the flatfiles of the modules from their files in db/: dbconvert loads the modules, but not their data
 *
 * @param gamefile Path of the flatfile of the game
 * @return false after an error
 */
bool db_module_flat_export(const char *gamefile)
{
	bool ok = true;

	for (MODULE *mp = mushstate.modules_list; mp != NULL; mp = mp->next)
	{
		char *source = NULL;

		if (!mp->dump_database)
		{
			continue;
		}

		source = XASPRINTF("source", "%s/%s_mod_%s.db", mushconf.dbhome, mushconf.mush_shortname, mp->modname);

		if (access(source, F_OK) != 0 && errno == ENOENT)
		{
			log_write_raw(1, "Module %s has no data: there is no %s\n", mp->modname, source);
		}
		else
		{
			char *path = write_flat(mp, gamefile, source);

			ok = ok && path;

			if (path)
			{
				log_write_raw(1, "Module %s is written to %s\n", mp->modname, path);
				XFREE(path);
			}
		}

		XFREE(source);
	}

	return ok;
}

/**
 * @brief Find a flatfile that is already where the flatfiles of a game and its modules will be written
 *
 * @param gamefile Path of the flatfile of the game
 * @return Path of this file, or NULL. The caller frees it.
 */
char *db_module_flat_exists(const char *gamefile)
{
	char *path = XSTRDUP(gamefile, "path");
	struct stat st;

	if (lstat(path, &st) == 0)
	{
		return path;
	}

	XFREE(path);

	for (MODULE *mp = mushstate.modules_list; mp != NULL; mp = mp->next)
	{
		path = flat_path(mp, gamefile);

		if (mp->dump_database && lstat(path, &st) == 0)
		{
			return path;
		}

		XFREE(path);
	}

	return NULL;
}

/**
 * @brief Read the header of the flatfile of a module, and check the whole file
 *
 * @param f       File
 * @param modname Name of the module
 * @param info    What the file says
 * @return NULL if the file is good, or what is wrong
 */
static const char *read_flat(FILE *f, const char *modname, FLAT_INFO *info)
{
	char line[SBUF_SIZE * 8], last[SBUF_SIZE], *end = NULL, *found = NULL;
	bool module = false, charset = false, game = false, data = false;
	unsigned int crc = 0, expected = 0;
	uint32_t computed = 0;
	long long size = 0, tail = 0;
	size_t got = 0;

	/* The last line */
	if (fseeko(f, 0, SEEK_END) != 0 || (size = ftello(f)) < 0)
	{
		return "it cannot be read";
	}

	tail = (size > (long long)sizeof(last) - 1) ? size - (long long)sizeof(last) + 1 : 0;
	fseeko(f, tail, SEEK_SET);
	got = fread(last, 1, sizeof(last) - 1, f);
	last[got] = '\0';

	for (size_t i = 0; i + 5 <= got; i++)
	{
		if (!memcmp(last + i, "+END ", 5))
		{
			end = last + i;
		}
	}

	if (!end || got == 0 || last[got - 1] != '\n' || sscanf(end, "+END %lld %8x", &info->end, &expected) != 2 || info->end != tail + (end - last))
	{
		return "it is not complete";
	}

	if (file_crc(f, info->end, &computed) != info->end || computed != expected)
	{
		return "its content is damaged";
	}

	/* The header */
	rewind(f);

	if (!fgets(line, sizeof(line), f) || strncmp(line, FLAT_MAGIC, strlen(FLAT_MAGIC)))
	{
		return "it is not the flatfile of a module";
	}

	if (atoi(line + strlen(FLAT_MAGIC)) != FLAT_FORMAT)
	{
		return "this server does not know this version of the format";
	}

	while (!data && fgets(line, sizeof(line), f) && (found = strchr(line, '\n')) != NULL)
	{
		*found = '\0';

		if (!strcmp(line, "+DATA"))
		{
			data = true;
		}
		else if (!strncmp(line, "module ", 7))
		{
			module = !strcmp(line + 7, modname);
		}
		else if (!strncmp(line, "charset ", 8))
		{
			charset = flat_charset_known(line + 8);
		}
		else if (!strncmp(line, "game-flatfile ", 14))
		{
			game = (sscanf(line + 14, "%lld %8x", &info->game_size, &crc) == 2);
			info->game_crc = crc;
		}
	}

	info->start = ftello(f);

	if (!data || !game || info->start > info->end)
	{
		return "its header is not complete";
	}

	if (!module)
	{
		return "it belongs to another module";
	}

	return charset ? NULL : "this server does not know its character set";
}

/**
 * @brief Put the content of the flatfile of a module in its file, in db/. The previous file is kept with .old
 *
 * @param mp   Module
 * @param in   Flatfile, after its header
 * @param info Its header
 */
static bool install_flat(MODULE *mp, FILE *in, const FLAT_INFO *info)
{
	char *filename = XASPRINTF("filename", "%s/%s_mod_%s.db", mushconf.dbhome, mushconf.mush_shortname, mp->modname);
	char *newname = XASPRINTF("newname", "%s.new", filename);
	char *oldname = XASPRINTF("oldname", "%s.old", filename);
	char *buff = XMALLOC(LBUF_SIZE, "buff");
	long long left = info->end - info->start;
	FILE *out = db_module_flatfile(newname, true);
	bool ok = (out != NULL) && fseeko(in, info->start, SEEK_SET) == 0;

	while (ok && left > 0)
	{
		size_t want = (left > LBUF_SIZE) ? LBUF_SIZE : (size_t)left;

		ok = fread(buff, 1, want, in) == want && fwrite(buff, 1, want, out) == want;
		left -= want;
	}

	if (out != NULL)
	{
		ok = ok && (fflush(out) == 0) && (fsync(fileno(out)) == 0);
		tf_fclose(out);
	}

	ok = ok && (rename(filename, oldname) == 0 || errno == ENOENT) && rename(newname, filename) == 0;

	if (!ok)
	{
		log_perror("INI", "FAIL", "Writing module file", filename);
		unlink(newname);
	}

	XFREE(buff);
	XFREE(oldname);
	XFREE(newname);
	XFREE(filename);
	return ok;
}

/**
 * @brief Name in the log the flatfiles of modules that are not loaded: their data stays out of the game
 *
 * @param gamefile Path of the flatfile of the game
 */
static void warn_unknown_flats(const char *gamefile)
{
	const char *slash = strrchr(gamefile, '/');
	char *folder = slash ? XASPRINTF("folder", "%.*s/", (int)(slash - gamefile), gamefile) : XSTRDUP("./", "folder");
	char *prefix = XASPRINTF("prefix", "%s_mod_", mushconf.mush_shortname);
	DIR *dir = opendir(folder);
	struct dirent *entry = NULL;

	while (dir && (entry = readdir(dir)) != NULL)
	{
		const char *name = entry->d_name + strlen(prefix);
		size_t len = strlen(entry->d_name);
		MODULE *mp = mushstate.modules_list;

		if (strncmp(entry->d_name, prefix, strlen(prefix)) || len < strlen(prefix) + 5 || strcmp(entry->d_name + len - 5, ".FLAT"))
		{
			continue;
		}

		len = strlen(name) - 5;

		while (mp != NULL && (strlen(mp->modname) != len || strncmp(mp->modname, name, len)))
		{
			mp = mp->next;
		}

		if (mp == NULL)
		{
			log_write(LOG_ALWAYS, "INI", "LOAD", "Not loaded: %s%s. To load its data, add 'module %.*s' to the configuration, then load the flatfile again", folder, entry->d_name, (int)len, name);
		}
	}

	if (dir)
	{
		closedir(dir);
	}

	XFREE(prefix);
	XFREE(folder);
}

/**
 * @brief Check or load the flatfiles of the modules that are next to the flatfile of the game
 *
 * @param gamefile Path of the flatfile of the game
 * @param force    Accept the files written with another flatfile of the game
 * @param install  Load them, instead of only checking them
 * @return false if a file is refused
 */
bool db_module_flat_load(const char *gamefile, bool force, bool install)
{
	uint32_t game_crc = 0;
	long long game_size = path_crc(gamefile, &game_crc);
	bool ok = true;

	for (MODULE *mp = mushstate.modules_list; mp != NULL; mp = mp->next)
	{
		FLAT_INFO info = {0};
		const char *wrong = NULL;
		char *path = mp->dump_database ? flat_path(mp, gamefile) : NULL;
		FILE *f = path ? open_regular(path) : NULL;

		if (f != NULL)
		{
			wrong = read_flat(f, mp->modname, &info);

			if (!wrong && !force && !install && (info.game_size != game_size || info.game_crc != game_crc))
			{
				wrong = "it was not written with this flatfile of the game, so its object numbers can be wrong. To load it anyway, add --modules force";
			}

			if (wrong)
			{
				log_write(LOG_ALWAYS, "INI", "FATAL", "Refused module flatfile %s: %s", path, wrong);
				ok = false;
			}
			else if (install)
			{
				ok = install_flat(mp, f, &info) && ok;
			}

			fclose(f);
		}
		else if (path && errno != ENOENT)
		{
			log_perror("INI", "FATAL", "Opening module flatfile", path);
			ok = false;
		}
		else if (path && !install)
		{
			log_write(LOG_ALWAYS, "INI", "LOAD", "There is no %s: module %s keeps its present data", path, mp->modname);
		}

		XFREE(path);
	}

	if (!install)
	{
		warn_unknown_flats(gamefile);
	}

	return ok;
}

/**
 * @file core_backup.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Backups of the game, and copies of files
 * @ingroup core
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

#include <dirent.h>
#include <errno.h>
#include <libgen.h>
#include <limits.h>
#include <string.h>
#include <fcntl.h>
#include <signal.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/utsname.h>
#include <sys/wait.h>

/*
 * ----------------------------------------------------------------------
 * Miscellaneous startup/stop routines.
 */

#define CHECKSUMS "SHA256SUMS"/**
 * @brief Add a copy of a text to a list that grows as needed
 *
 * @param b   List
 * @param s   Text
 * @param i   Number of texts, which is changed
 * @param cap Room of the list, which is changed, or NULL if it is not known
 * @return The list, which can be at another place
 */
static char **add_array_with_cap(char **b, char *s, int *i, int *cap)
{
	int capacity = (cap ? *cap : 0);
	int new_capacity;

	/* Growth strategy: allocate in chunks to avoid O(n²) reallocations */
	if (*i >= capacity)
	{
		/* Without a known size, the array only grows by one */
		new_capacity = !cap ? *i + 1 : (capacity == 0) ? 16 : capacity * 2;
		b = (char **)XREALLOC(b, new_capacity * sizeof(char *), "b");
		if (!b)
		{
			return NULL;
		}
		capacity = new_capacity;
		if (cap)
		{
			*cap = capacity;
		}
	}

	if (s != NULL)
	{
		b[*i] = XSTRDUP(s, "b[*i]");
	}
	else
	{
		b[*i] = NULL;
		if (cap)
		{
			*cap = 0; /* Reset capacity on array termination */
		}
	}

	*i = *i + 1;
	return (b);
}

/**
 * @brief Add a copy of a text to a list
 *
 * @param b List
 * @param s Text
 * @param i Number of texts, which is changed
 * @return The list, which can be at another place
 */
char **add_array(char **b, char *s, int *i)
{
	return add_array_with_cap(b, s, i, NULL);
}

/**
 * @brief Copy a file to a directory, under the same name
 *
 * @param src  File
 * @param dst  Directory
 * @param flag 1 to delete the first file
 * @return 0 if it worked
 */
static int backup_copy(char *src, char *dst, int flag)
{
	char *fn, *rp;
	char resolved_path[PATH_MAX];
	int i;
	/*
	 * Copy or move a file to dst directory
	 */
	rp = realpath(dst, resolved_path);
	if (rp == NULL)
	{
		return -1; /* realpath failed */
	}
	fn = XASPRINTF("fn", "%s/%s", rp, basename(src));
	i = copy_file(src, fn, flag);
	XFREE(fn);
	return (i);
}

/**
 * @brief Date and time for the name of a file, `20261230-173000`
 *
 * @return Text, to free with XFREE()
 */
char *mktimestamp(void)
{
	struct tm t;
	time_t ts;
	ts = time(NULL);
	localtime_r(&ts, &t);
	return XASPRINTF("buff", "%04d%02d%02d-%02d%02d%02d", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec);
}

/**
 * @brief The command \@backup
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    Not used
 */
void do_backup_mush(dbref player, dbref cause, int key)
{
	backup_mush(player, cause, key);
}

/** @brief Make a backup in another process, so that the game goes on */
void fork_and_backup(void)
{
	pid_t child;
	
	raw_broadcast(0, "GAME: Backup in progress. Game may freeze for a few minutes.");

	/* Write the attributes now: the child must not write to the database of its parent */
	al_store();
	pcache_sync();
	db_sync_attributes();
	child = fork();
	
	if (child < 0)
	{
		log_perror("BCK", "FORK", NULL, "fork()");
		return;
	}
	else if (child > 0)
	{
		/* Parent: backup_mush will be called in child process, don't wait */
		return;
	}
	else
	{
		/* Child: do the backup and exit */
		slaves_leave();
		backup_mush(NOTHING, NOTHING, 0);
		_exit(EXIT_SUCCESS);
	}
}

/**
 * @brief Files of a backup. Each list ends with NULL
 */
typedef struct
{
	dbref player;	  /*!< Player to tell about the backup, or NOTHING */
	char **texts;	  /*!< Text files */
	char **configs;	  /*!< Configuration files */
	char **databases; /*!< Flatfiles */
	char **keys;	  /*!< Key of the server for SSH, if there is one */
} BACKUP;

/**
 * @brief Write a message in the log, and send it to the player who asked for the backup
 *
 * @param backup	Backup
 * @param type		Secondary type of the message in the log
 * @param format	Format
 * @param ...		Arguments
 */
static void backup_tell(const BACKUP *backup, const char *type, const char *format, ...)
{
	char *msg = XMALLOC(LBUF_SIZE, "msg");
	va_list ap;

	va_start(ap, format);
	XVSNPRINTF(msg, LBUF_SIZE, format, ap);
	va_end(ap);
	log_write(LOG_ALWAYS, "BCK", type, "%s", msg);

	if (backup->player != NOTHING)
	{
		notify(backup->player, msg);
	}

	XFREE(msg);
}

/**
 * @brief Tell everybody about a backup, if a player asked for it
 *
 * @param backup	Backup
 * @param msg		Message
 */
static void backup_announce(const BACKUP *backup, const char *msg)
{
	if (backup->player != NOTHING)
	{
		raw_broadcast(0, "GAME: %s", msg);
	}
}

/**
 * @brief Count the files of a list
 *
 * @param files List, ends with NULL
 * @return int
 */
static int count_files(char **files)
{
	int count = 0;

	while (files[count] != NULL)
	{
		count++;
	}

	return count;
}

/**
 * @brief Free a list of files
 *
 * @param files List, ends with NULL
 */
static void free_files(char **files)
{
	for (int i = 0; files[i] != NULL; i++)
	{
		XFREE(files[i]);
	}

	XFREE(files);
}

/**
 * @brief List the text files: help, and those shown at the connection
 *
 * @return char** List, ends with NULL
 */
static char **list_texts(void)
{
	char *files[] = {mushconf.guest_file, mushconf.conn_file, mushconf.creg_file, mushconf.regf_file, mushconf.motd_file, mushconf.wizmotd_file,
					 mushconf.quit_file, mushconf.down_file, mushconf.full_file, mushconf.site_file, mushconf.crea_file};
	char **texts = NULL;
	int count = 0, cap = 0;

	for (int i = 0; help_text_path(i); i++)
	{
		char *name = XASPRINTF("name", "%s.txt", help_text_path(i));

		texts = add_array_with_cap(texts, name, &count, &cap);
		XFREE(name);
	}

	for (size_t i = 0; i < sizeof(files) / sizeof(files[0]); i++)
	{
		if (files[i])
		{
			char *name = find_text_file(files[i], "");

			texts = add_array_with_cap(texts, name, &count, &cap);
			XFREE(name);
		}
	}

	for (int page = LOGIN_PAGE_NONE + 1; page < LOGIN_PAGE_COUNT; page++)
	{
		const int nums[] = {FC_CONN, FC_CONN_REG};

		for (size_t i = 0; i < sizeof(nums) / sizeof(nums[0]); i++)
		{
			char *name = login_page_path(nums[i], page);

			if (name)
			{
				texts = add_array_with_cap(texts, name, &count, &cap);
				XFREE(name);
			}
		}
	}

	if (mushconf.have_pueblo == 1 && mushconf.htmlconn_file)
	{
		char *name = find_text_file(mushconf.htmlconn_file, "");

		texts = add_array_with_cap(texts, name, &count, &cap);
		XFREE(name);
	}

	return add_array_with_cap(texts, NULL, &count, &cap);
}

/**
 * @brief List the configuration files
 *
 * @return char** List, ends with NULL
 */
static char **list_configs(void)
{
	char **configs = NULL;
	int count = 0, cap = 0;

	for (int i = 0; i < mushstate.configfiles; i++)
	{
		configs = add_array_with_cap(configs, mushstate.cfiletab[i], &count, &cap);
	}

	return add_array_with_cap(configs, NULL, &count, &cap);
}

/** @brief List the key of the server for SSH, if there is one: with another key, the clients of the players warn them */
static char **list_keys(void)
{
	char **keys = NULL, *path = ssh_key_path();
	int count = 0, cap = 0;

	if (access(path, F_OK) == 0)
	{
		keys = add_array_with_cap(keys, path, &count, &cap);
	}

	XFREE(path);
	return add_array_with_cap(keys, NULL, &count, &cap);
}

/**
 * @brief Tell if a file was written without error, and close it
 *
 * @param fp File opened by tf_fopen()
 * @return bool
 */
static bool close_flatfile(FILE *fp)
{
	bool written = !fflush(fp) && !ferror(fp);

	tf_fclose(fp);
	return written;
}

/**
 * @brief Write the flatfile of a module
 *
 * @param path	File
 * @param write	Function of the module, can be NULL
 * @param files	List of files, where the file is added
 * @param count	Number of files in the list
 * @param cap	Capacity of the list
 * @return true if there is nothing to write, or if everything is written
 */
static bool write_module(char *path, void (*write)(FILE *), char ***files, int *count, int *cap)
{
	FILE *fp = NULL;

	if (!write)
	{
		return true;
	}

	fp = db_module_flatfile(path, 1);

	if (!fp)
	{
		return false;
	}

	*files = add_array_with_cap(*files, path, count, cap);
	(*write)(fp);
	return close_flatfile(fp);
}

/**
 * @brief Write the flatfiles of the modules and of the game
 *
 * @param backup Backup, where the list of databases is set
 * @return true if everything is written
 */
static bool write_databases(BACKUP *backup)
{
	char *path = NULL, **files = NULL;
	int count = 0, cap = 0;
	bool written = true;
	FILE *fp = NULL;

	for (MODULE *mp = mushstate.modules_list; mp != NULL; mp = mp->next)
	{
		path = XASPRINTF("path", "%s/%s_mod_%s.db", mushconf.bakhome, mushconf.mush_shortname, mp->modname);
		written = write_module(path, mp->db_write_flatfile, &files, &count, &cap) && written;
		XFREE(path);
	}

	path = XASPRINTF("path", "%s/%s.FLAT", mushconf.bakhome, mushconf.db_file);
	log_write(LOG_ALWAYS, "DMP", "DUMP", "Writing db: %s", path);
	pcache_sync();
	db_sync_attributes();
	fp = tf_fopen(path, O_WRONLY | O_CREAT | O_TRUNC);

	if (fp != NULL)
	{
		files = add_array_with_cap(files, path, &count, &cap);
		db_write_flatfile(fp, F_TINYMUSH4, UNLOAD_VERSION | UNLOAD_OUTFLAGS);
		written = close_flatfile(fp) && written;
	}
	else
	{
		written = false;
	}

	/* They name the flatfile of the game, so they are written after it */
	for (MODULE *mp = mushstate.modules_list; mp != NULL; mp = mp->next)
	{
		if (mp->dump_database)
		{
			char *flat = db_module_flat_write(mp, path);

			if (flat)
			{
				files = add_array_with_cap(files, flat, &count, &cap);
				XFREE(flat);
			}
			else
			{
				written = false;
			}
		}
	}

	/* A module can have another file. Without it, the rest is still a good backup */
	for (MODULE *mp = mushstate.modules_list; mp != NULL; mp = mp->next)
	{
		char *(*copy)(const char *, bool *) = (char *(*)(const char *, bool *))dlsym_format(mp->handle, "mod_%s_%s", mp->modname, "backup");
		bool failed = false;
		char *file = copy ? (*copy)(mushconf.bakhome, &failed) : NULL;

		if (file)
		{
			files = add_array_with_cap(files, file, &count, &cap);
			XFREE(file);
		}
		else if (failed)
		{
			backup_tell(backup, "COPY", "Unable to copy the database of the module %s: this backup does not have it", mp->modname);
		}
	}

	XFREE(path);
	backup->databases = add_array_with_cap(files, NULL, &count, &cap);
	return written;
}

/**
 * @brief Copy files to a directory, and forget those that cannot be copied
 *
 * @param backup	Backup
 * @param files		Files, ends with NULL
 * @param dir		Directory
 * @return true if all of them are copied
 */
static bool copy_files(const BACKUP *backup, char **files, char *dir)
{
	int kept = 0, count = count_files(files);

	for (int i = 0; i < count; i++)
	{
		if (backup_copy(files[i], dir, 0) == 0)
		{
			files[kept++] = files[i];
			continue;
		}

		backup_tell(backup, "COPY", "Unable to copy file %s", files[i]);
		XFREE(files[i]);
	}

	files[kept] = NULL;
	return kept == count;
}

/**
 * @brief Write the names of files on a line of the list of a backup
 *
 * @param fp	List
 * @param title	First word of the line
 * @param files	Files, ends with NULL
 */
static void write_names(FILE *fp, const char *title, char **files)
{
	fprintf(fp, "%s\t", title);

	for (int i = 0; files[i] != NULL; i++)
	{
		fprintf(fp, "%s%s", i ? " " : "", basename(files[i]));
	}

	fputc('\n', fp);
}

/** @brief Describe the server and the game, to know later what is in an old archive */
static void write_server(FILE *fp)
{
	char date[SBUF_SIZE] = "";
	time_t now = time(NULL);
	struct utsname os = {0};
	char *name = XSTRDUP(mushconf.mush_name, "name");

	for (char *c = name; *c; c++)
	{
		*c = ((unsigned char)*c < ' ') ? ' ' : *c;
	}

	strftime(date, sizeof(date), "%Y-%m-%d %H:%M:%S %z", localtime(&now));
	uname(&os);
	fprintf(fp, "created\t%s\ngame\t%s\nserver\t%s\nsystem\t%s %s %s\n", date, name, mushstate.version.versioninfo, os.sysname, os.release, os.machine);
#ifdef USE_LMDB
	fprintf(fp, "engine\tLMDB\n");
#else
	fprintf(fp, "engine\tGDBM\n");
#endif
	fprintf(fp, "charset\t%s\nobjects\t%d\nmodules\t", (mushconf.charset == CHARSET_UTF8) ? "utf-8" : "legacy", mushstate.db_top);

	for (MODULE *mp = mushstate.modules_list; mp != NULL; mp = mp->next)
	{
		fprintf(fp, "%s%s", mp->modname, mp->next ? " " : "");
	}

	fputc('\n', fp);
	XFREE(name);
}

/**
 * @brief Write the checksums of all the files of a backup, as the command sha256sum does
 *
 * @param backup	Backup
 * @param dir		Directory of the files
 */
static void write_checksums(const BACKUP *backup, const char *dir)
{
	char *path = XASPRINTF("path", "%s/%s", dir, CHECKSUMS), sum[SHA256_SIZE];
	struct dirent **entries = NULL;
	int count = scandir(dir, &entries, NULL, alphasort); /* Before the list exists: it is not in itself */
	FILE *fp = fopen(path, "w");
	bool written = fp != NULL && count >= 0;

	for (int i = 0; i < count; i++)
	{
		if (written && *entries[i]->d_name != '.')
		{
			char *file = XASPRINTF("file", "%s/%s", dir, entries[i]->d_name);

			written = sha256_file(file, sum) && fprintf(fp, "%s  %s\n", sum, entries[i]->d_name) > 0;
			XFREE(file);
		}

		free(entries[i]);
	}

	free(entries);

	if (fp != NULL && fclose(fp) != 0)
	{
		written = false;
	}

	if (!written)
	{
		backup_tell(backup, "SUM", "Unable to write the checksums");
	}

	XFREE(path);
}

/**
 * @brief Write the description of a backup: the server, the game, and the list of the files
 *
 * @param backup	Backup
 * @param dir		Directory of the list
 */
static void write_list(const BACKUP *backup, const char *dir)
{
	char *path = XASPRINTF("path", "%s/netmush.backup", dir);
	FILE *fp = fopen(path, "w");

	if (fp != NULL)
	{
		fprintf(fp, "version\t%d\n", BACKUP_VERSION);
		write_server(fp);
		write_names(fp, "texts", backup->texts);
		write_names(fp, "configs", backup->configs);
		write_names(fp, "databases", backup->databases);
		write_names(fp, "keys", backup->keys);
		fclose(fp);
	}

	XFREE(path);
}

/**
 * @brief Run a command, and write its output in the log
 *
 * Our handler of SIGCHLD would take the status of the command before pclose().
 *
 * @param command	Command
 * @return int		Status of the command, as given by waitpid(), or -1
 */
int backup_run(const char *command)
{
	struct sigaction dfl = {.sa_handler = SIG_DFL}, old;
	char *buff = XMALLOC(MBUF_SIZE, "buff");
	int status = -1;
	FILE *fp = NULL;

	sigemptyset(&dfl.sa_mask);
	sigaction(SIGCHLD, &dfl, &old);
	fp = popen(command, "r");

	if (fp != NULL)
	{
		while (fgets(buff, MBUF_SIZE, fp) != NULL)
		{
			buff[strcspn(buff, "\r\n")] = '\0';
			log_write(LOG_ALWAYS, "BCK", "RUN", "%s", buff);
		}

		status = pclose(fp);
	}

	sigaction(SIGCHLD, &old, NULL);
	raise(SIGCHLD); /* For the other children that ended during this time */
	XFREE(buff);
	return status;
}

/**
 * @brief Write a text as one word for the shell
 *
 * @param text Text
 * @return The same text between quotes, to free with XFREE()
 */
static char *shell_word(const char *text)
{
	char *word = XMALLOC(strlen(text) * 4 + 3, "word");
	char *end = word;

	*end++ = '\'';

	for (; *text; text++)
	{
		if (*text == '\'')
		{
			*end++ = '\'';
			*end++ = '\\';
			*end++ = '\'';
		}

		*end++ = *text;
	}

	*end++ = '\'';
	*end = '\0';
	return word;
}

/**
 * @brief Run the external command that packs the current directory
 *
 * @param backup Backup
 * @return true if it succeeds
 */
static bool pack_files(const BACKUP *backup)
{
	char *ts = mktimestamp();
	char *archive = XASPRINTF("archive", "%s/%s_%s.%s", mushconf.bakhome, mushconf.mush_shortname, ts, mushconf.backup_ext);
	char *word = shell_word(archive);
	char *command = XASPRINTF("command", "%s %s %s * 2>&1", mushconf.backup_exec, mushconf.backup_compress, word);
	int status = 0;

	backup_tell(backup, "RUN", "Executing external command %s", command);
	status = backup_run(command);

	if (status == -1)
	{
		backup_tell(backup, "RUN", "Unable to run external command");
	}
	else if (WIFSIGNALED(status))
	{
		backup_tell(backup, "RUN", "External command terminated by signal %d", WTERMSIG(status));
	}
	else if (WEXITSTATUS(status) != 0)
	{
		backup_tell(backup, "RUN", "External command failed with exit code %d. Do not trust %s", WEXITSTATUS(status), archive);
	}
	else
	{
		backup_tell(backup, "RUN", "External command done");
	}

	XFREE(ts);
	XFREE(archive);
	XFREE(word);
	XFREE(command);
	return status == 0;
}

/**
 * @brief Pack a directory in an archive
 *
 * @param backup	Backup
 * @param dir		Directory
 * @return true if the archive is complete
 */
static bool pack_directory(const BACKUP *backup, const char *dir)
{
	char *cwd = getcwd(NULL, 0);
	bool packed = false;

	if ((cwd == NULL) || (chdir(dir) == -1))
	{
		backup_tell(backup, "SETCD", "Unable to set the working directory (%s)", dir);
	}
	else
	{
		packed = pack_files(backup);

		if (chdir(cwd) == -1)
		{
			backup_tell(backup, "SETCD", "Unable to restore the working directory");
		}
	}

	free(cwd);
	return packed;
}

/**
 * @brief Remove a file from a directory
 *
 * @param backup	Backup
 * @param dir		Directory
 * @param name		Name of the file
 */
static void remove_file(const BACKUP *backup, const char *dir, const char *name)
{
	char *path = XASPRINTF("path", "%s/%s", dir, name);

	if (unlink(path) == -1)
	{
		backup_tell(backup, "UNLK", "Unable to remove file %s", path);
	}

	XFREE(path);
}

/**
 * @brief Remove the directory where the files of a backup were copied
 *
 * @param backup	Backup
 * @param dir		Directory
 */
static void remove_copies(const BACKUP *backup, const char *dir)
{
	char **lists[] = {backup->texts, backup->configs, backup->databases, backup->keys};

	for (size_t i = 0; i < sizeof(lists) / sizeof(lists[0]); i++)
	{
		for (int j = 0; lists[i][j] != NULL; j++)
		{
			remove_file(backup, dir, basename(lists[i][j]));
		}
	}

	remove_file(backup, dir, "netmush.backup");
	remove_file(backup, dir, CHECKSUMS);

	if (rmdir(dir) == -1)
	{
		backup_tell(backup, "RMDIR", "Unable to remove directory %s", dir);
	}
}

/**
 * @brief Copy the files of a backup to a new directory, and pack it
 *
 * @param backup Backup
 * @return true if the archive is complete
 */
static bool make_archive(const BACKUP *backup)
{
	char *dir = XASPRINTF("dir", "%s/backup.XXXXXX", mushconf.bakhome);
	bool packed = false;

	if (mkdtemp(dir) == NULL)
	{
		backup_tell(backup, "MKDIR", "Unable to create temp directory");
		XFREE(dir);
		return false;
	}

	backup_tell(backup, "INFO", "Creating backup set");
	copy_files(backup, backup->texts, dir);
	copy_files(backup, backup->configs, dir);
	copy_files(backup, backup->keys, dir);

	/* A backup without the databases is useless */
	packed = copy_files(backup, backup->databases, dir);
	write_list(backup, dir);
	write_checksums(backup, dir);
	packed = packed && pack_directory(backup, dir);

	backup_tell(backup, "INFO", "Cleaning up");
	remove_copies(backup, dir);
	XFREE(dir);

	if (!packed)
	{
		backup_tell(backup, "INFO", "There is no complete archive. The flatfiles are in %s", mushconf.bakhome);
		return false;
	}

	/* Without an archive, they are the only backup */
	for (int i = 0; backup->databases[i] != NULL; i++)
	{
		unlink(backup->databases[i]);
	}

	return true;
}

/**
 * @brief Tell how many files a backup has
 *
 * @param backup Backup
 */
static void tell_counts(const BACKUP *backup)
{
	int texts = count_files(backup->texts), configs = count_files(backup->configs), databases = count_files(backup->databases);

	log_write(LOG_ALWAYS, "BCK", "INFO", "Found %d text files to backup", texts);
	log_write(LOG_ALWAYS, "BCK", "INFO", "Found %d config files to backup", configs);
	log_write(LOG_ALWAYS, "BCK", "INFO", "Found %d db files to backup", databases);

	if (backup->player != NOTHING)
	{
		notify_check(backup->player, backup->player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Found, %d text files, %d config files and %d db files to backup", texts, configs, databases);
	}
}

/**
 * @brief Make an archive of the texts, the configuration and the databases
 *
 * @param player	Player who asked for it, or NOTHING
 * @param cause		Not used
 * @param key		Not used
 * @return int		0, or -1 if there is no complete archive
 */
int backup_mush(dbref player, dbref cause, int key)
{
	BACKUP backup = {.player = player};
	bool done = false;

	backup_announce(&backup, "Backup in progress. Game may freeze for a few minutes.");
	backup_tell(&backup, "INFO", "Getting list of files to backup");
	backup.texts = list_texts();
	backup.configs = list_configs();
	backup.keys = list_keys();
	backup_tell(&backup, "INFO", "Making sure flatfiles are up to date");
	done = write_databases(&backup);

	if (!done)
	{
		backup_tell(&backup, "INFO", "Unable to write the flatfiles in %s", mushconf.bakhome);
	}

	tell_counts(&backup);
	done = done && make_archive(&backup);
	free_files(backup.texts);
	free_files(backup.configs);
	free_files(backup.databases);
	free_files(backup.keys);
	log_write(LOG_ALWAYS, "BCK", "INFO", done ? "Backup done" : "Backup failed");
	backup_announce(&backup, done ? "Backup finished." : "Backup failed.");
	run_event(player, done ? "BACKUP`COMPLETE" : "BACKUP`ERROR", "%s", done ? "Backup finished." : "Backup failed.");
	return done ? 0 : -1;
}

/**
 * @brief Copy a file
 *
 * @param src  File
 * @param dst  Its copy
 * @param flag 1 to delete the first file
 * @return 0 if it worked
 */
int copy_file(char *src, char *dst, int flag)
{
	FILE *fsrc, *fdst;
	size_t size;
	bool copied = true;
	char *buff;
	/*
	 * Rename could work, but only within the same filesystem.
	 * It's slower but safer. If flag is set, delete src (move file)
	 */
	buff = XMALLOC(LBUF_SIZE, "buff");

	if ((fsrc = fopen(src, "r")) == NULL)
	{
		XFREE(buff);
		return (-1);
	}

	unlink(dst);

	if ((fdst = fopen(dst, "w")) == NULL)
	{
		fclose(fsrc);
		XFREE(buff);
		return (-1);
	}

	while (copied && ((size = fread(buff, sizeof(char), LBUF_SIZE, fsrc)) > 0))
	{
		copied = fwrite(buff, sizeof(char), size, fdst) == size;
	}

	copied = copied && !ferror(fsrc);
	fclose(fsrc);

	/* The last write is done here: the disk can be full */
	if (fclose(fdst) != 0)
	{
		copied = false;
	}

	XFREE(buff);

	if (!copied)
	{
		unlink(dst);
		return (-1);
	}

	if (flag)
	{
		unlink(src);
	}

	return (0);
}

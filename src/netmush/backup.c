/**
 * @file backup.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Backups of the game, and copies of files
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
#include <libgen.h>
#include <limits.h>
#include <string.h>
#include <fcntl.h>
#include <signal.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/wait.h>

/*
 * ----------------------------------------------------------------------
 * Miscellaneous startup/stop routines.
 */

char **add_array_with_cap(char **b, char *s, int *i, int *cap)
{
	int capacity = (cap ? *cap : 0);
	int new_capacity;

	/* Growth strategy: allocate in chunks to avoid O(n²) reallocations */
	if (*i >= capacity)
	{
		new_capacity = (capacity == 0) ? 16 : capacity * 2;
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

char **add_array(char **b, char *s, int *i)
{
	return add_array_with_cap(b, s, i, NULL);
}

int backup_copy(char *src, char *dst, int flag)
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

char *mktimestamp(void)
{
	struct tm t;
	time_t ts;
	ts = time(NULL);
	localtime_r(&ts, &t);
	return XASPRINTF("buff", "%04d%02d%02d-%02d%02d%02d", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec);
}

void do_backup_mush(dbref player, dbref cause, int key)
{
	backup_mush(player, cause, key);
}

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
		backup_mush(NOTHING, NOTHING, 0);
		_exit(EXIT_SUCCESS);
	}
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
 * @brief Run a command, and write its output in the log
 *
 * Our handler of SIGCHLD would take the status of the command before pclose().
 *
 * @param command	Command
 * @return int		Status of the command, as given by waitpid(), or -1
 */
static int run_command(const char *command)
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
 * @brief Copy files to a directory, and forget those that cannot be copied
 *
 * @param player	Player to tell about them, or NOTHING
 * @param files		Files, ends with NULL
 * @param dir		Directory
 * @return int		Number of files that could not be copied
 */
static int copy_files(dbref player, char **files, char *dir)
{
	int kept = 0, lost = 0;

	for (int i = 0; files[i] != NULL; i++)
	{
		if (backup_copy(files[i], dir, 0) == 0)
		{
			files[kept++] = files[i];
			continue;
		}

		log_write(LOG_ALWAYS, "BCK", "COPY", "Unable to copy file %s", files[i]);

		if (player != NOTHING)
		{
			notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Unable to copy file %s", files[i]);
		}

		XFREE(files[i]);
		lost++;
	}

	files[kept] = NULL;
	return lost;
}

int backup_mush(dbref player, dbref cause, int key)
{
	int i, txt_n = 0, cnf_n = 0, dbf_n = 0;
	int txt_cap = 0, cnf_cap = 0, dbf_cap = 0;
	char **txt = NULL, **cnf = NULL, **dbf = NULL;
	char *tmpdir, *s, *cwd, *ts, *archive;
	int status = 0;
	bool failed = false;
	char *s1 = XMALLOC(MBUF_SIZE, "s1");
	FILE *fp = NULL;
	MODULE *mp;

	if (player != NOTHING)
	{
		raw_broadcast(0, "GAME: Backup in progress. Game may freeze for a few minutes.");
	}

	log_write(LOG_ALWAYS, "BCK", "INFO", "Getting list of files to backup");

	if (player != NOTHING)
	{
		notify(player, "Getting list of files to backup");
	}

	/*
	 * First, get a list of all our text files
	 */

	for (i = 0; i < mushstate.helpfiles; i++)
	{
		XSNPRINTF(s1, MBUF_SIZE, "%s.txt", mushstate.hfiletab[i]);
		txt = add_array_with_cap(txt, s1, &txt_n, &txt_cap);
	}

	txt = add_array_with_cap(txt, mushconf.guest_file, &txt_n, &txt_cap);
	txt = add_array_with_cap(txt, mushconf.conn_file, &txt_n, &txt_cap);
	txt = add_array_with_cap(txt, mushconf.creg_file, &txt_n, &txt_cap);
	txt = add_array_with_cap(txt, mushconf.regf_file, &txt_n, &txt_cap);
	txt = add_array_with_cap(txt, mushconf.motd_file, &txt_n, &txt_cap);
	txt = add_array_with_cap(txt, mushconf.wizmotd_file, &txt_n, &txt_cap);
	txt = add_array_with_cap(txt, mushconf.quit_file, &txt_n, &txt_cap);
	txt = add_array_with_cap(txt, mushconf.down_file, &txt_n, &txt_cap);
	txt = add_array_with_cap(txt, mushconf.full_file, &txt_n, &txt_cap);
	txt = add_array_with_cap(txt, mushconf.site_file, &txt_n, &txt_cap);
	txt = add_array_with_cap(txt, mushconf.crea_file, &txt_n, &txt_cap);

	if (mushconf.have_pueblo == 1)
	{
		txt = add_array_with_cap(txt, mushconf.htmlconn_file, &txt_n, &txt_cap);
	}

	/*
	 * Next, get a list of all our config files
	 */
	for (i = 0; i < mushstate.configfiles; i++)
	{
		cnf = add_array_with_cap(cnf, mushstate.cfiletab[i], &cnf_n, &cnf_cap);
	}

	log_write(LOG_ALWAYS, "BCK", "INFO", "Making sure flatfiles are up to date");

	if (player != NOTHING)
	{
		notify(player, "Making sure flatfiles are up to date");
	}

	/*
	 * Next. get a list of all our module files
	 */

	for (mp = mushstate.modules_list; mp != NULL; mp = mp->next)
	{
		s = XASPRINTF("s", "%s/%s_mod_%s.db", mushconf.bakhome, mushconf.mush_shortname, mp->modname);

		if (mp->db_write_flatfile)
		{
			fp = db_module_flatfile(s, 1);

			if (fp)
			{
				dbf = add_array_with_cap(dbf, s, &dbf_n, &dbf_cap);
				(*(mp->db_write_flatfile))(fp);
				failed |= !close_flatfile(fp);
			}
			else
			{
				failed = true;
			}
		}

		if (mp->dump_database)
		{
			fp = db_module_flatfile(s, 1);

			if (fp)
			{
				dbf = add_array_with_cap(dbf, s, &dbf_n, &dbf_cap);
				(*(mp->dump_database))(fp);
				failed |= !close_flatfile(fp);
			}
			else
			{
				failed = true;
			}
		}

		XFREE(s);
	}

	/* Finally Dump our flatfile */
	s = XASPRINTF("s", "%s/%s.FLAT", mushconf.bakhome, mushconf.db_file);
	log_write(LOG_ALWAYS, "DMP", "DUMP", "Writing db: %s", s);
	pcache_sync();
	db_sync_attributes();
	fp = tf_fopen(s, O_WRONLY | O_CREAT | O_TRUNC);

	if (fp != NULL)
	{
		dbf = add_array_with_cap(dbf, s, &dbf_n, &dbf_cap);
		db_write_flatfile(fp, F_TINYMUSH, UNLOAD_VERSION | UNLOAD_OUTFLAGS);
		failed |= !close_flatfile(fp);
	}
	else
	{
		failed = true;
	}

	XFREE(s);

	if (failed)
	{
		log_write(LOG_ALWAYS, "BCK", "INFO", "Unable to write the flatfiles in %s", mushconf.bakhome);

		if (player != NOTHING)
		{
			notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Unable to write the flatfiles in %s", mushconf.bakhome);
		}
	}

	/*
	 * End our argument list
	 */
	txt = add_array_with_cap(txt, NULL, &txt_n, &txt_cap);
	cnf = add_array_with_cap(cnf, NULL, &cnf_n, &cnf_cap);
	dbf = add_array_with_cap(dbf, NULL, &dbf_n, &dbf_cap);
	log_write(LOG_ALWAYS, "BCK", "INFO", "Found %d text files to backup", txt_n - 1);
	log_write(LOG_ALWAYS, "BCK", "INFO", "Found %d config files to backup", cnf_n - 1);
	log_write(LOG_ALWAYS, "BCK", "INFO", "Found %d db files to backup", dbf_n - 1);

	if (player != NOTHING)
	{
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Found, %d text files, %d config files and %d db files to backup", txt_n - 1, cnf_n - 1, dbf_n - 1);
	}

	/* We have everything we need to backup, create a temp directory */
	tmpdir = XASPRINTF("tmpdir", "%s/backup.XXXXXX", mushconf.bakhome);

	if (failed || (mkdtemp(tmpdir)) == NULL)
	{
		if (!failed)
		{
			log_write(LOG_ALWAYS, "BCK", "MKDIR", "Unable to create temp directory");

			if (player != NOTHING)
			{
				notify(player, "Unable to create temp directory");
			}
		}

		log_write(LOG_ALWAYS, "BCK", "INFO", "Backup failed");

		if (player != NOTHING)
		{
			raw_broadcast(0, "GAME: Backup failed.");
		}

		XFREE(tmpdir);
		XFREE(s1);

		for (i = 0; txt[i] != NULL; i++)
		{
			XFREE(txt[i]);
		}

		for (i = 0; cnf[i] != NULL; i++)
		{
			XFREE(cnf[i]);
		}

		for (i = 0; dbf[i] != NULL; i++)
		{
			XFREE(dbf[i]);
		}

		XFREE(txt);
		XFREE(cnf);
		XFREE(dbf);
		return (-1);
	}

	log_write(LOG_ALWAYS, "BCK", "INFO", "Creating backup set");

	if (player != NOTHING)
	{
		notify(player, "Creating backup set");
	}

	/* Copy files to our backup directory */

	copy_files(player, txt, tmpdir);
	copy_files(player, cnf, tmpdir);

	/* A backup without the databases is useless */
	failed = copy_files(player, dbf, tmpdir) > 0;

	/* Create our backup config file */
	s = XASPRINTF("s", "%s/netmush.backup", tmpdir);

	if ((fp = fopen(s, "w")) != NULL)
	{
		fprintf(fp, "version\t%d\n", BACKUP_VERSION);
		fprintf(fp, "texts\t");

		for (i = 0; txt[i] != NULL; i++)
		{
			if (txt[i + 1] != NULL)
			{
				fprintf(fp, "%s ", basename(txt[i]));
			}
			else
			{
				fprintf(fp, "%s", basename(txt[i]));
			}
		}

		fprintf(fp, "\nconfigs\t");

		for (i = 0; cnf[i] != NULL; i++)
		{
			if (cnf[i + 1] != NULL)
			{
				fprintf(fp, "%s ", basename(cnf[i]));
			}
			else
			{
				fprintf(fp, "%s", basename(cnf[i]));
			}
		}

		fprintf(fp, "\ndatabases\t");

		for (i = 0; dbf[i] != NULL; i++)
		{
			if (dbf[i + 1] != NULL)
			{
				fprintf(fp, "%s ", basename(dbf[i]));
			}
			else
			{
				fprintf(fp, "%s", basename(dbf[i]));
			}
		}

		fprintf(fp, "\n");
		fclose(fp);
	}

	XFREE(s);
	/* Call our external utility to pack everything together */
	ts = mktimestamp();
	archive = XASPRINTF("archive", "%s/%s_%s.%s", mushconf.bakhome, mushconf.mush_shortname, ts, mushconf.backup_ext);
	s = XASPRINTF("s", "%s %s %s * 2>&1", mushconf.backup_exec, mushconf.backup_compress, archive);
	XFREE(ts);
	cwd = failed ? NULL : getcwd(NULL, 0);

	if (failed)
	{
		/* The files that could not be copied are already named */
	}
	else if ((cwd == NULL) || (chdir(tmpdir) == -1))
	{
		failed = true;
		log_write(LOG_ALWAYS, "BCK", "SETCD", "Unable to set the working directory (%s)", tmpdir);

		if (player != NOTHING)
		{
			notify(player, "Unable to set the working directory");
		}
	}
	else
	{
		log_write(LOG_ALWAYS, "BCK", "RUN", "Executing external command %s", s);

		if (player != NOTHING)
		{
			notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Executing external command %s", s);
		}

		status = run_command(s);
		XFREE(s);

		if (status == -1)
		{
			s = XASPRINTF("s", "Unable to run external command");
		}
		else if (WIFSIGNALED(status))
		{
			s = XASPRINTF("s", "External command terminated by signal %d", WTERMSIG(status));
		}
		else if (WEXITSTATUS(status) != 0)
		{
			s = XASPRINTF("s", "External command failed with exit code %d. Do not trust %s", WEXITSTATUS(status), archive);
		}
		else
		{
			s = XASPRINTF("s", "External command done");
		}

		failed = status != 0;
		log_write(LOG_ALWAYS, "BCK", "RUN", "%s", s);

		if (player != NOTHING)
		{
			notify(player, s);
		}

		if (chdir(cwd) == -1)
		{
			log_write(LOG_ALWAYS, "BCK", "SETCD", "Unable to restore the working directory");

			if (player != NOTHING)
			{
				notify(player, "Unable to restore the working directory");
			}
		}
	}

	free(cwd);
	XFREE(archive);
	XFREE(s);
	/* Cleanup */
	log_write(LOG_ALWAYS, "BCK", "INFO", "Cleaning up");

	if (player != NOTHING)
	{
		notify(player, "Cleaning up");
	}

	for (i = 0; txt[i] != NULL; i++)
	{
		s = XASPRINTF("s", "%s/%s", tmpdir, basename(txt[i]));

		if (unlink(s) == -1)
		{
			log_write(LOG_ALWAYS, "BCK", "UNLK", "Unable to remove file %s", s);

			if (player != NOTHING)
			{
				notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Unable to remove file %s", s);
			}
		}

		XFREE(txt[i]);
		XFREE(s);
	}

	XFREE(txt);

	for (i = 0; cnf[i] != NULL; i++)
	{
		s = XASPRINTF("s", "%s/%s", tmpdir, basename(cnf[i]));

		if (unlink(s) == -1)
		{
			log_write(LOG_ALWAYS, "BCK", "UNLK", "Unable to remove file %s", s);

			if (player != NOTHING)
			{
				notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Unable to remove file %s", s);
			}
		}

		XFREE(cnf[i]);
		XFREE(s);
	}

	XFREE(cnf);

	for (i = 0; dbf[i] != NULL; i++)
	{
		s = XASPRINTF("s", "%s/%s", tmpdir, basename(dbf[i]));

		if (unlink(s) == -1)
		{
			log_write(LOG_ALWAYS, "BCK", "UNLK", "Unable to remove file %s", s);

			if (player != NOTHING)
			{
				notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Unable to remove file %s", s);
			}
		}

		/* Without an archive, the flatfiles are the only backup: keep them */
		if (!failed)
		{
			unlink(dbf[i]);
		}

		XFREE(dbf[i]);
		XFREE(s);
	}

	XFREE(dbf);
	s = XASPRINTF("s", "%s/netmush.backup", tmpdir);

	if (unlink(s) == -1)
	{
		log_write(LOG_ALWAYS, "BCK", "UNLK", "Unable to remove file %s", s);

		if (player != NOTHING)
		{
			notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Unable to remove file %s", s);
		}
	}

	XFREE(s);

	if (rmdir(tmpdir) == -1)
	{
		log_write(LOG_ALWAYS, "BCK", "RMDIR", "Unable to remove directory %s", tmpdir);

		if (player != NOTHING)
		{
			notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Unable to remove directory %s", tmpdir);
		}
	}

	XFREE(tmpdir);
	XFREE(s1);

	if (failed)
	{
		log_write(LOG_ALWAYS, "BCK", "INFO", "Backup failed. The flatfiles are in %s", mushconf.bakhome);

		if (player != NOTHING)
		{
			notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "There is no complete archive. The flatfiles are in %s", mushconf.bakhome);
			raw_broadcast(0, "GAME: Backup failed.");
		}

		return -1;
	}

	log_write(LOG_ALWAYS, "BCK", "INFO", "Backup done");

	if (player != NOTHING)
	{
		raw_broadcast(0, "GAME: Backup finished.");
	}

	return 0;
}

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

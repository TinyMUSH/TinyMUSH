/**
 * @file core_main.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Server startup and shutdown, command line, and process files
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
#include "db_storage.h"

#include <ctype.h>
#include <errno.h>
#include <getopt.h>
#include <libgen.h>
#include <string.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/resource.h>
#include <signal.h>
#include <termios.h>
#include <limits.h>
#ifdef __APPLE__
#include <libproc.h>
#endif

static void init_rlimit(void);

extern LOGFILETAB logfds_table[];

#ifdef NEED_EMPTY_LTPLSYM
const lt_dlsymlist lt_preloaded_symbols[] = {{0, (lt_ptr_t)0}};
#endif

/**
 * @brief Does this process work in the directory of this game?
 *
 * After a crash or a power failure, another program can have the number written in the file, even the server
 * of another game. When the system does not tell, the answer is yes: two servers must never share a database.
 */
static bool works_here(pid_t pid)
{
	struct stat here, there;
	char path[PATH_MAX];

#ifdef __APPLE__
	struct proc_vnodepathinfo info;

	if (proc_pidinfo(pid, PROC_PIDVNODEPATHINFO, 0, &info, sizeof(info)) != (int)sizeof(info))
	{
		return true;
	}

	snprintf(path, sizeof(path), "%s", info.pvi_cdir.vip_path);
#else
	snprintf(path, sizeof(path), "/proc/%ld/cwd", (long)pid);
#endif

	return stat(mushconf.game_home, &here) != 0 || stat(path, &there) != 0 || (here.st_dev == there.st_dev && here.st_ino == there.st_ino);
}

/** @brief Number of the process of this game if it already runs, 0 otherwise */
static pid_t isrunning(char *pidfile)
{
	FILE *fp;
	pid_t pid = 0;
	char *buff = XMALLOC(MBUF_SIZE, "buff");

	if (mushstate.restarting)
	{
		XFREE(buff);
		return 0;
	}

	fp = fopen(pidfile, "r");

	if (fp == NULL)
	{
		XFREE(buff);
		return 0;
	}

	if (fgets(buff, MBUF_SIZE, fp) == NULL)
	{
		fclose(fp);
		XFREE(buff);
		return 0;
	}

	fclose(fp);
	pid = (pid_t)strtol(buff, (char **)NULL, 10);
	if (pid > 0 && kill(pid, 0) == 0 && works_here(pid))
	{
		XFREE(buff);
		return pid;
	}

	XFREE(buff);
	return 0;
}

/** @brief Tell if a file exists */
static int fileexist(char *file)
{
	int fp;
	fp = open(file, O_RDONLY);

	if (fp < 0)
	{
		return (0);
	}

	close(fp);
	return (1);
}

/**
 * @brief Tell if a file is a flatfile, complete and not damaged
 */
static bool complete_flatfile(const char *path)
{
	FILE *f = fopen(path, "r");
	bool complete = f && db_flatfile_complete(f);

	if (f)
	{
		fclose(f);
	}

	return complete;
}

/**
 * @brief Load the flatfile that the server wrote when it was killed or when it crashed, if it is complete and newer
 * than the database, then rename it with a date
 *
 * @param flag HANDLE_FLAT_KILL or HANDLE_FLAT_CRASH
 */
static void handlestartupflatfiles(int flag)
{
	char *db, *flat, *db_bak, *flat_bak;
	char *ts;
	int i;
	struct stat sb1, sb2;
	ts = mktimestamp();

	db = XASPRINTF("db", "%s/%s", mushconf.dbhome, mushconf.db_file);
	flat = XASPRINTF("flat", "%s/%s.%s", mushconf.bakhome, mushconf.db_file, (flag == HANDLE_FLAT_CRASH ? "CRASH" : "KILLED"));
	db_bak = XASPRINTF("db_bak", "%s/%s.%s", mushconf.bakhome, mushconf.db_file, ts);
	flat_bak = XASPRINTF("flat_bak", "%s/%s.%s.%s", mushconf.bakhome, mushconf.db_file, (flag == HANDLE_FLAT_CRASH ? "CRASH" : "KILLED"), ts);
	XFREE(ts);
	i = open(flat, O_RDONLY);

	if (i > 0)
	{
		fstat(i, &sb1);
		close(i);
		
		/* Check for LMDB directory first, then GDBM file */
		/* The date of the directory does not change when the database is written */
		char *db_lmdb = XASPRINTF("db_lmdb", "%s.lmdb/data.mdb", db);
		bool db_exists = (stat(db_lmdb, &sb2) == 0 || stat(db, &sb2) == 0);
		XFREE(db_lmdb);
		
		if (!db_exists)
		{
			/* No database exists - initialize sb2 with epoch time for comparison */
			sb2.st_mtime = 0;
			log_write(LOG_ALWAYS, "INI", "LOAD", "No database exists, flatfile %s will be loaded if valid", flat);
		}

		if (complete_flatfile(flat))
		{
			log_write(LOG_ALWAYS, "INI", "LOAD", "A non-corrupt %s file is present.", (flag == HANDLE_FLAT_CRASH ? "CRASH" : "KILL"));

			if (difftime(sb1.st_mtime, sb2.st_mtime) >= (double)0)
			{
				log_write(LOG_ALWAYS, "INI", "LOAD", "The %s file is newer than your current database.", (flag == HANDLE_FLAT_CRASH ? "CRASH" : "KILL"));

				if (copy_file(db, db_bak, 1) != 0)
				{
					log_write(LOG_ALWAYS, "INI", "LOAD", "Unable to archive previous db to : %s", db_bak);
				}

			recover_flatfile(flat);

				log_write(LOG_ALWAYS, "INI", "LOAD", "Recovery successful");
				
				/* Rename the processed KILL/CRASH file with timestamp to avoid reuse */
				if (copy_file(flat, flat_bak, 1) == 0)
				{
					log_write(LOG_ALWAYS, "INI", "LOAD", "Processed %s file archived as : %s", (flag == HANDLE_FLAT_CRASH ? "CRASH" : "KILL"), flat_bak);
				}
				else
				{
					log_write(LOG_ALWAYS, "INI", "LOAD", "Unable to archive processed %s file", (flag == HANDLE_FLAT_CRASH ? "CRASH" : "KILL"));
				}
			}
			else
			{
				log_write(LOG_ALWAYS, "INI", "LOAD", "The %s file is older than your current database.", (flag == HANDLE_FLAT_CRASH ? "CRASH" : "KILL"));

				if (copy_file(flat, flat_bak, 1) == 0)
				{
					log_write(LOG_ALWAYS, "INI", "LOAD", "Older %s file archived as : %s", (flag == HANDLE_FLAT_CRASH ? "CRASH" : "KILL"), flat_bak);
				}
				else
				{
					log_write(LOG_ALWAYS, "INI", "LOAD", "Unable to archive %s file as : %s", (flag == HANDLE_FLAT_CRASH ? "CRASH" : "KILL"), flat_bak);
				}
			}
		}
		else
		{
			log_write(LOG_ALWAYS, "INI", "LOAD", "A corrupt %s file is present.", (flag == HANDLE_FLAT_CRASH ? "CRASH" : "KILL"));

			if (!copy_file(flat, flat_bak, 1))
			{
				log_write(LOG_ALWAYS, "INI", "LOAD", "Archived as : %s, using previous db to load", flat_bak);
			}
			else
			{
				log_write(LOG_ALWAYS, "INI", "LOAD", "Unable to archive %s file, using previous db to load", (flag == HANDLE_FLAT_CRASH ? "CRASH" : "KILL"));
			}
		}
	}

	XFREE(db);
	XFREE(flat);
	XFREE(db_bak);
	XFREE(flat_bak);
}

/** @brief Hashtable resize */
void do_hashresize(dbref player, dbref cause, int key)
{
	MODULE *mp;
	MODHASHES *m_htab, *hp;
	MODHASHES *m_ntab, *np;
	char *s;
	hashresize(&mushstate.command_htab, 512);
	hashresize(&mushstate.player_htab, 16);
	hashresize(&mushstate.nref_htab, 8);
	hashresize(&mushstate.vattr_name_htab, 256);
	nhashresize(&mushstate.qpid_htab, 256);
	nhashresize(&mushstate.fwdlist_htab, 8);
	nhashresize(&mushstate.propdir_htab, 8);
	nhashresize(&mushstate.redir_htab, 8);
	hashresize(&mushstate.ufunc_htab, 8);
	hashresize(&mushstate.structs_htab, (mushstate.max_structs < 16) ? 16 : mushstate.max_structs);
	hashresize(&mushstate.cdefs_htab, (mushstate.max_cdefs < 16) ? 16 : mushstate.max_cdefs);
	hashresize(&mushstate.instance_htab, (mushstate.max_instance < 16) ? 16 : mushstate.max_instance);
	hashresize(&mushstate.instdata_htab, (mushstate.max_instdata < 16) ? 16 : mushstate.max_instdata);
	nhashresize(&mushstate.objstack_htab, (mushstate.max_stacks < 16) ? 16 : mushstate.max_stacks);
	nhashresize(&mushstate.objgrid_htab, 16);
	hashresize(&mushstate.vars_htab, (mushstate.max_vars < 16) ? 16 : mushstate.max_vars);
	hashresize(&mushstate.api_func_htab, 8);
	s = XMALLOC(MBUF_SIZE, "s");

	for (mp = mushstate.modules_list; mp != NULL; mp = mp->next)
	{
		XSNPRINTF(s, MBUF_SIZE, "mod_%s_%s", mp->modname, "hashtable");
		m_htab = (MODHASHES *)dlsym(mp->handle, s);

		if (m_htab)
		{
			for (hp = m_htab; hp->tabname != NULL; hp++)
			{
				hashresize(hp->htab, hp->min_size);
			}
		}

		XSNPRINTF(s, MBUF_SIZE, "mod_%s_%s", mp->modname, "nhashtable");
		m_ntab = (MODHASHES *)dlsym(mp->handle, s);

		if (m_ntab)
		{
			for (np = m_ntab; np->tabname != NULL; np++)
			{
				nhashresize(np->htab, np->min_size);
			}
		}
	}

	XFREE(s);

	if (!mushstate.restarting)
	{
		notify(player, "Resized.");
	}
}

/**
 * @brief Reporting of CPU information
 *
 * @param player     Who does it
 * @param yes_screen Show it to the player
 * @param yes_log    Write it in the log
 * @param yes_clear  Start again from zero
 */
static void report_timecheck(dbref player, int yes_screen, int yes_log, int yes_clear)
{
	int thing, obj_counted;
	long used_msecs, total_msecs;
	struct timeval obj_time;
	char *pname;

	if (mushconf.lag_check_clk)
	{
		pname = log_getname(player);

		if (!(yes_log && (LOG_TIMEUSE & mushconf.log_options) != 0))
		{
			yes_log = 0;
			log_write(LOG_ALWAYS, "WIZ", "TIMECHECK", "%s checks object time use over %d seconds\n", pname, (int)(time(NULL) - mushstate.cpu_count_from));
		}
		else
		{
			log_write(LOG_ALWAYS, "OBJ", "CPU", "%s checks object time use over %d seconds\n", pname, (int)(time(NULL) - mushstate.cpu_count_from));
		}

		XFREE(pname);
		obj_counted = 0;
		total_msecs = 0;
		/*
		 * Step through the db. Care only about the ones that are nonzero.
		 * And yes, we violate several rules of good programming practice by
		 * failing to abstract our log calls. Oh well.
		 */
		for (thing = 0; thing < mushstate.db_top; thing++)
		{
			obj_time = Time_Used(thing);

			if (obj_time.tv_sec || obj_time.tv_usec)
			{
				obj_counted++;
				used_msecs = (obj_time.tv_sec * 1000) + (obj_time.tv_usec / 1000);
				total_msecs += used_msecs;

				if (yes_log)
				{
					log_write(LOG_ALWAYS, "OBJ", "CPU", "#%d\t%ld\n", thing, used_msecs);
				}

				if (yes_screen)
				{
					raw_notify(player, "#%d\t%ld", thing, used_msecs);
				}

				if (yes_clear)
				{
					obj_time.tv_usec = obj_time.tv_sec = 0;
				}
			}

			db[thing].cpu_time_used.tv_sec = obj_time.tv_sec;
			db[thing].cpu_time_used.tv_usec = obj_time.tv_usec;
		}

		if (yes_screen)
		{
			raw_notify(player, "Counted %d objects using %ld msecs over %d seconds.", obj_counted, total_msecs, (int)(time(NULL) - mushstate.cpu_count_from));
		}

		if (yes_log)
		{
			log_write(LOG_ALWAYS, "OBJ", "CPU", "Counted %d objects using %ld msecs over %d seconds.", obj_counted, total_msecs, (int)(time(NULL) - mushstate.cpu_count_from));
		}

		if (yes_clear)
		{
			mushstate.cpu_count_from = time(NULL);
		}
	}
	else
	{
		raw_notify(player, NULL, "Sorry, this command has been disabled.");
	}
}

/**
 * @brief The command \@timecheck: processor time used by each object
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    TIMECHK_*
 */
void do_timecheck(dbref player, dbref cause, int key)
{
	int yes_screen, yes_log, yes_clear;
	yes_screen = yes_log = yes_clear = 0;

	if (key == 0)
	{
		/*
		 * No switches, default to printing to screen and clearing
		 * counters
		 */
		yes_screen = 1;
		yes_clear = 1;
	}
	else
	{
		if (key & TIMECHK_RESET)
		{
			yes_clear = 1;
		}

		if (key & TIMECHK_SCREEN)
		{
			yes_screen = 1;
		}

		if (key & TIMECHK_LOG)
		{
			yes_log = 1;
		}
	}

	report_timecheck(player, yes_screen, yes_log, yes_clear);
}

/**
 * @brief Write the number of this process in a file
 *
 * @param fn File
 * @return The number, even if the file could not be written
 */
static pid_t write_pidfile(char *fn)
{
	FILE *f;
	pid_t pid;

	pid = getpid();

	if ((f = fopen(fn, "w")) != NULL)
	{
		fprintf(f, "%d\n", pid);
		fclose(f);
	}
	else
	{
		log_write(LOG_ALWAYS, "PID", "FAIL", "Failed to write pidfile %s\n", fn);
	}

	return (pid);
}

/**
 * @brief Create a temporary file and open it
 *
 * @param template Its name, which ends with `XXXXXX`: they are replaced
 * @return The file, or NULL
 */
FILE *fmkstemp(char *template)
{
	FILE *fp;
	int fd = -1;

	if ((fd = mkstemp(template)) == -1 || (fp = fdopen(fd, "w+")) == NULL)
	{
		if (fd != -1)
		{
			unlink(template);
			close(fd);
		}

		return (NULL);
	}

	return (fp);
}

/**
 * @brief Write who stopped the server, and why
 *
 * @param player  Who stopped it, or NOTHING
 * @param message Why, or NULL
 */
void write_status_file(dbref player, char *message)
{
	int fd, size;
	char *msg;
	fd = tf_open(mushconf.status_file, O_RDWR | O_CREAT | O_TRUNC);

	if (player != NOTHING)
	{
		msg = XASPRINTF("msg", "Shutdown by : %s\n", Name(Owner(player)));
	}
	else
	{
		msg = XSTRDUP("Shutdown by : System\n", "write_status_file");
	}

	size = write(fd, msg, strlen(msg));
	XFREE(msg);

	if (size < 0)
	{
		log_write(LOG_ALWAYS, "WIZ", "WRSTF", "Error while writing to status file");
	}

	if (message && *message)
	{
		msg = XASPRINTF("msg", "Status : %s\n", message);
		size = write(fd, msg, strlen(msg));
		log_write(LOG_ALWAYS, "WIZ", "WRSTF", "Shutdown status: %s", message);

		if (size < 0)
		{
			log_write(LOG_ALWAYS, "WIZ", "WRSTF", "Error while writing to status file");
		}

		XFREE(msg);
	}

	tf_close(fd);
}

/**
 * @brief The command \@shutdown
 *
 * @param player  Who types it, or NOTHING for the server itself
 * @param cause   Object that started everything
 * @param key     SHUTDN_*
 * @param message Why
 */
void do_shutdown(dbref player, dbref cause, int key, char *message)
{
	char *name;
	name = log_getname(player);

	if (key & SHUTDN_COREDUMP)
	{
		if (player != NOTHING)
		{
			raw_broadcast(0, "GAME: Aborted by %s", Name(Owner(player)));
			log_write(LOG_ALWAYS, "WIZ", "SHTDN", "Abort and coredump by %s", name);
		}

		write_status_file(player, "Abort and coredump");
		/*
		 * Don't bother to even shut down the network or dump.
		 */
		/*
		 * Die. Die now.
		 */
		abort();
	}

	if (mushstate.dumping)
	{
		notify(player, "Dumping. Please try again later.");
		XFREE(name);
		return;
	}

	do_dbck(NOTHING, NOTHING, 0); /* dump consistent state */

	if (player != NOTHING)
	{
		if (message && *message)
		{
			raw_broadcast(0, "GAME: Shutdown by %s: %s", Name(Owner(player)), message);
		}
		else
		{
			raw_broadcast(0, "GAME: Shutdown by %s", Name(Owner(player)));
		}

		log_write(LOG_ALWAYS, "WIZ", "SHTDN", "Shutdown by %s", name);
	}
	else
	{
		raw_broadcast(0, "GAME: Fatal Error: %s", message);
		log_write(LOG_ALWAYS, "WIZ", "SHTDN", "Fatal error: %s", message);
	}

	write_status_file(player, message);
	/*
	 * Force a database dump before shutdown to save all changes
	 */
	if (mushconf.dump_msg)
	{
		if (*mushconf.dump_msg)
		{
			raw_broadcast(0, "%s", mushconf.dump_msg);
		}
	}

	mushstate.epoch++;
	mushstate.dumping = 1;
	log_write(LOG_DBSAVES, "DMP", "SHTDN", "Dumping database before shutdown: %s.#%d#", mushconf.db_file, mushstate.epoch);
	dump_database_internal(DUMP_DB_NORMAL);
	mushstate.dumping = 0;

	if (mushconf.postdump_msg)
	{
		if (*mushconf.postdump_msg)
		{
			raw_broadcast(0, "%s", mushconf.postdump_msg);
		}
	}

	/*
	 * Set up for normal shutdown
	 */
	mushstate.shutdown_flag = 1;
	XFREE(name);
	return;
}

/**
 * @brief Write message to logfile
 *
 * @param player  Who does it
 * @param cause   Object that started everything
 * @param key     Switches
 * @param msgtype First code of the line, or the message
 * @param message Message
 */
void do_logwrite(dbref player, dbref cause, int key, char *msgtype, char *message)
{
	const char *mt;
	char *msg, *p, *pname;

	/*
	 * If we don't have both a msgtype and a message, make msgtype LOCAL.
	 * Otherwise, truncate msgtype to five characters and capitalize.
	 */

	if (!message || !*message)
	{
		mt = (const char *)"LOCAL";
		msg = msgtype;
	}
	else
	{
		if (strlen(msgtype) > 5)
		{
			msgtype[5] = '\0';
		}

		for (p = msgtype; *p; p++)
		{
			*p = toupper(*p);
		}

		mt = (const char *)msgtype;
		msg = message;
	}

	/*
	 * Just dump it to the log.
	 */
	pname = log_getname(player);
	log_write(LOG_LOCAL, "MSG", mt, "%s: %s", pname, msg);
	XFREE(pname);
	notify_quiet(player, "Logged.");
}

/**
 * @brief The command \@readcache: read the help and the text files again
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    Not used
 */
void do_readcache(dbref player, dbref cause, int key)
{
	helpindex_load(player);
	fcache_load(player);
	site_lists_load(player);
}

/** @brief Read the forward lists and the property directories of all the objects, and run the `Startup` attributes */
static void process_preload(void)
{
	dbref thing, parent, aowner;
	int aflags, alen, lev;
	char *tstr;
	char *tbuf = XMALLOC(SBUF_SIZE, "tbuf");
	FWDLIST *fp;
	PROPDIR *pp;
	fp = (FWDLIST *)XMALLOC(sizeof(FWDLIST), "fp");
	pp = (PROPDIR *)XMALLOC(sizeof(PROPDIR), "pp");
	tstr = XMALLOC(LBUF_SIZE, "tstr");

	for (thing = 0; thing < mushstate.db_top; thing++)
	{
		/*
		 * Ignore GOING objects
		 */
		if (Going(thing))
		{
			continue;
		}

		/*
		 * Look for a FORWARDLIST attribute. Load these before doing
		 * anything else, so startup notifications work correctly.
		 */

		if (H_Fwdlist(thing))
		{
			(void)atr_get_str(tstr, thing, A_FORWARDLIST, &aowner, &aflags, &alen);

			if (*tstr)
			{
				fp->data = NULL;
				fwdlist_load(fp, GOD, tstr);

				if (fp->count > 0)
				{
					fwdlist_set(thing, fp);
				}

				if (fp->data)
				{
					XFREE(fp->data);
				}
			}
		}

		/*
		 * Ditto for PROPDIRs
		 */

		if (H_Propdir(thing))
		{
			(void)atr_get_str(tstr, thing, A_PROPDIR, &aowner, &aflags, &alen);

			if (*tstr)
			{
				pp->data = NULL;
				propdir_load(pp, GOD, tstr);

				if (pp->count > 0)
				{
					propdir_set(thing, pp);
				}

				if (pp->data)
				{
					XFREE(pp->data);
				}
			}
		}

		cque_do_top(10);
		/*
		 * Look for STARTUP and DAILY attributes on parents.
		 */
		for (lev = 0, parent = thing; (Good_obj(parent) && (lev < mushconf.parent_nest_lim)); parent = Parent(parent), lev++)
		{
			if (H_Startup(thing))
			{
				did_it(Owner(thing), thing, A_NULL, NULL, A_NULL, NULL, A_STARTUP, 0, (char **)NULL, 0, 0);
				/*
				 * Process queue entries as we add them
				 */
				cque_do_second();
				cque_do_top(10);
				break;
			}
		}

		for (lev = 0, parent = thing; (Good_obj(parent) && (lev < mushconf.parent_nest_lim)); parent = Parent(parent), lev++)
		{
			if (Flags2(thing) & HAS_DAILY)
			{
				XSPRINTF(tbuf, "0 %d * * *", mushconf.events_daily_hour);
				call_cron(thing, thing, A_DAILY, tbuf);
				break;
			}
		}
	}
	XFREE(fp);
	XFREE(pp);
	XFREE(tstr);
	XFREE(tbuf);
}

/**
 * @brief Show the options of a program
 *
 * @param prog  Its name
 * @param which 0 for the server, or another program in the same file
 */
void usage(char *prog, int which)
{
	fprintf(stderr, "\n%s\n\n", mushstate.version.versioninfo);

	switch (which)
	{
	case 0:
		fprintf(stderr, "Usage: %s [options] [CONFIG-FILE]\n", prog);
		fprintf(stderr, "       %s --dbconvert DBM-FILE [< INPUT-FILE] [> OUTPUT-FILE]\n", prog);
#ifdef USE_GDBM
		fprintf(stderr, "       %s --recover -i INPUT-DBM -o OUTPUT-DBM\n", prog);
#endif
		fprintf(stderr, "       %s --load-flatfile FLATFILE [CONFIG-FILE]\n", prog);
		fprintf(stderr, "       %s --reset-password [CONFIG-FILE]\n\n", prog);
		fprintf(stderr, "Server Mode: When call without --dbconvert, --recover or --load-flatfile option, %s accept the following options:\n\n", prog);
		fprintf(stderr, "  CONFIG-FILE               configuration file\n");
		fprintf(stderr, "  -d, --debug               debug mode, do not fork to background\n");
		fprintf(stderr, "  -m, --mindb               delete the current databases and create a new one\n");
		fprintf(stderr, "  --load-flatfile FLATFILE  load database from a flatfile and replace current database\n");
		fprintf(stderr, "  --modules skip            do not load the flatfiles of the modules next to it\n");
		fprintf(stderr, "  --modules force           load them even if they come from another dump\n");
		fprintf(stderr, "  --reset-password          ask for a new password for God (#1), then exit. The game must be stopped\n\n");
		fprintf(stderr, "DBConvert Mode: When call with the --dbconvert option, %s accept the following options:\n\n", prog);
		usage_dbconvert();
#ifdef USE_GDBM
		fprintf(stderr, "Recover Mode: When call with the --recover option, %s accept the following options:\n\n", prog);
		usage_dbrecover();
#endif
		break;

	case 1:
		fprintf(stderr, "Usage: dbconvert [options] DBM-FILE [< INPUT-FILE] [> OUTPUT-FILE]\n");
		fprintf(stderr, "Options:\n");
		usage_dbconvert();
		break;

#ifdef USE_GDBM
	case 2:
		fprintf(stderr, "Usage: recover -i INPUT-DBM -o OUTPUT-DBM\n");
		usage_dbrecover();
		break;
#endif
	}

	fprintf(stderr, "\nDefault configuration file : %s\n\n", DEFAULT_CONFIG_FILE);
}

/**
 * @brief What the command line asks for
 */
typedef struct
{
	bool mindb;			 /*!< Replace the database with a minimal one */
	char *load_flatfile; /*!< Flatfile to load in the database, or NULL */
	bool skip_modules;	 /*!< Do not load the flatfiles of the modules */
	bool force_modules;	 /*!< Load them even if they come from another dump */
	int password_input;	 /*!< Where to read the new password of God, or -1 to run the game */
} STARTUP_OPTIONS;

/**
 * @brief Use this configuration file and its directory
 *
 * @param path Path of the file. If it does not exist, mushconf.config_file is NULL.
 */
static void set_config_file(const char *path)
{
	mushconf.config_file = realpath(path, NULL);
	char *file = XSTRDUP(mushconf.config_file, "file");
	mushconf.config_home = XSTRDUP(dirname(file), "mushconf.config_home");
	XFREE(file);
}

/**
 * @brief Find the program of the server, to run it again after a restart
 *
 * @param name First argument of the command line. Without a directory, the shell found it with PATH.
 * @return Full path, or NULL if it is not found
 */
static char *find_program(const char *name)
{
	const char *path = getenv("PATH");
	char *program = NULL;

	if (strchr(name, '/') || !path)
	{
		return realpath(name, NULL);
	}

	while (!program)
	{
		size_t len = strcspn(path, ":");
		char *file = len ? XASPRINTF("file", "%.*s/%s", (int)len, path, name) : XSTRDUP(name, "file");
		struct stat info;

		if (stat(file, &info) == 0 && S_ISREG(info.st_mode) && access(file, X_OK) == 0)
		{
			program = realpath(file, NULL);
		}

		XFREE(file);

		if (!path[len])
		{
			break;
		}

		path += len + 1;
	}

	return program;
}

/**
 * @brief Read the command line. Does not return if it is wrong, or asks for a conversion.
 *
 * @param argc Number of arguments
 * @param argv Arguments
 * @return What the command line asks for
 */
static STARTUP_OPTIONS parse_command_line(int argc, char *argv[])
{
	STARTUP_OPTIONS options = {false, NULL, false, false, -1};
	bool valid = true;
	int c;
	struct option long_options[] = {
		{"debug", no_argument, 0, 'd'},
		{"mindb", no_argument, 0, 'm'},
		{"dbconvert", no_argument, 0, 1001},
		{"recover", no_argument, 0, 1002},
		{"load-flatfile", required_argument, 0, 1003},
		{"modules", required_argument, 0, 1004},
		{"reset-password", no_argument, 0, 1005},
		{"help", no_argument, 0, '?'},
		{0, 0, 0, 0}};

	while ((c = getopt_long(argc, argv, "dmcr?", long_options, NULL)) != -1)
	{
		switch (c)
		{
		case 'd': /* Debug mode, do not fork */
			mushstate.debug = 1;
			break;

		case 'm': /* Force minimum db generation */
			options.mindb = true;
			break;

		case 1001: /* dbconvert */
			dbconvert(argc, argv);
			exit(EXIT_SUCCESS);
			break;

#ifdef USE_GDBM
		case 1002: /* recover */
			dbrecover(argc, argv);
			exit(EXIT_SUCCESS);
			break;
#endif

		case 1003: /* load-flatfile */
			options.load_flatfile = XSTRDUP(optarg, "load_flatfile");
			break;

		case 1004: /* modules */
			options.skip_modules = !strcmp(optarg, "skip");
			options.force_modules = !strcmp(optarg, "force");
			valid = valid && (options.skip_modules || options.force_modules);
			break;

		case 1005: /* reset-password */
			/* A copy: tf_init() closes the standard input */
			options.password_input = fcntl(STDIN_FILENO, F_DUPFD_CLOEXEC, STDERR_FILENO + 1);

			if (options.password_input < 0)
			{
				fprintf(stderr, "Cannot read the standard input: %s\n", strerror(errno));
				exit(EXIT_FAILURE);
			}
			break;

		default:
			valid = false;
			break;
		}
	}

	/* The first argument that is not an option is the configuration file */
	const char *config = optind < argc ? argv[optind++] : DEFAULT_CONFIG_FILE;
	set_config_file(config);

	if (!mushconf.config_file || !fileexist(mushconf.config_file))
	{
		fprintf(stderr, "Unable to read configuration file %s.\n", config);
		valid = false;
	}

	if (!valid)
	{
		usage(basename(argv[0]), 0);
		exit(EXIT_FAILURE);
	}

	return options;
}

/**
 * @brief Initialize what the configuration file needs: log, commands, flags, functions, attributes
 *
 * @param templog Name of the log until the configuration is known. Its XXXXXX are replaced.
 */
static void init_subsystems(char *templog)
{
	tf_init();
	time(&mushstate.start_time);
	mushstate.restart_time = mushstate.start_time;
	time(&mushstate.cpu_count_from);
	mundane_char_table_init();
	tcache_init();
	pcache_init();
	logfile_init(templog);
	cf_init();
	init_rlimit();
	init_cmdtab();
	init_logout_cmdtab();
	init_flagtab();
	init_powertab();
	init_functab();
	init_attrtab();
	log_version();
	init_mstate();
}

/**
 * @brief Exit before the real log is open. The messages were also sent to the terminal.
 *
 * @param templog Temporary log, removed
 */
static void refuse_to_start(const char *templog)
{
	unlink(templog);
	exit(EXIT_FAILURE);
}

/**
 * @brief Check the limits of the configuration. Does not return if one makes no sense.
 *
 * @param templog Log used until now
 */
static void check_settings(const char *templog)
{
	if ((mushconf.max_global_regs < 10) || (mushconf.max_global_regs > 36))
	{
		fprintf(stderr, "max_global_registers is configured to be less than 10 or more than 36. Please fix this error.\n");
		refuse_to_start(templog);
	}

	if (mushconf.hash_factor < 2)
	{
		mushconf.hash_factor = 2;
		fprintf(stderr, "hash_factor increased to 2, fix your configuration to remove this warning.\n");
	}

	if (mushconf.hash_factor > 10000)
	{
		mushconf.hash_factor = 10000;
		fprintf(stderr, "hash_factor reduced to 10000, fix your configuration to remove this warning.\n");
	}

	if (mushconf.output_block_size < 1024)
	{
		mushconf.output_block_size = 1024;
		fprintf(stderr, "output_block_size increased to 1024, fix your configuration to remove this warning.\n");
	}

	if (mushconf.max_command_args < 10)
	{
		mushconf.max_command_args = 10;
		fprintf(stderr, "max_command_arguments increased to 10, fix your configuration to remove this warning.\n");
	}

	/* Each argument has at least a comma in the text: there are never more of them, and each command reserves their places */
	if (mushconf.max_command_args > LBUF_SIZE)
	{
		mushconf.max_command_args = LBUF_SIZE;
		fprintf(stderr, "max_command_arguments reduced to %d, fix your configuration to remove this warning.\n", LBUF_SIZE);
	}

	if (mushconf.player_name_length < 22)
	{
		mushconf.player_name_length = 22;
		fprintf(stderr, "max_player_name_length increased to 22, fix your configuration to remove this warning.\n");
	}
}

/**
 * @brief Create the tables whose size depends on hash_factor
 */
static void init_hash_tables(void)
{
	hashinit(&mushstate.player_htab, 250 * mushconf.hash_factor, HT_STR);
	hashinit(&mushstate.nref_htab, 5 * mushconf.hash_factor, HT_STR);
	nhashinit(&mushstate.qpid_htab, 50 * mushconf.hash_factor);
	nhashinit(&mushstate.fwdlist_htab, 25 * mushconf.hash_factor);
	nhashinit(&mushstate.propdir_htab, 25 * mushconf.hash_factor);
	nhashinit(&mushstate.redir_htab, 5 * mushconf.hash_factor);
	nhashinit(&mushstate.objstack_htab, 50 * mushconf.hash_factor);
	nhashinit(&mushstate.objgrid_htab, 50 * mushconf.hash_factor);
	nhashinit(&mushstate.parent_htab, 5 * mushconf.hash_factor);
	nhashinit(&mushstate.desc_htab, 25 * mushconf.hash_factor);
	hashinit(&mushstate.vars_htab, 250 * mushconf.hash_factor, HT_STR);
	hashinit(&mushstate.structs_htab, 15 * mushconf.hash_factor, HT_STR);
	hashinit(&mushstate.cdefs_htab, 15 * mushconf.hash_factor, HT_STR);
	hashinit(&mushstate.instance_htab, 15 * mushconf.hash_factor, HT_STR);
	hashinit(&mushstate.instdata_htab, 25 * mushconf.hash_factor, HT_STR);
	hashinit(&mushstate.api_func_htab, 5 * mushconf.hash_factor, HT_STR);
}

/**
 * @brief Keep a copy of the current log, with the date in its name
 *
 * @param announce Write the new name in the log
 */
static void archive_log(bool announce)
{
	if (!fileexist(mushconf.log_file))
	{
		return;
	}

	char *s = log_archive_name(mushconf.log_file);

	if (announce)
	{
		log_write(LOG_STARTUP, "LOG", "CLN", "Renaming old logfile to %s", basename(s));
	}

	copy_file(mushconf.log_file, s, 1);
	XFREE(s);
}

/**
 * @brief Open the real log, and keep the previous one
 *
 * @param templog Log used until now, moved to the real one
 */
static void open_log(char *templog)
{
	mushconf.log_file = XASPRINTF("mushconf.log_file", "%s/%s.log", mushconf.log_home, mushconf.mush_shortname);
	archive_log(true);
	logfile_move(templog, mushconf.log_file);
}

/**
 * @brief Name the files of this game, and detect a restart
 */
static void set_process_files(void)
{
	mushconf.pid_file = XASPRINTF("mushconf.pid_file", "%s/%s.pid", mushconf.pid_home, mushconf.mush_shortname);
	mushconf.db_file = XASPRINTF("mushconf.db_file", "%s.db", mushconf.mush_shortname);

	if (!mushconf.status_file || !*mushconf.status_file)
	{
		XFREE(mushconf.status_file);
		mushconf.status_file = XASPRINTF("mushconf.status_file", "%s/%s.SHUTDOWN", mushconf.log_home, mushconf.mush_shortname);
	}

	mushstate.restarting = find_restart_db();
}

/**
 * @brief Make sure that this game is not running yet. Does not return if it is.
 *
 * This is done before opening the real log, which belongs to the running game.
 *
 * @param templog Log used until now
 */
static void check_not_running(const char *templog)
{
	pid_t pid = isrunning(mushconf.pid_file);

	if (pid)
	{
		log_write(LOG_ALWAYS, "INI", "FATAL", "The MUSH already seems to be running at pid %ld.", (long)pid);
		refuse_to_start(templog);
	}
}

/**
 * @brief Read a line. On a terminal, it is not shown.
 *
 * Ctrl-C ends the line instead of the program, so that the terminal always gets its settings back: the character
 * that it leaves is refused in a password.
 *
 * @param input  Descriptor to read
 * @param prompt Question for the terminal
 * @param buff   Answer, without the end of the line
 * @param size   Size of buff
 * @return false at the end of the input, or if the line is too long
 */
static bool read_hidden_line(int input, const char *prompt, char *buff, size_t size)
{
	struct termios before;
	bool terminal = (tcgetattr(input, &before) == 0);
	size_t length = 0;
	bool complete = false;
	char c = '\0';

	if (terminal)
	{
		struct termios hidden = before;

		hidden.c_lflag &= ~(tcflag_t)(ECHO | ISIG);
		hidden.c_lflag |= ICANON;
		hidden.c_cc[VEOL] = '\003';
		fprintf(stderr, "%s", prompt);
		tcsetattr(input, TCSAFLUSH, &hidden);
	}

	while (!complete && length < size - 1 && read(input, &c, 1) == 1)
	{
		complete = (c == '\n' || c == '\003');

		if (c != '\n')
		{
			buff[length++] = c;
		}
	}

	buff[length] = '\0';

	if (terminal)
	{
		tcsetattr(input, TCSAFLUSH, &before);
		fprintf(stderr, "\n");
	}

	/* The last line of a file can have no end */
	return complete || (length > 0 && length < size - 1);
}

/**
 * @brief Ask for the new password of God. Does not return if there is none, or if it is not acceptable.
 *
 * It is never an argument of the command line, that the other accounts of the computer can read.
 *
 * @param input    Descriptor to read
 * @param password Buffer for the password
 * @param size     Size of the buffer
 * @param templog  Log used until now
 */
static void ask_new_password(int input, char *password, size_t size, const char *templog)
{
	char again[SBUF_SIZE * 2];
	const char *problem = NULL;

	if (!read_hidden_line(input, "New password for God (#1): ", password, size))
	{
		problem = "There is no password, or it is too long.";
	}
	else if (!ok_password(password, NOTHING))
	{
		problem = mushconf.safer_passwords
					  ? "This password is refused: it cannot have a space, and needs a capital letter, a lowercase letter, and a number or a symbol."
					  : "This password is refused: it cannot be empty, nor have a space or a control character.";
	}
	else if (isatty(input) && (!read_hidden_line(input, "Again: ", again, sizeof(again)) || strcmp(password, again)))
	{
		problem = "The two passwords are different.";
	}

	if (problem)
	{
		log_write(LOG_ALWAYS, "INI", "FATAL", "%s Nothing is changed.", problem);
		refuse_to_start(templog);
	}
}

/**
 * @brief Reserve the port of this game. Does not return if it cannot.
 *
 * This is done before touching the database, and while we can still return an error.
 * After a restart, the socket is already open.
 */
static void reserve_port(void)
{
	if (!slaves_exist())
	{
		exit(EXIT_FAILURE);
	}

	if (!mushstate.restarting)
	{
		sock = bsd_socket_create(mushconf.port);

		if (sock < 0)
		{
			log_write(LOG_ALWAYS, "INI", "FATAL", "Cannot open port %d. Is another server using it?", mushconf.port);
			exit(EXIT_FAILURE);
		}
	}
}

/**
 * @brief Use a file of the text directory if the configuration does not give another one
 *
 * @param setting Setting of the configuration
 * @param label Name of the setting, for the list of allocations
 * @param command For a help file, its command and a space. Otherwise empty.
 * @param name Name of the file
 */
static void default_text_file(char **setting, const char *label, const char *command, const char *name)
{
	if (*setting == NULL)
	{
		*setting = XASPRINTF(label, "%s%s/%s", command, mushconf.txthome, name);
	}
}

/**
 * @brief Complete the list of text files, and add the help commands
 */
static void init_text_files(void)
{
	default_text_file(&mushconf.help_users, "mushconf.help_users", "help ", "help");
	default_text_file(&mushconf.help_wizards, "mushconf.help_wizards", "wizhelp ", "wizhelp");
	default_text_file(&mushconf.help_quick, "mushconf.help_quick", "qhelp ", "qhelp");
	cf_add_helpfile(GOD, (char *)"main:cf_add_helpfile", mushconf.help_users, 1);
	cf_add_helpfile(GOD, (char *)"main:cf_add_helpfile", mushconf.help_wizards, 1);
	cf_add_helpfile(GOD, (char *)"main:cf_add_helpfile", mushconf.help_quick, 1);

	default_text_file(&mushconf.guest_file, "mushconf.guest_file", "", "guest.txt");
	default_text_file(&mushconf.conn_file, "mushconf.conn_file", "", "connect.txt");
	default_text_file(&mushconf.creg_file, "mushconf.creg_file", "", "register.txt");
	default_text_file(&mushconf.regf_file, "mushconf.regf_file", "", "create_reg.txt");
	default_text_file(&mushconf.motd_file, "mushconf.motd_file", "", "motd.txt");
	default_text_file(&mushconf.wizmotd_file, "mushconf.wizmotd_file", "", "wizmotd.txt");
	default_text_file(&mushconf.quit_file, "mushconf.quit_file", "", "quit.txt");
	default_text_file(&mushconf.down_file, "mushconf.down_file", "", "down.txt");
	default_text_file(&mushconf.full_file, "mushconf.full_file", "", "full.txt");
	default_text_file(&mushconf.site_file, "mushconf.site_file", "", "badsite.txt");
	default_text_file(&mushconf.crea_file, "mushconf.crea_file", "", "newuser.txt");

	if (mushconf.have_pueblo == 1)
	{
		default_text_file(&mushconf.htmlconn_file, "mushconf.htmlconn_file", "", "htmlconn.txt");
	}
}

/**
 * @brief Keep the names of the modules in mushstate.modloaded
 */
static void list_loaded_modules(void)
{
	char *bp = mushstate.modloaded;

	for (MODULE *mp = mushstate.modules_list; mp != NULL; mp = mp->next)
	{
		if (bp != mushstate.modloaded)
		{
			XSAFEMBCHR(' ', mushstate.modloaded, &bp);
		}

		XSAFEMBSTR(mp->modname, mushstate.modloaded, &bp);
	}
}

/**
 * @brief Convert a flatfile to the database of this game. Does not return if it is not a complete flatfile.
 *
 * @param path          Path of the flatfile
 * @param skip_modules  Do not load the flatfiles of the modules
 * @param force_modules Load them even if they come from another dump
 */
static void load_flatfile(char *path, bool skip_modules, bool force_modules)
{
	/* Check the file before touching anything */
	if (!fileexist(path))
	{
		log_write(LOG_ALWAYS, "INI", "FATAL", "Flatfile does not exist: %s", path);
		exit(EXIT_FAILURE);
	}

	if (!complete_flatfile(path))
	{
		log_write(LOG_ALWAYS, "INI", "FATAL", "Flatfile is incomplete, damaged or not a flatfile: %s", path);
		exit(EXIT_FAILURE);
	}

	if (!skip_modules && !db_module_flat_load(path, force_modules, false))
	{
		log_write(LOG_ALWAYS, "INI", "FATAL", "Nothing is changed. To load the game without the flatfiles of its modules, add --modules skip");
		exit(EXIT_FAILURE);
	}

	log_write(LOG_ALWAYS, "INI", "LOAD", "Loading flatfile from: %s", path);
	recover_flatfile(path);

	if (!skip_modules && !db_module_flat_load(path, force_modules, true))
	{
		log_write(LOG_ALWAYS, "INI", "FATAL", "The game is loaded, but not all of its modules");
		exit(EXIT_FAILURE);
	}

	log_write(LOG_ALWAYS, "INI", "DONE", "Flatfile successfully loaded and written to database");
}

/**
 * @brief Tell if there is a file or a directory for a database
 *
 * @param name   Name of the database
 * @param suffix What an engine adds to this name
 */
static bool database_file_exists(const char *name, const char *suffix)
{
	char *path = XASPRINTF("path", "%s/%s%s", mushconf.dbhome, name, suffix);
	bool found = fileexist(path);
	XFREE(path);
	return found;
}

/**
 * @brief Tell if this game has a database that this server can read
 */
static bool database_exists(void)
{
#if defined(USE_MEMORY)
	return database_file_exists(mushconf.db_file, ".mem");
#elif defined(USE_GDBM)
	return database_file_exists(mushconf.db_file, "");
#else
	bool found = database_file_exists(mushconf.db_file, ".lmdb");

	if (!found)
	{
		/* Old name, without .db: do not discard data created before it changed */
		char *name = XSTRDUP(mushconf.db_file, "name");
		char *dot = strrchr(name, '.');

		if (dot)
		{
			*dot = '\0';
			found = database_file_exists(name, ".lmdb");
		}

		XFREE(name);
	}

	return found;
#endif
}

/**
 * @brief Stop if the database of this game is for a server built with another engine: a new empty game must not hide it
 */
static void refuse_other_engine(void)
{
	static const char *suffixes[] = {".lmdb", ".mem", ""};

	for (size_t i = 0; i < sizeof(suffixes) / sizeof(suffixes[0]); i++)
	{
		if (database_file_exists(mushconf.db_file, suffixes[i]))
		{
			log_write(LOG_ALWAYS, "INI", "FATAL", "%s/%s%s is the database of a server built with another engine than %s. Nothing was changed: see \"Change the Database\" in INSTALL.md, or use --mindb for a new game.", mushconf.dbhome, mushconf.db_file, suffixes[i], dddb_name());
			exit(EXIT_FAILURE);
		}
	}
}

/**
 * @brief Open the database and load its objects. Does not return if it cannot.
 *
 * @param mindb Replace the database with a minimal one. Also done if there is none.
 */
static void open_database(bool mindb)
{
	bool new_database = !database_exists();

	if (new_database && !mindb)
	{
		refuse_other_engine();
	}

	if (new_database)
	{
		log_write(LOG_ALWAYS, "INI", "LOAD", "No database exist, creating a new database.");
		mindb = true;
	}

	if (init_database(mushconf.db_file) < 0)
	{
		log_write(LOG_ALWAYS, "INI", "FATAL", "Couldn't load text database: %s", mushconf.db_file);
		exit(EXIT_FAILURE);
	}

	mushstate.record_players = 0;
	mushstate.loading_db = 1;

	if (mindb)
	{
		if (!new_database && dddb_clear() != 0)
		{
			log_write(LOG_ALWAYS, "INI", "FATAL", "Couldn't delete the old database: %s", mushconf.db_file);
			exit(EXIT_FAILURE);
		}

		db_make_minimal();
		call_all_modules_nocache("make_minimal");
	}
	else if (load_game() < 0)
	{
		log_write(LOG_ALWAYS, "INI", "FATAL", "Couldn't load objects.");
		exit(EXIT_FAILURE);
	}

	mushstate.loading_db = 0;
	bsd_signal_enable();

	/*
	 * Do a consistency check and set up the freelist
	 */
	if (!Good_obj(GOD) || !isPlayer(GOD))
	{
		log_write(LOG_ALWAYS, "CNF", "VRFY", "Fatal error: GOD object #%d is not a valid player.", GOD);
		exit(EXIT_FAILURE);
	}

	do_dbck(NOTHING, NOTHING, 0);

	/*
	 * Save a new database now: until its first dump it is empty, and the
	 * server could not start again after a crash.
	 */
	if (mindb)
	{
		db_write(); /* Before the commit of dump_database(), so that it contains everything */
		dump_database();
	}
}

/**
 * @brief Give a new password to God, for --reset-password
 *
 * @param password Password, already checked
 */
static void set_god_password(const char *password)
{
	char *hash = hash_password(password);

	if (!hash)
	{
		log_write(LOG_ALWAYS, "INI", "FATAL", "Password encryption failed. The password of God (#%d) is not changed.", GOD);
		exit(EXIT_FAILURE);
	}

	s_Pass(GOD, hash);
	XFREE(hash);
	log_write(LOG_ALWAYS, "WIZ", "PASS", "--reset-password changed the password of God (#%d)", GOD);

	/* As @newpassword: who had the old password could have added a key */
	if (count_ssh_keys(GOD))
	{
		atr_clr(GOD, A_SSHKEYS);
		log_write(LOG_ALWAYS, "WIZ", "PASS", "The SSH keys of God (#%d) are removed", GOD);
	}
}

/**
 * @brief Reset the statistics of all the hash tables, modules included
 */
static void reset_hash_stats(void)
{
	hashreset(&mushstate.command_htab);
	hashreset(&mushstate.logout_cmd_htab);
	hashreset(&mushstate.func_htab);
	hashreset(&mushstate.ufunc_htab);
	hashreset(&mushstate.powers_htab);
	hashreset(&mushstate.flags_htab);
	hashreset(&mushstate.attr_name_htab);
	hashreset(&mushstate.vattr_name_htab);
	hashreset(&mushstate.player_htab);
	hashreset(&mushstate.nref_htab);
	nhashreset(&mushstate.desc_htab);
	nhashreset(&mushstate.qpid_htab);
	nhashreset(&mushstate.fwdlist_htab);
	nhashreset(&mushstate.propdir_htab);
	nhashreset(&mushstate.objstack_htab);
	nhashreset(&mushstate.objgrid_htab);
	nhashreset(&mushstate.parent_htab);
	hashreset(&mushstate.vars_htab);
	hashreset(&mushstate.structs_htab);
	hashreset(&mushstate.cdefs_htab);
	hashreset(&mushstate.instance_htab);
	hashreset(&mushstate.instdata_htab);
	hashreset(&mushstate.api_func_htab);

	for (int i = 0; i < mushstate.helpfiles; i++)
	{
		hashreset(&mushstate.hfile_hashes[i]);
	}

	char *s = XMALLOC(MBUF_SIZE, "s");

	for (MODULE *mp = mushstate.modules_list; mp != NULL; mp = mp->next)
	{
		XSNPRINTF(s, MBUF_SIZE, "mod_%s_%s", mp->modname, "hashtable");

		for (MODHASHES *hp = (MODHASHES *)dlsym(mp->handle, s); hp && hp->tabname != NULL; hp++)
		{
			hashreset(hp->htab);
		}

		XSNPRINTF(s, MBUF_SIZE, "mod_%s_%s", mp->modname, "nhashtable");

		for (MODHASHES *np = (MODHASHES *)dlsym(mp->handle, s); np && np->tabname != NULL; np++)
		{
			nhashreset(np->htab);
		}
	}

	XFREE(s);
}

/**
 * @brief Start the game: restart database, modules, STARTUP attributes, first backup
 */
static void run_startup(void)
{
	mushstate.now = time(NULL);
	/*
	 * Initialize PCRE tables for locale.
	 */
	mushstate.retabs = NULL;

	if (mushstate.restarting)
	{
		load_restart_db();
	}

	history_load();
	object_copies_load();
	site_lists_load(NOTHING);

	/*
	 * We have to do an update, even though we're starting up, because
	 * there may be players connected from a restart, as well as objects.
	 */
	call_all_modules_nocache("cleanup_startup");
	/*
	 * You must do your startups AFTER you load your restart database, or
	 * softcode that depends on knowing who is connected and so forth
	 * will be hosed.
	 */
	process_preload();
	mushstate.initializing = 0;
	/*
	 * This must happen after startups are run, in order to get a really
	 * good idea of what's actually out there.
	 */
	do_hashresize(GOD, GOD, 0);
	log_write(LOG_STARTUP, "INI", "LOAD", "Cleanup completed.");

	if (mushstate.restarting)
	{
		raw_broadcast(0, "GAME: Restart finished.");
	}
	else if (backup_mush(NOTHING, NOTHING, 0) != 0)
	{
		log_write(LOG_STARTUP, "INI", "FATAL", "Unable to backup");
	}
}

/**
 * @brief Go on in the background, unless in debug mode. The first process exits here.
 */
static void run_in_background(void)
{
	if (getppid() == 1 || mushstate.debug)
	{
		return;
	}

	int forkstatus = fork();

	if (forkstatus < 0)
	{
		log_write(LOG_STARTUP, "INI", "FORK", "Unable to fork, %s", safe_strerror(errno));
	}
	else if (forkstatus > 0)
	{
		exit(EXIT_SUCCESS);
	}
	else
	{
		setsid();

		if (chdir(mushconf.game_home) < 0)
		{
			log_write(LOG_STARTUP, "INI", "FORK", "Unable to chdir to game directory, %s", safe_strerror(errno));
		}
	}
}

/**
 * @brief Stop writing on the terminal, unless in debug mode
 */
static void close_terminal(void)
{
	if (!mushstate.restarting)
	{
		/*
		 * Cosmetic, force a newline to stderr to clear console logs
		 */
		fflush(stderr);
		fflush(stdout);
		fprintf(stderr, "\n");

		if (!mushstate.debug)
		{
			if (freopen(DEV_NULL, "w", stdout) == NULL)
			{
				log_write(LOG_STARTUP, "INI", "LOAD", "Cannot redirect stdout to /dev/null");
			}

			if (freopen(DEV_NULL, "w", stderr) == NULL)
			{
				log_write(LOG_STARTUP, "INI", "LOAD", "Cannot redirect stdout to /dev/null");
			}
		}
	}

	if (!mushstate.debug)
	{
		mushstate.logstderr = 0;
	}
}

/**
 * @brief Disconnect everybody, save the database and the log
 */
static void stop_server(void)
{
	log_write(LOG_STARTUP, "INI", "SHDN", "Going down.");
	bsd_conn_all_close(0, (char *)"Going down - Bye");
	call_all_modules_nocache("shutdown");
	dump_database();
	db_sync_attributes();
	dddb_close();
	archive_log(false);
}

/**
 * @brief Main entry point of the server
 *
 * @param argc Number of arguments from command line
 * @param argv Array of arguments from command line
 * @return EXIT_SUCCESS after a normal shutdown
 */
int main(int argc, char *argv[])
{
	mushstate.initializing = 1;
	mushstate.debug = 0;
	mushstate.restarting = 0;
	/*
	 * Do this first, before anything gets a chance to allocate memory.
	 */
	mushstate.raw_allocs = NULL;
	keep_memory();
	stack_init();
	umask(077); /* Keep things to us by default */
	init_version();
	/*
	 * If we are called with the name 'dbconvert', do a DB conversion and
	 * exit
	 */
	char *s = basename(argv[0]);

	if (s && *s && !strcmp(s, "dbconvert"))
	{
		dbconvert(argc, argv);
	}

#ifdef USE_GDBM
	if (s && *s && !strcmp(s, "recover"))
	{
		dbrecover(argc, argv);
	}
#endif

	/*
	 * Configure the minimum default values we need to start.
	 */
	mushconf.mush_shortname = XSTRDUP(DEFAULT_SHORTNAME, "cf_string");
	s = getcwd(NULL, 0);
	mushconf.game_home = realpath(s, NULL);
	XFREE(s);
	mushconf.game_exec = find_program(argv[0]);
	STARTUP_OPTIONS options = parse_command_line(argc, argv);

	/*
	 * Read the configuration
	 */
	char *templog = XSTRDUP("netmush.XXXXXX", "templog");
	init_subsystems(templog);
	log_write(LOG_ALWAYS, "INI", "LOAD", "Full path and name of netmush : %s", mushconf.game_exec);
	log_write(LOG_ALWAYS, "INI", "LOAD", "Full path of work directory : %s", mushconf.game_home);
	log_write(LOG_ALWAYS, "INI", "LOAD", "Configuration file : %s", mushconf.config_file);
	log_write(LOG_ALWAYS, "INI", "LOAD", "Configuration home : %s", mushconf.config_home);
	cf_read(mushconf.config_file);

	if (!random_bytes(&(char){0}, 1))
	{
		log_write(LOG_ALWAYS, "INI", "FAIL", "The system does not give random numbers.");
		exit(EXIT_FAILURE);
	}

	check_settings(templog);
	init_hash_tables();
	set_process_files();
	check_not_running(templog);

	/* Before anything changes, so that it is still possible to give up */
	char password[SBUF_SIZE * 2] = "";

	if (options.password_input >= 0)
	{
		if (!options.mindb && !options.load_flatfile && !database_exists())
		{
			log_write(LOG_ALWAYS, "INI", "FATAL", "There is no database in %s. Is it the right configuration file?", mushconf.dbhome);
			refuse_to_start(templog);
		}

		ask_new_password(options.password_input, password, sizeof(password), templog);
	}

	open_log(templog);
	XFREE(templog);

	/* Nobody connects while the password changes */
	if (options.password_input < 0)
	{
		reserve_port();
	}

	handlestartupflatfiles(HANDLE_FLAT_KILL);
	handlestartupflatfiles(HANDLE_FLAT_CRASH);
	init_text_files();
	vattr_init();
	CMDENT *cmdp = (CMDENT *)hashfind((char *)"wizhelp", &mushstate.command_htab);

	if (cmdp)
	{
		cmdp->perms |= CA_WIZARD;
	}

	list_loaded_modules();
	mushconf.exec_path = XSTRDUP(argv[0], "argv");
	fcache_init();
	helpindex_init();

	/*
	 * Load the database. A flatfile is converted first, then we start as
	 * usual from the resulting database.
	 */
	if (options.load_flatfile != NULL)
	{
		load_flatfile(options.load_flatfile, options.skip_modules, options.force_modules);
		XFREE(options.load_flatfile);
		options.mindb = false; /* The flatfile already replaced the database */
	}

	open_database(options.mindb);

	if (options.password_input >= 0)
	{
		set_god_password(password);
		stop_server();
		printf("The password of God (#%d) is changed. You can start the game.\n", GOD);
		exit(EXIT_SUCCESS);
	}

	reset_hash_stats();

	/*
	 * Run the game
	 */
	run_startup();
	run_in_background();
	log_write(LOG_STARTUP, "INI", "RUN", "Startup processing complete. (Process ID : %d)\n", write_pidfile(mushconf.pid_file));
	close_terminal();
	init_timer();
	bsd_main_event_loop(mushconf.port);
	stop_server();
	exit(EXIT_SUCCESS);
}

/** @brief Allow as many open files as the system accepts */
static void init_rlimit(void)
{
	struct rlimit *rlp;
	rlp = (struct rlimit *)XMALLOC(sizeof(struct rlimit), "rlp");

	if (getrlimit(RLIMIT_NOFILE, rlp))
	{
		log_perror("RLM", "FAIL", NULL, "getrlimit()");
		XFREE(rlp);
		return;
	}

	rlp->rlim_cur = rlp->rlim_max;

	if (setrlimit(RLIMIT_NOFILE, rlp))
	{
		log_perror("RLM", "FAIL", NULL, "setrlimit()");
	}

	XFREE(rlp);
}

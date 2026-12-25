/**
 * @file game.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Server startup and shutdown, command line, and process files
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

extern LOGFILETAB logfds_table[];

#ifdef NEED_EMPTY_LTPLSYM
const lt_dlsymlist lt_preloaded_symbols[] = {{0, (lt_ptr_t)0}};
#endif

/*
 * Used to figure out if netmush is already running. Since there's
 * so many differences between sysctl implementation, i prefer to
 * call pgrep. If every system would do like FreeBSD and implement
 * PIDFILE(3), the world would be a better place!
 */

pid_t isrunning(char *pidfile)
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
	if (pid > 0 && kill(pid, 0) == 0)
	{
		XFREE(buff);
		return pid;
	}

	XFREE(buff);
	return 0;
}

/*
 * CHeck if a file exist
 */

int fileexist(char *file)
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

void handlestartupflatfiles(int flag)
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
		char *db_lmdb = XASPRINTF("db_lmdb", "%s.lmdb", db);
		bool db_exists = (stat(db_lmdb, &sb2) == 0 || stat(db, &sb2) == 0);
		XFREE(db_lmdb);
		
		if (!db_exists)
		{
			/* No database exists - initialize sb2 with epoch time for comparison */
			sb2.st_mtime = 0;
			log_write(LOG_ALWAYS, "INI", "LOAD", "No database exists, flatfile %s will be loaded if valid", flat);
		}

		if (tailfind(flat, "***END OF DUMP***\n"))
		{
			log_write(LOG_ALWAYS, "INI", "LOAD", "A non-corrupt %s file is present.", (flag == HANDLE_FLAT_CRASH ? "CRASH" : "KILL"));

			if (difftime(sb1.st_mtime, sb2.st_mtime) > (double)0)
			{
				log_write(LOG_ALWAYS, "INI", "LOAD", "The %s file is newer than your current database.", (flag == HANDLE_FLAT_CRASH ? "CRASH" : "KILL"));

				if (copy_file(db, db_bak, 1) != 0)
				{
					log_write(LOG_ALWAYS, "INI", "LOAD", "Unable to archive previous db to : %s", db_bak);
				}

			recover_flatfile(flat);

				log_write(LOG_ALWAYS, "INI", "LOAD", "Recovery successfull");
				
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

/*
 * Read the last line of a file and compare
 * with the given key. Return 1 of they
 * match.
 */

int tailfind(char *file, char *key)
{
	int fp;
	struct stat st;
	ssize_t klen = (ssize_t)strlen(key);
	char *s = XMALLOC(MBUF_SIZE, "s");
	fp = open(file, O_RDONLY);

	if (fp < 0)
	{
		XFREE(s);
		return 0;
	}

	if (fstat(fp, &st) != 0)
	{
		close(fp);
		XFREE(s);
		return 0;
	}

	if (st.st_size < klen)
	{
		close(fp);
		XFREE(s);
		return 0;
	}

	if (lseek(fp, (off_t)(st.st_size - klen), SEEK_SET) == (off_t)-1)
	{
		close(fp);
		XFREE(s);
		return 0;
	}

	if (read(fp, s, (size_t)klen) == klen)
	{
		if (strncmp(s, key, (size_t)klen) == 0)
		{
			close(fp);
			XFREE(s);
			return 1;
		}
	}

	close(fp);
	XFREE(s);
	return 0;
}

/*
 * ----------------------------------------------------------------------
 * Hashtable resize.
 */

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

/*
 * ----------------------------------------------------------------------
 * Reporting of CPU information.
 */

void report_timecheck(dbref player, int yes_screen, int yes_log, int yes_clear)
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

pid_t write_pidfile(char *fn)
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

/*
 * ----------------------------------------------------------------------
 * Write message to logfile.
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

/*
 * ----------------------------------------------------------------------
 * Database and startup stuff.
 */

void do_readcache(dbref player, dbref cause, int key)
{
	helpindex_load(player);
	fcache_load(player);
}

void process_preload(void)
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

#ifdef USE_LMDB
#endif  /* USE_LMDB */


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
		fprintf(stderr, "       %s --load-flatfile FLATFILE [CONFIG-FILE]\n\n", prog);
		fprintf(stderr, "Server Mode: When call without --dbconvert, --recover or --load-flatfile option, %s accept the following options:\n\n", prog);
		fprintf(stderr, "  CONFIG-FILE               configuration file\n");
		fprintf(stderr, "  -d, --debug               debug mode, do not fork to background\n");
		fprintf(stderr, "  -m, --mindb               delete the current databases and create a new one\n");
		fprintf(stderr, "  --load-flatfile FLATFILE  load database from a flatfile and replace current database\n\n");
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

#ifdef USE_LMDB
#endif  /* USE_LMDB */


/**
 * \fn int main ( int argc, char *argv[] )
 * \brief main entry point for TinyMUSH
 *
 * \param argc Number of arguments from command line
 * \param argv Array of arguments from command line
 * \return 0 if everything went well, anything else indicate that an error occured.
 */

int main(int argc, char *argv[])
{
	int mindb = 0;
	bool new_database = false;
	CMDENT *cmdp;
	int i, c;
	int errflg = 0;
	pid_t pid;
	char *s, *ts;
	char *templog;
	MODULE *mp;
	char *bp;
	struct stat;
	MODHASHES *m_htab, *hp;
	MODHASHES *m_ntab, *np;
	int option_index = 0;
	char *load_flatfile = NULL;
	struct option long_options[] = {
		{"debug", no_argument, 0, 'd'},
		{"mindb", no_argument, 0, 'm'},
		{"dbconvert", no_argument, 0, 1001},
		{"recover", no_argument, 0, 1002},
		{"load-flatfile", required_argument, 0, 1003},
		{"help", no_argument, 0, '?'},
		{0, 0, 0, 0}};
	mushstate.initializing = 1;
	mushstate.debug = 0;
	mushstate.restarting = 0;
	/*
	 * Do this first, before anything gets a chance to allocate memory.
	 */
	mushstate.raw_allocs = NULL;
	umask(077); /* Keep things to us by default */
	init_version();
	/*
	 * If we are called with the name 'dbconvert', do a DB conversion and
	 * exit
	 */
	s = basename(argv[0]);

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
	mushconf.game_exec = realpath(argv[0], NULL);

	/*
	 * Parse options
	 */
	// while ( ( c = getopt ( argc, argv, "drmc?" ) ) != -1 ) {
	while ((c = getopt_long(argc, argv, "dmcr?", long_options, &option_index)) != -1)
	{
		switch (c)
		{
		case 'd': /* Debug mode, do not fork */
			mushstate.debug = 1;
			break;

		case 'm': /* Force minimum db generation */
			mindb = 1;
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
			load_flatfile = XSTRDUP(optarg, "load_flatfile");
			break;

		default:
			errflg++;
			break;
		}
	}

	if (optind < argc)
	{
		/*
		 * The first non-option element is our config file.
		 */
		s = XSTRDUP(argv[optind++], "s");
		mushconf.config_file = realpath(s, NULL);
		XFREE(s);

		s = XSTRDUP(mushconf.config_file, "s");
		mushconf.config_home = XSTRDUP(dirname(s), "mushconf.config_home");
		XFREE(s);
	}
	else
	{
		/*
		 * If there was none, use the default value.
		 */
		s = XSTRDUP(DEFAULT_CONFIG_FILE, "s");
		mushconf.config_file = realpath(s, NULL);
		XFREE(s);

		s = XSTRDUP(mushconf.config_file, "s");
		mushconf.config_home = XSTRDUP(dirname(s), "mushconf.config_home");
		XFREE(s);
	}

	/* Make sure we can read the config file */

	if (!fileexist(mushconf.config_file))
	{
		fprintf(stderr, "Unable to read configuration file %s.\n", mushconf.config_file);
		errflg++;
	}

	if (errflg)
	{
		usage(basename(argv[0]), 0);
		exit(EXIT_FAILURE);
	}

	tf_init();
	time(&mushstate.start_time);
	mushstate.restart_time = mushstate.start_time;
	time(&mushstate.cpu_count_from);
	mundane_char_table_init();
	tcache_init();
	pcache_init();
	templog = XSTRDUP("netmush.XXXXXX", "templog");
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
	log_write(LOG_ALWAYS, "INI", "LOAD", "Full path and name of netmush : %s", mushconf.game_exec);
	log_write(LOG_ALWAYS, "INI", "LOAD", "Full path of work directory : %s", mushconf.game_home);
	log_write(LOG_ALWAYS, "INI", "LOAD", "Configuration file : %s", mushconf.config_file);
	log_write(LOG_ALWAYS, "INI", "LOAD", "Configuration home : %s", mushconf.config_home);
	cf_read(mushconf.config_file);

	/* Seed global RNG after reading config so rng_seed takes effect */
	rng_global_init();

	/*
	 * Abort if someone tried to set the number of global registers to
	 * something stupid. Also adjust the character table if we need to.
	 */
	if ((mushconf.max_global_regs < 10) || (mushconf.max_global_regs > 36))
	{
		fprintf(stderr, "max_global_registers is configured to be less than 10 or more than 36. Please fix this error.\n");
		exit(EXIT_FAILURE);
	}

	if (mushconf.hash_factor < 2)
	{
		mushconf.hash_factor = 2;
		fprintf(stderr, "hash_factor increased to 2, fix your configuration to remove this warning.\n");
	}

	if (mushconf.max_command_args < 10)
	{
		mushconf.max_command_args = 10;
		fprintf(stderr, "max_command_arguments increased to 10, fix your configuration to remove this warning.\n");
	}

	if (mushconf.player_name_length < 22)
	{
		mushconf.player_name_length = 22;
		fprintf(stderr, "max_player_name_length increased to 22, fix your configuration to remove this warning.\n");
	}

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

	mushconf.log_file = XASPRINTF("mushconf.log_file", "%s/%s.log", mushconf.log_home, mushconf.mush_shortname);

	if (tailfind(mushconf.log_file, "GDBM panic: write error\n"))
	{
		log_write(LOG_ALWAYS, "INI", "FATAL", "Log indicate the last run ended with GDBM panic: write error");
		fprintf(stderr, "\nYour log file indicates that the MUSH went down on a GDBM panic\n");
		fprintf(stderr, "while trying to write to the database. This error normally\n");
		fprintf(stderr, "occurs with an out-of-disk-space problem, though it might also\n");
		fprintf(stderr, "be the result of disk-quota-exceeded, or an NFS server issue.\n");
		fprintf(stderr, "Please check to make sure that this condition has been fixed,\n");
		fprintf(stderr, "before restarting the MUSH.\n\n");
		fprintf(stderr, "This error may also indicates that the issue prevented the MUSH\n");
		fprintf(stderr, "from writing out the data it was trying to save to disk, which\n");
		fprintf(stderr, "means that you may have suffered from some database corruption.\n");
		fprintf(stderr, "Please type the following now, to ensure database integrity:\n\n");
		fprintf(stderr, "    ./Reconstruct\n");
		fprintf(stderr, "    ./Backup\n");
		fprintf(stderr, "    mv -f %s %s.old\n\n", mushconf.log_file, mushconf.log_file);
		fprintf(stderr, "If this is all successful, you may type ./Startmush again to\n");
		fprintf(stderr, "restart the MUSH. If the recovery attempt fails, you will\n");
		fprintf(stderr, "need to restore from a previous backup.\n\n");
		exit(EXIT_FAILURE);
	}

	if (fileexist(mushconf.log_file))
	{
		ts = mktimestamp();
		s = XASPRINTF("s", "%s.%s", mushconf.log_file, ts);
		log_write(LOG_STARTUP, "LOG", "CLN", "Renaming old logfile to %s", basename(s));
		copy_file(mushconf.log_file, s, 1);
		XFREE(s);
		XFREE(ts);
	}

	logfile_move(templog, mushconf.log_file);
	XFREE(templog);
	mushconf.pid_file = XASPRINTF("mushconf.pid_file", "%s/%s.pid", mushconf.pid_home, mushconf.mush_shortname);
	mushconf.db_file = XASPRINTF("mushconf.db_file", "%s.db", mushconf.mush_shortname);
	mushconf.status_file = XASPRINTF("mushconf.status_file", "%s/%s.SHUTDOWN", mushconf.log_home, mushconf.mush_shortname);

	s = XASPRINTF("s", "%s/%s.db.RESTART", mushconf.dbhome, mushconf.mush_shortname);

	if (fileexist(s))
	{
		log_write(LOG_ALWAYS, "INI", "LOAD", "There is a restart database, %s, present. Restarting", s);
		mushstate.restarting = 1;
	}

	XFREE(s);
	pid = isrunning(mushconf.pid_file);

	if (pid)
	{
		log_write(LOG_ALWAYS, "INI", "FATAL", "The MUSH already seems to be running at pid %ld.", (long)pid);
		exit(EXIT_FAILURE);
	}

	/*
	 * Reserve the port before touching the database, and while we can still
	 * return an error. After a restart, the socket is already open.
	 */
	if (!mushstate.restarting)
	{
		sock = bsd_socket_create(mushconf.port);

		if (sock < 0)
		{
			log_write(LOG_ALWAYS, "INI", "FATAL", "Cannot open port %d. Is another server using it?", mushconf.port);
			exit(EXIT_FAILURE);
		}
	}

	handlestartupflatfiles(HANDLE_FLAT_KILL);
	handlestartupflatfiles(HANDLE_FLAT_CRASH);

	if (mushconf.help_users == NULL)
	{
		mushconf.help_users = XASPRINTF("mushconf.help_users", "help %s/help", mushconf.txthome);
	}

	if (mushconf.help_wizards == NULL)
	{
		mushconf.help_wizards = XASPRINTF("mushconf.help_wizards", "wizhelp %s/wizhelp", mushconf.txthome);
	}

	if (mushconf.help_quick == NULL)
	{
		mushconf.help_quick = XASPRINTF("mushconf.help_quick", "qhelp %s/qhelp", mushconf.txthome);
	}

	cf_add_helpfile(GOD, (char *)"main:cf_add_helpfile", mushconf.help_users, 1);
	cf_add_helpfile(GOD, (char *)"main:cf_add_helpfile", mushconf.help_wizards, 1);
	cf_add_helpfile(GOD, (char *)"main:cf_add_helpfile", mushconf.help_quick, 1);

	if (mushconf.guest_file == NULL)
	{
		mushconf.guest_file = XASPRINTF("mushconf.guest_file", "%s/guest.txt", mushconf.txthome);
	}

	if (mushconf.conn_file == NULL)
	{
		mushconf.conn_file = XASPRINTF("mushconf.conn_file", "%s/connect.txt", mushconf.txthome);
	}

	if (mushconf.creg_file == NULL)
	{
		mushconf.creg_file = XASPRINTF("mushconf.creg_file", "%s/register.txt", mushconf.txthome);
	}

	if (mushconf.regf_file == NULL)
	{
		mushconf.regf_file = XASPRINTF("mushconf.regf_file", "%s/create_reg.txt", mushconf.txthome);
	}

	if (mushconf.motd_file == NULL)
	{
		mushconf.motd_file = XASPRINTF("mushconf.motd_file", "%s/motd.txt", mushconf.txthome);
	}

	if (mushconf.wizmotd_file == NULL)
	{
		mushconf.wizmotd_file = XASPRINTF("mushconf.wizmotd_file", "%s/wizmotd.txt", mushconf.txthome);
	}

	if (mushconf.quit_file == NULL)
	{
		mushconf.quit_file = XASPRINTF("mushconf.quit_file", "%s/quit.txt", mushconf.txthome);
	}

	if (mushconf.down_file == NULL)
	{
		mushconf.down_file = XASPRINTF("mushconf.down_file", "%s/down.txt", mushconf.txthome);
	}

	if (mushconf.full_file == NULL)
	{
		mushconf.full_file = XASPRINTF("mushconf.full_file", "%s/full.txt", mushconf.txthome);
	}

	if (mushconf.site_file == NULL)
	{
		mushconf.site_file = XASPRINTF("mushconf.site_file", "%s/badsite.txt", mushconf.txthome);
	}

	if (mushconf.crea_file == NULL)
	{
		mushconf.crea_file = XASPRINTF("mushconf.crea_file", "%s/newuser.txt", mushconf.txthome);
	}

	if (mushconf.have_pueblo == 1)
	{
		if (mushconf.htmlconn_file == NULL)
		{
			mushconf.htmlconn_file = XASPRINTF("mushconf.htmlconn_file", "%s/htmlconn.txt", mushconf.txthome);
		}
	}

	vattr_init();
	cmdp = (CMDENT *)hashfind((char *)"wizhelp", &mushstate.command_htab);

	if (cmdp)
	{
		cmdp->perms |= CA_WIZARD;
	}

	bp = mushstate.modloaded;

	for (mp = mushstate.modules_list; mp != NULL; mp = mp->next)
	{
		if (bp != mushstate.modloaded)
		{
			XSAFEMBCHR(' ', mushstate.modloaded, &bp);
		}

		XSAFEMBSTR(mp->modname, mushstate.modloaded, &bp);
	}

	mushconf.exec_path = XSTRDUP(argv[0], "argv");
	fcache_init();
	helpindex_init();

	/*
	 * Convert the flatfile first, then start as usual from the resulting
	 * database. Check the file before touching anything.
	 */
	if (load_flatfile != NULL)
	{
		if (!fileexist(load_flatfile))
		{
			log_write(LOG_ALWAYS, "INI", "FATAL", "Flatfile does not exist: %s", load_flatfile);
			exit(EXIT_FAILURE);
		}

		if (!tailfind(load_flatfile, "***END OF DUMP***\n") && !tailfind(load_flatfile, "***END OF DUMP***"))
		{
			log_write(LOG_ALWAYS, "INI", "FATAL", "Flatfile is incomplete or not a flatfile: %s", load_flatfile);
			exit(EXIT_FAILURE);
		}

		log_write(LOG_ALWAYS, "INI", "LOAD", "Loading flatfile from: %s", load_flatfile);
		recover_flatfile(load_flatfile);
		log_write(LOG_ALWAYS, "INI", "DONE", "Flatfile successfully loaded and written to database");
		XFREE(load_flatfile);
		load_flatfile = NULL;
		mindb = 0; /* The flatfile already replaced the database */
	}

	/*
	 * If after doing all that stuff, there is still no db, create a minimal one.
	 */
	/* Detect presence of an existing database. For LMDB, the environment is a directory
	 * named <db_file>.lmdb containing data.mdb. For legacy flat/GDBM, we still check
	 * the flat file name. If neither exists, we will bootstrap a minimal database. */
	s = XASPRINTF("s", "%s/%s", mushconf.dbhome, mushconf.db_file);
	int have_flat_db = fileexist(s);
	XFREE(s);

	int have_lmdb_db = 0;
#ifdef USE_LMDB
	char *lmdb_dir = XASPRINTF("lmdb_dir", "%s/%s.lmdb", mushconf.dbhome, mushconf.db_file);
	char *lmdb_data = XASPRINTF("lmdb_data", "%s/data.mdb", lmdb_dir);
	if (fileexist(lmdb_dir) || fileexist(lmdb_data))
	{
		have_lmdb_db = 1;
	}

	/* Also check legacy LMDB path without the .db suffix (netmush.lmdb) to avoid
	 * discarding existing data created before the path change. */
	char *basename = XSTRDUP(mushconf.db_file, "lmdb_base");
	char *dot = strrchr(basename, '.');
	if (dot)
	{
		*dot = '\0';
		char *lmdb_dir_legacy = XASPRINTF("lmdb_dir_legacy", "%s/%s.lmdb", mushconf.dbhome, basename);
		char *lmdb_data_legacy = XASPRINTF("lmdb_data_legacy", "%s/data.mdb", lmdb_dir_legacy);
		if (fileexist(lmdb_dir_legacy) || fileexist(lmdb_data_legacy))
		{
			have_lmdb_db = 1;
		}
		XFREE(lmdb_data_legacy);
		XFREE(lmdb_dir_legacy);
	}
	XFREE(basename);
	XFREE(lmdb_data);
	XFREE(lmdb_dir);
#endif

	if (!have_flat_db && !have_lmdb_db)
	{
		log_write(LOG_ALWAYS, "INI", "LOAD", "No database exist, creating a new database.");
		mindb = 1;
		new_database = true;
	}

	if (mindb)
	{
		unlink(mushconf.db_file);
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
	 * server could not start again after a crash. With --mindb, an existing
	 * one is only replaced at the first dump, after the startup backup.
	 */
	if (new_database)
	{
		dump_database();
	}

	/*
	 * Reset all the hash stats
	 */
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

	for (i = 0; i < mushstate.helpfiles; i++)
	{
		hashreset(&mushstate.hfile_hashes[i]);
	}

	s = XMALLOC(MBUF_SIZE, "s");

	for (mp = mushstate.modules_list; mp != NULL; mp = mp->next)
	{
		XSNPRINTF(s, MBUF_SIZE, "mod_%s_%s", mp->modname, "hashtable");
		m_htab = (MODHASHES *)dlsym(mp->handle, s);

		if (m_htab)
		{
			for (hp = m_htab; hp->tabname != NULL; hp++)
			{
				hashreset(hp->htab);
			}
		}

		XSNPRINTF(s, MBUF_SIZE, "mod_%s_%s", mp->modname, "nhashtable");
		m_ntab = (MODHASHES *)dlsym(mp->handle, s);

		if (m_ntab)
		{
			for (np = m_ntab; np->tabname != NULL; np++)
			{
				nhashreset(np->htab);
			}
		}
	}

	XFREE(s);
	mushstate.now = time(NULL);
	/*
	 * Initialize PCRE tables for locale.
	 */
	mushstate.retabs = NULL;
	/*
	 * Go do restart things.
	 */
	if (mushstate.restarting)
	{
		load_restart_db();
	}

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

	/*
	 * Startup is done.
	 */
	mushstate.initializing = 0;

	/* Cache layer removed; nothing to reset here. */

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

	if (!mushstate.restarting)
	{
		if (backup_mush(NOTHING, NOTHING, 0) != 0)
		{
			log_write(LOG_STARTUP, "INI", "FATAL", "Unable to backup");
		}
	}

	if (!(getppid() == 1) && !mushstate.debug)
	{
		int forkstatus;
		forkstatus = fork();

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

	log_write(LOG_STARTUP, "INI", "RUN", "Startup processing complete. (Process ID : %d)\n", write_pidfile(mushconf.pid_file));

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

	/*
	 * go do it
	 */
	if (!mushstate.debug)
	{
		mushstate.logstderr = 0;
	}

	init_timer();
	bsd_main_event_loop(mushconf.port);
	log_write(LOG_STARTUP, "INI", "SHDN", "Going down.");
	bsd_conn_all_close(0, (char *)"Going down - Bye");
	call_all_modules_nocache("shutdown");
	dump_database();
	db_sync_attributes();
	dddb_close();

	if (fileexist(mushconf.log_file))
	{
		ts = mktimestamp();
		s = XASPRINTF("s", "%s.%s", mushconf.log_file, ts);
		copy_file(mushconf.log_file, s, 1);
		XFREE(s);
		XFREE(ts);
	}

	exit(EXIT_SUCCESS);
}

void init_rlimit(void)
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

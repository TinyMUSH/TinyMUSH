/**
 * @file core_dump.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Database dumps and loading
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

#include <errno.h>
#include <string.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <signal.h>
#include <unistd.h>
#include <sys/param.h>
#include <sys/stat.h>

/**
 * @brief The command \@dump
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    DUMP_*
 */
void do_dump(dbref player, dbref cause, int key)
{
	/* Log the optimization, and keep it when it is asked for */
	if (key & DUMP_OPTIMIZE)
	{
		if (mushstate.dumping)
		{
			/* A dump is already running: refuse the optimization, and log it */
			log_write(LOG_DBSAVES, "DMP", "OPT", "Refusing optimize: dump already in progress");
			notify(player, "Dumping. Please try again later.");
			return;
		}

		/* No dump is running: log who asks for it */
		log_write(LOG_DBSAVES, "DMP", "OPT", "Optimize requested by player #%d", player);
	}

	if (mushstate.dumping)
	{
		notify(player, "Dumping. Please try again later.");
		return;
	}

	notify(player, "Dumping");
	fork_and_dump(player, cause, key);
}

/** @brief Write the database, or a copy of it. Returns false if it is not complete: the log says why */
bool dump_database_internal(int dump_type)
{
	bool done = true;
	char *tmpfile = XMALLOC(MAXPATHLEN, "tmpfile");
	MODULE *mp;
	/*
	 * Call modules to write to DBM
	 */
	db_lock();

	for (MODULE *cam__mp = mushstate.modules_list; cam__mp != NULL; cam__mp = cam__mp->next)
	{
		if (cam__mp->db_write)
		{
			(*(cam__mp->db_write))();
		}
	}

	db_unlock();

	switch (dump_type)
	{
	case DUMP_DB_CRASH:
		XSPRINTF(tmpfile, "%s/%s.CRASH", mushconf.bakhome, mushconf.db_file);
		done = db_flatfile_save(tmpfile);
		break;

	case DUMP_DB_RESTART:
		db_write();
		done = db_commit();
		break;

	case DUMP_DB_FLATFILE:

		/*
		 * Trigger modules to write their flat-text dbs
		 */
		for (mp = mushstate.modules_list; mp != NULL; mp = mp->next)
		{
			if (mp->db_write_flatfile)
			{
				db_module_write(mp, mp->db_write_flatfile);
			}

			if (mp->dump_database)
			{
				db_module_write(mp, mp->dump_database);
			}
		}

		/*
		 * Write the game's flatfile
		 */
		XSPRINTF(tmpfile, "%s/%s.FLAT", mushconf.bakhome, mushconf.db_file);

		if (!db_flatfile_save(tmpfile))
		{
			done = false;
			break;
		}

		/* Then those of the modules, which name it */
		for (mp = mushstate.modules_list; mp != NULL; mp = mp->next)
		{
			if (mp->dump_database)
			{
				char *path = db_module_flat_write(mp, tmpfile);

				if (path)
				{
					XFREE(path);
				}
			}
		}

		break;

	default:
		db_write();
		done = db_commit();
	}

	if (dump_type != DUMP_DB_FLATFILE)
	{
		/*
		 * Call modules to write to their flat-text database
		 */
		for (mp = mushstate.modules_list; mp != NULL; mp = mp->next)
		{
			if (mp->db_write_flatfile)
			{
				db_module_write(mp, mp->db_write_flatfile);
			}

			if (mp->dump_database)
			{
				db_module_write(mp, mp->dump_database);
			}
		}
	}
	XFREE(tmpfile);
	return done;
}

/** @brief Write the whole database before the server stops */
void dump_database(void)
{
	bool done = true;

	mushstate.epoch++;
	mushstate.dumping = 1;
	log_write(LOG_DBSAVES, "DMP", "DUMP", "Dumping: %s.#%d#", mushconf.db_file, mushstate.epoch);
	al_store(); /* Persist any in-memory attribute list before sync */
	pcache_sync();
	done = db_sync_attributes();
	done = dump_database_internal(DUMP_DB_NORMAL) && done;
	log_write(LOG_DBSAVES, "DMP", done ? "DONE" : "FAIL", done ? "Dump complete: %s.#%d#" : "Dump failed: %s.#%d#", mushconf.db_file, mushstate.epoch);
	mushstate.dumping = 0;
}

/**
 * @brief Write the database while the game goes on: a dump of \@dump, or of the timer
 *
 * @param player Who asks, or NOTHING
 * @param cause  Object that started everything
 * @param key    DUMP_*
 */
void fork_and_dump(dbref player, dbref cause, int key)
{
	/* A child cannot save the changes of its parent when the database is in memory. It can still write a flatfile */
	bool done = true, forked = mushconf.fork_dump && ((key & DUMP_FLATFILE) || !dddb_is_private());

	if (mushconf.dump_msg)
	{
		raw_broadcast(0, "%s", mushconf.dump_msg);
	}

	mushstate.epoch++;
	mushstate.dumping = 1;

	if (!key || (key & DUMP_TEXT))
	{
		log_write(LOG_DBSAVES, "DMP", "CHKPT", "SYNCing");
	}

	if (!key || (key & DUMP_STRUCT) || (key & DUMP_FLATFILE))
	{
		log_write(LOG_DBSAVES, "DMP", "CHKPT", "Checkpointing: %s.#%d#", mushconf.db_file, mushstate.epoch);
	}

	al_store(); /* Save cached modified attribute list */

	if (!key || (key & DUMP_TEXT))
	{
		pcache_sync();
	}

	/* Also for a flatfile: with fork_dump, the child must not write to the database of its parent */
	done = db_sync_attributes();

	if (!(key & DUMP_FLATFILE))
	{
		if ((key & DUMP_OPTIMIZE) || (mushconf.dbopt_interval && (mushstate.epoch % mushconf.dbopt_interval == 0)))
		{
            /* Log the start and the end of the optimization by the command */
            log_write(LOG_DBSAVES, "DMP", "OPT", "Optimize start: %s.#%d#", mushconf.db_file, mushstate.epoch);
			dddb_optimize();
            log_write(LOG_DBSAVES, "DMP", "OPT", "Optimize done: %s.#%d#", mushconf.db_file, mushstate.epoch);
		}
	}

	if (!key || (key & DUMP_STRUCT) || (key & DUMP_FLATFILE))
	{
		if (forked)
		{
			mushstate.dumper = fork();

			if (mushstate.dumper == 0)
			{
				slaves_leave();
				dddb_detach();
			}
		}
		else
		{
			mushstate.dumper = 0;
		}

		if (mushstate.dumper == 0)
		{
			if (key & DUMP_FLATFILE)
			{
				done = dump_database_internal(DUMP_DB_FLATFILE) && done;
			}
			else
			{
				done = dump_database_internal(DUMP_DB_NORMAL) && done;
			}

			if (forked)
			{
				_exit(done ? EXIT_SUCCESS : EXIT_FAILURE);
			}
		}
		else if (mushstate.dumper < 0)
		{
			log_perror("DMP", "FORK", NULL, "fork()");
			run_event(NOTHING, "DUMP`ERROR", "%s\n1\nFORK", "The database is not saved.");
		}
	}

	if (mushstate.dumper <= 0 || kill(mushstate.dumper, 0) == -1)
	{
		mushstate.dumping = 0;
		mushstate.dumper = 0;
	}

	if (mushconf.postdump_msg)
	{
		if (*mushconf.postdump_msg)
		{
			raw_broadcast(0, "%s", mushconf.postdump_msg);
		}
	}

	/* With another process, it is not finished: see mushstate.dump_status */
	if (!forked)
	{
		if (done)
		{
			run_event(NOTHING, "DUMP`COMPLETE", "%s\n0", mushconf.postdump_msg ? mushconf.postdump_msg : "");
		}
		else
		{
			run_event(NOTHING, "DUMP`ERROR", "%s\n0\nWRITE", "The database is not saved.");
		}
	}

	if (!Quiet(player) && (player != NOTHING))
	{
		notify(player, done ? "Done" : "The database is not saved: see the log.");
	}
}

/**
 * @brief Call a function of all the modules that have it
 *
 * @param xfn Name, without `mod_<module>_`
 */
void call_all_modules_nocache(char *xfn)
{
	MODULE *mp;
	void (*ip)(void);
	char *s;
	s = XMALLOC(MBUF_SIZE, "s");

	for (mp = mushstate.modules_list; mp != NULL; mp = mp->next)
	{
		XSNPRINTF(s, MBUF_SIZE, "mod_%s_%s", mp->modname, xfn);

		if ((ip = (void (*)(void))dlsym(mp->handle, s)) != NULL)
		{
			(*ip)();
		}
	}

	XFREE(s);
}

/**
 * @brief Read the database, then the files of the modules
 *
 * @return 0 if it worked, -1 if not
 */
int load_game(void)
{
	FILE *f;
	MODULE *mp;
	void (*modfunc)(FILE *);
	char *s, *s1;
	log_write(LOG_STARTUP, "INI", "LOAD", "Loading object structures.");

	if (db_read() < 0)
	{
		log_write(LOG_ALWAYS, "INI", "FATAL", "Error loading object structures.");
		return -1;
	}

	/*
	 * Call modules to load data from DBM
	 */
	call_all_modules_nocache("db_read");
	/*
	 * Call modules to load data from their flat-text database
	 */
	s1 = XMALLOC(MBUF_SIZE, "s1");

	for (mp = mushstate.modules_list; mp != NULL; mp = mp->next)
	{
		XSNPRINTF(s1, MBUF_SIZE, "mod_%s_%s", mp->modname, "load_database");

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
	log_write(LOG_STARTUP, "INI", "LOAD", "Load complete.");
	return (0);
}

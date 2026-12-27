/**
 * @file core_dump.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Database dumps and loading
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
#include <string.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <signal.h>
#include <unistd.h>
#include <sys/param.h>
#include <sys/stat.h>

/*
 * used to allocate storage for temporary stuff, cleared before command
 * execution
 */

void do_dump(dbref player, dbref cause, int key)
{
	/* Journaliser et garder l'optimisation lorsqu'elle est demandée explicitement */
	if (key & DUMP_OPTIMIZE)
	{
		if (mushstate.dumping)
		{
			/* Dump déjà en cours: refuser l'optimisation et consigner */
			log_write(LOG_DBSAVES, "DMP", "OPT", "Refusing optimize: dump already in progress");
			notify(player, "Dumping. Please try again later.");
			return;
		}

		/* Pas de dump en cours: consigner la demande d'optimisation */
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

void dump_database_internal(int dump_type)
{
	char *tmpfile = XMALLOC(MAXPATHLEN, "tmpfile");
	/* *c; */
	FILE *f = NULL;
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
		unlink(tmpfile);
		f = tf_fopen(tmpfile, O_WRONLY | O_CREAT | O_TRUNC);

		if (f != NULL)
		{
			db_write_flatfile(f, F_TINYMUSH4, UNLOAD_VERSION | UNLOAD_OUTFLAGS);
			tf_fclose(f);
		}
		else
		{
			log_perror("DMP", "FAIL", "Opening crash file", tmpfile);
		}

		break;

	case DUMP_DB_RESTART:
		db_write();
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
		f = tf_fopen(tmpfile, O_WRONLY | O_CREAT | O_TRUNC);

		if (f != NULL)
		{
			db_write_flatfile(f, F_TINYMUSH4, UNLOAD_VERSION | UNLOAD_OUTFLAGS);
			tf_fclose(f);
		}
		else
		{
			log_perror("DMP", "FAIL", "Opening flatfile", tmpfile);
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

	case DUMP_DB_KILLED:
		XSPRINTF(tmpfile, "%s/%s.KILLED", mushconf.bakhome, mushconf.db_file);
		f = tf_fopen(tmpfile, O_WRONLY | O_CREAT | O_TRUNC);

		if (f != NULL)
		{
			/*
			 * Write a flatfile
			 */
			db_write_flatfile(f, F_TINYMUSH4, UNLOAD_VERSION | UNLOAD_OUTFLAGS);
			tf_fclose(f);
		}
		else
		{
			log_perror("DMP", "FAIL", "Opening killed file", tmpfile);
		}

		break;

	default:
		db_write();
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
}

void dump_database(void)
{
	mushstate.epoch++;
	mushstate.dumping = 1;
	log_write(LOG_DBSAVES, "DMP", "DUMP", "Dumping: %s.#%d#", mushconf.db_file, mushstate.epoch);
	al_store(); /* Persist any in-memory attribute list before sync */
	pcache_sync();
	db_sync_attributes();
	dump_database_internal(DUMP_DB_NORMAL);
	log_write(LOG_DBSAVES, "DMP", "DONE", "Dump complete: %s.#%d#", mushconf.db_file, mushstate.epoch);
	mushstate.dumping = 0;
}

void fork_and_dump(dbref player, dbref cause, int key)
{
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

	if (!(key & DUMP_FLATFILE))
	{
		db_sync_attributes();

		if ((key & DUMP_OPTIMIZE) || (mushconf.dbopt_interval && (mushstate.epoch % mushconf.dbopt_interval == 0)))
		{
            /* Journaliser le début/fin de l'optimisation côté commande */
            log_write(LOG_DBSAVES, "DMP", "OPT", "Optimize start: %s.#%d#", mushconf.db_file, mushstate.epoch);
			dddb_optimize();
            log_write(LOG_DBSAVES, "DMP", "OPT", "Optimize done: %s.#%d#", mushconf.db_file, mushstate.epoch);
		}
	}

	if (!key || (key & DUMP_STRUCT) || (key & DUMP_FLATFILE))
	{
		if (mushconf.fork_dump)
		{
			dddb_commit(); /* The child must not have a transaction of the parent */
			mushstate.dumper = fork();
		}
		else
		{
			mushstate.dumper = 0;
		}

		if (mushstate.dumper == 0)
		{
			if (key & DUMP_FLATFILE)
			{
				dump_database_internal(DUMP_DB_FLATFILE);
			}
			else
			{
				dump_database_internal(DUMP_DB_NORMAL);
			}

			if (mushconf.fork_dump)
			{
				_exit(EXIT_SUCCESS);
			}
		}
		else if (mushstate.dumper < 0)
		{
			log_perror("DMP", "FORK", NULL, "fork()");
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

	if (!Quiet(player) && (player != NOTHING))
	{
		notify(player, "Done");
	}
}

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

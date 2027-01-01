/**
 * @file db_records.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Objects and attribute names in the database: reading and writing their records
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
#include <string.h>

/**
 * @brief Read a DB
 *
 * @return int
 */
int db_read(void)
{
	UDB_DATA key, data;
	int *c = NULL, vattr_flags = 0, i = 0, j = 0, blksize = 0, num = 0;
	char *s = NULL;
	struct timeval obj_time;

	/**
	 * Fetch the database info
	 *
	 */
	key.dptr = "TM3";
	key.dsize = strlen("TM3") + 1;
	data = db_get(key, DBTYPE_DBINFO);

	if (!data.dptr)
	{
		log_write(LOG_ALWAYS, "DBR", "LOAD", "Could not open main record");
		return -1;
	}

	/**
	 * Unroll the data returned
	 *
	 */
	c = data.dptr;
	XMEMCPY((void *)&mushstate.min_size, (void *)c, sizeof(int));
	c++;
	XMEMCPY((void *)&mushstate.attr_next, (void *)c, sizeof(int));
	c++;
	XMEMCPY((void *)&mushstate.record_players, (void *)c, sizeof(int));
	c++;
	XMEMCPY((void *)&mushstate.moduletype_top, (void *)c, sizeof(int));
	XFREE(data.dptr);
	set_next_attribute(mushstate.attr_next);

	/**
	 * Load the attribute numbers
	 *
	 */
	blksize = ATRNUM_BLOCK_SIZE;

	for (i = 0; i <= ENTRY_NUM_BLOCKS(mushstate.attr_next, blksize); i++)
	{
		key.dptr = &i;
		key.dsize = sizeof(int);
		data = db_get(key, DBTYPE_ATRNUM);

		if (data.dptr)
		{
			/**
			 * Unroll the data into flags and name
			 *
			 */
			s = data.dptr;

			while ((s - (char *)data.dptr) < data.dsize)
			{
				const int left = data.dsize - (int)(s - (char *)data.dptr), header = 2 * sizeof(int);
				const char *end = (left > header) ? memchr(s + header, '\0', left - header) : NULL;

				if (end)
				{
					XMEMCPY((void *)&j, (void *)s, sizeof(int));
				}

				/* With a wrong name or number, the next dump would damage the good ones */
				if (!end || j < A_USER_START || j >= mushstate.attr_next)
				{
					log_write(LOG_ALWAYS, "DBR", "LOAD", "The names of the attributes are damaged in the database: restore the last backup.");
					XFREE(data.dptr);
					return -1;
				}

				XMEMCPY((void *)&vattr_flags, (void *)(s + sizeof(int)), sizeof(int));
				vattr_define(s + header, j, vattr_flags);
				s += end + 1 - s;
			}

			XFREE(data.dptr);
		}
	}

	/**
	 * Load the object structures
	 *
	 */
	if (mushstate.standalone)
	{
		log_write(LOG_ALWAYS, "DBR", "LOAD", "Reading ");
	}

	blksize = OBJECT_BLOCK_SIZE;

	for (i = 0; i <= ENTRY_NUM_BLOCKS(mushstate.min_size, blksize); i++)
	{
		key.dptr = &i;
		key.dsize = sizeof(int);
		data = db_get(key, DBTYPE_OBJECT);

		if (data.dptr)
		{

			/**
			 * Unroll the data into objnum and object
			 *
			 */
			s = data.dptr;

			while ((s - (char *)data.dptr) < data.dsize)
			{
				num = -1;

				if (data.dsize - (s - (char *)data.dptr) >= (long)(sizeof(int) + sizeof(DUMPOBJ)))
				{
					XMEMCPY((void *)&num, (void *)s, sizeof(int));
				}

				if (num < 0)
				{
					log_write(LOG_ALWAYS, "DBR", "LOAD", "The objects are damaged in the database: restore the last backup.");
					XFREE(data.dptr);
					return -1;
				}

				s += sizeof(int);
				db_grow(num + 1);

				if (mushstate.standalone && !(num % 100))
				{
					log_write_raw(1, ".");
				}

				/**
				 * We read the entire object structure in and copy it into place
				 *
				 */
				XMEMCPY((void *)&(db[num]), (void *)s, sizeof(DUMPOBJ));
				s += sizeof(DUMPOBJ);

				if (mushconf.lag_check_clk)
				{
					obj_time.tv_sec = obj_time.tv_usec = 0;
					db[num].cpu_time_used.tv_sec = obj_time.tv_sec;
					db[num].cpu_time_used.tv_usec = obj_time.tv_usec;
				}

				s_StackCount(num, 0);
				s_VarsCount(num, 0);
				s_StructCount(num, 0);
				s_InstanceCount(num, 0);
				/**
				 * Check to see if it's a player
				 *
				 */
				if (Typeof(num) == TYPE_PLAYER)
				{
					c_Connected(num);
				}

				s_Clean(num);
			}

			XFREE(data.dptr);
		}
	}

	module_flags_read();

	if (!mushstate.standalone)
	{
		load_player_names();
	}

	if (mushstate.standalone)
	{
		log_write_raw(1, "\n");
	}

	return (0);
}

/**
 * @brief Consider that all the objects and names of attributes changed
 *
 * The write of some of them failed: they must be written again.
 */
static void db_set_dirty(void)
{
	mushstate.vattrs_deleted = true;
	module_flags_set_dirty();

	for (dbref thing = 0; thing < mushstate.db_top; thing++)
	{
		db[thing].flags3 |= DIRTY;
	}

	for (int number = A_USER_START; number < mushstate.attr_next; number++)
	{
		VATTR *vp = (VATTR *)anum_table[number];

		if (vp)
		{
			vp->flags |= AF_DIRTY;
		}
	}
}

/**
 * @brief Write DB to file
 *
 * @return dbref
 */
dbref db_write(void)
{
	VATTR *vp = NULL;
	UDB_DATA key, data;
	int *c = NULL, blksize = 0, num = 0, i = 0, j = 0, k = 0, dirty = 0, len = 0;
	char *s = NULL;
	bool failed = false;

	al_store();

	if (mushstate.standalone)
	{
		log_write_raw(1, "Writing ");
	}

	/**
	 * Lock the database
	 *
	 */
	db_lock();

	/**
	 * Write database information
	 *
	 */
	i = mushstate.attr_next;

	/**
	 * Roll up various parameters needed for startup into one record.
	 * This should be the only data record of its type
	 *
	 */
	c = data.dptr = (int *)XMALLOC(4 * sizeof(int), "c");
	XMEMCPY((void *)c, (void *)&mushstate.db_top, sizeof(int));
	c++;
	XMEMCPY((void *)c, (void *)&i, sizeof(int));
	c++;
	XMEMCPY((void *)c, (void *)&mushstate.record_players, sizeof(int));
	c++;
	XMEMCPY((void *)c, (void *)&mushstate.moduletype_top, sizeof(int));

	/**
	 * "TM3" is our unique key
	 *
	 */
	key.dptr = "TM3";
	key.dsize = strlen("TM3") + 1;
	data.dsize = 4 * sizeof(int);
	failed |= db_put(key, data, DBTYPE_DBINFO) != 0;
	XFREE(data.dptr);

	/**
	 * Dump user-named attribute info
	 *
	 * First, calculate the number of attribute entries we can fit in a
	 * block, allowing for some minor DBM key overhead. This should not
	 * change unless the size of VNAME_SIZE or LBUF_SIZE changes, in
	 * which case you'd have to reload anyway
	 *
	 */
	blksize = ATRNUM_BLOCK_SIZE;

	/**
	 * Step through the attribute number array, writing stuff in 'num'
	 * sized chunks
	 *
	 */
	data.dptr = (char *)XMALLOC(ATRNUM_BLOCK_BYTES, "data.dptr");

	for (i = 0; i <= ENTRY_NUM_BLOCKS(mushstate.attr_next, blksize); i++)
	{
		dirty = 0;
		num = 0;
		s = data.dptr;

		for (j = ENTRY_BLOCK_STARTS(i, blksize); (j <= ENTRY_BLOCK_ENDS(i, blksize)) && (j < mushstate.attr_next); j++)
		{
			if (j < A_USER_START)
			{
				continue;
			}

			vp = (VATTR *)anum_table[j];

			if (vp && !(vp->flags & AF_DELETED))
			{
				if (!mushstate.standalone && !mushstate.vattrs_deleted)
				{
					if (vp->flags & AF_DIRTY)
					{
						/**
						 * Only write the dirty attribute numbers and clear the flag
						 *
						 */
						vp->flags &= ~AF_DIRTY;
						dirty = 1;
					}
				}
				else
				{
					/* The entry that was deleted cannot tell in which block it was */
					vp->flags &= ~AF_DIRTY;
					dirty = 1;
				}

				num++;
			}
		}

		if (!num)
		{
			/**
			 * No valid attributes in this block, delete it
			 *
			 */
			key.dptr = &i;
			key.dsize = sizeof(int);
			db_del(key, DBTYPE_ATRNUM);
		}

		if (dirty)
		{
			/**
			 * Something is dirty in this block, write all of the
			 * attribute numbers in this block
			 *
			 */
			for (j = 0; (j < blksize) && ((ENTRY_BLOCK_STARTS(i, blksize) + j) < mushstate.attr_next); j++)
			{
				/**
				 * j is an offset of attribute numbers into
				 * the current block
				 *
				 */
				if ((ENTRY_BLOCK_STARTS(i, blksize) + j) < A_USER_START)
				{
					continue;
				}

				vp = (VATTR *)anum_table[ENTRY_BLOCK_STARTS(i, blksize) + j];

				if (vp && !(vp->flags & AF_DELETED))
				{
					len = strlen(vp->name) + 1;
					XMEMCPY((void *)s, (void *)&vp->number, sizeof(int));
					s += sizeof(int);
					XMEMCPY((void *)s, (void *)&vp->flags, sizeof(int));
					s += sizeof(int);
					XMEMCPY((void *)s, (void *)vp->name, len);
					s += len;
				}
			}

			/**
			 * Write the block: Block number is our key
			 *
			 */
			key.dptr = &i;
			key.dsize = sizeof(int);
			data.dsize = s - (char *)data.dptr;
			failed |= db_put(key, data, DBTYPE_ATRNUM) != 0;
		}
	}

	XFREE(data.dptr);

	/**
	 * Dump object structures using the same block-based method we use to
	 * dump attribute numbers
	 *
	 */
	blksize = OBJECT_BLOCK_SIZE;

	/**
	 * Step through the object structure array, writing stuff in 'num'
	 * sized chunks
	 *
	 */
	data.dptr = (char *)XMALLOC(OBJECT_BLOCK_BYTES, "data.dptr");

	for (i = 0; i <= ENTRY_NUM_BLOCKS(mushstate.db_top, blksize); i++)
	{
		dirty = 0;
		num = 0;
		s = data.dptr;

		for (j = ENTRY_BLOCK_STARTS(i, blksize); (j <= ENTRY_BLOCK_ENDS(i, blksize)) && (j < mushstate.db_top); j++)
		{
			if (mushstate.standalone && !(j % 100))
			{
				log_write_raw(1, ".");
			}

			/**
			 * Only write the dirty objects and clear the flag. An object
			 * that was destroyed also changes its block.
			 *
			 */
			if (mushstate.standalone || (Flags3(j) & DIRTY))
			{
				s_Clean(j);
				dirty = 1;
			}

			if (!isGarbage(j))
			{
				num++;
			}
		}

		if (!num)
		{
			/**
			 * No valid objects in this block, delete it
			 *
			 */
			key.dptr = &i;
			key.dsize = sizeof(int);
			db_del(key, DBTYPE_OBJECT);
		}
		else if (dirty)
		{
			/**
			 * Something is dirty in this block, write all of the
			 * objects in this block
			 *
			 */
			for (j = 0; (j < blksize) && ((ENTRY_BLOCK_STARTS(i, blksize) + j) < mushstate.db_top); j++)
			{
				/**
				 * j is an offset of object numbers into the current block
				 *
				 */
				k = ENTRY_BLOCK_STARTS(i, blksize) + j;

				/* An object that waits for its destruction is still in the lists of others: the next dbck needs it */
				if (!isGarbage(k))
				{
					XMEMCPY((void *)s, (void *)&k, sizeof(int));
					s += sizeof(int);
					XMEMCPY((void *)s, (void *)&(db[k]), sizeof(DUMPOBJ));
					s += sizeof(DUMPOBJ);
				}
			}

			/**
			 * Write the block: Block number is our key
			 *
			 */
			key.dptr = &i;
			key.dsize = sizeof(int);
			data.dsize = s - (char *)data.dptr;
			failed |= db_put(key, data, DBTYPE_OBJECT) != 0;
		}
	}

	XFREE(data.dptr);

	failed |= !module_flags_write();

	/**
	 * Unlock the database
	 *
	 */
	db_unlock();

	mushstate.vattrs_deleted = false;

	if (failed)
	{
		db_set_dirty();
	}

	if (mushstate.standalone)
	{
		log_write_raw(1, "\n");
	}

	return (mushstate.db_top);
}

/**
 * @brief Tell if an object or the name of an attribute changed since db_write()
 *
 * @return bool
 */
static bool db_is_dirty(void)
{
	if (mushstate.vattrs_deleted || module_flags_changed())
	{
		return true;
	}

	for (dbref thing = 0; thing < mushstate.db_top; thing++)
	{
		if (Flags3(thing) & DIRTY)
		{
			return true;
		}
	}

	for (int number = A_USER_START; number < mushstate.attr_next; number++)
	{
		VATTR *vp = (VATTR *)anum_table[number];

		if (vp && (vp->flags & AF_DIRTY))
		{
			return true;
		}
	}

	return false;
}

/**
 * @brief Commit what is written. If it fails, everything is written again later.
 */
bool db_commit(void)
{
	if (dddb_commit() != 0)
	{
		/* The names of the objects are attributes too */
		attrib_set_dirty();
		db_set_dirty();
		return false;
	}

	return true;
}

/**
 * @brief Write the changes to the database every db_commit_interval seconds, or sooner after many writes.
 * Called between two commands, and never during one.
 *
 * Objects, names of attributes and attributes are committed together: a server
 * that is killed finds its database as it was at one moment.
 */
void db_save_changes(void)
{
	static time_t last = 0;
	time_t now = time(NULL);

	/* The clock can go back */
	if (now >= last && now - last < mushconf.db_commit_interval && !dddb_is_full())
	{
		return;
	}

	last = now;
	al_store();
	db_lock();
	attrib_sync();
	db_unlock();

	/* The process that dumps the database already writes them */
	if (!mushstate.dumping && db_is_dirty())
	{
		db_write();
	}

	db_commit();

	/* After the objects: the mail and the channels name them */
	db_module_save_changes();
}

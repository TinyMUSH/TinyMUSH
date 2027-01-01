/**
 * @file db_backend_lmdb.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief LMDB database backend implementation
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
#include <errno.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <lmdb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <stdint.h>
#include <stddef.h>
#include <time.h>

/* LMDB-specific state */
static char *lmdb_dbfile = DEFAULT_DBMCHUNKFILE;
static int lmdb_db_initted = 0;
static MDB_env *lmdb_env = NULL;
static MDB_dbi lmdb_dbi = 0;

/* LMDB map sizing (default 1 GB, grows as needed up to 16 GB) */
#define LMDB_DEFAULT_MAPSIZE (1UL * 1024UL * 1024UL * 1024UL)
#define LMDB_MAX_MAPSIZE (16UL * 1024UL * 1024UL * 1024UL)
#define LMDB_MAP_GROWTH_FACTOR 2UL
static size_t lmdb_mapsize = LMDB_DEFAULT_MAPSIZE;

/*
 * Each commit waits for the disk, so writes share one transaction, committed after
 * db_commit_interval seconds. After a power failure, the database is as it was at the last commit.
 */
static MDB_txn *lmdb_batch = NULL;    /* Transaction with the writes to commit, or NULL */
static MDB_txn *lmdb_reader = NULL;   /* Transaction for reading, used again for each read, or NULL */
static bool lmdb_child = false;         /* This process is a dump or a backup: its parent writes at the same time */
static size_t lmdb_batch_size = 0;    /* Estimated size of the pages that it changed */

/*
 * A commit in the middle of a command leaves half of its changes in the database if the server is
 * killed. So the transaction is committed between two commands when the changed pages reach a first
 * size, and during a command only when they reach a second one, that one command should not reach.
 */
#define LMDB_BATCH_FULL (64UL * 1024UL * 1024UL)
#define LMDB_BATCH_MAX (512UL * 1024UL * 1024UL)
#define LMDB_WRITE_COST (64UL * 1024UL)         /* Pages of the tree that a write can change, at most */
#define LMDB_PEEK_KEY 16                        /* Longest key of lmdb_peek(), which reads objects */

/*
 * LMDB is working. A fatal signal can come at that moment, and its handler also uses the database:
 * the transaction must then be left alone, because a commit could write half of a change.
 */
static volatile sig_atomic_t lmdb_busy = 0;

/**
 * @brief Start an operation. A signal in the middle of one must not start another one
 *
 * @return false if one is already running
 */
static bool lmdb_enter(void)
{
    if (lmdb_busy)
    {
        return false;
    }

    lmdb_busy = 1;
    atomic_signal_fence(memory_order_seq_cst);
    return true;
}

/** @brief End an operation */
static void lmdb_leave(void)
{
    atomic_signal_fence(memory_order_seq_cst);
    lmdb_busy = 0;
}

/* Some writes were lost since the last lmdb_commit(), which has to tell it */
static bool lmdb_lost = false;

static int lmdb_commit(void);
static int lmdb_commit_batch(void);

/**
 * @brief Choose if each commit waits for the disk
 *
 * @param flag 1 to wait, 0 not to
 */
static void lmdb_setsync(int flag)
{
    int rc;

    if (!lmdb_env) {
        return;
    }

    /* Keep it for the caller of dddb_commit(), who can write again */
    lmdb_lost = lmdb_commit() != 0;

    /* Note: mdb_env_set_flags can only change certain flags after open */
    rc = mdb_env_set_flags(lmdb_env, MDB_NOSYNC, flag == 0);
    if (rc != 0) {
        log_write(LOG_ALWAYS, "DB", "WARN", "lmdb_setsync: cannot set sync mode: %s", mdb_strerror(rc));
    } else {
        log_write(LOG_ALWAYS, "DB", "INFO", "LMDB: set sync mode to %s on %s.", 
                  flag ? "sync" : "async", lmdb_dbfile);

        /* What was committed in async mode may not be on the disk yet */
        if (flag && (rc = mdb_env_sync(lmdb_env, 1)) != 0)
        {
            log_write(LOG_ALWAYS, "DB", "WARN", "lmdb_setsync: mdb_env_sync failed: %s", mdb_strerror(rc));
        }
    }
}

/** @brief Forget the transaction for reading */
static void lmdb_free_reader(void)
{
    if (lmdb_reader)
    {
        mdb_txn_abort(lmdb_reader);
        lmdb_reader = NULL;
    }
}

/** @brief Grow the LMDB mapsize to accommodate additional writes */
static int lmdb_grow_mapsize(size_t minimum)
{
    MDB_envinfo info;
    size_t current;
    size_t target;
    int rc;

    if (!lmdb_env)
    {
        return 1;
    }

    rc = mdb_env_info(lmdb_env, &info);
    if (rc != 0)
    {
        log_write(LOG_ALWAYS, "DB", "WARN", "lmdb_grow_mapsize: mdb_env_info failed: %s", mdb_strerror(rc));
        return 1;
    }

    current = (size_t)info.me_mapsize;
    target = current;

    if (target < LMDB_DEFAULT_MAPSIZE)
    {
        target = LMDB_DEFAULT_MAPSIZE;
    }

    if (minimum > target)
    {
        target = minimum;
    }

    while (target < minimum && target <= (LMDB_MAX_MAPSIZE / LMDB_MAP_GROWTH_FACTOR))
    {
        target *= LMDB_MAP_GROWTH_FACTOR;
    }

    if (target > LMDB_MAX_MAPSIZE)
    {
        target = LMDB_MAX_MAPSIZE;
    }

    if (target <= current)
    {
        return 1;
    }

    rc = mdb_env_set_mapsize(lmdb_env, target);
    if (rc != 0)
    {
        log_write(LOG_ALWAYS, "DB", "WARN", "lmdb_grow_mapsize: mdb_env_set_mapsize failed: %s", mdb_strerror(rc));
        return 1;
    }

    lmdb_mapsize = target;
    log_write(LOG_ALWAYS, "DB", "INFO", "LMDB: grew map to %zu bytes", target);
    return 0;
}

/** @brief Commit the shared transaction, if there is one */
static int lmdb_commit_batch(void)
{
    MDB_txn *txn = lmdb_batch;
    int rc;

    if (!txn)
    {
        return 0;
    }

    lmdb_batch = NULL;
    lmdb_batch_size = 0;

    if ((rc = mdb_txn_commit(txn)) != 0)
    {
        log_write(LOG_ALWAYS, "DB", "FAIL", "lmdb_commit: the last changes are not written, and can be lost: %s", mdb_strerror(rc));
        lmdb_lost = true;
        return 1;
    }

    return 0;
}

/**
 * @brief Commit the shared transaction
 *
 * @return 0 if nothing was lost since the last call
 */
static int lmdb_commit(void)
{
    int rc;

    if (!lmdb_enter())
    {
        return 1;
    }

    lmdb_commit_batch();
    /* Also those of the commits between two writes, when the transaction was too big */
    rc = lmdb_lost;
    lmdb_lost = false;
    lmdb_leave();
    return rc;
}

/** @brief The shared transaction is big enough to commit it before the end of db_commit_interval */
static bool lmdb_is_full(void)
{
    return lmdb_batch_size >= LMDB_BATCH_FULL;
}

/**
 * @brief Get the shared transaction, ready for a write of this size
 *
 * A transaction that fills the map is lost as a whole, so the map must grow before that. It can only grow between
 * transactions.
 */
static MDB_txn *lmdb_write_begin(size_t size)
{
    MDB_envinfo info;
    MDB_stat st;
    int rc;

    size += LMDB_WRITE_COST;

    if (lmdb_batch && lmdb_batch_size + size > LMDB_BATCH_MAX)
    {
        lmdb_commit_batch();
    }

    if (!lmdb_batch)
    {
        if ((mdb_env_info(lmdb_env, &info) == 0) && (mdb_env_stat(lmdb_env, &st) == 0) &&
            ((info.me_last_pgno + 1) * st.ms_psize + size + LMDB_BATCH_MAX + LMDB_BATCH_FULL > info.me_mapsize))
        {
            lmdb_grow_mapsize(info.me_mapsize * LMDB_MAP_GROWTH_FACTOR);
        }

        if ((rc = mdb_txn_begin(lmdb_env, NULL, 0, &lmdb_batch)) != 0)
        {
            log_write(LOG_ALWAYS, "DB", "WARN", "lmdb_write_begin: mdb_txn_begin failed: %s", mdb_strerror(rc));
            lmdb_batch = NULL;
            return NULL;
        }
    }

    lmdb_batch_size += size;
    return lmdb_batch;
}

/**
 * @brief End a write: commit it now if writes are not grouped
 *
 * @param rc   Result of the write
 * @param what What was written, for the log
 */
static int lmdb_write_end(int rc, const char *what)
{
    if (rc != 0 && rc != MDB_NOTFOUND)
    {
        log_write(LOG_ALWAYS, "DB", "FAIL", "%s failed: %s", what, mdb_strerror(rc));

        /* A wrong key or value leaves the transaction usable. After anything else, it can only be given up. */
        if (rc != MDB_BAD_VALSIZE && rc != EINVAL)
        {
            log_write(LOG_ALWAYS, "DB", "FAIL", "The last changes of attributes are lost");
            lmdb_lost = true;
            mdb_txn_abort(lmdb_batch);
            lmdb_batch = NULL;
            lmdb_batch_size = 0;
        }

        return 1;
    }

    return (!mushstate.standalone && mushconf.db_commit_interval <= 0) ? lmdb_commit_batch() : 0;
}

/**
 * @brief Nothing: LMDB does it by itself
 *
 * @return Always 0
 */
static int lmdb_optimize(void)
{
    /* LMDB doesn't require manual optimization like GDBM */
    /* It automatically manages space and coalesces pages */
    log_write(LOG_ALWAYS, "DB", "INFO", "LMDB: optimization not required (automatic)");
    return 0;
}

/**
 * @brief Say in the log if the database comes from LMDB 0.9 or 1.0, and this server uses the other one
 *
 * LMDB only says that it is not an LMDB file, as for a damaged database.
 */
static void explain_other_version(const char *tmpdir)
{
    /* The header of the first page got longer in LMDB 1.0. The magic number comes after it */
    static const struct
    {
        size_t place;
        uint32_t version;
        const char *name;
    } formats[] = {{16, 1, "0.9"}, {24, 3, "1.0"}};
    const uint32_t magic = 0xBEEFC0DE;
    const int ours = (MDB_VERSION_MAJOR > 0) ? 1 : 0;
    unsigned char head[32];
    char *path = XASPRINTF("path", "%s/data.mdb", tmpdir);
    FILE *f = fopen(path, "rb");
    size_t got = f ? fread(head, 1, sizeof(head), f) : 0;

    if (f)
    {
        fclose(f);
    }

    XFREE(path);

    if (got == sizeof(head) && !memcmp(head + formats[!ours].place, &magic, sizeof(magic)) && !memcmp(head + formats[!ours].place + sizeof(magic), &formats[!ours].version, sizeof(uint32_t)))
    {
        log_write(LOG_ALWAYS, "DB", "FAIL", "This database was written by LMDB %s, and this server uses LMDB %d.%d, which cannot read it. Nothing was changed.", formats[!ours].name, MDB_VERSION_MAJOR, MDB_VERSION_MINOR);
        log_write(LOG_ALWAYS, "DB", "FAIL", "Export it to a flatfile with a server that uses LMDB %s, move %s to another place, then load the flatfile with --load-flatfile.", formats[!ours].name, tmpdir);
    }
}

/**
 * @brief Open the database, or create it
 *
 * @return 0 if it worked
 */
static int lmdb_init(void)
{
    char *tmpfile;
    char *tmpdir;
    int rc;
    MDB_txn *txn = NULL;
    MDB_envinfo info;
    struct stat st;

    if (!mushstate.standalone)
    {
        tmpfile = XASPRINTF("tmpfile", "%s/%s", mushconf.dbhome, lmdb_dbfile);
    }
    else
    {
        tmpfile = XSTRDUP(lmdb_dbfile, "tmpfile");
    }

    /* LMDB needs a directory, not a file */
    tmpdir = XASPRINTF("tmpdir", "%s.lmdb", tmpfile);
    
    /* Create directory if it doesn't exist */
    if (stat(tmpdir, &st) != 0) {
        if (mkdir(tmpdir, 0700) != 0) {
            log_write(LOG_ALWAYS, "DB", "WARN", "lmdb_init: cannot create directory %s", tmpdir);
            XFREE(tmpfile);
            XFREE(tmpdir);
            return (1);
        }
    }
    
    log_write(LOG_ALWAYS, "DB", "INFO", "LMDB: opening %s", tmpdir);

    /* Create LMDB environment */
    rc = mdb_env_create(&lmdb_env);
    if (rc != 0) {
        log_write(LOG_ALWAYS, "DB", "WARN", "lmdb_init: mdb_env_create failed: %s", mdb_strerror(rc));
        XFREE(tmpfile);
        XFREE(tmpdir);
        return (1);
    }

    /* Set map size (1 GB default, can grow) */
    rc = mdb_env_set_mapsize(lmdb_env, LMDB_DEFAULT_MAPSIZE);
    if (rc != 0) {
        log_write(LOG_ALWAYS, "DB", "WARN", "lmdb_init: mdb_env_set_mapsize failed: %s", mdb_strerror(rc));
        mdb_env_close(lmdb_env);
        lmdb_env = NULL;
        XFREE(tmpfile);
        XFREE(tmpdir);
        return (1);
    }

    lmdb_mapsize = LMDB_DEFAULT_MAPSIZE;

    /* Set max databases (we only use 1, but allow expansion) */
    rc = mdb_env_set_maxdbs(lmdb_env, 1);
    if (rc != 0) {
        log_write(LOG_ALWAYS, "DB", "WARN", "lmdb_init: mdb_env_set_maxdbs failed: %s", mdb_strerror(rc));
        mdb_env_close(lmdb_env);
        lmdb_env = NULL;
        XFREE(tmpfile);
        XFREE(tmpdir);
        return (1);
    }

    /* Open environment - use MDB_NOSYNC for standalone mode. LMDB expects a directory. */
    unsigned int env_flags = 0;
    if (mushstate.standalone) {
        env_flags |= MDB_NOSYNC;
    }
    
    rc = mdb_env_open(lmdb_env, tmpdir, env_flags, 0600);
    if (rc != 0) {
        log_write(LOG_ALWAYS, "DB", "WARN", "lmdb_init: mdb_env_open failed on %s: %s", tmpdir, mdb_strerror(rc));

        if (rc == MDB_INVALID || rc == MDB_VERSION_MISMATCH) {
            explain_other_version(tmpdir);
        }

        mdb_env_close(lmdb_env);
        lmdb_env = NULL;
        XFREE(tmpfile);
        XFREE(tmpdir);
        return (1);
    }

    rc = mdb_env_info(lmdb_env, &info);
    if (rc == 0) {
        lmdb_mapsize = (size_t)info.me_mapsize;
    } else {
        log_write(LOG_ALWAYS, "DB", "WARN", "lmdb_init: mdb_env_info failed: %s", mdb_strerror(rc));
    }

    /* Open main database */
    rc = mdb_txn_begin(lmdb_env, NULL, 0, &txn);
    if (rc != 0) {
        log_write(LOG_ALWAYS, "DB", "WARN", "lmdb_init: mdb_txn_begin failed: %s", mdb_strerror(rc));
        mdb_env_close(lmdb_env);
        lmdb_env = NULL;
        XFREE(tmpfile);
        XFREE(tmpdir);
        return (1);
    }

    rc = mdb_dbi_open(txn, NULL, MDB_CREATE, &lmdb_dbi);
    if (rc != 0) {
        log_write(LOG_ALWAYS, "DB", "WARN", "lmdb_init: mdb_dbi_open failed: %s", mdb_strerror(rc));
        mdb_txn_abort(txn);
        mdb_env_close(lmdb_env);
        lmdb_env = NULL;
        XFREE(tmpfile);
        XFREE(tmpdir);
        return (1);
    }

    rc = mdb_txn_commit(txn);
    if (rc != 0) {
        log_write(LOG_ALWAYS, "DB", "WARN", "lmdb_init: mdb_txn_commit failed: %s", mdb_strerror(rc));
        mdb_env_close(lmdb_env);
        lmdb_env = NULL;
        XFREE(tmpfile);
        XFREE(tmpdir);
        return (1);
    }

    /* LMDB doesn't use file descriptors in the same way as GDBM */
    mushstate.dbm_fd = -1;
    lmdb_db_initted = 1;
    
    XFREE(tmpfile);
    XFREE(tmpdir);
    return (0);
}

/**
 * @brief Choose the file, before lmdb_init()
 *
 * @param fil File
 * @return 0 if it worked, 1 if the database is already open
 */
static int lmdb_setfile(char *fil)
{
    char *xp;

    if (lmdb_db_initted)
    {
        return (1);
    }

    xp = XSTRDUP(fil, "xp");
    if (xp == (char *)0)
    {
        return (1);
    }

    lmdb_dbfile = xp;
    return (0);
}

/**
 * @brief Commit what is left, and close the database
 *
 * @return false if something could not be written
 */
static bool lmdb_close(void)
{
    log_write(LOG_ALWAYS, "DB", "INFO", "LMDB: closing %s", lmdb_dbfile);

    if (lmdb_busy)
    {
        log_write(LOG_ALWAYS, "DB", "FAIL", "LMDB: crash during an operation, the last changes of attributes are lost");
    }
    else if (lmdb_env != NULL)
    {
        lmdb_commit();
        lmdb_free_reader();
        mdb_env_sync(lmdb_env, 1); /* Closing does not do it */
        mdb_env_close(lmdb_env);
        lmdb_env = NULL;
    }

    lmdb_db_initted = 0;
    lmdb_mapsize = LMDB_DEFAULT_MAPSIZE;
    return true;
}

/**
 * @brief Get a transaction to read: the shared one, which sees the writes that are not committed yet, or the one for reading
 *
 * @return NULL after an error
 */
static MDB_txn *lmdb_read_begin(void)
{
    int rc;

    if (lmdb_batch)
    {
        return lmdb_batch;
    }

    rc = lmdb_reader ? mdb_txn_renew(lmdb_reader) : mdb_txn_begin(lmdb_env, NULL, MDB_RDONLY, &lmdb_reader);

    if (rc != 0)
    {
        log_write(LOG_ALWAYS, "DB", "WARN", "lmdb_read_begin: cannot start a transaction: %s", mdb_strerror(rc));
        lmdb_free_reader();
        return NULL;
    }

    return lmdb_reader;
}

/** @brief End a read. The transaction for reading is kept: a new one for each read takes longer than the read */
static void lmdb_read_end(MDB_txn *txn)
{
    if (txn != lmdb_batch)
    {
        mdb_txn_reset(txn);
    }
}

/**
 * @brief Look at a record in the memory of LMDB, without a copy
 *
 * @param gamekey  Key
 * @param type     DBTYPE_*
 * @param gamedata Gets the record, or a NULL pointer if there is none. Only a commit can change these pages, and this
 *                 process makes none before its next write
 * @return false if the database cannot be used now
 */
static bool lmdb_peek(UDB_DATA gamekey, unsigned int type, UDB_DATA *gamedata)
{
    char keybuf[LMDB_PEEK_KEY + sizeof(unsigned int)];
    MDB_val key = {0, keybuf}, data = {0, NULL};
    MDB_txn *txn;
    int rc;

    /* With another process that commits, these pages could change before the caller copies them */
    if (lmdb_child || mushstate.dumper > 0 || !lmdb_db_initted || !gamekey.dptr || gamekey.dsize < 0 || gamekey.dsize > LMDB_PEEK_KEY || !lmdb_enter())
    {
        return false;
    }

    XMEMCPY(keybuf, gamekey.dptr, gamekey.dsize);
    XMEMCPY(keybuf + gamekey.dsize, &type, sizeof(type));
    key.mv_size = (size_t)gamekey.dsize + sizeof(type);

    if ((txn = lmdb_read_begin()) == NULL)
    {
        lmdb_leave();
        return false;
    }

    rc = mdb_get(txn, lmdb_dbi, &key, &data);
    lmdb_read_end(txn);
    lmdb_leave();
    gamedata->dptr = rc == 0 ? data.mv_data : NULL;
    gamedata->dsize = rc == 0 ? (int)data.mv_size : 0;
    return rc == 0 || rc == MDB_NOTFOUND;
}

/**
 * @brief Read a record
 *
 * @param gamekey Key
 * @param type    DBTYPE_*: each type has its own keys
 * @return The record, to free with XFREE(), or a NULL pointer
 */
static UDB_DATA lmdb_get(UDB_DATA gamekey, unsigned int type)
{
    UDB_DATA gamedata;
    MDB_txn *txn = NULL;
    MDB_val key, data;
    char *keybuf;
    size_t keylen;
    int rc;

    gamedata.dptr = NULL;
    gamedata.dsize = 0;

    if (!lmdb_db_initted || !gamekey.dptr || gamekey.dsize < 0)
    {
        return gamedata;
    }

    keylen = (size_t)gamekey.dsize + sizeof(unsigned int);
    if (keylen > INT_MAX)
    {
        return gamedata;
    }

    /* Construct composite key */
    keybuf = (char *)XMALLOC(keylen, "keybuf");
    XMEMCPY((void *)keybuf, gamekey.dptr, gamekey.dsize);
    XMEMCPY((void *)(keybuf + gamekey.dsize), (void *)&type, sizeof(unsigned int));

    key.mv_data = keybuf;
    key.mv_size = keylen;

    if (!lmdb_enter())
    {
        XFREE(keybuf);
        return gamedata;
    }

    if ((txn = lmdb_read_begin()) == NULL) {
        lmdb_leave();
        XFREE(keybuf);
        return gamedata;
    }

    /* Fetch data */
    rc = mdb_get(txn, lmdb_dbi, &key, &data);
    if (rc == 0) {
        /* Found - copy data (caller must free) */
        gamedata.dptr = (char *)XMALLOC(data.mv_size, "gamedata.dptr");
        XMEMCPY(gamedata.dptr, data.mv_data, data.mv_size);
        gamedata.dsize = (int)data.mv_size;
    } else if (rc != MDB_NOTFOUND) {
        log_write(LOG_ALWAYS, "DB", "WARN", "lmdb_get: mdb_get failed: %s", mdb_strerror(rc));
    }

    lmdb_read_end(txn);
    lmdb_leave();
    XFREE(keybuf);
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
static int lmdb_put(UDB_DATA gamekey, UDB_DATA gamedata, unsigned int type)
{
    MDB_txn *txn = NULL;
    MDB_val key, data;
    char *keybuf;
    size_t keylen;
    int rc;

    if (!lmdb_db_initted || !gamekey.dptr || gamekey.dsize < 0)
    {
        return (1);
    }

    keylen = (size_t)gamekey.dsize + sizeof(unsigned int);
    if (keylen > INT_MAX)
    {
        return (1);
    }

    /* Construct composite key */
    keybuf = (char *)XMALLOC(keylen, "keybuf");
    XMEMCPY((void *)keybuf, gamekey.dptr, gamekey.dsize);
    XMEMCPY((void *)(keybuf + gamekey.dsize), (void *)&type, sizeof(unsigned int));

    key.mv_data = keybuf;
    key.mv_size = keylen;
    data.mv_data = gamedata.dptr;
    data.mv_size = gamedata.dsize;

    if (!lmdb_enter())
    {
        XFREE(keybuf);
        return (1);
    }

    txn = lmdb_write_begin(data.mv_size);
    rc = txn ? lmdb_write_end(mdb_put(txn, lmdb_dbi, &key, &data, 0), "lmdb_put: mdb_put") : 1;
    lmdb_leave();
    XFREE(keybuf);
    return rc;
}

/**
 * @brief Delete a record
 *
 * @param gamekey Key
 * @param type    DBTYPE_*
 * @return 0 if it worked
 */
static int lmdb_del(UDB_DATA gamekey, unsigned int type)
{
    MDB_txn *txn = NULL;
    MDB_val key;
    char *keybuf;
    size_t keylen;
    int rc;

    if (!lmdb_db_initted || !gamekey.dptr || gamekey.dsize < 0)
    {
        return (-1);
    }

    keylen = (size_t)gamekey.dsize + sizeof(unsigned int);
    if (keylen > INT_MAX)
    {
        return (1);
    }

    /* Construct composite key */
    keybuf = (char *)XMALLOC(keylen, "keybuf");
    XMEMCPY((void *)keybuf, gamekey.dptr, gamekey.dsize);
    XMEMCPY((void *)(keybuf + gamekey.dsize), (void *)&type, sizeof(unsigned int));

    key.mv_data = keybuf;
    key.mv_size = keylen;

    if (!lmdb_enter())
    {
        XFREE(keybuf);
        return (1);
    }

    txn = lmdb_write_begin(0);
    rc = txn ? lmdb_write_end(mdb_del(txn, lmdb_dbi, &key, NULL), "lmdb_del: mdb_del") : 1;
    lmdb_leave();
    XFREE(keybuf);
    return rc;
}

/** @brief This is now the process of a dump or of a backup */
static void lmdb_detach(void)
{
    lmdb_child = true;
}

/** @brief In the same transaction as the next writes: if the server stops before they are committed, nothing is lost */
static int lmdb_clear(void)
{
    MDB_txn *txn = NULL;
    int rc = 1;

    if (!lmdb_db_initted || !lmdb_enter())
    {
        return 1;
    }

    if ((txn = lmdb_write_begin(0)) != NULL)
    {
        rc = lmdb_write_end(mdb_drop(txn, lmdb_dbi, 0), "lmdb_clear: mdb_drop");
    }

    lmdb_leave();
    return rc;
}

/* LMDB backend structure */
db_backend_t lmdb_backend = {
    .name = "LMDB",
    .setsync = lmdb_setsync,
    .init = lmdb_init,
    .setfile = lmdb_setfile,
    .clear = lmdb_clear,
    .close = lmdb_close,
    .optimize = lmdb_optimize,
    .commit = lmdb_commit,
    .is_full = lmdb_is_full,
    .get = lmdb_get,
    .peek = lmdb_peek,
    .detach = lmdb_detach,
    .put = lmdb_put,
    .del = lmdb_del,
    .private_data = NULL
};

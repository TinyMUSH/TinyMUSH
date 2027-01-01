/**
 * @file db_backend_memory.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Database kept in memory, without any library: the disk only receives the changes
 * @ingroup db
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 * All the records are in a hash table. The file is only read when the server
 * starts. It has a header, then groups of records: first a complete copy of
 * the database, then the changes of each commit. Each group has a checksum: a
 * server that is killed while it writes the last one finds the database as it
 * was at the commit before. When the file has too many old records, a new
 * complete copy replaces it.
 */

#include "config.h"

#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"
#include "db_storage.h"

#include <errno.h>
#include <fcntl.h>
#include <libgen.h>
#include <limits.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#define MEMORY_MAGIC "TinyMUSH memory"     /* 16 bytes, with its end */
#define MEMORY_MARK "TMgroup"              /* 8 bytes, with its end */
#define MEMORY_VERSION 1
#define MEMORY_ORDER 0x01020304            /* Read as another number by a processor with another order of bytes */
#define MEMORY_FULL 1                      /* Group with all the database */
#define MEMORY_CHANGES 2                   /* Group with the changes of a commit */
#define MEMORY_WASTE (16UL * 1024UL * 1024UL) /* Old records that the file can always have */
#define MEMORY_BATCH_FULL (64UL * 1024UL * 1024UL) /* Changes to write before the end of db_commit_interval */
#define MEMORY_BUFFER 65536                /* Buffer of a complete copy, and of the changes at first */
#define MEMORY_LOCK_TRIES 50               /* Tenths of a second to wait for the end of another server */

/** @brief Start of the file */
typedef struct memory_header
{
    char magic[16];   /*!< MEMORY_MAGIC */
    uint32_t version; /*!< MEMORY_VERSION */
    uint32_t order;   /*!< MEMORY_ORDER */
} MEMORY_HEADER;

/** @brief Start of a group. Its records come next, then a checksum of 64 bits of both */
typedef struct memory_group
{
    char mark[8];  /*!< MEMORY_MARK */
    uint64_t kind; /*!< MEMORY_FULL or MEMORY_CHANGES */
    uint64_t size; /*!< Size of the records */
} MEMORY_GROUP;

/** @brief Start of a record in the file. Its key and its content come next */
typedef struct memory_change
{
    uint32_t type;     /*!< DBTYPE_* */
    uint32_t key_size; /*!< Size of the key */
    uint32_t size;     /*!< Size of the content */
    uint32_t deleted;  /*!< 1 if the record is deleted */
} MEMORY_CHANGE;

/** @brief Record in memory */
typedef struct memory_record
{
    struct memory_record *next; /*!< Next one with the same place in the table */
    uint64_t hash;              /*!< Hash of the type and of the key */
    uint32_t type;              /*!< DBTYPE_* */
    uint32_t key_size;          /*!< Size of the key */
    uint32_t size;              /*!< Size of the content */
    char data[];                /*!< Key, then content */
} MEMORY_RECORD;

static char *memory_dbfile = DEFAULT_DBMCHUNKFILE;
static char *memory_path = NULL;          /* File of the database */
static bool memory_open = false;
static bool memory_left = false;          /* This process only writes to its own memory */
static bool memory_sync = true;           /* Each commit waits for the disk */
static bool memory_unsynced = false;      /* Something was written without waiting */
static int memory_fd = -1;                /* -1 before the first commit of a new database */
static size_t memory_file_size = 0;       /* End of the last complete group */
static size_t memory_file_limit = 0;      /* Write a new complete copy when the file reaches this size */

static MEMORY_RECORD **memory_table = NULL;
static size_t memory_slots = 0;           /* Size of the table, a power of 2 */
static size_t memory_count = 0;           /* Number of records */
static size_t memory_live = 0;            /* Size of all the records in a complete copy */

static char *memory_changes = NULL;       /* Next group, with room for its start */
static size_t memory_changes_size = 0;
static size_t memory_changes_room = 0;
static bool memory_rewrite = false;       /* The next commit writes a complete copy */
static bool memory_failed = false;        /* The last commit failed */

/*
 * The table is changing, or the file. A fatal signal can come at that moment, and its handler also uses the database.
 */
static volatile sig_atomic_t memory_busy = 0;

/**
 * @brief Start an operation. A signal in the middle of one must not start another one
 *
 * @return false if one is already running
 */
static bool memory_enter(void)
{
    if (memory_busy)
    {
        return false;
    }

    memory_busy = 1;
    atomic_signal_fence(memory_order_seq_cst);
    return true;
}

/** @brief End an operation */
static void memory_leave(void)
{
    atomic_signal_fence(memory_order_seq_cst);
    memory_busy = 0;
}

/**
 * @brief Continue a checksum (FNV-1a, 64 bits)
 *
 * @param sum  Checksum of what comes before, or 0
 * @param data Data
 * @param size Size of the data
 */
static uint64_t memory_checksum(uint64_t sum, const void *data, size_t size)
{
    const unsigned char *s = data;

    sum = sum ? sum : 0xcbf29ce484222325ULL;

    for (size_t i = 0; i < size; i++)
    {
        sum = (sum ^ s[i]) * 0x100000001b3ULL;
    }

    return sum;
}

/** @brief Size of a record in the file */
static size_t memory_record_size(size_t key_size, size_t size)
{
    return sizeof(MEMORY_CHANGE) + key_size + size;
}

/**
 * @brief Find the place of a record
 *
 * @return Link to the record, or to the NULL where it has to go
 */
static MEMORY_RECORD **memory_find(const void *key, size_t key_size, uint32_t type, uint64_t *hash)
{
    MEMORY_RECORD **link;

    *hash = memory_checksum(memory_checksum(0, &type, sizeof(type)), key, key_size);
    *hash ^= *hash >> 32;
    link = &memory_table[*hash & (memory_slots - 1)];

    while (*link && ((*link)->hash != *hash || (*link)->type != type || (*link)->key_size != key_size || memcmp((*link)->data, key, key_size)))
    {
        link = &(*link)->next;
    }

    return link;
}

/** @brief Make the table twice as large */
static void memory_grow(void)
{
    size_t slots = memory_slots * 2;
    MEMORY_RECORD **table = (MEMORY_RECORD **)XCALLOC(slots, sizeof(MEMORY_RECORD *), "memory_table");

    for (size_t i = 0; i < memory_slots; i++)
    {
        MEMORY_RECORD *record = memory_table[i], *next;

        for (; record; record = next)
        {
            next = record->next;
            record->next = table[record->hash & (slots - 1)];
            table[record->hash & (slots - 1)] = record;
        }
    }

    XFREE(memory_table);
    memory_table = table;
    memory_slots = slots;
}

/** @brief Remove the record of this link */
static void memory_remove(MEMORY_RECORD **link)
{
    MEMORY_RECORD *record = *link;

    *link = record->next;
    memory_live -= memory_record_size(record->key_size, record->size);
    memory_count--;
    XFREE(record);
}

/**
 * @brief Write a record in the table, or delete it
 *
 * @param change Type and sizes
 * @param key    Key
 * @param data   Content
 * @return false if the table already has it
 */
static bool memory_apply(const MEMORY_CHANGE *change, const char *key, const char *data)
{
    uint64_t hash;
    MEMORY_RECORD **link = memory_find(key, change->key_size, change->type, &hash), *record = *link;

    if (change->deleted)
    {
        if (!record)
        {
            return false;
        }

        memory_remove(link);
        return true;
    }

    if (record && record->size == change->size)
    {
        if (!change->size || !memcmp(record->data + record->key_size, data, change->size))
        {
            return false;
        }

        memcpy(record->data + record->key_size, data, change->size);
        return true;
    }

    record = (MEMORY_RECORD *)XMALLOC(sizeof(MEMORY_RECORD) + change->key_size + change->size, "memory_record");
    record->hash = hash;
    record->type = change->type;
    record->key_size = change->key_size;
    record->size = change->size;
    memcpy(record->data, key, change->key_size);

    if (change->size)
    {
        memcpy(record->data + change->key_size, data, change->size);
    }

    if (*link)
    {
        memory_remove(link);
    }

    record->next = *link;
    *link = record;
    memory_live += memory_record_size(record->key_size, record->size);

    if (++memory_count > memory_slots)
    {
        memory_grow();
    }

    return true;
}

/** @brief Delete all the records of the table */
static void memory_empty(void)
{
    for (size_t i = 0; i < memory_slots; i++)
    {
        while (memory_table[i])
        {
            memory_remove(&memory_table[i]);
        }
    }
}

/** @brief Free everything: the database is closed */
static void memory_free(void)
{
    memory_empty();
    XFREE(memory_table);
    XFREE(memory_changes);
    XFREE(memory_path);
    memory_table = NULL;
    memory_changes = memory_path = NULL;
    memory_slots = memory_changes_size = memory_changes_room = memory_file_size = 0;
    memory_rewrite = memory_failed = memory_unsynced = false;
}

/** @brief Forget the changes to write, and free a buffer that became large */
static void memory_forget_changes(void)
{
    memory_changes_size = sizeof(MEMORY_GROUP);

    if (memory_changes_room > MEMORY_BUFFER * 16)
    {
        XFREE(memory_changes);
        memory_changes = NULL;
        memory_changes_room = 0;
    }
}

/** @brief Add bytes to the next group */
static void memory_add(const void *data, size_t size)
{
    if (memory_changes_size + size > memory_changes_room)
    {
        size_t room = memory_changes_room ? memory_changes_room : MEMORY_BUFFER;

        while (room < memory_changes_size + size)
        {
            room *= 2;
        }

        memory_changes = (char *)(memory_changes ? XREALLOC(memory_changes, room, "memory_changes") : XMALLOC(room, "memory_changes"));
        memory_changes_room = room;
    }

    if (size)
    {
        memcpy(memory_changes + memory_changes_size, data, size);
    }

    memory_changes_size += size;
}

/** @brief Wait until the disk has the file */
static bool memory_flush(int fd)
{
#ifdef F_FULLFSYNC
    /* On macOS, fsync() does not wait for the cache of the disk */
    if (fcntl(fd, F_FULLFSYNC) == 0)
    {
        return true;
    }
#endif
    return fsync(fd) == 0;
}

/** @brief Write bytes at a place of a file */
static bool memory_write(int fd, const char *data, size_t size, size_t place)
{
    while (size > 0)
    {
        ssize_t wrote = pwrite(fd, data, size, (off_t)place);

        if (wrote > 0)
        {
            data += wrote;
            place += (size_t)wrote;
            size -= (size_t)wrote;
        }
        else if (wrote == 0 || errno != EINTR)
        {
            errno = wrote == 0 ? ENOSPC : errno;
            return false;
        }
    }

    return true;
}

/** @brief Complete copy that is being written */
typedef struct memory_copy
{
    int fd;       /*!< File */
    bool ok;      /*!< No error yet */
    size_t place; /*!< Where the buffer goes in the file */
    size_t used;  /*!< Size of what is in the buffer */
    uint64_t sum; /*!< Checksum of the group */
    char *buffer; /*!< Buffer of MEMORY_BUFFER bytes */
} MEMORY_COPY;

/** @brief Add bytes to a complete copy */
static void memory_copy_add(MEMORY_COPY *copy, const void *data, size_t size)
{
    const char *s = data;

    copy->sum = memory_checksum(copy->sum, data, size);

    while (size > 0)
    {
        size_t part = MEMORY_BUFFER - copy->used;

        part = (size < part) ? size : part;
        memcpy(copy->buffer + copy->used, s, part);
        copy->used += part;
        s += part;
        size -= part;

        if (copy->used == MEMORY_BUFFER)
        {
            copy->ok = copy->ok && memory_write(copy->fd, copy->buffer, copy->used, copy->place);
            copy->place += copy->used;
            copy->used = 0;
        }
    }
}

/** @brief Wait until the disk knows the new name of a file */
static void memory_flush_directory(void)
{
    char *path = XSTRDUP(memory_path, "path");
    int fd = open(dirname(path), O_RDONLY | O_CLOEXEC);

    if (fd >= 0)
    {
        fsync(fd); /* Some file systems refuse it */
        close(fd);
    }

    XFREE(path);
}

/**
 * @brief Replace the file by a complete copy of the database. After an error, the file did not change.
 *
 * @return true if it worked
 */
static bool memory_write_all(void)
{
    MEMORY_HEADER header = {MEMORY_MAGIC, MEMORY_VERSION, MEMORY_ORDER};
    MEMORY_GROUP group = {MEMORY_MARK, MEMORY_FULL, memory_live};
    char *name = XASPRINTF("name", "%s.new", memory_path);
    MEMORY_COPY copy = {.fd = open(name, O_RDWR | O_CREAT | O_TRUNC | O_CLOEXEC, 0600)};
    bool done = false;

    if (copy.fd >= 0)
    {
        copy.buffer = (char *)XMALLOC(MEMORY_BUFFER, "buffer");
        copy.ok = flock(copy.fd, LOCK_EX | LOCK_NB) == 0;
        memory_copy_add(&copy, &header, sizeof(header));
        copy.sum = 0;
        memory_copy_add(&copy, &group, sizeof(group));

        for (size_t i = 0; copy.ok && i < memory_slots; i++)
        {
            for (MEMORY_RECORD *record = memory_table[i]; copy.ok && record; record = record->next)
            {
                MEMORY_CHANGE change = {record->type, record->key_size, record->size, 0};

                memory_copy_add(&copy, &change, sizeof(change));
                memory_copy_add(&copy, record->data, (size_t)record->key_size + record->size);
            }
        }

        uint64_t sum = copy.sum;
        memory_copy_add(&copy, &sum, sizeof(sum));
        done = copy.ok && memory_write(copy.fd, copy.buffer, copy.used, copy.place) && (!memory_sync || memory_flush(copy.fd)) && rename(name, memory_path) == 0;
        XFREE(copy.buffer);
    }

    if (!done)
    {
        log_write(LOG_ALWAYS, "DB", "FAIL", "memory_commit: cannot write %s: %s", name, strerror(errno));

        if (copy.fd >= 0)
        {
            close(copy.fd);
            unlink(name);
        }

        XFREE(name);
        return false;
    }

    XFREE(name);

    if (memory_fd >= 0)
    {
        close(memory_fd);
    }

    if (memory_sync)
    {
        memory_flush_directory();
    }

    memory_unsynced = !memory_sync;
    memory_fd = copy.fd;
    memory_file_size = copy.place + copy.used;
    memory_file_limit = memory_live * 2 + MEMORY_WASTE;
    memory_rewrite = false;
    memory_forget_changes();
    return true;
}

/**
 * @brief Add the changes to the file. After an error, they stay to be written.
 *
 * @return true if it worked
 */
static bool memory_write_changes(void)
{
    MEMORY_GROUP group = {MEMORY_MARK, MEMORY_CHANGES, memory_changes_size - sizeof(MEMORY_GROUP)};
    size_t size = memory_changes_size;
    uint64_t sum;

    if (size <= sizeof(MEMORY_GROUP))
    {
        return true;
    }

    memcpy(memory_changes, &group, sizeof(group));
    sum = memory_checksum(0, memory_changes, size);
    memory_add(&sum, sizeof(sum));
    memory_changes_size = size;

    if (!memory_write(memory_fd, memory_changes, size + sizeof(sum), memory_file_size))
    {
        log_write(LOG_ALWAYS, "DB", "FAIL", "memory_commit: the last changes are not written, the server will try again: %s", strerror(errno));

        /* Nothing can follow a group that is not complete. Too many changes: a complete copy is shorter */
        memory_rewrite = ftruncate(memory_fd, (off_t)memory_file_size) != 0 || size > memory_live + MEMORY_WASTE;
    }
    else if (memory_sync && !memory_flush(memory_fd))
    {
        /* The system can have lost any part of what it accepted: this file is not good anymore */
        log_write(LOG_ALWAYS, "DB", "FAIL", "memory_commit: the last changes may not be on the disk, the server will write everything again: %s", strerror(errno));
        memory_rewrite = true;
    }
    else
    {
        memory_unsynced = memory_unsynced || !memory_sync;
        memory_file_size += size + sizeof(sum);
        memory_forget_changes();
        return true;
    }

    if (memory_rewrite)
    {
        memory_forget_changes();
    }

    return false;
}

/** @brief Write what changed since the last commit. Returns true if everything is in the file */
static bool memory_commit_changes(void)
{
    /* An empty file would look like a database that lost everything */
    if (memory_left || (memory_fd < 0 && !memory_count))
    {
        return true;
    }

    if (!memory_rewrite && memory_file_size > memory_file_limit && !memory_write_all())
    {
        /* Not necessary now: the changes can still fit in the file */
        memory_file_limit = memory_file_size + MEMORY_WASTE;
    }

    memory_failed = !(memory_rewrite ? memory_write_all() : memory_write_changes());
    return !memory_failed;
}

/**
 * @brief Write what changed since the last commit
 *
 * @return 0 if everything is in the file
 */
static int memory_commit(void)
{
    bool done;

    if (!memory_open || !memory_enter())
    {
        return 1;
    }

    done = memory_commit_changes();
    memory_leave();
    return done ? 0 : 1;
}

/** @brief There are enough changes to write them before the end of db_commit_interval */
static bool memory_is_full(void)
{
    return !memory_failed && memory_changes_size >= MEMORY_BATCH_FULL;
}

/**
 * @brief Choose if each commit waits for the disk
 *
 * @param flag 1 to wait, 0 not to
 */
static void memory_setsync(int flag)
{
    memory_sync = flag != 0;

    if (memory_sync && memory_unsynced && memory_fd >= 0)
    {
        if (memory_flush(memory_fd))
        {
            memory_flush_directory();
            memory_unsynced = false;
        }
        else
        {
            log_write(LOG_ALWAYS, "DB", "FAIL", "memory_setsync: the last changes may not be on the disk: %s", strerror(errno));
            memory_rewrite = true;
        }
    }
}

/**
 * @brief Write a complete copy of the database, without the old records
 *
 * @return 0 if it worked
 */
static int memory_optimize(void)
{
    size_t before = memory_file_size;
    bool done;

    if (!memory_open || memory_left || !memory_enter())
    {
        return -1;
    }

    done = memory_write_all();
    memory_leave();

    if (done)
    {
        log_write(LOG_ALWAYS, "DB", "INFO", "Memory: %zu records, the file had %zu bytes and has now %zu", memory_count, before, memory_file_size);
    }

    return done ? 0 : -1;
}

/**
 * @brief Check a group: its start, its size and its checksum
 *
 * @param data  File
 * @param size  Size of the file
 * @param place Place of the group
 * @param group Receives the start of the group
 */
static bool memory_check_group(const char *data, size_t size, size_t place, MEMORY_GROUP *group)
{
    const size_t around = sizeof(MEMORY_GROUP) + sizeof(uint64_t);
    uint64_t sum;

    if (size - place < around)
    {
        return false;
    }

    memcpy(group, data + place, sizeof(*group));

    if (memcmp(group->mark, MEMORY_MARK, sizeof(group->mark)) || group->size > size - place - around)
    {
        return false;
    }

    memcpy(&sum, data + place + sizeof(*group) + group->size, sizeof(sum));
    return sum == memory_checksum(0, data + place, sizeof(*group) + group->size);
}

/** @brief Tell if there is a good group after this place: what is before it was not the last commit */
static bool memory_good_group_after(const char *data, size_t size, size_t place)
{
    MEMORY_GROUP group;

    for (place++; place < size; place++)
    {
        const char *found = memchr(data + place, MEMORY_MARK[0], size - place);

        if (!found)
        {
            return false;
        }

        place = (size_t)(found - data);

        if (memory_check_group(data, size, place, &group))
        {
            return true;
        }
    }

    return false;
}

/**
 * @brief Read the records of a group
 *
 * @return false if their sizes are wrong
 */
static bool memory_read_group(const char *data, size_t size)
{
    while (size > 0)
    {
        MEMORY_CHANGE change;

        if (size < sizeof(change))
        {
            return false;
        }

        memcpy(&change, data, sizeof(change));

        if (change.size > INT_MAX || (size_t)change.key_size + change.size > size - sizeof(change))
        {
            return false;
        }

        memory_apply(&change, data + sizeof(change), data + sizeof(change) + change.key_size);
        data += memory_record_size(change.key_size, change.size);
        size -= memory_record_size(change.key_size, change.size);
    }

    return true;
}

/**
 * @brief Read the groups of the file
 *
 * @param data File
 * @param size Size of the file
 * @return NULL, or why this file cannot be used
 */
static const char *memory_read(const char *data, size_t size)
{
    MEMORY_HEADER header;
    MEMORY_GROUP group;
    size_t place = sizeof(header);

    if (size < sizeof(header) || memcmp(data, MEMORY_MAGIC, sizeof(header.magic)))
    {
        return "it is not a database of this kind";
    }

    memcpy(&header, data, sizeof(header));

    if (header.order != MEMORY_ORDER)
    {
        return "it comes from a computer that writes the numbers in another order. Use a flatfile to move a game";
    }

    if (header.version != MEMORY_VERSION)
    {
        return "it comes from another version of the server";
    }

    while (place < size)
    {
        bool first = place == sizeof(header);

        if (!memory_check_group(data, size, place, &group))
        {
            if (first || memory_good_group_after(data, size, place))
            {
                return "it is damaged. Nothing was changed: load the flatfile of a backup with --load-flatfile";
            }

            log_write(LOG_ALWAYS, "DB", "WARN", "Memory: the server stopped while it wrote its last changes: they are ignored (%zu bytes)", size - place);
            break;
        }

        if ((group.kind == MEMORY_FULL) != first || !memory_read_group(data + place + sizeof(group), group.size))
        {
            return "its content is wrong";
        }

        place += sizeof(group) + group.size + sizeof(uint64_t);
    }

    if (place == sizeof(header))
    {
        return "it is empty";
    }

    memory_file_size = place;
    return NULL;
}

/**
 * @brief Open the file, and keep the other servers out of it
 *
 * @return false if it cannot be used: the log says why
 */
static bool memory_open_file(void)
{
    struct stat opened, named;

    for (int tries = 0; tries < MEMORY_LOCK_TRIES; tries++)
    {
        if ((memory_fd = open(memory_path, O_RDWR | O_CLOEXEC)) < 0)
        {
            log_write(LOG_ALWAYS, "DB", "FAIL", "Memory: cannot open %s: %s", memory_path, strerror(errno));
            return false;
        }

        if (flock(memory_fd, LOCK_EX | LOCK_NB) == 0)
        {
            /* The other server can have replaced this file just before it stopped */
            if (fstat(memory_fd, &opened) == 0 && stat(memory_path, &named) == 0 && opened.st_ino == named.st_ino && opened.st_dev == named.st_dev)
            {
                return true;
            }
        }
        else if (errno != EWOULDBLOCK && errno != EINTR)
        {
            log_write(LOG_ALWAYS, "DB", "FAIL", "Memory: cannot lock %s: %s", memory_path, strerror(errno));
            close(memory_fd);
            memory_fd = -1;
            return false;
        }

        close(memory_fd);
        memory_fd = -1;
        usleep(100000);
    }

    log_write(LOG_ALWAYS, "DB", "FAIL", "Memory: another program uses %s. Stop the game first", memory_path);
    return false;
}

/**
 * @brief Read the file in memory
 *
 * @return false if it cannot be used: the log says why
 */
static bool memory_load(void)
{
    struct stat st;
    const char *why = NULL;

    if (!memory_open_file())
    {
        return false;
    }

    if (fstat(memory_fd, &st) != 0 || st.st_size == 0)
    {
        why = "it is empty";
    }
    else
    {
        size_t size = (size_t)st.st_size;
        void *data = mmap(NULL, size, PROT_READ, MAP_PRIVATE, memory_fd, 0);

        if (data == MAP_FAILED)
        {
            why = strerror(errno);
        }
        else
        {
            why = memory_read(data, size);
            munmap(data, size);
        }

        /* A new group comes after the last good one */
        if (!why && size > memory_file_size && ftruncate(memory_fd, (off_t)memory_file_size) != 0)
        {
            memory_rewrite = true;
        }
    }

    if (why)
    {
        log_write(LOG_ALWAYS, "DB", "FAIL", "Memory: cannot use %s: %s", memory_path, why);
        close(memory_fd);
        memory_fd = -1;
        return false;
    }

    memory_file_limit = memory_live * 2 + MEMORY_WASTE;
    return true;
}

/**
 * @brief Read the database in memory. A new one only has a file after its first commit
 *
 * @return 0 if it worked
 */
static int memory_init(void)
{
    struct stat st;

    memory_path = mushstate.standalone ? XASPRINTF("memory_path", "%s.mem", memory_dbfile) : XASPRINTF("memory_path", "%s/%s.mem", mushconf.dbhome, memory_dbfile);
    memory_slots = 1024;
    memory_table = (MEMORY_RECORD **)XCALLOC(memory_slots, sizeof(MEMORY_RECORD *), "memory_table");
    memory_forget_changes();
    log_write(LOG_ALWAYS, "DB", "INFO", "Memory: opening %s", memory_path);

    if (stat(memory_path, &st) == 0)
    {
        memory_open = memory_load();
    }
    else
    {
        char *path = XSTRDUP(memory_path, "path");

        memory_rewrite = true;
        memory_open = errno == ENOENT && access(dirname(path), W_OK | X_OK) == 0;

        if (!memory_open)
        {
            log_write(LOG_ALWAYS, "DB", "FAIL", "Memory: cannot create %s: %s", memory_path, strerror(errno));
        }

        XFREE(path);
    }

    if (!memory_open)
    {
        memory_free();
        return 1;
    }

    mushstate.dbm_fd = -1;
    return 0;
}

/**
 * @brief Choose the file, before memory_init()
 *
 * @param fil File
 * @return 0 if it worked, 1 if the database is already open
 */
static int memory_setfile(char *fil)
{
    if (memory_open)
    {
        return 1;
    }

    memory_dbfile = XSTRDUP(fil, "memory_dbfile");
    return 0;
}

/**
 * @brief Write what is left, and free the memory
 *
 * @return false if something could not be written
 */
static bool memory_close(void)
{
    bool done = false;

    log_write(LOG_ALWAYS, "DB", "INFO", "Memory: closing %s", memory_dbfile);

    if (!memory_open)
    {
        return true;
    }

    if (memory_busy)
    {
        log_write(LOG_ALWAYS, "DB", "FAIL", "Memory: crash during an operation, the last changes of attributes are lost");
    }
    else
    {
        memory_setsync(1);
        done = memory_commit() == 0;
        memory_free();
    }

    if (memory_fd >= 0)
    {
        close(memory_fd);
        memory_fd = -1;
    }

    memory_open = false;
    return done;
}

/** @brief In the process of a dump or a backup: leave the file to the server */
static void memory_detach(void)
{
    memory_left = true;

    if (memory_fd >= 0)
    {
        close(memory_fd);
        memory_fd = -1;
    }
}

/**
 * @brief Look at a record without a copy
 *
 * @param gamekey  Key
 * @param type     DBTYPE_*
 * @param gamedata Gets the record, or a NULL pointer if there is none
 * @return false if the table cannot be used now
 */
static bool memory_peek(UDB_DATA gamekey, unsigned int type, UDB_DATA *gamedata)
{
    MEMORY_RECORD *record;
    uint64_t hash;

    if (!memory_open || !gamekey.dptr || gamekey.dsize < 0 || !memory_enter())
    {
        return false;
    }

    record = *memory_find(gamekey.dptr, (size_t)gamekey.dsize, type, &hash);
    gamedata->dptr = record ? record->data + record->key_size : NULL;
    gamedata->dsize = record ? (int)record->size : 0;
    memory_leave();
    return true;
}

/**
 * @brief Read a record
 *
 * @param gamekey Key
 * @param type    DBTYPE_*: each type has its own keys
 * @return The record, to free with XFREE(), or a NULL pointer
 */
static UDB_DATA memory_get(UDB_DATA gamekey, unsigned int type)
{
    UDB_DATA gamedata = {NULL, 0};
    MEMORY_RECORD *record;
    uint64_t hash;

    if (!memory_open || !gamekey.dptr || gamekey.dsize < 0 || !memory_enter())
    {
        return gamedata;
    }

    if ((record = *memory_find(gamekey.dptr, (size_t)gamekey.dsize, type, &hash)) != NULL)
    {
        gamedata.dptr = XMALLOC((size_t)record->size + 1, "gamedata.dptr");
        memcpy(gamedata.dptr, record->data + record->key_size, record->size);
        gamedata.dsize = (int)record->size;
    }

    memory_leave();
    return gamedata;
}

/**
 * @brief Write or delete a record
 *
 * @param gamekey Key
 * @param change  Type and size
 * @param data    Content
 * @return 0 if it worked
 */
static int memory_change(UDB_DATA gamekey, MEMORY_CHANGE change, const char *data)
{
    bool done = true;

    if (!memory_open || !gamekey.dptr || gamekey.dsize < 0 || !memory_enter())
    {
        return 1;
    }

    change.key_size = (uint32_t)gamekey.dsize;

    /* A complete copy will have it */
    if (memory_apply(&change, gamekey.dptr, data) && !memory_rewrite && !memory_left)
    {
        memory_add(&change, sizeof(change));
        memory_add(gamekey.dptr, change.key_size);
        memory_add(data, change.size);
    }

    if (!mushstate.standalone && mushconf.db_commit_interval <= 0)
    {
        done = memory_commit_changes();
    }

    memory_leave();
    return done ? 0 : 1;
}

/**
 * @brief Write a record
 *
 * @param gamekey  Key
 * @param gamedata Record
 * @param type     DBTYPE_*
 * @return 0 if it worked
 */
static int memory_put(UDB_DATA gamekey, UDB_DATA gamedata, unsigned int type)
{
    if (gamedata.dsize < 0 || (gamedata.dsize > 0 && !gamedata.dptr))
    {
        return 1;
    }

    return memory_change(gamekey, (MEMORY_CHANGE){.type = type, .size = (uint32_t)gamedata.dsize}, gamedata.dptr);
}

/**
 * @brief Delete a record
 *
 * @param gamekey Key
 * @param type    DBTYPE_*
 * @return 0 if it worked
 */
static int memory_del(UDB_DATA gamekey, unsigned int type)
{
    return memory_change(gamekey, (MEMORY_CHANGE){.type = type, .deleted = 1}, NULL);
}

/** @brief The file keeps the old database until the next commit replaces it */
static int memory_clear(void)
{
    if (!memory_open || !memory_enter())
    {
        return 1;
    }

    memory_empty();
    memory_rewrite = true;
    memory_forget_changes();
    memory_leave();
    return 0;
}

/** @brief Memory used by the records */
static size_t memory_used(void)
{
    return memory_slots * sizeof(MEMORY_RECORD *) + memory_live + memory_count * (sizeof(MEMORY_RECORD) - sizeof(MEMORY_CHANGE)) + memory_changes_room;
}

/* Memory backend structure */
db_backend_t memory_backend = {
    .name = "memory",
    .setsync = memory_setsync,
    .init = memory_init,
    .setfile = memory_setfile,
    .clear = memory_clear,
    .close = memory_close,
    .optimize = memory_optimize,
    .commit = memory_commit,
    .is_full = memory_is_full,
    .detach = memory_detach,
    .is_private = true,
    .used = memory_used,
    .get = memory_get,
    .peek = memory_peek,
    .put = memory_put,
    .del = memory_del,
    .private_data = NULL
};

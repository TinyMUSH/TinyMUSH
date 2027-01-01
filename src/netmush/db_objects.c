/**
 * @file db_objects.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Core object management: database growth, names, initialization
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
#include <stdlib.h>
#include <string.h>

OBJ *db = NULL;         /*!< struct database */
NAME *names = NULL;     /*!< Name buffer */
NAME *purenames = NULL; /*!< Pure Name Buffer */

/**
 * @brief Name that was replaced, but that the current command may still use
 */
typedef struct old_name
{
    NAME text;             /*!< Name */
    struct old_name *next; /*!< Next one */
} OLDNAME;

static OLDNAME *old_names = NULL; /*!< Names to free when no command is running */

/**
 * @brief Sanitize a name
 *
 * @param thing Thing to check name
 * @param outbuf Output buffer
 * @param bufc Tracking buffer
 */
void safe_name(dbref thing, char *outbuf, char **bufc)
{
    dbref aowner = NOTHING;
    int aflags = 0, alen = 0;
    time_t save_access_time = 0L;
    char *buff = NULL, *buf = NULL;

    /**
     * Retrieving a name never counts against an object's access time.
     *
     */
    save_access_time = AccessTime(thing);

    if (!purenames[thing])
    {
        buff = atr_get(thing, A_NAME, &aowner, &aflags, &alen);
        buf = ansi_strip_ansi(buff);
        purenames[thing] = XSTRDUP(buf, "purenames[thing]");
        XFREE(buf);
        XFREE(buff);
    }

    if (!names[thing])
    {
        buff = atr_get(thing, A_NAME, &aowner, &aflags, &alen);
        names[thing] = XSTRDUP(buff, "names[thing]");
        s_NameLen(thing, alen);
        XFREE(buff);
    }

    XSAFESTRNCAT(outbuf, bufc, names[thing], NameLen(thing), LBUF_SIZE);
    s_AccessTime(thing, save_access_time);
}

/**
 * @brief Get the name of a thing
 *
 * @param thing     DBref of the thing
 * @return char*
 */
char *Name(dbref thing)
{
    dbref aowner = NOTHING;
    int aflags = 0, alen = 0;
    char *buff = NULL, *buf = NULL;
    time_t save_access_time = AccessTime(thing);

    if (!purenames[thing])
    {
        buff = atr_get(thing, A_NAME, &aowner, &aflags, &alen);
        buf = ansi_strip_ansi(buff);
        purenames[thing] = XSTRDUP(buf, "purenames[thing]");
        XFREE(buf);
        XFREE(buff);
    }

    if (!names[thing])
    {
        buff = atr_get(thing, A_NAME, &aowner, &aflags, &alen);
        names[thing] = XSTRDUP(buff, "names[thing] ");
        s_NameLen(thing, alen);
        XFREE(buff);
    }

    s_AccessTime(thing, save_access_time);
    return names[thing];
}

/**
 * @brief Get the pure name (no ansi) of the thing
 *
 * @param thing     DBref of the thing
 * @return char*
 */
char *PureName(dbref thing)
{
    dbref aowner = NOTHING;
    int aflags = 0, alen = 0;
    char *buff = NULL, *buf = NULL;
    time_t save_access_time = AccessTime(thing);

    if (!names[thing])
    {
        buff = atr_get(thing, A_NAME, &aowner, &aflags, &alen);
        names[thing] = XSTRDUP(buff, "names[thing]");
        s_NameLen(thing, alen);
        XFREE(buff);
    }

    if (!purenames[thing])
    {
        buff = atr_get(thing, A_NAME, &aowner, &aflags, &alen);
        buf = ansi_strip_ansi(buff);
        purenames[thing] = XSTRDUP(buf, "purenames[thing]");
        XFREE(buf);
        XFREE(buff);
    }

    s_AccessTime(thing, save_access_time);
    return purenames[thing];
}

/**
 * @brief Keep a name that is being replaced until free_old_names()
 *
 * Name() and PureName() return the stored text, not a copy: the command that
 * changes the name, or one that called it, can still hold this pointer.
 *
 * @param text  Name, or NULL
 */
static void keep_old_name(NAME text)
{
    OLDNAME *old = NULL;

    if (!text)
    {
        return;
    }

    old = XMALLOC(sizeof(OLDNAME), "old");
    old->text = text;
    old->next = old_names;
    old_names = old;
}

/**
 * @brief Free the names that were replaced. Only call it when no command is running.
 */
void free_old_names(void)
{
    while (old_names)
    {
        OLDNAME *old = old_names;

        old_names = old->next;
        XFREE(old->text);
        XFREE(old);
    }
}

/**
 * @brief Set the name of the thing
 *
 * @param thing     DBref of thing
 * @param s         Name
 */
void s_Name(dbref thing, char *s)
{
    int len = 0;
    char *buf = NULL;

    /**
     * Truncate the name if we have to
     *
     */
    if (s)
    {
        len = strlen(s);

        if (len > MBUF_SIZE)
        {
            len = utf8_cut(s, MBUF_SIZE - 1);
            s[len] = '\0';
        }
    }
    else
    {
        len = 0;
    }

    atr_add_raw(thing, A_NAME, (char *)s);
    s_NameLen(thing, len);
    keep_old_name(names[thing]);
    names[thing] = XSTRDUP(s, "names[thing]");
    buf = ansi_strip_ansi(s);
    keep_old_name(purenames[thing]);
    purenames[thing] = XSTRDUP(buf, "purenames[thing]");
    XFREE(buf);
}

/**
 * @brief Sanitize an exit name
 *
 * @param it    DBref of exit
 * @param buff  Buffer
 * @param bufc  Tracking buffer
 */
void safe_exit_name(dbref it, char *buff, char **bufc)
{
    char *start = *bufc;
    char *cursor = NULL;
    ColorState *states = NULL;
    char *stripped = NULL;
    ColorState normal = color_normal;
    ColorType color_type = ColorTypeAnsi;

    safe_name(it, buff, bufc);

    cursor = start;
    while (*cursor && (*cursor != EXIT_DELIMITER))
    {
        /* The code of a color has the same character: 1;31 */
        if (*cursor == C_ANSI_ESC)
        {
            skip_esccode(&cursor);
        }
        else
        {
            ++cursor;
        }
    }

    /* The callers use the text: end it before the aliases */
    *cursor = '\0';

    int len = ansi_map_states_colorstate(start, &states, &stripped);
    ColorState final_state = (states && len >= 0) ? states[len] : normal;

    *bufc = cursor;

    if (!colorstate_equal(&final_state, &normal))
    {
        char *seq = ansi_transition_colorstate(final_state, normal, color_type, false);

        if (seq)
        {
            XSAFELBSTR(seq, buff, bufc);
            XFREE(seq);
        }
    }

    if (states)
    {
        XFREE(states);
    }

    if (stripped)
    {
        XFREE(stripped);
    }
}

/**
 * @brief Add a raw attribute to a thing
 *
 * @param thing     DBref of the thing
 * @param s         Attribute
 */
void s_Pass(dbref thing, const char *s)
{
    if (mushstate.standalone)
    {
        log_write_raw(1, "P");
    }

    atr_add_raw(thing, A_PASS, (char *)s);
}

/**
 * @brief Initialize an object
 *
 * @param first DBref of first object to initialize
 * @param last DBref of last object to initialize
 */
static void initialize_objects(dbref first, dbref last)
{
    dbref thing = NOTHING;

    for (thing = first; thing < last; thing++)
    {
        s_Owner(thing, GOD);
        s_Flags(thing, (TYPE_GARBAGE | GOING));
        s_Powers(thing, 0);
        s_Powers2(thing, 0);
        s_Module_flags(thing, 0);
        s_Module_powers(thing, 0);
        s_Location(thing, NOTHING);
        s_Contents(thing, NOTHING);
        s_Exits(thing, NOTHING);
        s_Link(thing, NOTHING);
        s_Next(thing, NOTHING);
        s_Zone(thing, NOTHING);
        s_Parent(thing, NOTHING);
    }
}

/**
 * @brief Make room for more objects
 *
 * @param newtop New number of objects
 */
void db_grow(dbref newtop)
{
    int newsize = 0, oldsize = 0, marksize = 0, delta = 0;
    MARKBYTE *newmarkbuf = NULL;
    OBJ *newdb = NULL;
    NAME *newnames = NULL, *newpurenames = NULL;
    char *cp = NULL;

    if (!mushstate.standalone)
    {
        delta = mushconf.init_size;
    }
    else
    {
        delta = 1000;
    }

    /**
     * Determine what to do based on requested size, current top and
     * size. Make sure we grow in reasonable-size chunks to prevent
     * frequent reallocations of the db array.
     *
     */
    if (newtop <= mushstate.db_top)
    {
        /**
         * If requested size is smaller than the current db size, ignore it
         *
         */
        return;
    }

    /**
     * If requested size is greater than the current db size but smaller
     * than the amount of space we have allocated, raise the db size
     * and initialize the new area.
     *
     */
    if (newtop <= mushstate.db_size)
    {
        for (int i = mushstate.db_top; i < newtop; i++)
        {
            names[i] = NULL;
            purenames[i] = NULL;
        }

        initialize_objects(mushstate.db_top, newtop);
        mushstate.db_top = newtop;
        return;
    }

    /**
     * Grow by a minimum of delta objects
     *
     */
    if (newtop <= mushstate.db_size + delta)
    {
        newsize = mushstate.db_size + delta;
    }
    else
    {
        newsize = newtop;
    }

    /**
     * Enforce minimum database size
     *
     */
    if (newsize < mushstate.min_size)
    {
        newsize = mushstate.min_size + delta;
    }

    /**
     * Grow the name tables
     *
     */
    newnames = (NAME *)XCALLOC(newsize + 1, sizeof(NAME), "newnames");

    if (!newnames)
    {
        log_write_raw(1, "ABORT! db.c, could not allocate space for %d item name cache in db_grow().\n", newsize);
        abort();
    }

    if (names)
    {
        /**
         * An old name cache exists.  Copy it.
         *
         */
        names -= 1;
        XMEMCPY((char *)newnames, (char *)names, (mushstate.db_top + 1) * sizeof(NAME));
        cp = (char *)names;
        XFREE(cp);
    }
    else
    {
        /**
         * Creating a brand new struct database. Fill in the
         * 'reserved' area in case it gets referenced.
         *
         */
        names = newnames;

        for (int i = 0; i < 1; i++)
        {
            names[i] = NULL;
        }
    }

    names = newnames + 1;
    newnames = NULL;
    newpurenames = (NAME *)XCALLOC(newsize + 1, sizeof(NAME), "newpurenames");

    if (!newpurenames)
    {
        log_write_raw(1, "ABORT! db.c, could not allocate space for %d item name cache in db_grow().\n", newsize);
        abort();
    }

    XMEMSET((char *)newpurenames, 0, (newsize + 1) * sizeof(NAME));

    if (purenames)
    {
        /**
         * An old name cache exists.  Copy it.
         *
         */
        purenames -= 1;
        XMEMCPY((char *)newpurenames, (char *)purenames, (mushstate.db_top + 1) * sizeof(NAME));
        cp = (char *)purenames;
        XFREE(cp);
    }
    else
    {
        /**
         * Creating a brand new struct database.  Fill in the
         * 'reserved' area in case it gets referenced.
         *
         */
        purenames = newpurenames;

        for (int i = 0; i < 1; i++)
        {
            purenames[i] = NULL;
        }
    }

    purenames = newpurenames + 1;
    newpurenames = NULL;
    /**
     * Grow the db array
     *
     */
    newdb = (OBJ *)XCALLOC(newsize + 1, sizeof(OBJ), "newdb");

    if (!newdb)
    {
        log_write(LOG_ALWAYS, "ALC", "DB", "Could not allocate space for %d item struct database.", newsize);
        abort();
    }

    if (db)
    {
        /**
         * An old struct database exists.  Copy it to the new buffer
         *
         */
        db -= 1;
        XMEMCPY((char *)newdb, (char *)db, (mushstate.db_top + 1) * sizeof(OBJ));
        cp = (char *)db;
        XFREE(cp);
    }
    else
    {
        /**
         * Creating a brand new struct database.  Fill in the
         * 'reserved' area in case it gets referenced.
         *
         */
        db = newdb;

        for (int i = 0; i < 1; i++)
        {
            s_Owner(i, GOD);
            s_Flags(i, (TYPE_GARBAGE | GOING));
            s_Flags2(i, 0);
            s_Flags3(i, 0);
            s_Powers(i, 0);
            s_Powers2(i, 0);
            s_Module_flags(i, 0);
            s_Module_powers(i, 0);
            s_Location(i, NOTHING);
            s_Contents(i, NOTHING);
            s_Exits(i, NOTHING);
            s_Link(i, NOTHING);
            s_Next(i, NOTHING);
            s_Zone(i, NOTHING);
            s_Parent(i, NOTHING);
        }
    }

    db = newdb + 1;
    newdb = NULL;
    /**
     * Go do the rest of the things
     *
     */

    for (MODULE *cam__mp = mushstate.modules_list; cam__mp != NULL; cam__mp = cam__mp->next)
    {
        /**
         * Call all modules
         *
         */
        if (cam__mp->db_grow)
        {
            (*(cam__mp->db_grow))(newsize, newtop);
        }
    }

    for (int i = mushstate.db_top; i < newtop; i++)
    {
        names[i] = NULL;
        purenames[i] = NULL;
    }

    initialize_objects(mushstate.db_top, newtop);
    mushstate.db_top = newtop;
    oldsize = mushstate.db_size;
    mushstate.db_size = newsize;
    /**
     * Grow the db mark buffer
     *
     */
    marksize = (newsize + 7) >> 3;
    newmarkbuf = (MARKBYTE *)XMALLOC(marksize, "newmarkbuf");
    XMEMSET((char *)newmarkbuf, 0, marksize);

    if (mushstate.markbits)
    {
        marksize = (oldsize + 7) >> 3;
        XMEMCPY((char *)newmarkbuf, (char *)mushstate.markbits, marksize);
        cp = (char *)mushstate.markbits;
        XFREE(cp);
    }

    mushstate.markbits = newmarkbuf;
}

/**
 * @brief Free a DB
 *
 */
void db_free(void)
{
    if (db != NULL)
    {
        db -= 1;
        XFREE((char *)db);
        db = NULL;
    }

    mushstate.db_top = 0;
    mushstate.db_size = 0;
    mushstate.freelist = NOTHING;
}

/**
 * @brief Create a minimal DB
 *
 */
void db_make_minimal(void)
{
    dbref obj = NOTHING;

    db_free();
    db_grow(1);
    s_Name(0, "Limbo");
    s_Flags(0, TYPE_ROOM);
    s_Flags2(0, 0);
    s_Flags3(0, 0);
    s_Powers(0, 0);
    s_Powers2(0, 0);
    s_Module_flags(0, 0);
    s_Module_powers(0, 0);
    s_Location(0, NOTHING);
    s_Exits(0, NOTHING);
    s_Link(0, NOTHING);
    s_Parent(0, NOTHING);
    s_Zone(0, NOTHING);
    s_Pennies(0, 1);
    s_Owner(0, 1);

    /**
     * should be #1
     *
     */
    load_player_names();
    obj = create_player((char *)"Wizard", (char *)"potrzebie", NOTHING, 0, 1);
    s_Flags(obj, Flags(obj) | WIZARD);
    s_Flags2(obj, 0);
    s_Flags3(obj, 0);
    s_Powers(obj, 0);
    s_Powers2(obj, 0);
    s_Module_flags(obj, 0);
    s_Module_powers(obj, 0);
    s_Pennies(obj, 1000);

    /**
     * Manually link to Limbo, just in case
     */
    s_Location(obj, 0);
    s_Next(obj, NOTHING);
    s_Contents(0, obj);
    s_Link(obj, 0);
}

/**
 * @brief Initialize database backend (LMDB or GDBM)
 *
 * @param dbfile Database filename
 * @return int 0 on success, non-zero on error
 */
int init_database(char *dbfile)
{
    for (mushstate.db_block_size = 1; mushstate.db_block_size < (LBUF_SIZE * 4); mushstate.db_block_size = mushstate.db_block_size << 1)
    {
        /**
         * Calculate proper database block size
         *
         */
    }

    dddb_setfile(dbfile);

    if (dddb_init() != 0)
    {
        return -1;
    }
    
    /*
     * Log database backend and location
     */
#ifdef USE_LMDB
    log_write(LOG_ALWAYS, "INI", "LOAD", "Using LMDB database: %s.lmdb/", dbfile);
#elif USE_GDBM
    log_write(LOG_ALWAYS, "INI", "LOAD", "Using GDBM database: %s.gdbm", dbfile);
#else
    log_write(LOG_ALWAYS, "INI", "LOAD", "Using memory database: %s.mem", dbfile);
#endif
    
    db_free();
    return (0);
}

/**
 * @file db_fwdlist.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Lists of objects that the server keeps ready: @forwardlist and @propdir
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
#include <ctype.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <string.h>
#include <unistd.h>
#include <stdlib.h>
#include <errno.h>

#include <stdbool.h>
#include <ctype.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include <limits.h>

/** @brief What makes the two lists different */
typedef struct
{
    HASHTAB *table;                                /*!< Lists of all the objects */
    int attribute;                                 /*!< Attribute that has the text */
    const int *limit;                              /*!< How many objects a list can have */
    const char *action;                            /*!< For the messages: cannot ... to #12 */
    const char *name;                              /*!< Name for the messages */
    bool (*allowed)(dbref player, dbref target); /*!< Can this player put this object in a list? */
} LIST_KIND;

static void list_clr(const LIST_KIND *kind, dbref thing);
static OBJECT_LIST *list_get(const LIST_KIND *kind, dbref thing);

/** @brief Can this player forward messages to this object? */
static bool can_forward_to(dbref player, dbref target)
{
    return God(player) || controls(player, target) || (Link_ok(target) && could_doit(player, target, A_LLINK));
}

/** @brief Can this player use this object as a parent? */
static bool can_parent_to(dbref player, dbref target)
{
    return Parentable(player, target);
}

static const LIST_KIND forward_kind = {&mushstate.fwdlist_htab, A_FORWARDLIST, &mushconf.fwdlist_lim, "forward", "Forwardlist", can_forward_to};
static const LIST_KIND propdir_kind = {&mushstate.propdir_htab, A_PROPDIR, &mushconf.propdir_lim, "parent", "Propdir", can_parent_to};

/**
 * @brief Keep the list of an object
 *
 * @param kind      Which list
 * @param thing DBref of thing
 * @param ifp   List
 */
static void list_set(const LIST_KIND *kind, dbref thing, OBJECT_LIST *ifp)
{
    OBJECT_LIST *fp = NULL, *xfp = NULL;
    int stat = 0;

    /**
     * Without a list, clear
     *
     */
    if (!ifp || (ifp->count <= 0))
    {
        list_clr(kind, thing);
        return;
    }

    /**
     * Copy the list to a correctly-sized buffer
     *
     */
    fp = (OBJECT_LIST *)XMALLOC(sizeof(OBJECT_LIST), "fp");
    fp->data = (int *)XCALLOC(ifp->count, sizeof(int), "fp->data");

    for (int i = 0; i < ifp->count; i++)
    {
        fp->data[i] = ifp->data[i];
    }

    fp->count = ifp->count;

    /**
     * Replace an existing list, or add a new one
     *
     */
    xfp = list_get(kind, thing);

    if (xfp)
    {
        if (xfp->data)
        {
            XFREE_LATER(xfp->data);
        }

        XFREE_LATER(xfp);
        stat = nhashrepl(thing, (int *)fp, kind->table);
    }
    else
    {
        stat = nhashadd(thing, (int *)fp, kind->table);
    }

    if (stat < 0)
    {
        /**
         * the add or replace failed
         *
         */
        if (fp->data)
        {
            XFREE(fp->data);
        }

        XFREE(fp);
    }
}

/**
 * @brief Forget the list of an object
 *
 * @param kind      Which list
 * @param thing DBref of thing
 */
static void list_clr(const LIST_KIND *kind, dbref thing)
{
    OBJECT_LIST *xfp = NULL;
    /**
     * If there is a list, delete it
     *
     */
    xfp = list_get(kind, thing);

    if (xfp)
    {
        if (xfp->data)
        {
            XFREE_LATER(xfp->data);
        }

        XFREE_LATER(xfp);
        nhashdelete(thing, kind->table);
    }
}

/**
 * @brief Read a list from a text
 *
 * @param kind      Which list
 * @param fp        List
 * @param player    DBref of player
 * @param atext     Text
 * @return int
 */
static int list_load(const LIST_KIND *kind, OBJECT_LIST *fp, dbref player, char *atext)
{
    dbref target = NOTHING;
    int i = 0, count = 0, errors = 0, fail = 0;
    int *tmp_array = (int *)XCALLOC((LBUF_SIZE / 2), sizeof(int), "tmp_array");
    char *tp = XMALLOC(LBUF_SIZE, "tp");
    char *dp = NULL, *bp = tp;

    XSTRCPY(tp, atext);

    do
    {
        for (; *bp && isspace(*bp); bp++)
        {
            /**
             * skip spaces
             *
             */
        }

        for (dp = bp; *bp && !isspace(*bp); bp++)
        {
            /**
             * remember string
             *
             */
        }

        if (*bp)
        {
            /**
             * terminate string
             *
             */
            *bp++ = '\0';
        }

        if ((*dp++ == '#') && isdigit(*dp))
        {
            char *endptr = NULL;
            long val = 0;

            errno = 0;
            val = strtol(dp, &endptr, 10);

            if (errno == ERANGE || val > INT_MAX || val < INT_MIN || endptr == dp || *endptr != '\0')
            {
                target = NOTHING;
                fail = 1;
            }
            else
            {
                target = (int)val;
            }

            if (!mushstate.standalone)
            {
                fail = (!Good_obj(target) || !kind->allowed(player, target));
            }
            else
            {
                fail = !Good_obj(target);
            }

            if (fail)
            {
                if (!mushstate.standalone)
                {
                    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Cannot %s to #%d: Permission denied.", kind->action, target);
                }

                errors++;
            }
            else if (count < *kind->limit)
            {
                if (fp->data)
                {
                    fp->data[count++] = target;
                }
                else
                {
                    tmp_array[count++] = target;
                }
            }
            else
            {
                if (!mushstate.standalone)
                {
                    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Cannot %s to #%d: %s limit exceeded.", kind->action, target, kind->name);
                }

                errors++;
            }
        }
    } while (*bp);

    XFREE(tp);

    if ((fp->data == NULL) && (count > 0))
    {
        fp->data = (int *)XCALLOC(count, sizeof(int), "fp->data");

        for (i = 0; i < count; i++)
        {
            fp->data[i] = tmp_array[i];
        }
    }

    fp->count = count;
    XFREE(tmp_array);
    return errors;
}

/**
 * @brief Write a list in a text
 *
 * @param fp    List
 * @param atext Text buffer
 * @return int
 */
static int list_rewrite(OBJECT_LIST *fp, char *atext)
{
    char *tp = NULL, *bp = NULL;
    int count = 0;

    if (fp && fp->count)
    {
        count = fp->count;
        tp = XMALLOC(SBUF_SIZE, "tp");
        bp = atext;

        for (int i = 0; i < fp->count; i++)
        {
            if (Good_obj(fp->data[i]))
            {
                XSPRINTF(tp, "#%d ", fp->data[i]);
                XSAFELBSTR(tp, atext, &bp);
            }
            else
            {
                count--;
            }
        }

        *bp = '\0';
        XFREE(tp);
    }
    else
    {
        count = 0;
        *atext = '\0';
    }

    return count;
}

/**
 * @brief Check the text of a list and keep the list
 *
 * @param kind      Which list
 * @param player    DBref of player
 * @param thing     DBref of thing
 * @param atext     Attribute text
 * @return int
 */
static int list_ck(const LIST_KIND *kind, dbref player, dbref thing, char *atext)
{
    OBJECT_LIST *fp = NULL;
    int count = 0;

    if (mushstate.standalone)
    {
        return 1;
    }

    count = 0;

    if (atext && *atext)
    {
        fp = (OBJECT_LIST *)XMALLOC(sizeof(OBJECT_LIST), "fp");
        fp->data = NULL;
        list_load(kind, fp, player, atext);
    }
    else
    {
        fp = NULL;
    }

    /**
     * Set the cached list
     *
     */
    list_set(kind, thing, fp);
    count = list_rewrite(fp, atext);

    if (fp)
    {
        if (fp->data)
        {
            XFREE(fp->data);
        }

        XFREE(fp);
    }

    return ((count > 0) || !atext || !*atext);
}

/**
 * @brief Get the list of an object
 *
 * @param kind      Which list
 * @param thing     DBref of thing
 * @return The list
 */
static OBJECT_LIST *list_get(const LIST_KIND *kind, dbref thing)
{
    dbref aowner = NOTHING;
    OBJECT_LIST *fp = NULL;
    int aflags = 0, alen = 0;
    char *tp = NULL;

    if (!mushstate.standalone)
    {
        return (OBJECT_LIST *)nhashfind((thing), kind->table);
    }

    if (!fp)
    {
        fp = (OBJECT_LIST *)XMALLOC(sizeof(OBJECT_LIST), "fp");
        fp->data = NULL;
    }

    tp = atr_get(thing, kind->attribute, &aowner, &aflags, &alen);
    list_load(kind, fp, GOD, tp);
    XFREE(tp);
    return fp;
}

/** @brief Keep the @forwardlist of an object */
void fwdlist_set(dbref thing, FWDLIST *ifp)
{
    list_set(&forward_kind, thing, ifp);
}

/** @brief Forget the @forwardlist of an object */
void fwdlist_clr(dbref thing)
{
    list_clr(&forward_kind, thing);
}

/** @brief Read a @forwardlist from a text. Returns how many objects were refused */
int fwdlist_load(FWDLIST *fp, dbref player, char *atext)
{
    return list_load(&forward_kind, fp, player, atext);
}

/** @brief Write a @forwardlist in a text. Returns how many objects it has */
int fwdlist_rewrite(FWDLIST *fp, char *atext)
{
    return list_rewrite(fp, atext);
}

/** @brief Check the text of a @forwardlist when it is set, and keep the list */
int fwdlist_ck(int key, dbref player, dbref thing, int anum, char *atext)
{
    return list_ck(&forward_kind, player, thing, atext);
}

/** @brief Get the @forwardlist of an object */
FWDLIST *fwdlist_get(dbref thing)
{
    return list_get(&forward_kind, thing);
}

/** @brief Keep the @propdir of an object */
void propdir_set(dbref thing, PROPDIR *ifp)
{
    list_set(&propdir_kind, thing, ifp);
}

/** @brief Forget the @propdir of an object */
void propdir_clr(dbref thing)
{
    list_clr(&propdir_kind, thing);
}

/** @brief Read a @propdir from a text. Returns how many objects were refused */
int propdir_load(PROPDIR *fp, dbref player, char *atext)
{
    return list_load(&propdir_kind, fp, player, atext);
}

/** @brief Write a @propdir in a text. Returns how many objects it has */
int propdir_rewrite(PROPDIR *fp, char *atext)
{
    return list_rewrite(fp, atext);
}

/** @brief Check the text of a @propdir when it is set, and keep the list */
int propdir_ck(int key, dbref player, dbref thing, int anum, char *atext)
{
    return list_ck(&propdir_kind, player, thing, atext);
}

/** @brief Get the @propdir of an object */
PROPDIR *propdir_get(dbref thing)
{
    return list_get(&propdir_kind, thing);
}

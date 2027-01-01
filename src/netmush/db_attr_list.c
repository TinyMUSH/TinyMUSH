/**
 * @file db_attr_list.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Lists of the attributes of an object, and work on all of its attributes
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
 * @brief Fetch an attribute number from an alist.
 *
 * @param app Attribute list
 * @return int
 */
static int al_decode(char **app)
{
    int atrnum = 0, anum, atrshft = 0;
    char *ap;
    ap = *app;

    while (true)
    {
        anum = ((*ap) & 0x7f);

        if (atrshft > 0)
        {
            atrnum += (anum << atrshft);
        }
        else
        {
            atrnum = anum;
        }

        if (!(*ap++ & 0x80))
        {
            *app = ap;
            return atrnum;
        }

        atrshft += 7;
    }
}

/**
 * @brief Store an attribute number in an alist.
 *
 * @param app       Attribute list
 * @param atrnum    Attribute number
 */
static void al_code(char **app, int atrnum)
{
    char *ap;
    ap = *app;

    while (true)
    {
        *ap = atrnum & 0x7f;
        atrnum = atrnum >> 7;

        if (!atrnum)
        {
            *app = ++ap;
            return;
        }

        *ap++ |= 0x80;
    }
}

/**
 * @brief check if an object has any $-commands in its attributes.
 *
 * @param thing DBref of thing
 * @return int
 */
bool Commer(dbref thing)
{
    char *s = NULL, *as = NULL;
    int attr = 0, aflags = 0, alen = 0;
    dbref aowner = NOTHING;
    ATTR *ap = NULL;

    if ((!Has_Commands(thing) && mushconf.req_cmds_flag) || Halted(thing))
    {
        return false;
    }

    s = XMALLOC(LBUF_SIZE, "s");
    atr_push();

    for (attr = atr_head(thing, &as); attr; attr = atr_next(&as))
    {
        ap = atr_num(attr);

        if (!ap || (ap->flags & AF_NOPROG))
        {
            continue;
        }

        s = atr_get_str(s, thing, attr, &aowner, &aflags, &alen);

        if ((*s == '$') && !(aflags & AF_NOPROG))
        {
            atr_pop();
            XFREE(s);
            return true;
        }
    }

    atr_pop();
    XFREE(s);
    return false;
}

/**
 * @brief Get more space for attributes, if needed
 *
 * @param buffer    Attribute buffer
 * @param bufsiz    Buffer size
 * @param len       Length
 * @param copy      Copy buffer content to the extended buffer?
 */
static void al_extend(char **buffer, int *bufsiz, int len, bool copy)
{
    char *tbuff = NULL;
    int newsize = 0;

    if (len > *bufsiz)
    {
        newsize = len + ATR_BUF_CHUNK;
        tbuff = (char *)XMALLOC(newsize, "tbuff");

        if (*buffer)
        {
            if (copy)
            {
                XMEMCPY(tbuff, *buffer, *bufsiz);
            }

            XFREE(*buffer);
        }

        *buffer = tbuff;
        *bufsiz = newsize;
    }
}

/**
 * @brief Return length of attribute list in chars
 *
 * @param astr Attribute list
 * @return int
 */
static int al_size(char *astr)
{
    if (!astr)
    {
        return 0;
    }

    return (strlen(astr) + 1);
}

/**
 * @brief Write modified attribute list
 *
 */
void al_store(void)
{
    if (mushstate.mod_al_id != NOTHING)
    {
        if (mushstate.mod_alist && *mushstate.mod_alist)
        {
            atr_add_raw(mushstate.mod_al_id, A_LIST, mushstate.mod_alist);
        }
        else
        {
            atr_clr(mushstate.mod_al_id, A_LIST);
        }
    }

    mushstate.mod_al_id = NOTHING;
}

/**
 * @brief Load attribute list
 *
 * @param thing     DBref of thing
 * @return char*
 */
static char *al_fetch(dbref thing)
{
    char *astr = NULL;
    int len = 0;

    /**
     * We only need fetch if we change things
     *
     */
    if (mushstate.mod_al_id == thing)
    {
        return mushstate.mod_alist;
    }

    /**
     * Fetch and set up the attribute list
     *
     */
    al_store();
    astr = atr_get_raw(thing, A_LIST);

    if (astr)
    {
        len = al_size(astr);
        al_extend(&mushstate.mod_alist, &mushstate.mod_size, len, 0);
        XMEMCPY(mushstate.mod_alist, astr, len);
        XFREE(astr);
    }
    else
    {
        al_extend(&mushstate.mod_alist, &mushstate.mod_size, 1, 0);
        *mushstate.mod_alist = '\0';
    }

    mushstate.mod_al_id = thing;
    return mushstate.mod_alist;
}

/**
 * @brief Add an attribute to an attribute list
 *
 * @param thing     DBref of thing
 * @param attrnum   Attribute number
 */
void al_add(dbref thing, int attrnum)
{
    char *abuf = NULL, *cp = NULL;
    int anum = 0;

    /**
     * If trying to modify List attrib, return.  Otherwise, get the
     * attribute list.
     *
     */
    if (attrnum == A_LIST)
    {
        return;
    }

    abuf = al_fetch(thing);

    /**
     * See if attr is in the list.  If so, exit (need not do anything)
     *
     */
    cp = abuf;

    while (*cp)
    {
        anum = al_decode(&cp);

        if (anum == attrnum)
        {
            return;
        }
    }

    /**
     * Nope, extend it
     *
     */
    al_extend(&mushstate.mod_alist, &mushstate.mod_size, (cp - abuf + ATR_BUF_INCR), 1);

    if (mushstate.mod_alist != abuf)
    {
        /**
         * extend returned different buffer, re-find the end
         *
         */
        abuf = mushstate.mod_alist;

        for (cp = abuf; *cp; anum = al_decode(&cp))
            ;
    }

    /**
     * Add the new attribute on to the end
     *
     */
    al_code(&cp, attrnum);
    *cp = '\0';
    return;
}

/**
 * @brief Remove an attribute from an attribute list
 *
 * @param thing     DBref of thing
 * @param attrnum   Attribute number
 */
void al_delete(dbref thing, int attrnum)
{
    int anum = 0;
    char *abuf = NULL, *cp = NULL, *dp = NULL;

    /**
     * If trying to modify List attrib, return.  Otherwise, get the attribute list.
     *
     */
    if (attrnum == A_LIST)
    {
        return;
    }

    abuf = al_fetch(thing);

    if (!abuf)
    {
        return;
    }

    cp = abuf;

    while (*cp)
    {
        dp = cp;
        anum = al_decode(&cp);

        if (anum == attrnum)
        {
            while (*cp)
            {
                anum = al_decode(&cp);
                al_code(&dp, anum);
            }

            *dp = '\0';
            return;
        }
    }

    return;
}

/**
 * @brief wipe out an object's attribute list.
 *
 * @param thing DBref of thing
 */
static void al_destroy(dbref thing)
{
    if (mushstate.mod_al_id == thing)
    {
        /**
         * remove from cache
         *
         */
        al_store();
    }

    atr_clr(thing, A_LIST);
}

/**
 * @brief Remove all attributes of an object.
 *
 * @param thing DBref of thing
 */
void atr_free(dbref thing)
{
    int attr = 0;
    char *as = NULL;

    atr_push();

    for (attr = atr_head(thing, &as); attr; attr = atr_next(&as))
    {
        atr_clr(thing, attr);
    }

    atr_pop();
    /**
     * Just to be on the safe side
     *
     */
    al_destroy(thing);
}

/**
 * @brief Copy all attributes from one object to another.  Takes the
 * player argument to ensure that only attributes that COULD be set by
 * the player are copied.
 *
 * @param player    DBref of player
 * @param dest      DBref of source
 * @param source    DBref of destination
 */
void atr_cpy(dbref player, dbref dest, dbref source)
{
    int attr = 0, aflags = 0, alen = 0;
    ATTR *at = NULL;
    dbref aowner = NOTHING, owner = Owner(dest);
    char *as = NULL, *buf = XMALLOC(LBUF_SIZE, "buf");

    atr_push();

    for (attr = atr_head(source, &as); attr; attr = atr_next(&as))
    {
        buf = atr_get_str(buf, source, attr, &aowner, &aflags, &alen);

        if (!(aflags & AF_LOCK))
        {
            /**
             * change owner
             *
             */
            aowner = owner;
        }

        at = atr_num(attr);

        if (attr && at)
        {
            if (Write_attr(owner, dest, at, aflags))
            {
                /**
                 * Only set attrs that owner has perm to set
                 *
                 */
                /* These lists are also in memory: without it, they are not used before the next start */
                if (attr == A_FORWARDLIST || attr == A_PROPDIR)
                {
                    (*at->check)(0, player, dest, attr, buf);
                }

                atr_add(dest, attr, buf, aowner, aflags);
            }
        }
    }

    atr_pop();
    XFREE(buf);
}

/**
 * @brief Change the ownership of the attributes of an object to the
 * current owner if they are not locked.
 *
 * @param obj DBref of object
 */
void atr_chown(dbref obj)
{
    int attr = 0, aflags = 0, alen = 0;
    dbref aowner = NOTHING, owner = Owner(obj);
    char *as, *buf = XMALLOC(LBUF_SIZE, "buf");

    atr_push();

    for (attr = atr_head(obj, &as); attr; attr = atr_next(&as))
    {
        buf = atr_get_str(buf, obj, attr, &aowner, &aflags, &alen);

        if ((aowner != owner) && !(aflags & AF_LOCK))
        {
            atr_add(obj, attr, buf, owner, aflags);
        }
    }

    atr_pop();
    XFREE(buf);
}

/**
 * @brief Return next attribute in attribute list.
 *
 * @param attrp
 * @return int
 */
int atr_next(char **attrp)
{
    if (!*attrp || !**attrp)
    {
        return 0;
    }
    else
    {
        return al_decode(attrp);
    }
}

/**
 * @brief Push attr lists.
 *
 */
void atr_push(void)
{
    ALIST *new_alist = (ALIST *)XMALLOC(SBUF_SIZE, "new_alist");

    new_alist->data = mushstate.iter_alist.data;
    new_alist->len = mushstate.iter_alist.len;
    new_alist->next = mushstate.iter_alist.next;
    mushstate.iter_alist.data = NULL;
    mushstate.iter_alist.len = 0;
    mushstate.iter_alist.next = new_alist;

    return;
}

/**
 * @brief Pop attr lists.
 *
 */
void atr_pop(void)
{
    ALIST *old_alist = mushstate.iter_alist.next;

    if (mushstate.iter_alist.data)
    {
        XFREE(mushstate.iter_alist.data);
    }

    if (old_alist)
    {
        mushstate.iter_alist.data = old_alist->data;
        mushstate.iter_alist.len = old_alist->len;
        mushstate.iter_alist.next = old_alist->next;
        XFREE((char *)old_alist);
    }
    else
    {
        mushstate.iter_alist.data = NULL;
        mushstate.iter_alist.len = 0;
        mushstate.iter_alist.next = NULL;
    }

    return;
}

/**
 * @brief Returns the head of the attr list for object 'thing'
 *
 * There is only one list at a time. Who reads one calls atr_push() first and atr_pop() at the end, so that a
 * caller that is reading another one, such as the search of a $-command that runs at once, finds it again.
 *
 * @param thing DBref of thing
 * @param attrp Attribute
 * @return int
 */
int atr_head(dbref thing, char **attrp)
{
    char *astr = NULL;
    bool needs_free = false;
    int alen = 0;

    /**
     * Get attribute list. Save a read if it is in the modify atr list
     *
     */
    if (thing == mushstate.mod_al_id)
    {
        astr = mushstate.mod_alist;
    }
    else
    {
        astr = atr_get_raw(thing, A_LIST);
        needs_free = true;
    }

    alen = al_size(astr);

    /**
     * If no list, return nothing
     *
     */
    if (!alen)
    {
        return 0;
    }

    /**
     * Set up the list and return the first entry
     *
     */
    al_extend(&mushstate.iter_alist.data, &mushstate.iter_alist.len, alen, 0);
    XMEMCPY(mushstate.iter_alist.data, astr, alen);

    if (needs_free && astr)
    {
        XFREE(astr);
    }

    *attrp = mushstate.iter_alist.data;
    return atr_next(attrp);
}

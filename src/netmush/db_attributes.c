
/**
 * @file db_attributes.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Attributes in the database: storing, reading, and inheriting them
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2025 TinyMUSH development team.
 *            You may distribute under the terms of the Artistic License,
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
#include <string.h>

/**
 * @brief Make a key
 *
 * @param thing DBref of thing
 * @param atr   Attribute number
 * @param abuff Attribute buffer
 */
void makekey(dbref thing, int atr, UDB_ANAME *abuff)
{
    abuff->object = thing;
    abuff->attrnum = atr;
    return;
}

/**
 * @brief Encode an attribute string.
 *
 * @param iattr Attribute string
 * @param thing DBref of thing
 * @param owner DBref of owner
 * @param flags Flags
 * @param atr   Attribute numbrer
 * @return char* iattr itself if there is nothing to encode, or a new string
 */
char *atr_encode(char *iattr, dbref thing, dbref owner, int flags, int atr)
{
    char *attr = NULL;

    /**
     * If using the default owner and flags (almost all attributes will),
     * just store the string.
     *
     */
    if (((owner == Owner(thing)) || (owner == NOTHING)) && !flags)
    {
        return (iattr);
    }

    /**
     * Encode owner and flags into the attribute text
     *
     */
    if (owner == NOTHING)
    {
        owner = Owner(thing);
    }

    attr = XMALLOC(LBUF_SIZE, "attr");
    XSNPRINTF(attr, LBUF_SIZE, "%c%d:%d:%s", ATR_INFO_CHAR, owner, flags, iattr);
    return (attr);
}

/**
 * @brief Decode an attribute string.
 *
 * @param iattr Input attribute string
 * @param oattr Output attribute string
 * @param thing DBref of thing
 * @param owner DBref of owner
 * @param flags Flags
 * @param atr   Attribute number
 * @param alen  Attribute len
 */
void atr_decode(char *iattr, char *oattr, dbref thing, dbref *owner, int *flags, int atr, int *alen)
{
    char *cp = NULL;
    int neg = 0;

    /**
     * See if the first char of the attribute is the special character
     *
     */
    if (*iattr == ATR_INFO_CHAR)
    {
        /**
         * It is, crack the attr apart
         *
         */
        cp = &iattr[1];
        /**
         * Get the attribute owner
         *
         */
        *owner = 0;
        neg = 0;

        if (*cp == '-')
        {
            neg = 1;
            cp++;
        }

        while (isdigit(*cp))
        {
            *owner = (*owner * 10) + (*cp++ - '0');
        }

        if (neg)
        {
            *owner = 0 - *owner;
        }

        /**
         * If delimiter is not ':', just return attribute
         *
         */
        if (*cp++ != ':')
        {
            *owner = Owner(thing);
            *flags = 0;

            if (oattr)
            {
                *alen = strlen(iattr);
                XMEMCPY(oattr, iattr, (size_t)(*alen) + 1);
            }

            return;
        }

        /**
         * Get the attribute flags
         *
         */
        *flags = 0;

        while (isdigit(*cp))
        {
            *flags = (*flags * 10) + (*cp++ - '0');
        }

        /**
         * If delimiter is not ':', just return attribute
         *
         */
        if (*cp++ != ':')
        {
            *owner = Owner(thing);
            *flags = 0;

            if (oattr)
            {
                *alen = strlen(iattr);
                XMEMCPY(oattr, iattr, (size_t)(*alen) + 1);
            }
        }

        /**
         * Get the attribute text
         *
         */
        if (oattr)
        {
            *alen = strlen(cp);
            XMEMCPY(oattr, cp, (size_t)(*alen) + 1);
        }

        if (*owner == NOTHING)
        {
            *owner = Owner(thing);
        }
    }
    else
    {
        /**
         * Not the special character, return normal info
         *
         */
        *owner = Owner(thing);
        *flags = 0;

        if (oattr)
        {
            *alen = strlen(iattr);
            XMEMCPY(oattr, iattr, (size_t)(*alen) + 1);
        }
    }
}

static void notify_module_attr_put(UDB_DATA key)
{
    for (MODULE *mp = mushstate.modules_list; mp != NULL; mp = mp->next)
    {
        if (mp->cache_put_notify)
        {
            mp->cache_put_notify(key, DBTYPE_ATTRIBUTE);
        }
    }
}

static void notify_module_attr_del(UDB_DATA key)
{
    for (MODULE *mp = mushstate.modules_list; mp != NULL; mp = mp->next)
    {
        if (mp->cache_del_notify)
        {
            mp->cache_del_notify(key, DBTYPE_ATTRIBUTE);
        }
    }
}

static void db_attribute_delete(UDB_ANAME *okey)
{
    UDB_DATA key = {okey, sizeof(UDB_ANAME)};

    notify_module_attr_del(key);

    if (mushstate.standalone)
    {
        pipe_del_attrib(okey->attrnum, okey->object);
        return;
    }

    db_lock();
    pipe_del_attrib(okey->attrnum, okey->object);
    attrib_sync();
    db_unlock();
}

static void db_attribute_store(UDB_ANAME *okey, char *value)
{
    UDB_DATA key = {okey, sizeof(UDB_ANAME)};

    notify_module_attr_put(key);

    if (mushstate.standalone)
    {
        pipe_set_attrib(okey->attrnum, okey->object, value);
        XFREE(value);
        return;
    }

    db_lock();
    pipe_set_attrib(okey->attrnum, okey->object, value);
    attrib_sync();
    db_unlock();

    XFREE(value);
}

static char *db_attribute_fetch(UDB_ANAME *okey)
{
    return pipe_get_attrib(okey->attrnum, okey->object);
}

int db_sync_attributes(void)
{
    if (mushstate.standalone || mushstate.restarting)
    {
        dddb_setsync(0);
    }

    db_lock();
    attrib_sync();
    db_unlock();

    if (mushstate.standalone || mushstate.restarting)
    {
        dddb_setsync(1);
    }

    return 0;
}

/**
 * @brief clear an attribute in the list.
 *
 * @param thing DBref of thing
 * @param atr Attribute number
 */
void atr_clr(dbref thing, int atr)
{
    UDB_ANAME okey;

    /**
     * Delete the entry from cache
     *
     */
    makekey(thing, atr, &okey);
    db_attribute_delete(&okey);
    al_delete(thing, atr);

    if (!mushstate.standalone && !mushstate.loading_db)
    {
        s_Modified(thing);
    }

    switch (atr)
    {
    case A_STARTUP:
        s_Flags(thing, Flags(thing) & ~HAS_STARTUP);
        break;

    case A_DAILY:
        s_Flags2(thing, Flags2(thing) & ~HAS_DAILY);

        if (!mushstate.standalone)
        {
            (void)cron_clr(thing, A_DAILY);
        }

        break;

    case A_FORWARDLIST:
        s_Flags2(thing, Flags2(thing) & ~HAS_FWDLIST);
        break;

    case A_LISTEN:
        s_Flags2(thing, Flags2(thing) & ~HAS_LISTEN);
        break;

    case A_SPEECHFMT:
        s_Flags3(thing, Flags3(thing) & ~HAS_SPEECHMOD);
        break;

    case A_PROPDIR:
        s_Flags3(thing, Flags3(thing) & ~HAS_PROPDIR);
        break;

    case A_TIMEOUT:
        if (!mushstate.standalone)
        {
            desc_reload(thing);
        }

        break;

    case A_QUEUEMAX:
        if (!mushstate.standalone)
        {
            pcache_reload(thing);
        }

        break;
    }
}

/**
 * @brief add attribute of type atr to list
 *
 * @param thing DBref of thing
 * @param atr   Attribute type
 * @param buff  Attribute buffer
 */
void atr_add_raw(dbref thing, int atr, char *buff)
{
    char *a = NULL;
    UDB_ANAME okey;

    makekey(thing, atr, &okey);

    if (!buff || !*buff)
    {
        /**
         * Delete the entry from cache
         *
         */
        db_attribute_delete(&okey);
        al_delete(thing, atr);
        return;
    }

    if ((a = (char *)XMALLOC(strlen(buff) + 1, "a")) == (char *)0)
    {
        return;
    }

    XSTRCPY(a, buff);
    /**
     * Store the value in cache
     *
     */
    db_attribute_store(&okey, a);
    al_add(thing, atr);

    if (!mushstate.standalone && !mushstate.loading_db)
    {
        s_Modified(thing);
    }

    switch (atr)
    {
    case A_STARTUP:
        s_Flags(thing, Flags(thing) | HAS_STARTUP);
        break;

    case A_DAILY:
        s_Flags2(thing, Flags2(thing) | HAS_DAILY);

        if (!mushstate.standalone && !mushstate.loading_db)
        {
            char *tbuf = XMALLOC(SBUF_SIZE, "tbuf");
            (void)cron_clr(thing, A_DAILY);
            XSPRINTF(tbuf, "0 %d * * *", mushconf.events_daily_hour);
            call_cron(thing, thing, A_DAILY, tbuf);
            XFREE(tbuf);
        }

        break;

    case A_FORWARDLIST:
        s_Flags2(thing, Flags2(thing) | HAS_FWDLIST);
        break;

    case A_LISTEN:
        s_Flags2(thing, Flags2(thing) | HAS_LISTEN);
        break;

    case A_SPEECHFMT:
        s_Flags3(thing, Flags3(thing) | HAS_SPEECHMOD);
        break;

    case A_PROPDIR:
        s_Flags3(thing, Flags3(thing) | HAS_PROPDIR);
        break;

    case A_TIMEOUT:
        if (!mushstate.standalone)
        {
            desc_reload(thing);
        }

        break;

    case A_QUEUEMAX:
        if (!mushstate.standalone)
        {
            pcache_reload(thing);
        }

        break;
    }
}

/**
 * @brief add attribute of type atr to list
 *
 * @param thing DBref of thing
 * @param atr   Attribute type
 * @param buff  Attribute buffer
 * @param owner DBref of owner
 * @param flags Attribute flags
 */
void atr_add(dbref thing, int atr, char *buff, dbref owner, int flags)
{
    char *tbuff = NULL;

    if (!buff || !*buff)
    {
        atr_clr(thing, atr);
    }
    else
    {
        tbuff = atr_encode(buff, thing, owner, flags, atr);
        atr_add_raw(thing, atr, tbuff);

        /* Without owner and flags, this is the buffer of the caller */
        if (tbuff != buff)
        {
            XFREE(tbuff);
        }
    }
}

/**
 * @brief Set owner of attribute
 *
 * @param thing DBref of thing
 * @param atr   Attribute type
 * @param owner DBref of owner
 */
void atr_set_owner(dbref thing, int atr, dbref owner)
{
    dbref aowner = NOTHING;
    int aflags = 0, alen = 0;
    char *buff = atr_get(thing, atr, &aowner, &aflags, &alen);

    atr_add(thing, atr, buff, owner, aflags);

    XFREE(buff);
}

/**
 * @brief Set flag of attribute
 *
 * @param thing DBref of thing
 * @param atr   Attribute type
 * @param flags Flags
 */
void atr_set_flags(dbref thing, int atr, dbref flags)
{
    dbref aowner = NOTHING;
    int aflags = 0, alen = 0;
    char *buff = atr_get(thing, atr, &aowner, &aflags, &alen);

    atr_add(thing, atr, buff, aowner, flags);

    XFREE(buff);
}

/**
 * @brief Get an attribute from the database.
 *
 * Caller owns the returned buffer and must free it with XFREE().
 *
 * @param thing DBref of thing
 * @param atr Attribute type
 * @return char*
 */
char *atr_get_raw(dbref thing, int atr)
{
    UDB_ANAME okey;

    if (Typeof(thing) == TYPE_GARBAGE)
    {
        return NULL;
    }

    if (!mushstate.standalone && !mushstate.loading_db)
    {
        s_Accessed(thing);
    }

    makekey(thing, atr, &okey);
    /**
     * Fetch the entry from cache and return it
     *
     */
    return db_attribute_fetch(&okey);
}

/**
 * @brief Get an attribute from the database.
 *
 * @param s     String buffer
 * @param thing DBref of thing
 * @param atr   Attribute type
 * @param owner DBref of owner
 * @param flags Attribute flag
 * @param alen  Attribute length
 * @return char*
 */
char *atr_get_str(char *s, dbref thing, int atr, dbref *owner, int *flags, int *alen)
{
    char *buff = atr_get_raw(thing, atr);

    if (!buff)
    {
        *owner = Owner(thing);
        *flags = 0;
        *alen = 0;
        *s = '\0';
    }
    else
    {
        atr_decode(buff, s, thing, owner, flags, atr, alen);
    }

    if (buff)
    {
        XFREE(buff);
    }
    return s;
}

/**
 * @brief Get an attribute from the database.
 *
 * @param thing DBref of thing
 * @param atr   Attribute type
 * @param owner DBref of owner
 * @param flags Flags
 * @param alen  Attribute length
 * @return char*
 */
char *atr_get(dbref thing, int atr, dbref *owner, int *flags, int *alen)
{
    char *buff = XMALLOC(LBUF_SIZE, "buff");

    return atr_get_str(buff, thing, atr, owner, flags, alen);
}

/**
 * @brief Get information about an attribute
 *
 * @param thing DBref of thing
 * @param atr   Attribute type
 * @param owner DBref of owner
 * @param flags Flags
 * @return bool
 */
bool atr_get_info(dbref thing, int atr, dbref *owner, int *flags)
{
    int alen = 0;
    char *buff = atr_get_raw(thing, atr);

    if (!buff)
    {
        *owner = Owner(thing);
        *flags = 0;
        return false;
    }

    atr_decode(buff, NULL, thing, owner, flags, atr, &alen);
    XFREE(buff);
    return true;
}

/**
 * @brief Get a propdir attribute
 *
 * @param s     String buffer
 * @param thing DBref of thing
 * @param atr   Attribute type
 * @param owner Owner of thing
 * @param flags Flags
 * @param alen  Attribute length
 * @return char*
 */
char *atr_pget_str(char *s, dbref thing, int atr, dbref *owner, int *flags, int *alen)
{
    char *buff = NULL;
    dbref parent = NOTHING;
    int lev = 0;
    ATTR *ap = NULL;
    PROPDIR *pp = NULL;

    for (lev = 0, parent = thing; (Good_obj(parent) && (lev < mushconf.parent_nest_lim)); parent = Parent(parent), lev++)
    {
        buff = atr_get_raw(parent, atr);

        if (buff && *buff)
        {
            atr_decode(buff, s, thing, owner, flags, atr, alen);

            if ((lev == 0) || !(*flags & AF_PRIVATE))
            {
                XFREE(buff);
                return s;
            }
        }

        if (buff)
        {
            XFREE(buff);
            buff = NULL;
        }

        if ((lev == 0) && Good_obj(Parent(parent)))
        {
            ap = atr_num(atr);

            if (!ap || ap->flags & AF_PRIVATE)
            {
                break;
            }
        }
    }

    if (H_Propdir(thing) && ((pp = propdir_get(thing)) != NULL))
    {
        for (lev = 0; (lev < pp->count) && (lev < mushconf.propdir_lim); lev++)
        {
            parent = pp->data[lev];

            if (Good_obj(parent) && (parent != thing))
            {
                buff = atr_get_raw(parent, atr);

                if (buff && *buff)
                {
                    atr_decode(buff, s, thing, owner, flags, atr, alen);

                    if (!(*flags & AF_PRIVATE))
                    {
                        XFREE(buff);
                        return s;
                    }
                }

                if (buff)
                {
                    XFREE(buff);
                    buff = NULL;
                }
            }
        }
    }

    *owner = Owner(thing);
    *flags = 0;
    *alen = 0;
    *s = '\0';
    return s;
}

/**
 * @brief  * @brief Get a propdir attribute
 *
 * @param thing DBref of thing
 * @param atr   Attribute type
 * @param owner Owner of thing
 * @param flags Flags
 * @param alen  Attribute length
 * @return char*
 */
char *atr_pget(dbref thing, int atr, dbref *owner, int *flags, int *alen)
{
    char *buff = XMALLOC(LBUF_SIZE, "buff");

    return atr_pget_str(buff, thing, atr, owner, flags, alen);
}

/**
 * @brief Get information about a propdir attribute
 *
 * @param thing DBref of thing
 * @param atr   Attribute type
 * @param owner DBref of owner
 * @param flags Flags
 * @return int
 */
int atr_pget_info(dbref thing, int atr, dbref *owner, int *flags)
{
    char *buff = NULL;
    dbref parent = NOTHING;
    int lev = 0, alen = 0;
    ATTR *ap = NULL;
    PROPDIR *pp = NULL;

    for (lev = 0, parent = thing; (Good_obj(parent) && (lev < mushconf.parent_nest_lim)); parent = Parent(parent), lev++)
    {
        buff = atr_get_raw(parent, atr);

        if (buff && *buff)
        {
            atr_decode(buff, NULL, thing, owner, flags, atr, &alen);

            if ((lev == 0) || !(*flags & AF_PRIVATE))
            {
                XFREE(buff);
                return 1;
            }
        }

        if (buff)
        {
            XFREE(buff);
            buff = NULL;
        }

        if ((lev == 0) && Good_obj(Parent(parent)))
        {
            ap = atr_num(atr);

            if (!ap || ap->flags & AF_PRIVATE)
            {
                break;
            }
        }
    }

    if (H_Propdir(thing) && ((pp = propdir_get(thing)) != NULL))
    {
        for (lev = 0; (lev < pp->count) && (lev < mushconf.propdir_lim); lev++)
        {
            parent = pp->data[lev];

            if (Good_obj(parent) && (parent != thing))
            {
                buff = atr_get_raw(parent, atr);

                if (buff && *buff)
                {
                    atr_decode(buff, NULL, thing, owner, flags, atr, &alen);

                    if (!(*flags & AF_PRIVATE))
                    {
                        XFREE(buff);
                        return 1;
                    }
                }

                if (buff)
                {
                    XFREE(buff);
                    buff = NULL;
                }
            }
        }
    }

    *owner = Owner(thing);
    *flags = 0;
    return 0;
}

/**
 * @brief Initialize an object
 *
 * @param first DBref of first object to initialize
 * @param last DBref of last object to initialize
 */
void initialize_objects(dbref first, dbref last)
{
    dbref thing = NOTHING;

    for (thing = first; thing < last; thing++)
    {
        s_Owner(thing, GOD);
        s_Flags(thing, (TYPE_GARBAGE | GOING));
        s_Powers(thing, 0);
        s_Powers2(thing, 0);
        s_Location(thing, NOTHING);
        s_Contents(thing, NOTHING);
        s_Exits(thing, NOTHING);
        s_Link(thing, NOTHING);
        s_Next(thing, NOTHING);
        s_Zone(thing, NOTHING);
        s_Parent(thing, NOTHING);
    }
}

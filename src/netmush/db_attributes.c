
/**
 * @file db_attributes.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Attributes in the database: storing, reading, and inheriting them
 * @ingroup db
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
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
static void makekey(dbref thing, int atr, UDB_ANAME *abuff)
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
static char *atr_encode(char *iattr, dbref thing, dbref owner, int flags, int atr)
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

    size_t size = strlen(iattr) + ATR_INFO_SIZE + 1;
    attr = XMALLOC(size, "attr");
    XSNPRINTF(attr, size, "%c%d:%d:%s", ATR_INFO_CHAR, owner, flags, iattr);
    return (attr);
}

/**
 * @brief Copy the text of an attribute to a buffer of LBUF_SIZE
 *
 * @param dest Buffer
 * @param text Text, that may come from a flatfile and be longer than the buffer
 * @return int Length of the copy
 */
static int copy_text(char *dest, const char *text)
{
    size_t len = strlen(text);

    if (len >= LBUF_SIZE)
    {
        len = utf8_cut(text, LBUF_SIZE - 1);
    }

    XMEMCPY(dest, text, len);
    dest[len] = '\0';
    return (int)len;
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
static void atr_decode(char *iattr, char *oattr, dbref thing, dbref *owner, int *flags, int atr, int *alen)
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
                *alen = copy_text(oattr, iattr);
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
                *alen = copy_text(oattr, iattr);
            }

            return;
        }

        /**
         * Get the attribute text
         *
         */
        if (oattr)
        {
            *alen = copy_text(oattr, cp);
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
            *alen = copy_text(oattr, iattr);
        }
    }
}

/** @brief Tell the modules that an attribute changes */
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

/** @brief Tell the modules that an attribute is deleted */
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

/**
 * @brief Write a change now, if db_commit_interval asks for it. Otherwise db_save_changes() writes it with the others.
 */
static void write_change(void)
{
    if (mushconf.db_commit_interval <= 0)
    {
        attrib_sync();
    }
}

/**
 * @brief Delete an attribute
 *
 * @param okey Object and attribute
 */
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
    write_change();
    db_unlock();
}

/**
 * @brief Write an attribute
 *
 * @param okey  Object and attribute
 * @param value Text, which is freed
 */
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
    write_change();
    db_unlock();

    XFREE(value);
}

/**
 * @brief Read an attribute
 *
 * @param okey Object and attribute
 * @return Text, to free with XFREE(), or NULL
 */
static char *db_attribute_fetch(UDB_ANAME *okey)
{
    return pipe_get_attrib(okey->attrnum, okey->object);
}

/** @brief Write the changes of the attributes. Returns false if they are not written: they stay to be written */
bool db_sync_attributes(void)
{
    bool done = true;

    if (mushstate.standalone || mushstate.restarting)
    {
        dddb_setsync(0);
    }

    db_lock();
    attrib_sync();
    done = db_commit();
    db_unlock();

    if (mushstate.standalone || mushstate.restarting)
    {
        dddb_setsync(1);
    }

    return done;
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

    /* The links of clickable() do not outlive the server */
    remove_link_codes(a);

    if (!*a)
    {
        XFREE(a);
        atr_add_raw(thing, atr, NULL);
        return;
    }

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

    mushstate.total_reads++;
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
    char *buff = XTEXT(LBUF_SIZE, "buff");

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
    char *buff = XTEXT(LBUF_SIZE, "buff");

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

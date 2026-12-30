/**
 * @file db_user_attributes.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief User-defined attribute registry: creation, lookup, persistence, and permissions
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

#include <ctype.h>
#include <string.h>

static char *store_string(char *str);
static void fixcase(char *name);

/*
 * Current block we're putting stuff in
 */

static char *stringblock = (char *)0;

/*
 * High water mark.
 */

static int stringblock_hwm = 0;

/** @brief Make the table of the user-named attributes */
void vattr_init(void)
{
    hashinit(&mushstate.vattr_name_htab, VATTR_HASH_SIZE, HT_STR | HT_KEYREF);
}

/**
 * @brief Find a user-named attribute
 *
 * @param name Its name, in upper case
 * @return The attribute, or NULL
 */
VATTR *vattr_find(char *name)
{
    return (VATTR *)hashfind(name, &mushstate.vattr_name_htab);
}

/**
 * @brief Create a user-named attribute, with the next free number
 *
 * @param name  Its name. It is changed to upper case
 * @param flags Its flags
 * @return The attribute, or NULL if the name is not valid
 */
VATTR *vattr_alloc(char *name, int flags)
{
    int number;

    if (((number = mushstate.attr_next++) & 0x7f) == 0)
    {
        number = mushstate.attr_next++;
    }

    anum_extend(number);
    flags |= AF_DIRTY;
    return (vattr_define(name, number, flags));
}

/**
 * @brief Create a user-named attribute with a number that is known
 *
 * @param name   Its name. It is changed to upper case, and cut if it is too long
 * @param number Its number
 * @param flags  Its flags
 * @return The attribute, the one that already has this name, or NULL if the name is not valid
 */
VATTR *vattr_define(char *name, int number, int flags)
{
    VATTR *vp;

    /*
     * Be ruthless.
     */

    if (strlen(name) >= VNAME_SIZE)
    {
        name[VNAME_SIZE - 1] = '\0';
    }

    fixcase(name);

    if (!ok_attr_name(name))
    {
        return (NULL);
    }

    if ((vp = vattr_find(name)) != NULL)
    {
        return (vp);
    }

    vp = (VATTR *)XMALLOC(sizeof(VATTR), "vp");
    vp->name = store_string(name);
    vp->flags = flags;
    vp->number = number;
    hashadd(vp->name, (int *)vp, &mushstate.vattr_name_htab, 0);
    anum_extend(vp->number);
    anum_set(vp->number, (ATTR *)vp);
    return (vp);
}

/**
 * @brief Forget a user-named attribute
 *
 * @param name Its name. It is changed to upper case
 */
void vattr_delete(char *name)
{
    VATTR *vp;
    int number;
    fixcase(name);

    if (!ok_attr_name(name))
    {
        return;
    }

    number = 0;
    vp = (VATTR *)hashfind(name, &mushstate.vattr_name_htab);

    if (vp)
    {
        number = vp->number;
        anum_set(number, NULL);
        hashdelete(name, &mushstate.vattr_name_htab);
        XFREE_LATER(vp);
        mushstate.vattrs_deleted = true;
    }

    return;
}

/**
 * @brief Change the name of a user-named attribute
 *
 * @param name    Old name
 * @param newname New name. Both are changed to upper case
 * @return The attribute, or NULL
 */
VATTR *vattr_rename(char *name, char *newname)
{
    VATTR *vp;
    fixcase(name);

    if (!ok_attr_name(name))
    {
        return (NULL);
    }

    /*
     * Be ruthless.
     */

    if (strlen(newname) >= VNAME_SIZE)
    {
        newname[VNAME_SIZE - 1] = '\0';
    }

    fixcase(newname);

    if (!ok_attr_name(newname))
    {
        return (NULL);
    }

    /*
     * We must explicitly delete and add the name to the hashtable,
     * * since we are changing the data.
     */
    vp = (VATTR *)hashfind(name, &mushstate.vattr_name_htab);

    if (vp)
    {
        vp->name = store_string(newname);
        vp->flags |= AF_DIRTY;
        hashdelete(name, &mushstate.vattr_name_htab);
        /* The table keeps the pointer: newname belongs to the caller */
        hashadd(vp->name, (int *)vp, &mushstate.vattr_name_htab, 0);
    }

    return (vp);
}

/**
 * @brief First user-named attribute, to read them all
 *
 * @return The attribute, or NULL
 */
VATTR *vattr_first(void)
{
    return (VATTR *)hash_firstentry(&mushstate.vattr_name_htab);
}

/**
 * @brief Next user-named attribute
 *
 * @param vp The one before, or NULL to start
 * @return The attribute, or NULL
 */
VATTR *vattr_next(VATTR *vp)
{
    if (vp == NULL)
    {
        return (vattr_first());
    }

    return ((VATTR *)hash_nextentry(&mushstate.vattr_name_htab));
}

/** @brief Change a text to upper case, in place */
static void fixcase(char *name)
{
    char *cp = name;

    while (*cp)
    {
        *cp = (char)toupper((unsigned char)*cp);
        cp++;
    }

    return;
}

/**
 * @brief Keep a text until the server stops, without the cost of a block for each one
 *
 * There is no freeing mechanism.
 */
static char *store_string(char *str)
{
    int len;
    char *ret;
    len = strlen(str);

    /*
     * If we have no block, or there's not enough room left in the
     * current one, get a new one.
     */

    if (!stringblock || (STRINGBLOCK - stringblock_hwm) < (len + 1))
    {
        stringblock = (char *)XMALLOC(STRINGBLOCK, "stringblock");

        if (!stringblock)
        {
            return ((char *)0);
        }

        stringblock_hwm = 0;
    }

    ret = stringblock + stringblock_hwm;
    XSTRCPY(ret, str);
    stringblock_hwm += (len + 1);
    return (ret);
}

/**
 * @file db_attr_names.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Names and numbers of the attributes
 * @ingroup db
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

#include <ctype.h>
#include <string.h>

/**
 * @brief Initialize the attribute hash tables.
 *
 */
void init_attrtab(void)
{
    ATTR *a = NULL;
    char *p = NULL, *q = NULL, *buff = XMALLOC(SBUF_SIZE, "buff");

    hashinit(&mushstate.attr_name_htab, 100 * mushconf.hash_factor, HT_STR);

    for (a = attr; a->number; a++)
    {
        anum_extend(a->number);
        anum_set(a->number, a);

        for (p = buff, q = (char *)a->name; *q; p++, q++)
        {
            *p = toupper(*q);
        }

        *p = '\0';
        hashadd(buff, (int *)a, &mushstate.attr_name_htab, 0);
    }

    XFREE(buff);
}

/**
 * @brief Look up an attribute by name.
 *
 * @param s         Attribute name
 * @return ATTR*
 */
ATTR *atr_str(char *s)
{
    char *buff = NULL, *p = NULL, *q = NULL;
    static ATTR *a = NULL; /** @todo Should return a buffer instead of a static pointer */
    static ATTR tattr;     /** @todo Should return a buffer instead of a static pointer */
    VATTR *va = NULL;

    /**
     * Convert the buffer name to uppercase. Limit length of name.
     *
     */
    buff = XMALLOC(SBUF_SIZE, "buff");

    for (p = buff, q = s; *q && ((p - buff) < (VNAME_SIZE - 1)); p++, q++)
    {
        *p = toupper(*q);
    }

    *p = '\0';

    if (!ok_attr_name(buff))
    {
        XFREE(buff);
        return NULL;
    }

    /**
     * Look for a predefined attribute
     *
     */
    if (!mushstate.standalone)
    {
        a = (ATTR *)hashfind_generic((HASHKEY)(buff), (&mushstate.attr_name_htab));

        if (a != NULL)
        {
            XFREE(buff);
            return a;
        }
    }
    else
    {
        for (a = attr; a->name; a++)
        {
            if (!string_compare(a->name, s))
            {
                XFREE(buff);
                return a;
            }
        }
    }

    /**
     * Nope, look for a user attribute
     *
     */
    va = vattr_find(buff);
    XFREE(buff);

    /**
     * If we got one, load tattr and return a pointer to it.
     *
     */
    if (va != NULL)
    {
        tattr.name = va->name;
        tattr.number = va->number;
        tattr.flags = va->flags;
        tattr.check = NULL;
        return &tattr;
    }

    if (mushstate.standalone)
    {
        /**
         * No exact match, try for a prefix match on predefined attribs.
         * Check for both longer versions and shorter versions.
         */
        for (a = attr; a->name; a++)
        {
            if (string_prefix(s, a->name))
            {
                return a;
            }

            if (string_prefix(a->name, s))
            {
                return a;
            }
        }
    }

    /**
     * All failed, return NULL
     *
     */
    return NULL;
}

ATTR **anum_table = NULL;
int anum_alc_top = 0;

/**
 * @brief Grow the attr num lookup table.
 *
 * @param newtop New size
 */
void anum_extend(int newtop)
{
    ATTR **anum_table2 = NULL;
    int delta = 0;

    if (!mushstate.standalone)
    {
        delta = mushconf.init_size;
    }
    else
    {
        delta = 1000;
    }

    if (newtop <= anum_alc_top)
    {
        return;
    }

    if (newtop < anum_alc_top + delta)
    {
        newtop = anum_alc_top + delta;
    }

    if (anum_table == NULL)
    {
        anum_table = (ATTR **)XCALLOC(newtop + 1, sizeof(ATTR *), "anum_table");
    }
    else
    {
        anum_table2 = (ATTR **)XCALLOC(newtop + 1, sizeof(ATTR *), "anum_table2");

        for (int i = 0; i <= anum_alc_top; i++)
        {
            anum_table2[i] = anum_table[i];
        }

        XFREE(anum_table);
        anum_table = anum_table2;
    }

    anum_alc_top = newtop;
}

/**
 * @brief Look up an attribute by number.
 *
 * @param anum      Attribute number
 * @return ATTR*
 */
ATTR *atr_num(int anum)
{
    VATTR *va = NULL;
    static ATTR tattr; /** @todo Should return a buffer instead of a static pointer */

    /**
     * Look for a predefined attribute
     *
     */
    if (anum < A_USER_START)
    {
        return anum_get(anum);
    }

    if (anum > anum_alc_top)
    {
        return NULL;
    }

    /**
     * It's a user-defined attribute, we need to copy data
     *
     */
    va = (VATTR *)anum_get(anum);

    if (va != NULL)
    {
        tattr.name = va->name;
        tattr.number = va->number;
        tattr.flags = va->flags;
        tattr.check = NULL;
        return &tattr;
    }

    /**
     * All failed, return NULL
     *
     */
    return NULL;
}

/**
 * @brief Lookup attribute by name, creating if needed.
 *
 * @param buff  Attribute name
 * @return int
 */
int mkattr(char *buff)
{
    ATTR *ap = NULL;
    VATTR *va = NULL;
    int vflags = 0;
    KEYLIST *kp = NULL;

    if (!(ap = atr_str(buff)))
    {
        /**
         * Unknown attr, create a new one. Check if it matches any
         * attribute type pattern that we have defined; if it does, give it
         * those flags. Otherwise, use the default vattr flags.
         *
         */
        if (!mushstate.standalone)
        {
            vflags = mushconf.vattr_flags;

            for (kp = mushconf.vattr_flag_list; kp != NULL; kp = kp->next)
            {
                if (quick_wild(kp->name, buff))
                {
                    vflags = kp->data;
                    break;
                }
            }

            va = vattr_alloc(buff, vflags);
        }
        else
        {
            va = vattr_alloc(buff, mushconf.vattr_flags);
        }

        if (!va || !(va->number))
        {
            return -1;
        }

        return va->number;
    }

    if (!(ap->number))
    {
        return -1;
    }

    return ap->number;
}

/**
 * @file db_admin.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Direct work on the database: \@fixdb and \@attribute
 * @ingroup db
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2026 TinyMUSH development team.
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
#include <errno.h>
#include <limits.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

/**
 * @brief Manage user-named attributes.
 *
 * @param player    DBref of player
 * @param cause     DBref of cause
 * @param key       Key
 * @param aname     Attribute name
 * @param value     Value
 */
void do_attribute(dbref player, dbref cause, int key, char *aname, char *value)
{
    int success = 0, negate = 0, f = 0;
    char *buff = NULL, *sp = NULL, *p = NULL, *q = NULL, *tbuf = NULL, *tokst = NULL;
    VATTR *va = NULL;
    ATTR *va2 = NULL;

    /**
     * Look up the user-named attribute we want to play with.
     * Note vattr names have a limited size.
     *
     */
    buff = XMALLOC(SBUF_SIZE, "buff");

    for (p = buff, q = aname; *q && ((p - buff) < (VNAME_SIZE - 1)); p++, q++)
    {
        *p = toupper(*q);
    }

    *p = '\0';

    if (!(ok_attr_name(buff) && (va = vattr_find(buff))))
    {
        notify(player, "No such user-named attribute.");
        XFREE(buff);
        return;
    }

    switch (key)
    {
    case ATTRIB_ACCESS:

        /**
         * Modify access to user-named attribute
         *
         */
        for (sp = value; *sp; sp++)
        {
            *sp = toupper(*sp);
        }

        sp = strtok_r(value, " ", &tokst);
        success = 0;

        while (sp != NULL)
        {
            /**
             * Check for negation
             *
             */
            negate = 0;

            if (*sp == '!')
            {
                negate = 1;
                sp++;
            }

            /**
             * Set or clear the appropriate bit
             *
             */
            f = search_nametab(player, attraccess_nametab, sp);

            if (f > 0)
            {
                success = 1;

                if (negate)
                {
                    va->flags &= ~f;
                }
                else
                {
                    va->flags |= f;
                }

                /**
                 * Set the dirty bit
                 *
                 */
                va->flags |= AF_DIRTY;
            }
            else
            {
                notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Unknown permission: %s.", sp);
            }

            /**
             * Get the next token
             *
             */
            sp = strtok_r(NULL, " ", &tokst);
        }

        if (success && !Quiet(player))
        {
            notify(player, "Attribute access changed.");
        }

        break;

    case ATTRIB_RENAME:
        /**
         * Make sure the new name doesn't already exist
         *
         */
        va2 = atr_str(value);

        if (va2)
        {
            notify(player, "An attribute with that name already exists.");
            XFREE(buff);
            return;
        }

        if (vattr_rename(va->name, value) == NULL)
        {
            notify(player, "Attribute rename failed.");
        }
        else
        {
            notify(player, "Attribute renamed.");
        }

        break;

    case ATTRIB_DELETE:
        /**
         * Remove the attribute
         *
         */
        vattr_delete(buff);
        notify(player, "Attribute deleted.");
        break;

    case ATTRIB_INFO:
        /**
         * Print info, like \@list user_attr does
         *
         */
        if (!(va->flags & AF_DELETED))
        {
            tbuf = XMALLOC(LBUF_SIZE, "tbuf");
            XSPRINTF(tbuf, "%s(%d):", va->name, va->number);
            listset_nametab(player, attraccess_nametab, va->flags, true, "%s", tbuf);
            XFREE(tbuf);
        }
        else
        {
            notify(player, "That attribute has been deleted.");
        }

        break;
    }

    XFREE(buff);
    return;
}

/**
 * @brief Directly edit database fields
 *
 * @param player    DBref of plauyer
 * @param cause     DBref of cause
 * @param key       Key
 * @param arg1      Argument 1
 * @param arg2      Argument 2
 */
void do_fixdb(dbref player, dbref cause, int key, char *arg1, char *arg2)
{
    dbref thing = NOTHING, res = NOTHING;
    char *tname = NULL, *buf = NULL;

    init_match(player, arg1, NOTYPE);
    match_everything(0);
    thing = noisy_match_result();

    if (thing == NOTHING)
    {
        return;
    }

    res = NOTHING;

    switch (key)
    {
    case FIXDB_OWNER:
    case FIXDB_LOC:
    case FIXDB_CON:
    case FIXDB_EXITS:
    case FIXDB_NEXT:
        /* #-1 or nothing clears a pointer, but an object always has an owner */
        if (key != FIXDB_OWNER && (!*arg2 || !strcmp(arg2, "#-1")))
        {
            break;
        }

        init_match(player, arg2, NOTYPE);
        match_everything(0);
        res = noisy_match_result();

        if (res == NOTHING)
        {
            return;
        }

        if (!Good_obj(res) || (key == FIXDB_OWNER && !isPlayer(res)))
        {
            notify_quiet(player, "Invalid object.");
            return;
        }

        break;

    case FIXDB_PENNIES:
    {
        char *endptr = NULL;
        long val = 0;

        errno = 0;
        val = strtol(arg2, &endptr, 10);

        if (errno == ERANGE || val > INT_MAX || val < INT_MIN || endptr == arg2 || *endptr != '\0')
        {
            notify_quiet(player, "Invalid pennies value.");
            return;
        }

        res = (int)val;
        break;
    }
    }

    switch (key)
    {
    case FIXDB_OWNER:
        s_Owner(thing, res);

        if (!Quiet(player))
        {
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Owner set to #%d", res);
        }

        break;

    case FIXDB_LOC:
        s_Location(thing, res);

        if (!Quiet(player))
        {
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Location set to #%d", res);
        }

        break;

    case FIXDB_CON:
        s_Contents(thing, res);

        if (!Quiet(player))
        {
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Contents set to #%d", res);
        }

        break;

    case FIXDB_EXITS:
        s_Exits(thing, res);

        if (!Quiet(player))
        {
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Exits set to #%d", res);
        }

        break;

    case FIXDB_NEXT:
        s_Next(thing, res);

        if (!Quiet(player))
        {
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Next set to #%d", res);
        }

        break;

    case FIXDB_PENNIES:
        s_Pennies(thing, res);

        if (!Quiet(player))
        {
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Pennies set to %d", res);
        }

        break;

    case FIXDB_NAME:
        if (Typeof(thing) == TYPE_PLAYER)
        {
            if (!ok_player_name(arg2))
            {
                notify(player, "That's not a good name for a player.");
                return;
            }

            if (lookup_player(NOTHING, arg2, 0) != NOTHING)
            {
                notify(player, "That name is already in use.");
                return;
            }

            tname = log_getname(thing);
            buf = ansi_strip_ansi(arg2);
            log_write(LOG_SECURITY, "SEC", "CNAME", "%s renamed to %s", tname, buf);
            XFREE(buf);
            XFREE(tname);

            if (Suspect(player))
            {
                raw_broadcast(WIZARD, "[Suspect] %s renamed to %s", Name(thing), arg2);
            }

            delete_player_name(thing, Name(thing));
            s_Name(thing, arg2);
            add_player_name(thing, arg2);
        }
        else
        {
            if (!ok_name(arg2))
            {
                notify(player, "Warning: That is not a reasonable name.");
            }

            s_Name(thing, arg2);
        }

        if (!Quiet(player))
        {
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Name set to %s", arg2);
        }

        break;
    }
}

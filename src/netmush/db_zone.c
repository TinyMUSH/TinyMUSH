/**
 * @file db_zone.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Control of an object through its zone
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

#include <stdbool.h>

/**
 * @brief checks back through a zone tree for control
 *
 * @param player
 * @param thing
 * @return bool
 */
bool check_zone(dbref player, dbref thing)
{
    if (mushstate.standalone)
    {
        return false;
    }

    if (!mushconf.have_zones || (Zone(thing) == NOTHING) || isPlayer(thing) || (mushstate.zone_nest_num + 1 == mushconf.zone_nest_lim))
    {
        mushstate.zone_nest_num = 0;
        return false;
    }

    /**
     * We check Control_OK on the thing itself, not on its ZMO
     * that allows us to have things default into a zone without
     * needing to be controlled by that ZMO.
     *
     */
    if (!Control_ok(thing))
    {
        mushstate.zone_nest_num = 0;
        return false;
    }

    mushstate.zone_nest_num++;

    /**
     * If the zone doesn't have a ControlLock, DON'T allow control.
     *
     */
    char *lcontrol = atr_get_raw(Zone(thing), A_LCONTROL);
    bool allowed = lcontrol && could_doit(player, Zone(thing), A_LCONTROL);

    if (lcontrol)
    {
        XFREE(lcontrol);
    }

    if (allowed)
    {
        mushstate.zone_nest_num = 0;
        return true;
    }
    else
    {
        return check_zone(player, Zone(thing));
    }
}

bool check_zone_for_player(dbref player, dbref thing)
{
    if (!Control_ok(Zone(thing)))
    {
        return false;
    }

    mushstate.zone_nest_num++;

    if (!mushconf.have_zones || (Zone(thing) == NOTHING) || (mushstate.zone_nest_num == mushconf.zone_nest_lim) || !(isPlayer(thing)))
    {
        mushstate.zone_nest_num = 0;
        return false;
    }

    char *lcontrol = atr_get_raw(Zone(thing), A_LCONTROL);
    bool allowed = lcontrol && could_doit(player, Zone(thing), A_LCONTROL);

    if (lcontrol)
    {
        XFREE(lcontrol);
    }

    if (allowed)
    {
        mushstate.zone_nest_num = 0;
        return true;
    }
    else
    {
        return check_zone(player, Zone(thing));
    }
}

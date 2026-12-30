/**
 * @file db_zone.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Control of an object through its zone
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

#include <stdbool.h>

/**
 * @brief Tell if the ControlLock of a zone lets a player pass. A zone without this lock allows nobody.
 *
 * @param player Player
 * @param zone Zone
 * @return bool
 */
static bool zone_allows(dbref player, dbref zone)
{
    char *lcontrol = atr_get_raw(zone, A_LCONTROL);
    bool allowed = lcontrol && could_doit(player, zone, A_LCONTROL);

    if (lcontrol)
    {
        XFREE(lcontrol);
    }

    return allowed;
}

/**
 * @brief Checks back through a zone tree for control
 *
 * The softcode of a lock can come back here: the levels are counted together, and each call gives back its own.
 *
 * @param player Player
 * @param thing Object whose zone, zone of the zone... can give the control
 * @return bool
 */
bool check_zone(dbref player, dbref thing)
{
    int level = mushstate.zone_nest_num;
    bool allowed = false;

    if (mushstate.standalone || !mushconf.have_zones)
    {
        return false;
    }

    /**
     * We check Control_OK on the thing itself, not on its ZMO
     * that allows us to have things default into a zone without
     * needing to be controlled by that ZMO.
     *
     */
    while (!allowed && (Zone(thing) != NOTHING) && !isPlayer(thing) && Control_ok(thing) && (mushstate.zone_nest_num + 1 < mushconf.zone_nest_lim))
    {
        mushstate.zone_nest_num++;
        thing = Zone(thing);
        allowed = zone_allows(player, thing);
    }

    mushstate.zone_nest_num = level;
    return allowed;
}

/**
 * @brief Checks the zone of a player, then the zones of this zone
 *
 * @param player Player
 * @param thing Player whose zone can give the control
 * @return bool
 */
bool check_zone_for_player(dbref player, dbref thing)
{
    dbref zone = Zone(thing);
    bool allowed = false;

    if (!mushconf.have_zones || (zone == NOTHING) || !Control_ok(zone) || !isPlayer(thing) || (mushstate.zone_nest_num + 1 >= mushconf.zone_nest_lim))
    {
        return false;
    }

    mushstate.zone_nest_num++;
    allowed = zone_allows(player, zone) || check_zone(player, zone);
    mushstate.zone_nest_num--;
    return allowed;
}

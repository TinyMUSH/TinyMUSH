/**
 * @file cmd_destroy.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Destruction of objects: \@destroy
 * @ingroup cmd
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
#include <string.h>

/**
 * @brief Validates whether a player can destroy a specific exit object.
 *
 * Implements permission checking for exit destruction, enforcing location-based access control
 * and wizard override privileges. Players can destroy exits in their current location, exits
 * attached to themselves, or any exit if they possess wizard privileges. Prevents remote exit
 * destruction to maintain spatial integrity and prevent abuse.
 *
 * Permission validation logic (OR conditions):
 * - **Location match**: Player has valid location AND exit's location matches player's location
 *   - Checked via Has_location(player) && (Exits(exit) == Location(player))
 *   - Most common case: destroying exits in current room
 *   - Has_location() ensures player is not a ROOM or other locationless type
 *
 * - **Direct ownership**: Player DBref equals exit's location DBref
 *   - Handles exits attached directly to player object (rare case)
 *   - Allows exit cleanup on player-carried containers
 *
 * - **Self-reference**: Player DBref equals exit DBref
 *   - Edge case: player attempting to destroy themselves as exit
 *   - Prevents premature rejection before type-specific checks
 *
 * - **Wizard override**: Player has WIZARD flag set
 *   - Bypasses all location restrictions
 *   - Allows global exit administration
 *
 * Failure behavior:
 * - If no permission conditions met: notifies player with "You cannot destroy exits in another room."
 * - Returns false to abort destruction attempt
 * - No logging performed (called before actual destruction)
 *
 * @param player    DBref of player attempting exit destruction
 * @param exit      DBref of exit object to validate for destruction
 * @return true if player permitted to destroy exit (location match, ownership, or wizard privilege)
 * @return false if permission denied (exit in remote room without wizard privilege)
 *
 * @note Thread-safe: Yes (read-only database access, no state modification)
 * @note Called by do_destroy() before actual exit destruction occurs
 * @note Location validation prevents remote exit griefing across rooms
 * @note Exits(exit) macro returns exit's parent location (room containing exit)
 * @note Wizard check bypasses location restrictions entirely
 * @attention Does not validate exit existence (assumes valid DBref passed from caller)
 * @attention Does not check SAFE flag or Controls() predicate (handled by do_destroy)
 * @attention Notification sent only on failure; success returns silently
 * @attention Location(player) may be NOTHING for locationless objects (checked via Has_location)
 *
 * @see do_destroy() for complete destruction logic and SAFE flag validation
 * @see Exits() macro for retrieving exit's parent location
 * @see Has_location() for validating player has valid location
 * @see Wizard() predicate for wizard privilege check
 * @see create_destroyable() for special object protection checks
 */
static bool _create_can_destroy_exit(dbref player, dbref exit)
{
    dbref loc = Exits(exit);

    if (!((Has_location(player) && (loc == Location(player))) || (player == loc) || (player == exit) || Wizard(player)))
    {
        notify_quiet(player, "You cannot destroy exits in another room.");
        return false;
    }

    return true;
}

/**
 * @brief Validates whether an object is eligible for destruction or protected as special system object.
 *
 * Implements protection checking for critical system objects referenced in configuration tables,
 * preventing accidental or malicious destruction of essential database objects. Scans both core
 * configuration table and all loaded module configuration tables for DBref references matching
 * the target victim. Special handling for dbref 0 (master room) and God player.
 *
 * Protection criteria (returns false if any condition met):
 * - **DBref 0**: Master room/object 0 is foundational; destruction would corrupt database
 *   - Checked via `victim == (dbref)0` comparison
 *   - Unconditionally protected regardless of permissions
 *
 * - **God player**: Highest privilege level player; destruction would break administrative chain
 *   - Checked via God(victim) predicate
 *   - Even wizards cannot destroy God
 *
 * - **Core conftable references**: Objects referenced in core conftable as cf_dbref type
 *   - Iterates conftable[] entries checking tp->interpreter == cf_dbref
 *   - Compares victim against *((dbref *)(tp->loc)) for match
 *   - Examples: default_home, master_room, start_room, player_start, etc.
 *   - Protects system-configured special locations and objects
 *
 * - **Module conftable references**: Objects referenced in loaded module configuration tables
 *   - Iterates mushstate.modules_list for all loaded modules
 *   - Uses dlsym_format() to locate "mod_{modname}_conftable" symbol in module
 *   - Scans module conftable for cf_dbref entries matching victim
 *   - Allows modules to protect their own system objects
 *
 * Configuration table scanning logic:
 * 1. Core table scan via conftable[] iteration until tp->pname is NULL
 * 2. Module scan via mushstate.modules_list linked list traversal
 * 3. Each module's conftable loaded dynamically via dlsym_format()
 * 4. Module tables scanned identically to core table (tp->pname termination)
 * 5. First match in any table returns false (non-destroyable)
 *
 * Destruction eligibility:
 * - Returns true if no protection criteria matched (normal objects)
 * - Returns false if any special object condition detected
 * - Called by do_destroy() before type-specific validation
 * - Complements but does not replace Controls() or SAFE flag checks
 *
 * @param victim    DBref of object to validate for destruction eligibility
 * @return true if object is destroyable (not special, not protected by configuration)
 * @return false if object is protected (dbref 0, God, or configuration table reference)
 *
 * @note Thread-safe: Yes (read-only access to conftable, modules_list, configuration data)
 * @note Called early in destruction validation pipeline before permission checks
 * @note Does not check SAFE flag, Controls(), or ownership (handled by do_destroy)
 * @note Configuration table protection applies to objects of any type (ROOM, THING, PLAYER, EXIT)
 * @note Module system integration allows extensibility for custom protection rules
 * @note dlsym_format() returns NULL if module lacks conftable (not an error; skipped)
 * @attention DBref 0 and God protection cannot be overridden by any flags or permissions
 * @attention Configuration table matches prevent destruction even by God with /override
 * @attention Module unloading does not remove protection; references persist until server restart
 * @attention No notification sent by this function; do_destroy() handles user feedback
 *
 * @see do_destroy() for complete destruction logic and permission validation
 * @see cf_dbref for configuration table DBref interpreter type
 * @see conftable for core configuration table structure
 * @see mushstate.modules_list for loaded module list
 * @see dlsym_format() for dynamic module symbol lookup
 * @see God() predicate for God player check
 * @see CONF structure for configuration table entry format
 */
bool create_destroyable(dbref victim)
{
    CONF *tp = NULL, *ctab = NULL;
    MODULE *mp = NULL;

    if ((victim == (dbref)0) || God(victim))
    {
        return false;
    }

    for (tp = conftable; tp->pname; tp++)
    {
        if (tp->interpreter == cf_dbref && victim == *((dbref *)(tp->loc)))
        {
            return false;
        }
    }

    for (mp = mushstate.modules_list; mp != NULL; mp = mp->next)
    {
        ctab = (CONF *)dlsym_format(mp->handle, "mod_%s_%s", mp->modname, "conftable");
        
        if (ctab != NULL)
        {
            for (tp = ctab; tp->pname; tp++)
            {
                if (tp->interpreter == cf_dbref && victim == *((dbref *)(tp->loc)))
                {
                    return false;
                }
            }
        }
    }

    return true;
}

/**
 * @brief Validates whether a player can destroy another player character (including self-destruction).
 *
 * Implements permission checking for player destruction, enforcing wizard privilege requirements
 * and protecting wizard characters from destruction. Restricts player destruction to wizard-level
 * administrators while preventing even wizards from destroying each other. Provides safeguards
 * against accidental or malicious player account deletion.
 *
 * Permission validation logic (sequential checks):
 * - **Wizard requirement**: Player attempting destruction must have WIZARD flag set
 *   - Checked via Wizard(player) predicate
 *   - Prevents non-wizards from destroying any player (including themselves)
 *   - Notification on failure: "Sorry, no suicide allowed."
 *   - Blocks self-destruction by non-wizard players (prevents account suicide)
 *
 * - **Wizard protection**: Victim player must NOT have WIZARD flag set
 *   - Checked via Wizard(victim) predicate
 *   - Prevents wizards from destroying other wizards
 *   - Notification on failure: "Even you can't do that!"
 *   - Protects administrative hierarchy from lateral attacks
 *
 * Destruction eligibility by scenario:
 * - **Non-wizard destroys self**: Rejected (no suicide allowed)
 * - **Non-wizard destroys other non-wizard**: Rejected (requires wizard privileges)
 * - **Wizard destroys non-wizard**: Allowed (normal administrative action)
 * - **Wizard destroys wizard**: Rejected (wizard protection)
 * - **Wizard destroys self**: Rejected (wizard victim check prevents wizard suicide)
 *
 * Failure notifications:
 * - "Sorry, no suicide allowed." - Player lacks wizard privileges for any player destruction
 * - "Even you can't do that!" - Wizard attempting to destroy another wizard
 * - Both notifications use notify_quiet() (no room broadcast)
 *
 * @param player    DBref of player attempting player destruction
 * @param victim    DBref of player character targeted for destruction
 * @return true if player permitted to destroy victim (wizard destroying non-wizard)
 * @return false if permission denied (non-wizard player, or wizard victim)
 *
 * @note Thread-safe: Yes (read-only flag checks, no state modification)
 * @note Called by do_destroy() after general permission checks and before actual destruction
 * @note "No suicide allowed" message applies to both self-destruction and destroying others
 * @note Wizard protection absolute; no override switch bypasses wizard-vs-wizard restriction
 * @note Does not check SAFE flag, Controls(), or create_destroyable() (handled by do_destroy)
 * @note God player check performed elsewhere; this function treats God as wizard
 * @attention Non-wizard players cannot destroy any player character including themselves
 * @attention Wizards cannot destroy themselves (blocked by wizard victim check)
 * @attention Wizard mutual destruction prevention maintains administrative stability
 * @attention Notifications sent on failure; success returns silently for do_destroy to handle
 *
 * @see do_destroy() for complete destruction logic including instant/queued destruction
 * @see Wizard() predicate for wizard privilege check
 * @see create_destroyable() for special object protection (God player handled there)
 * @see _create_can_destroy_exit() for exit-specific destruction validation
 * @see destroy_player() for actual player destruction implementation
 */
static bool _create_can_destroy_player(dbref player, dbref victim)
{
    if (!Wizard(player))
    {
        notify_quiet(player, "Sorry, no suicide allowed.");
        return false;
    }

    if (Wizard(victim))
    {
        notify_quiet(player, "Even you can't do that!");
        return false;
    }

    return true;
}

/**
 * @brief Command handler for \@destroy: remove objects from the database with permission validation.
 *
 * Implements the \@destroy command to permanently remove or queue for removal objects from the
 * database. Performs multi-stage permission validation including control checks, SAFE flag
 * protection, special object protection, and type-specific validation. Supports both instant
 * destruction and queued destruction modes. Handles exits, players, rooms, things, and garbage
 * with type-appropriate cleanup and notifications.
 *
 * Object matching and permission hierarchy (sequential attempts):
 * 1. **Controlled objects**: Match any object controlled by player via match_controlled_quiet()
 *    - Primary permission check: player Controls() the object
 *    - Most common case for destruction
 *
 * 2. **Location exits**: If first match fails AND player controls their location
 *    - Matches exits in player's current location via match_exit()
 *    - Allows room owners to destroy exits without controlling them directly
 *    - Validated further by can_destroy_exit() for location restrictions
 *
 * 3. **DESTROY_OK inventory items**: If previous matches fail
 *    - Matches things in player's inventory with DESTROY_OK flag set
 *    - Type must be TYPE_THING (not players, rooms, or exits)
 *    - Provides mechanism for items to allow player destruction without Controls()
 *
 * Protection validation stages (sequential checks, early return on failure):
 * 1. Match status validation: Returns early if no valid object matched
 * 2. SAFE flag protection: Blocks destruction unless DEST_OVERRIDE switch used
 *    - Exception: DESTROY_OK things bypass SAFE protection
 *    - Notification: "Sorry, that object is protected. Use \@destroy/override to destroy it."
 * 3. Special object protection: Calls create_destroyable() to check system objects
 *    - Protects dbref 0, God, configuration table references
 *    - Notification: "You can't destroy that!"
 * 4. Type-specific validation: Calls can_destroy_exit() or can_destroy_player()
 *    - Exit: Location-based permission checks
 *    - Player: Wizard privilege requirements
 *    - Room/Thing/Garbage: Always permitted after reaching this stage
 *
 * Destruction modes:
 * - **Instant destruction** (immediate database removal):
 *   - Triggered by: DEST_INSTANT switch OR mushconf.instant_recycle enabled
 *   - instant_recycle applies to: DESTROY_OK objects OR objects owned by DESTROY_OK owner
 *   - Type-specific handlers: destroy_exit(), destroy_player(), empty_obj()+destroy_obj(), destroy_thing()
 *   - Players: A_DESTROYER attribute set to player DBref before destruction
 *   - No queue delay; object immediately removed from database
 *
 * - **Queued destruction** (delayed removal via Going flag):
 *   - Default mode when instant conditions not met
 *   - Sets Going flag via s_Going(thing) for later cleanup
 *   - Notifications: "The {typename} shakes and begins to crumble."
 *   - Owner notified: "You will be rewarded shortly for {name}(#{dbref})."
 *   - Players: A_DESTROYER attribute recorded for audit trail
 *   - Actual destruction occurs during periodic database maintenance
 *
 * Already-Going object handling:
 * - If object already has Going flag: "That {typename} has already been destroyed."
 * - Exception: /instant switch can immediately destroy Going objects (except TYPE_GARBAGE)
 * - Prevents duplicate destruction queue entries
 *
 * Notification behavior:
 * - Success notifications respect player Quiet flag
 * - Owner notifications respect owner and object Quiet flags
 * - Room destruction notifies all contents via notify_all()
 * - Other types notify player with MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN
 * - Different owner than player: Additional notification with owner name
 *
 * @param player    DBref of player issuing \@destroy command
 * @param cause     DBref of cause (usually equals player; used in logging/triggers)
 * @param key       Command switches: bitmask of DEST_OVERRIDE (ignore SAFE), DEST_INSTANT (immediate)
 * @param what      Object name/alias/DBref specification to destroy
 *
 * @note Thread-safe: No (modifies database, destroys objects, sets Going flag, sends notifications)
 * @note Multiple matching attempts allow flexible destruction without requiring explicit object specifications
 * @note SAFE flag provides protection layer; requires explicit /override to bypass
 * @note instant_recycle configuration allows automatic immediate destruction of DESTROY_OK objects
 * @note A_DESTROYER attribute tracking provides audit trail for player destruction
 * @note Queued destruction (Going flag) allows objects to trigger cleanup code before removal
 * @note Empty rooms notified via notify_all() to inform all occupants of destruction
 * @attention DEST_OVERRIDE bypasses SAFE flag but not special object protection or type-specific checks
 * @attention Already-Going objects cannot be destroyed again except with /instant switch
 * @attention Player destruction records destroyer DBref in A_DESTROYER before removal
 * @attention Exit destruction requires location permission validation via can_destroy_exit()
 * @attention Wizard/God protection enforced via can_destroy_player() and destroyable()
 * @attention TYPE_GARBAGE can be queued but not instantly destroyed (protection against corruption)
 *
 * @see match_controlled_quiet() for primary object matching and control validation
 * @see controls() for ownership/control predicate
 * @see create_destroyable() for special object protection (dbref 0, God, conftable references)
 * @see _create_can_destroy_exit() for exit-specific location permission validation
 * @see _create_can_destroy_player() for player-specific wizard privilege validation
 * @see destroy_exit() for instant exit removal implementation
 * @see destroy_player() for instant player removal implementation
 * @see destroy_thing() for instant thing removal implementation
 * @see destroy_obj() for generic object removal implementation
 * @see s_Going() for queued destruction flag setter
 * @see Safe() predicate for SAFE flag check
 * @see Destroy_ok() predicate for DESTROY_OK flag check
 * @see mushconf.instant_recycle for instant destruction configuration
 * @see DEST_OVERRIDE flag for SAFE override switch
 * @see DEST_INSTANT flag for instant destruction switch
 */
void create_do_destroy(dbref player, dbref cause, int key, char *what)
{
    dbref thing = NOTHING;
    bool can_doit = false;
    const char *typename = NULL;
    char *t = NULL, *tbuf = NULL, *s = NULL;

    /* You can destroy anything you control. */
    thing = match_controlled_quiet(player, what);

    /* If you own a location, you can destroy its exits. */
    if ((thing == NOTHING) && controls(player, Location(player)))
    {
        init_match(player, what, TYPE_EXIT);
        match_exit();
        thing = last_match_result();
    }

    /* You can destroy DESTROY_OK things in your inventory. */
    if (thing == NOTHING)
    {
        init_match(player, what, TYPE_THING);
        match_possession();
        thing = last_match_result();

        if (thing != NOTHING && !(isThing(thing) && Destroy_ok(thing)))
        {
            thing = NOPERM;
        }
    }

    /* Return an error if we didn't find anything to destroy. */
    if (match_status(player, thing) == NOTHING)
    {
        return;
    }

    /* Check SAFE and DESTROY_OK flags */
    if (Safe(thing, player) && !(key & DEST_OVERRIDE) && !(isThing(thing) && Destroy_ok(thing)))
    {
        notify_quiet(player, "Sorry, that object is protected.  Use @destroy/override to destroy it.");
        return;
    }

    /* Make sure we're not trying to destroy a special object */
    if (!create_destroyable(thing))
    {
        notify_quiet(player, "You can't destroy that!");
        return;
    }

    /* Make sure we can do it, on a type-specific basis */
    switch (Typeof(thing))
    {
    case TYPE_EXIT:
        typename = "exit";
        can_doit = _create_can_destroy_exit(player, thing);
        break;

    case TYPE_PLAYER:
        typename = "player";
        can_doit = _create_can_destroy_player(player, thing);
        break;

    case TYPE_ROOM:
        typename = "room";
        can_doit = true;
        break;

    case TYPE_THING:
        typename = "thing";
        can_doit = true;
        break;

    case TYPE_GARBAGE:
        typename = "garbage";
        can_doit = true;
        break;

    default:
        typename = "weird object";
        can_doit = true;
        break;
    }

    if (!can_doit)
    {
        return;
    }

    /* Allow /instant to destroy already-Going objects (except GARBAGE) */
    if (Going(thing) && !((key & DEST_INSTANT) && (Typeof(thing) != TYPE_GARBAGE)))
    {
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "That %s has already been destroyed.", typename);
        return;
    }

    /* Instant destruction: /instant switch or instant_recycle for DESTROY_OK objects */
    if ((key & DEST_INSTANT) || (mushconf.instant_recycle && (Destroy_ok(thing) || Destroy_ok(Owner(thing)))))
    {
        switch (Typeof(thing))
        {
        case TYPE_EXIT:
            destroy_exit(thing);
            break;

        case TYPE_PLAYER:
            s = XASPRINTF("s", "%d", player);
            atr_add_raw(thing, A_DESTROYER, s);
            destroy_player(thing);
            XFREE(s);
            break;

        case TYPE_ROOM:
            empty_obj(thing);
            destroy_obj(NOTHING, thing);
            break;

        case TYPE_THING:
            destroy_thing(thing);
            break;

        default:
            notify(player, "Weird object type cannot be destroyed.");
            break;
        }

        return;
    }

    /* Queue for destruction (set Going flag after notifications) */
    if (!isRoom(thing))
    {
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "The %s shakes and begins to crumble.", typename);
    }
    else
    {
        notify_all(thing, player, "The room shakes and begins to crumble.");
    }

    if (!Quiet(thing) && !Quiet(Owner(thing)))
    {
        notify_check(Owner(thing), Owner(thing), MSG_PUP_ALWAYS | MSG_ME, "You will be rewarded shortly for %s(#%d).", Name(thing), thing);
    }

    if (Owner(thing) != player && !Quiet(player))
    {
        t = tbuf = XMALLOC(SBUF_SIZE, "t");
        XSAFESBSTR(Name(Owner(thing)), tbuf, &t);
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "Destroyed. %s's %s(#%d)", tbuf, Name(thing), thing);
        XFREE(tbuf);
    }

    if (isPlayer(thing))
    {
        s = XASPRINTF("s", "%d", player);
        atr_add_raw(thing, A_DESTROYER, s);
        XFREE(s);
    }

    s_Going(thing);

    if (isPlayer(thing))
    {
        /* Do not wait for purge_going(). check_connect() keeps them out until then */
        boot_off(thing, (char *)"You have been destroyed!");
    }
}

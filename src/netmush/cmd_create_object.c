/**
 * @file cmd_create_object.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief New things, players and robots, and parents: \@create, \@pcreate, \@robot, \@parent
 * @ingroup cmd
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

#include <errno.h>
#include <limits.h>
#include <stdbool.h>
#include <string.h>

/**
 * @brief Command handler for \@parent: set or clear an object's parent for attribute inheritance.
 *
 * Implements the \@parent command to establish parent-child relationships for attribute
 * inheritance. Validates that the player controls the target object, has permission to
 * set the specified parent, and prevents circular parent chain references. Supports
 * clearing parent by specifying empty pname.
 *
 * Permission and validation flow:
 * 1. Finds target object via noisy_match_result() (must exist)
 * 2. Verifies player Controls() target object
 * 3. If pname non-empty: resolves parent object, verifies Parentable() permission
 * 4. Prevents circular references: walks parent chain up to parent_nest_lim levels
 * 5. Sets parent via s_Parent(); marks object as modified
 *
 * Circular reference detection:
 * - Walks current parent chain (curr = Parent(curr)) up to parent_nest_lim iterations
 * - Returns error if target object found in ancestor chain
 * - Prevents logical impossibilities (object as its own ancestor)
 *
 * Parent clearing:
 * - pname empty/NULL sets parent to NOTHING (clears existing parent)
 * - Does not require Parentable() check (always allowed)
 * - Notifies player "Parent cleared." unless both object and player have Quiet flag
 *
 * @param player    DBref of player issuing \@parent command (must control target)
 * @param cause     DBref of cause (usually equals player; used in logging/triggers)
 * @param key       Command switches (not used in current implementation)
 * @param tname     Target object specification (name, alias, DBref to set parent for)
 * @param pname     Parent object specification (name, alias, DBref), or empty to clear
 *
 * @note Thread-safe: No (modifies object parent chain, updates modification timestamp)
 * @note Quiet flags checked on both object and player before notifications
 * @note Parent chain limit enforced by mushconf.parent_nest_lim (prevents deep chains)
 * @note Always marks object as modified (s_Modified) even if parent unchanged
 * @attention Circular reference check compares actual object numbers, not names
 * @attention Both object and player must lack Quiet flag to receive notification
 * @attention Parentable() predicate checked even for parent clearing (see code flow)
 *
 * @see Parentable() for parent permission predicate
 * @see Parent() macro for accessing object parent
 * @see s_Parent() setter for parent modification
 * @see s_Modified() to update object's modification timestamp
 * @see mushconf.parent_nest_lim configuration limit
 */
void create_do_parent(dbref player, dbref cause, int key, char *tname, char *pname)
{
    dbref thing = NOTHING, parent = NOTHING, curr = NOTHING;
    int lev = 0;

    /* get victim */
    init_match(player, tname, NOTYPE);
    match_everything(0);
    thing = noisy_match_result();

    if (thing == NOTHING)
    {
        return;
    }

    /* Make sure we can do it */
    if (!Controls(player, thing))
    {
        notify_quiet(player, NOPERM_MESSAGE);
        return;
    }

    /* Find out what the new parent is */
    parent = NOTHING;
    
    if (*pname)
    {
        init_match(player, pname, Typeof(thing));
        match_everything(0);
        parent = noisy_match_result();

        if (parent == NOTHING)
        {
            return;
        }

        /* Make sure we have rights to set parent */
        if (!Parentable(player, parent))
        {
            notify_quiet(player, NOPERM_MESSAGE);
            return;
        }

        /* Verify no recursive reference */
        for (lev = 0, curr = parent; (Good_obj(curr) && (lev < mushconf.parent_nest_lim)); curr = Parent(curr), lev++)
        {
            if (curr == thing)
            {
                notify_quiet(player, "You can't have yourself as a parent!");
                return;
            }
        }
    }

    s_Parent(thing, parent);
    s_Modified(thing);

    if (!Quiet(thing) && !Quiet(player))
    {
        notify_quiet(player, (parent == NOTHING) ? "Parent cleared." : "Parent set.");
    }
}

/**
 * @brief Command handler for \@create: make a new tangible object (TYPE_THING) with optional cost.
 *
 * Implements the \@create command to create a new thing object with specified name and optional
 * initial cost (represented as pennies/endowment). Validates input parameters, creates the object,
 * places it in player's inventory, sets default home location, and notifies player of success.
 * The cost parameter determines initial money value the thing possesses.
 *
 * Input validation:
 * - Name must be non-empty and not strip to empty via ansi_strip_ansi_len()
 * - Returns "Create what?" if name is empty/invalid
 * - coststr optional; if provided, parses as integer via strtol()
 * - Cost must be within INT range (checked via errno ERANGE, INT_MAX/INT_MIN)
 * - Returns "Invalid cost value." if parsing fails or out of range
 * - Negative costs rejected with error message (no creation at negative cost)
 *
 * Object creation process:
 * 1. Validates name and cost parameters
 * 2. Creates new TYPE_THING object with create_obj(player, TYPE_THING, name, cost)
 * 3. Returns early if creation fails (quota exceeded, returns NOTHING)
 * 4. Moves object to player's inventory via move_via_generic()
 * 5. Sets object's home to player's default home via new_home(player)
 * 6. Notifies player unless player has Quiet flag
 *
 * Cost semantics:
 * - Cost parameter becomes initial penny endowment for the thing
 * - Uses OBJECT_ENDOWMENT() macro to calculate actual starting pennies
 * - Cost within system limits (enforced by create_obj or configuration)
 * - Zero cost allowed (creates "worthless" thing)
 *
 * @param player    DBref of player issuing \@create command (becomes owner)
 * @param cause     DBref of cause (usually equals player; used in logging/triggers)
 * @param key       Command switches (not used in current implementation)
 * @param name      Thing name specification (non-empty, valid characters required)
 * @param coststr   Optional cost string (integer pennies); NULL or empty for default cost
 *
 * @note Thread-safe: No (creates objects, modifies player inventory, stores in database)
 * @note Cost parsing uses strtol() with errno checking; does not validate endptr format initially
 * @note ANSI stripping applied to name to check if valid after color code removal
 * @note Object placed in player's inventory immediately after creation
 * @note Notifies player of object number only if not Quiet
 * @attention Negative costs explicitly rejected before object creation
 * @attention Cost values > INT_MAX or < INT_MIN rejected as out of range
 * @attention Object creation failures (quota, permission) return early; no inventory placement
 * @attention Home location determined by new_home(player), not player's current location
 *
 * @see create_obj() for thing object creation and cost enforcement
 * @see move_via_generic() for placing object in player inventory
 * @see new_home() for default home location determination
 * @see OBJECT_ENDOWMENT() for cost-to-pennies conversion
 * @see ansi_strip_ansi_len() for ANSI color code stripping validation
 * @see strtol() for cost string parsing
 */
void create_do_create(dbref player, dbref cause, int key, char *name, char *coststr)
{
    dbref thing = NOTHING;
    int cost = 0;
    char *endptr = NULL;
    long val = 0;

    if (!name || !*name || (ansi_strip_ansi_len(name) == 0))
    {
        notify_quiet(player, "Create what?");
        return;
    }

    if (coststr && *coststr)
    {
        errno = 0;
        val = strtol(coststr, &endptr, 10);

        if (errno == ERANGE || val > INT_MAX || val < INT_MIN)
        {
            notify_quiet(player, "Invalid cost value.");
            return;
        }

        if (endptr == coststr || *endptr != '\0')
        {
            notify_quiet(player, "Invalid cost value.");
            return;
        }

        cost = (int)val;
    }

    if (cost < 0)
    {
        notify_quiet(player, "You can't create an object for less than nothing!");
        return;
    }

    thing = create_obj(player, TYPE_THING, name, cost);

    if (thing == NOTHING)
    {
        return;
    }

    move_via_generic(thing, player, NOTHING, 0);
    s_Home(thing, new_home(player));

    if (!Quiet(player))
    {
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%s created as object #%d", Name(thing), thing);
    }
}

/**
 * @brief Command handler for \@pcreate: create new player characters or robot objects.
 *
 * Implements the \@pcreate command to create new player characters or robot objects with
 * specified name and password. Distinguishes between regular players and robots via command
 * switches, placing them in appropriate starting locations. Logs all creation attempts
 * (success or failure) for administrative audit trails.
 *
 * Player vs Robot distinction:
 * - **Regular players** (key != PCRE_ROBOT): Full player characters with login capability
 *   - Placed in mushconf.start_room (or dbref 0 if start_room invalid)
 *   - Logged to LOG_PCREATES | LOG_WIZARD with "WIZ" prefix
 *   - Notification: "New player '{name}' (#{dbref}) created with password '{pass}'"
 *
 * - **Robots** (key == PCRE_ROBOT): Player-controlled puppet objects
 *   - Placed at creator's current location via Location(player)
 *   - Logged to LOG_PCREATES with "CRE" prefix (no WIZARD flag)
 *   - Notification: "New robot '{name}' (#{dbref}) created with password '{pass}'"
 *   - Additional notification: "Your robot has arrived."
 *
 * Creation process:
 * 1. Determines type via key comparison (PCRE_ROBOT check)
 * 2. Obtains creator name via log_getname() for logging
 * 3. Creates player/robot object via create_player(name, pass, creator, isrobot, 0)
 * 4. Munges name with munge_space() for logging consistency
 * 5. On failure: Notifies creator, logs failure, frees memory, returns early
 * 6. On success: Places in location, notifies creator, logs creation, frees memory
 *
 * Failure handling:
 * - create_player() returns NOTHING on failure (quota exceeded, invalid name, duplicate name)
 * - Notifies player with "Failure creating '{name}'"
 * - Logs failure with creator name for administrative tracking
 * - Separate log entries for robots vs players (different log flags/prefixes)
 *
 * Memory management:
 * - Allocates strings via log_getname() and munge_space()
 * - All allocations freed via XFREE() in both success and failure paths
 * - Three allocated strings: cname (creator), nname (new player), newname (munged)
 *
 * @param player    DBref of player issuing \@pcreate command (becomes creator)
 * @param cause     DBref of cause (usually equals player; used in logging/triggers)
 * @param key       Command switches: PCRE_ROBOT creates robot, PCRE_AGENT the character of an AI, otherwise creates player
 * @param name      Name for new player/robot (must be valid, non-duplicate)
 * @param pass      Password for new player/robot (stored for authentication)
 *
 * @note Thread-safe: No (creates player objects, modifies database, writes logs)
 * @note Wizard-level command; requires appropriate permissions (enforced by command dispatcher)
 * @note Password stored in plaintext or hashed depending on create_player() implementation
 * @note Robots count against creator's quota; players do not (system-level objects)
 * @note Start room fallback to dbref 0 if mushconf.start_room invalid (Good_loc check)
 * @note Notifies player unless player has Quiet flag (via notify_check with MSG_PUP_ALWAYS)
 * @attention Both success and failure paths log to administrative logs (audit trail)
 * @attention Robot creation logs differ from player creation (different flags/prefixes)
 * @attention Memory leaks prevented via XFREE() in all exit paths
 * @attention Name validation occurs in create_player(); this function does not pre-validate
 *
 * @see create_player() for actual player/robot object creation and validation
 * @see move_object() for placing new player/robot in starting location
 * @see log_getname() for obtaining printable name strings
 * @see munge_space() for normalizing names for logging
 * @see Good_loc() for validating start room location
 * @see mushconf.start_room for default player starting location
 * @see LOG_PCREATES for player creation log flag
 * @see LOG_WIZARD for wizard action log flag
 */
void create_do_pcreate(dbref player, dbref cause, int key, char *name, char *pass)
{
    dbref newplayer = NOTHING;
    char *newname = NULL, *cname = NULL, *nname = NULL;
    bool isrobot = (key & PCRE_ROBOT) != 0;
    bool isagent = (key & PCRE_AGENT) || Agent(player); /* The robot of an AI is not a way to hide it */

    cname = log_getname(player);
    newplayer = create_player(name, pass, player, isrobot, 0);
    newname = munge_space(name);

    if (newplayer == NOTHING)
    {
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "Failure creating '%s'", newname);
        log_write(isrobot ? LOG_PCREATES : (LOG_PCREATES | LOG_WIZARD), 
                  isrobot ? "CRE" : "WIZ", 
                  isrobot ? "ROBOT" : "PCREA", 
                  "Failure creating '%s' by %s", newname, cname);
        XFREE(cname);
        XFREE(newname);
        return;
    }

    if (isagent)
    {
        s_Flags3(newplayer, Flags3(newplayer) | AI_AGENT);
    }

    run_event(player, "PLAYER`CREATE", "#%d\n%s\n%s\n", newplayer, Name(newplayer), isrobot ? "robot" : "pcreate");
    nname = log_getname(newplayer);

    if (isrobot)
    {
        move_object(newplayer, Location(player));
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "New robot '%s' (#%d) created with password '%s'", newname, newplayer, pass);
        notify_quiet(player, "Your robot has arrived.");
        log_write(LOG_PCREATES, "CRE", "ROBOT", "%s created by %s", nname, cname);
    }
    else
    {
        move_object(newplayer, Good_loc(mushconf.start_room) ? mushconf.start_room : 0);
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "New %s '%s' (#%d) created with password '%s'", isagent ? "AI agent" : "player", newname, newplayer, pass);
        log_write(LOG_PCREATES | LOG_WIZARD, "WIZ", "PCREA", "%s created by %s", nname, cname);
    }

    XFREE(cname);
    XFREE(nname);
    XFREE(newname);
}

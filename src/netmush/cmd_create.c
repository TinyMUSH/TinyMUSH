/**
 * @file cmd_create.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Rooms, exits, links and copies: \@dig, \@open, \@link, \@clone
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

#include <stdbool.h>
#include <string.h>
#include <errno.h>
#include <limits.h>

/* Internal function prototypes */
static dbref _create_parse_linkable_room(dbref player, char *room_name);
static void _create_open_exit(dbref player, dbref loc, char *direction, char *linkto);
static void _create_link_exit(dbref player, dbref exit, dbref dest);

/**
 * @brief Parse and validate a room name to ensure the player can link to it.
 *
 * Resolves a room name into a valid DBref that the player has permission to link to.
 * Supports numeric DBrefs, object names/aliases, and the special HOME keyword. Performs
 * comprehensive permission checking to ensure the target room is linkable by the player.
 *
 * Matching logic:
 * - Searches for exits, numeric DBrefs, and HOME keyword (MAT_NO_EXITS | MAT_NUMERIC | MAT_HOME)
 * - HOME is always linkable (special return value)
 * - Validates that targets are linkable objects (LINK_OK flag or player controls it)
 * - Checks Linkable() predicate to ensure permission
 *
 * @param player    DBref of player attempting to link (used for permission checks)
 * @param room_name Room specification string (object name, alias, numeric DBref, or \"home\")
 * @return HOME if target is the special HOME location, valid DBref if room is linkable,
 *         NOTHING if room_name is invalid, not linkable, or permission denied
 *
 * @note Thread-safe: No (modifies match state via init_match/match_result)
 * @note HOME is always linkable regardless of other conditions
 * @attention Notifies player on permission errors but returns NOTHING on invalid objects
 *
 * @see Linkable() for permission predicate
 * @see match_everything() for name resolution rules
 */
static dbref _create_parse_linkable_room(dbref player, char *room_name)
{
    dbref room = NOTHING;

    init_match(player, room_name, NOTYPE);
    match_everything(MAT_NO_EXITS | MAT_NUMERIC | MAT_HOME);
    room = match_result();

    /* HOME is always linkable */
    if (room == HOME)
    {
        return HOME;
    }

    /* Make sure we can link to it */
    if (!Good_obj(room))
    {
        notify_quiet(player, "That's not a valid object.");
        return NOTHING;
    }
    
    if (!Linkable(player, room))
    {
        notify_quiet(player, "You can't link to that.");
        return NOTHING;
    }
    
    return room;
}

/**
 * @brief Create a new exit in a location and optionally link it to a destination.
 *
 * Creates a new exit object with the specified name and direction, inserts it into
 * the location's exit list, and optionally links it to a destination room. Validates
 * permissions to ensure the player can open exits in the target location and can
 * afford the link cost if provided.
 *
 * Permission checks:
 * - Player must control the location or location must have OPEN_OK flag
 * - Player must pass the location's openlock
 * - If linking, player must pass destination's linklock and afford linkcost
 *
 * Exit creation process:
 * 1. Validates location is valid and direction is non-empty
 * 2. Checks Openable() and Passes_Openlock() permissions
 * 3. Creates new TYPE_EXIT object with specified direction name
 * 4. Inserts exit into location's exit list
 * 5. If linkto specified: resolves destination via parse_linkable_room(), validates linklock, charges cost
 *
 * @param player    DBref of player creating the exit (used for permission checks and cost)
 * @param loc       DBref of location where exit is being created
 * @param direction Direction/name of exit (e.g., "north", "out", "portal"); must be non-empty
 * @param linkto    Optional destination room specification (object name, alias, DBref, or NULL);
 *                  if NULL or empty, exit is created unlinked
 *
 * @note Thread-safe: No (modifies location's exit list, charges pennies, calls create_obj)
 * @note Notifies player quietly on success ("Opened.") and on error conditions
 * @note Creates exit even if linking fails; player can link later with \@link command
 * @attention Validates permissions but does not check SAFE flag (not SAFE-protected)
 * @attention linkcost charged if linking succeeds, but not if exit creation fails
 *
 * @see _create_parse_linkable_room() for destination resolution rules
 * @see Openable() for location permission predicate
 * @see Passes_Openlock() for openlock validation
 * @see _create_link_exit() for explicit exit linking
 */
static void _create_open_exit(dbref player, dbref loc, char *direction, char *linkto)
{
    dbref exit = NOTHING;

    if (!Good_obj(loc))
    {
        return;
    }

    if (!direction || !*direction)
    {
        notify_quiet(player, "Open where?");
        return;
    }
    
    /* Verify player can open exits here (location permissions and openlock) */
    if (!(Openable(player, loc) && Passes_Openlock(player, loc)))
    {
        notify_quiet(player, NOPERM_MESSAGE);
        return;
    }

    exit = create_obj(player, TYPE_EXIT, direction, 0);

    if (exit == NOTHING)
    {
        return;
    }

    /* Initialize everything and link it in. */
    s_Exits(exit, loc);
    s_Next(exit, Exits(loc));
    s_Exits(loc, exit);

    /* and we're done */
    notify_quiet(player, "Opened.");

    /* See if we should do a link */
    if (!linkto || !*linkto)
    {
        return;
    }

    loc = _create_parse_linkable_room(player, linkto);

    if (loc != NOTHING)
    {
        /* Make sure the player passes the link lock */
        if (loc != HOME && (!Good_obj(loc) || !Passes_Linklock(player, loc)))
        {
            notify_quiet(player, "You can't link to there.");
            return;
        }
        /* Link it if the player can pay for it */
        if (!payfor(player, mushconf.linkcost))
        {
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "You don't have enough %s to link.", mushconf.many_coins);
        }
        else
        {
            s_Location(exit, loc);
            notify_quiet(player, "Linked.");
        }
    }
}

/**
 * @brief Command handler for \@open: create new exits with optional back-linking.
 *
 * Implements the \@open command to create one or two linked exits. This is the top-level
 * command dispatcher that determines whether to create an exit in the current room or
 * player's inventory, and optionally creates a corresponding back-link in the destination.
 *
 * Behavior:
 * - /INVENTORY flag: Create exit in player's inventory (loc = player)
 * - Normal: Create exit in player's current location (loc = Location(player))
 * - Creates primary exit with open_exit(player, loc, direction, dest)
 * - If nlinks >= 2: Creates back-link exit in destination with exit number as destination
 *
 * Link handling:
 * - nlinks == 0: Exit created unlinked (no destination)
 * - nlinks == 1: Exit created with single link to dest (forward exit only)
 * - nlinks >= 2: Forward exit to dest, back-link from dest back to loc using exit number
 * - Back-link direction taken from links[1], destination stringified as room number
 *
 * @param player     DBref of player issuing \@open command (must be able to open in location)
 * @param cause      DBref of cause (usually equals player; used in logging/triggers)
 * @param key        Command switches: OPEN_INVENTORY creates exit in inventory instead of location
 * @param direction  Name/direction for primary exit (e.g., "north", "out", "portal")
 * @param links[]    Array of destination specifiers: links[0]=destination, links[1]=back-link direction
 * @param nlinks     Number of elements in links array (0, 1, or 2)
 *
 * @note Thread-safe: No (creates objects, modifies exit lists, charges coins)
 * @note Back-links only created if destination is linkable and nlinks >= 2
 * @note Notifies player of success/failure through notify_quiet() via open_exit()
 * @note Uses XASPRINTF to convert location number to string for back-link destination
 * @attention Both forward and back-link creation share cost; cost charged for each via _create_open_exit()
 * @attention If back-link creation fails, forward exit remains (not rolled back)
 *
 * @see _create_open_exit() for actual exit creation and linking logic
 * @see _create_parse_linkable_room() for destination resolution
 * @see OPEN_INVENTORY flag for inventory vs. room mode
 */
void create_do_open(dbref player, dbref cause, int key, char *direction, char *links[], int nlinks)
{
    dbref loc = NOTHING, destnum = NOTHING;
    char *dest = NULL, *s = NULL;

    /* Create the exit and link to the destination, if there is one */
    dest = (nlinks >= 1) ? links[0] : NULL;
    loc = (key == OPEN_INVENTORY) ? player : Location(player);

    _create_open_exit(player, loc, direction, dest);

    /* Open the back link if we can */
    if (nlinks >= 2)
    {
        destnum = _create_parse_linkable_room(player, dest);

        if (destnum != NOTHING)
        {
            s = XASPRINTF("s", "%d", loc);
            _create_open_exit(player, destnum, links[1], s);
            XFREE(s);
        }
    }
}

/**
 * @brief Link an exit to a destination, validating permissions and handling ownership/cost.
 *
 * Performs all necessary validation, permission checks, cost calculations, and state
 * management to link an exit object to a destination. Handles special cases like HOME,
 * variable exits (AMBIGUOUS), and ownership changes. Updates exit owner if destination
 * is owned by different player and charges appropriate fees.
 *
 * Destination validation:
 * - HOME always allowed (special return value)
 * - AMBIGUOUS allowed if player has LinkVariable power (variable exits)
 * - Normal destinations must pass Linkable() and Passes_Linklock() checks
 * - Returns with NOPERM_MESSAGE if destination not linkable
 *
 * Exit state validation:
 * - Exit must be unlinked (Location(exit) == NOTHING) OR player must control it
 * - Returns with NOPERM_MESSAGE if linked exit not controlled by player
 *
 * Cost calculation:
 * - Base cost: linkcost (charged to player)
 * - If Owner(exit) != Owner(player): add opencost and exit_quota (ownership change fee)
 * - Validates sufficient funds via canpayfees(); returns early if insufficient
 * - Deducts fees from player; pays owner if ownership changes
 * - Ownership change sets HALT flag and clears INHERIT/WIZARD flags
 *
 * @param player    DBref of player linking the exit (permission and cost validation)
 * @param exit      DBref of exit object to link (must be TYPE_EXIT)
 * @param dest      Destination DBref or special value (HOME, AMBIGUOUS, valid room)
 *
 * @note Thread-safe: No (modifies exit object, transfers currency, checks/updates ownership)
 * @note Ownership may change if exit owner differs from player
 * @note Halts exit if ownership changes (flag management prevents new owner issues)
 * @note Notifies player on success ("Linked.") unless player has Quiet flag
 * @note Does NOT notify on permission failures (uses NOPERM_MESSAGE only in code, not sent)
 * @attention HOME and AMBIGUOUS bypass linklock validation; normal destinations do not
 * @attention linkcost charged regardless of current owner; opencost only if owner changes
 * @attention Exit remains modified (s_Modified called) to update database timestamp
 *
 * @see Linkable() for destination permission predicate
 * @see Passes_Linklock() for linklock validation
 * @see LinkVariable() power check for AMBIGUOUS (variable) exit support
 * @see canpayfees() for fee validation including quotas
 * @see payfees() for currency deduction
 */
static void _create_link_exit(dbref player, dbref exit, dbref dest)
{
    int cost = 0, quot = 0;
    bool ownership_change = false;

    /* Make sure we can link there: Our destination is HOME Our
       destination is AMBIGUOUS and we can link to variable exits Normal
       destination check: - We must control the destination or it must be
       LINK_OK or we must have LinkToAny and the destination's not God. -
       We must be able to pass the linklock, or we must be able to
       LinkToAny (power, or be a wizard) and be config'd so wizards
       ignore linklocks */
    if (!((dest == HOME) || ((dest == AMBIGUOUS) && LinkVariable(player)) || (Linkable(player, dest) && Passes_Linklock(player, dest))))
    {
        notify_quiet(player, NOPERM_MESSAGE);
        return;
    }

    /* Exit must be unlinked or controlled by you */
    if ((Location(exit) != NOTHING) && !Controls(player, exit))
    {
        notify_quiet(player, NOPERM_MESSAGE);
        return;
    }

    /* Calculate cost (linkcost + opencost/quota if ownership changes) */
    cost = mushconf.linkcost;
    ownership_change = (Owner(exit) != Owner(player));

    if (ownership_change)
    {
        cost += mushconf.opencost;
        quot = mushconf.exit_quota;
    }

    if (!canpayfees(player, player, cost, quot, TYPE_EXIT))
    {
        return;
    }
    
    payfees(player, cost, quot, TYPE_EXIT);

    /* Pay the owner for his loss */
    if (ownership_change)
    {
        payfees(Owner(exit), -mushconf.opencost, -quot, TYPE_EXIT);
        s_Owner(exit, Owner(player));
        s_Flags(exit, (Flags(exit) & ~(INHERIT | WIZARD)) | HALT);
    }

    /* Apply validated link */
    s_Location(exit, dest);

    if (!Quiet(player))
    {
        notify_quiet(player, "Linked.");
    }

    s_Modified(exit);
}

/**
 * @brief Command handler for \@link: set exit destinations, player/thing homes, or room droptos.
 *
 * Unified command dispatcher that handles linking for three different object types with
 * distinct behaviors. Resolves target object, validates permissions, and applies appropriate
 * state changes based on object type. Supports unlinking when destination is unspecified.
 *
 * Type-specific behaviors:
 *
 * **TYPE_EXIT**: Links exit to destination via _create_link_exit()
 * - Special case: "variable" keyword creates variable/AMBIGUOUS exit (requires LinkVariable power)
 * - Normal destinations resolved via _create_parse_linkable_room()
 * - Calls _create_link_exit() which validates permissions, handles costs, potential ownership changes
 *
 * **TYPE_PLAYER / TYPE_THING**: Sets home location (s_Home)
 * - Requires player to control the object
 * - Destination must be linkable room (not exit) with Has_contents()
 * - Validates can_set_home() and Passes_Linklock() before applying
 * - Notifies player unless player has Quiet flag
 * - Sets object as modified
 *
 * **TYPE_ROOM**: Sets dropto location (s_Dropto)
 * - Requires player to control the room
 * - HOME always allowed (no linklock check)
 * - Normal destinations must be rooms (isRoom check) and pass Linkable/Passes_Linklock
 * - Notifies player unless player has Quiet flag
 * - Sets room as modified
 *
 * **Unlinking**: When where is empty/NULL, delegates to do_unlink() to remove links
 *
 * Permission and validation:
 * - Finds target via noisy_match_result() (returns NOTHING if not found)
 * - TYPE_GARBAGE objects rejected with NOPERM_MESSAGE
 * - Unknown types logged with BUG level
 *
 * @param player    DBref of player issuing \@link command (must control target object)
 * @param cause     DBref of cause (usually equals player; used in logging/triggers)
 * @param key       Command switches (not used in current implementation)
 * @param what      Target object specification (name, alias, DBref to link/unlink)
 * @param where     Destination specification (room name/alias/DBref, "variable" for exits, or empty to unlink)
 *
 * @note Thread-safe: No (modifies objects, validates permissions, potential cost implications via link_exit)
 * @note Unlinking creates separate command dispatch to do_unlink()
 * @note Notifies player only for successful changes (HOME set, dropto set, etc.)
 * @note Notifies player of permission failures via NOPERM_MESSAGE
 * @attention For exits: "variable" is case-insensitive special keyword, not a room name
 * @attention For players/things: destination must have contents (can't link to exits)
 * @attention For rooms: HOME is always linkable but shows different behavior
 * @attention Objects of GARBAGE type always rejected regardless of control/permissions
 *
 * @see _create_link_exit() for exit linking logic, cost calculation, ownership handling
 * @see _create_parse_linkable_room() for room name resolution and permission checking
 * @see do_unlink() for unlinking implementation when destination unspecified
 * @see can_set_home() for home location permission predicate
 * @see isRoom() for room type validation
 */
void create_do_link(dbref player, dbref cause, int key, char *what, char *where)
{
    dbref thing = NOTHING, room = NOTHING;

    /* Find the thing to link */
    init_match(player, what, TYPE_EXIT);
    match_everything(0);
    thing = noisy_match_result();

    if (thing == NOTHING)
    {
        return;
    }

    /* Allow unlink if where is not specified */
    if (!where || !*where)
    {
        do_unlink(player, cause, key, what);
        return;
    }

    switch (Typeof(thing))
    {
    case TYPE_EXIT:
        /* Set destination */
        room = (!strcasecmp(where, "variable")) ? AMBIGUOUS : _create_parse_linkable_room(player, where);

        if (room != NOTHING)
        {
            _create_link_exit(player, thing, room);
        }

        break;

    case TYPE_PLAYER:
    case TYPE_THING:
        /* Set home */
        if (!Controls(player, thing))
        {
            notify_quiet(player, NOPERM_MESSAGE);
            break;
        }

        init_match(player, where, NOTYPE);
        match_everything(MAT_NO_EXITS);
        room = noisy_match_result();

        if (!Good_obj(room))
        {
            break;
        }

        if (!Has_contents(room))
        {
            notify_quiet(player, "Can't link to an exit.");
            break;
        }

        if (!can_set_home(player, thing, room) || !Passes_Linklock(player, room))
        {
            notify_quiet(player, NOPERM_MESSAGE);
            break;
        }
        
        if (room == HOME)
        {
            notify_quiet(player, "Can't set home to home.");
            break;
        }

        s_Home(thing, room);

        if (!Quiet(player))
        {
            notify_quiet(player, "Home set.");
        }

        s_Modified(thing);
        break;

    case TYPE_ROOM:
        /* Set dropto */
        if (!Controls(player, thing))
        {
            notify_quiet(player, NOPERM_MESSAGE);
            break;
        }

        room = _create_parse_linkable_room(player, where);

        if (room == HOME)
        {
            s_Dropto(thing, room);

            if (!Quiet(player))
            {
                notify_quiet(player, "Dropto set.");
            }

            s_Modified(thing);
            break;
        }
        
        if (!Good_obj(room))
        {
            break;
        }
        
        if (!isRoom(room))
        {
            notify_quiet(player, "That is not a room!");
            break;
        }
        
        if (!(Linkable(player, room) && Passes_Linklock(player, room)))
        {
            notify_quiet(player, NOPERM_MESSAGE);
            break;
        }

        s_Dropto(thing, room);

        if (!Quiet(player))
        {
            notify_quiet(player, "Dropto set.");
        }

        s_Modified(thing);
        break;

    case TYPE_GARBAGE:
        notify_quiet(player, NOPERM_MESSAGE);
        break;

    default:
        log_write(LOG_BUGS, "BUG", "OTYPE", "Strange object type: object #%d = %d", thing, Typeof(thing));
    }
}

/**
 * @brief Command handler for \@dig: create a new room with optional exits and automatic teleport.
 *
 * Implements the \@dig command to create a new room in the game world. Supports optional
 * creation of forward/back-link exits connecting the player's current location to the new
 * room, and optional automatic teleportation to the newly created room. Note that rooms
 * can be created without requiring knowledge of player's current location.
 *
 * Room creation process:
 * 1. Validates room name is non-empty (returns error "Dig what?" if empty)
 * 2. Creates new TYPE_ROOM object with create_obj() (returns NOTHING if quota exceeded)
 * 3. Notifies player of creation: "{name} created with room number {dbref}."
 * 4. If nargs >= 1: Creates forward exit from current location to new room using args[0] as direction
 * 5. If nargs >= 2: Creates back-link exit from new room to current location using args[1] as direction
 * 6. If DIG_TELEPORT flag: Teleports player into newly created room
 *
 * Exit creation:
 * - Forward exit (nargs >= 1): open_exit(player, Location(player), args[0], "{room_number}")
 *   Connects player's location to new room via direction specified in args[0]
 * - Back-link (nargs >= 2): open_exit(player, room, args[1], "{location_number}")
 *   Connects new room back to player's original location via direction in args[1]
 * - Both exits share cost (linkcost); created via open_exit() which handles validation
 * - Exit creation failures do not prevent room creation or subsequent exit attempts
 *
 * Teleportation behavior:
 * - Only executed if DIG_TELEPORT flag set (e.g., \@dig/teleport)
 * - Uses move_via_teleport() to transport player to new room
 * - Teleport respects normal movement restrictions (e.g., JUMP_OK, control checks)
 *
 * @param player    DBref of player issuing \@dig command (becomes owner of new room)
 * @param cause     DBref of cause (usually equals player; used in logging/triggers)
 * @param key       Command switches: DIG_TELEPORT teleports player to room after creation
 * @param name      Name of room to create (non-empty required; must pass ok_name() checks)
 * @param args[]    Array of exit direction specifications: args[0]=forward exit name, args[1]=back-link name
 * @param nargs     Number of elements in args array (0=room only, 1=forward exit only, 2+=both exits)
 *
 * @note Thread-safe: No (creates objects, modifies exit lists, transfers player, charges coins)
 * @note Room creation not dependent on player's current location (no location validation needed)
 * @note Exits created via open_exit() inherit that function's cost/permission model
 * @note XASPRINTF used to convert DBref numbers to string destinations for exits
 * @note Notifies player of room creation regardless of exit or teleport success
 * @attention If room creation fails (quota exceeded), function returns early; no exits created
 * @attention Exit creation failures do not roll back room (room persists even if exits fail)
 * @attention Both forward and back-link creation charge player separately; costs not combined
 * @attention DIG_TELEPORT applied after exits; player teleported even if exit creation fails
 *
 * @see _create_open_exit() for exit creation logic, permission validation, cost calculation
 * @see create_obj() for room object creation and quota enforcement
 * @see move_via_teleport() for teleportation logic and restrictions
 * @see DIG_TELEPORT flag definition
 * @see ok_name() for room name validation
 */
void create_do_dig(dbref player, dbref cause, int key, char *name, char *args[], int nargs)
{
    dbref room = NOTHING;
    char *s = NULL;

    /* we don't need to know player's location!  hooray! */
    if (!name || !*name)
    {
        notify_quiet(player, "Dig what?");
        return;
    }

    room = create_obj(player, TYPE_ROOM, name, 0);

    if (room == NOTHING)
    {
        return;
    }

    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%s created with room number %d.", name, room);

    if ((nargs >= 1) && args[0] && *args[0])
    {
        s = XASPRINTF("s", "%d", room);
        _create_open_exit(player, Location(player), args[0], s);
        XFREE(s);
    }

    if ((nargs >= 2) && args[1] && *args[1])
    {
        s = XASPRINTF("s", "%d", Location(player));
        _create_open_exit(player, room, args[1], s);
        XFREE(s);
    }

    /* The location of a room or of an exit is a destination: they stay where they are */
    if ((key == DIG_TELEPORT) && Is_Fixed(player) && !Tel_Anywhere(player))
    {
        notify(player, mushconf.fixed_tel_msg);
    }
    else if ((key == DIG_TELEPORT) && Has_location(player))
    {
        (void)move_via_teleport(player, room, cause, 0);
    }
}

/**
 * @brief Command handler for \@clone: duplicate an existing object with optional customizations.
 *
 * Implements the \@clone command to create an exact or customized copy of an existing object.
 * Supports cloning of different object types (THING, ROOM, EXIT) with extensive control over
 * ownership, attributes, flags, and cost. Handles complex permission checks, parent linking,
 * and object relocation. Created clone placed in player's location or inventory based on type.
 *
 * Cloning eligibility and restrictions:
 * - Player must be Examinable to clone target object (View() permission checks)
 * - Cannot clone players (rejected with error "You cannot clone players!")
 * - Parent linking requires Controls() on source or Parent_ok() flag (with /parent switch)
 * - Ownership preservation (/preserve) requires Controls() on target's owner
 * - New owner defaults to player; may be overridden by /preserve switch
 *
 * Switch behaviors:
 * - /INVENTORY: Place clone in player inventory instead of player's location
 * - /SET_COST: Override default cost via arg2 parameter; validated within config limits
 * - /PRESERVE: Keep original owner (requires Controls on owner); deprecated behavior
 * - /FROM_PARENT: Link clone to source parent instead of copying attributes
 * - /INHERIT: Preserve INHERIT flag on clone (requires Inherits() power)
 * - /NOSTRIP: Keep original flags except WIZARD (unless player is God)
 *
 * Cost calculation by type:
 * - TYPE_THING: Default clone_copy_cost (copy pennies) or fixed value; respects createmin/createmax
 * - TYPE_ROOM: Uses digcost from configuration
 * - TYPE_EXIT: Requires Controls on location; uses opencost; fails if location uncontrollable
 *
 * Attribute handling:
 * - Default (/FROM_PARENT not set): Copies all attributes via atr_cpy(player, clone, source)
 * - With /FROM_PARENT: Links clone parent to source (s_Parent); no attribute copy
 * - Clears all attributes first via atr_free(), then copies or sets parent
 * - Resets name after attribute wipe (name cleared by atr_free)
 *
 * Flag management:
 * - Default (/NOSTRIP): Strips flags per mushconf.stripped_flags (word1, word2, word3)
 * - With /INHERIT and Inherits(): Preserves INHERIT flag
 * - With /NOSTRIP: Copies all flags/flags2/flags3 from source (unless God required)
 * - If clone owner differs from source, source WIZARD flag always stripped
 *
 * Object-specific post-processing:
 * - TYPE_THING: Sets home via clone_home(player, source); places in location/inventory
 * - TYPE_ROOM: Clears dropto; re-establishes via link_exit if source has Dropto
 * - TYPE_EXIT: Inserts into location exit list; clears location; re-links via link_exit if needed
 *
 * Aclone/halt behavior:
 * - Same owner: Triggers A_ACLONE attribute handler (did_it call)
 * - Different owner: Sets HALTED flag (prevents execution)
 *
 * @param player    DBref of player issuing \@clone command
 * @param cause     DBref of cause (usually equals player; used in logging/triggers)
 * @param key       Command switches: bitmask of CLONE_INVENTORY, CLONE_SET_COST, CLONE_PRESERVE, etc.
 * @param name      Source object specification (name, alias, DBref to clone)
 * @param arg2      Optional cost override for /SET_COST switch; parsed as integer or ignored
 *
 * @note Thread-safe: No (creates objects, modifies attributes, transfers ownership, charges coins)
 * @note Examinable() check is permission boundary; Controls() not required for basic cloning
 * @note Clone name defaults to source name; may be customized via arg2 if /SET_COST not used
 * @note Attribute wipe (atr_free) clears name; must re-set via s_Name after copying/parent-linking
 * @note Parent chain limit enforced during parent linking (parent_nest_lim via Parent() macro)
 * @note Ownership changes trigger flag alterations (HALT set, WIZARD/INHERIT cleared)
 * @attention Players cannot be cloned regardless of permissions or switches
 * @attention /SET_COST and name customization share arg2; cannot use both simultaneously
 * @attention Quota enforcement occurs during create_obj; no rollback if quota exceeded mid-clone
 * @attention Different ownership prevents Aclone trigger; clone will be halted instead
 * @attention Dropto/exit re-linking may fail silently if destination uncontrollable/unlinkable
 *
 * @see Examinable() for clone permission predicate
 * @see create_obj() for object creation and cost enforcement
 * @see atr_cpy() for attribute copying
 * @see atr_free() for attribute clearing
 * @see _create_link_exit() for re-establishing exit links
 * @see clone_home() for destination home determination
 * @see did_it() for A_ACLONE attribute trigger
 * @see OBJECT_ENDOWMENT() for cost-to-pennies conversion
 * @see mushconf.stripped_flags for flag stripping configuration
 */
void create_do_clone(dbref player, dbref cause, int key, char *name, char *arg2)
{
    dbref clone = NOTHING, thing = NOTHING, new_owner = NOTHING, loc = NOTHING;
    FLAG rmv_flags = 0;
    int cost = 0;
    const char *clone_name = NULL;

    loc = ((key & CLONE_INVENTORY) || !Has_location(player)) ? player : Location(player);

    if (!Good_obj(loc))
    {
        return;
    }

    init_match(player, name, NOTYPE);
    match_everything(0);
    thing = noisy_match_result();

    if ((thing == NOTHING) || (thing == AMBIGUOUS))
    {
        return;
    }

    /* Let players clone things set VISUAL.  It's easier than retyping in all that data */
    if (!Examinable(player, thing))
    {
        notify_quiet(player, NOPERM_MESSAGE);
        return;
    }

    if (isPlayer(thing))
    {
        notify_quiet(player, "You cannot clone players!");
        return;
    }

    /* You can only make a parent link to what you control */
    if (!Controls(player, thing) && !Parent_ok(thing) && (key & CLONE_FROM_PARENT))
    {
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "You don't control %s, ignoring /parent.", Name(thing));
        key &= ~CLONE_FROM_PARENT;
    }

    /* You can only preserve the owner on the clone of an object owned by another player, if you control that player. */
    new_owner = (key & CLONE_PRESERVE) ? Owner(thing) : Owner(player);

    if ((new_owner != Owner(player)) && !Controls(player, new_owner))
    {
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "You don't control the owner of %s, ignoring /preserve.", Name(thing));
        new_owner = Owner(player);
    }

    /* Calculate clone cost (attributes wiped, so must enforce limits here) */
    cost = 0;
    
    if (key & CLONE_SET_COST)
    {
        if (arg2 && *arg2)
        {
            char *endptr = NULL;
            long val = 0;

            errno = 0;
            val = strtol(arg2, &endptr, 10);

            if (errno == ERANGE || val > INT_MAX || val < INT_MIN)
            {
                notify_quiet(player, "Invalid cost value.");
                return;
            }

            if (endptr == arg2 || *endptr != '\0')
            {
                notify_quiet(player, "Invalid cost value.");
                return;
            }

            cost = (int)val;
        }
        arg2 = NULL;
    }

    switch (Typeof(thing))
    {
    case TYPE_THING:
        if (key & CLONE_SET_COST)
        {
            if (cost < mushconf.createmin)
            {
                cost = mushconf.createmin;
            }

            if (cost > mushconf.createmax)
            {
                cost = mushconf.createmax;
            }
        }
        else
        {
            cost = OBJECT_DEPOSIT((mushconf.clone_copy_cost) ? Pennies(thing) : 1);
        }

        break;

    case TYPE_ROOM:
        cost = mushconf.digcost;
        break;

    case TYPE_EXIT:
        if (!Controls(player, loc))
        {
            notify_quiet(player, NOPERM_MESSAGE);
            return;
        }

        cost = mushconf.opencost;
        break;
    }

    /* Create clone object */
    clone_name = ((arg2 && *arg2) && ok_name(arg2)) ? arg2 : Name(thing);
    clone = create_obj_from(new_owner, Typeof(thing), clone_name, cost, thing);

    if (clone == NOTHING)
    {
        return;
    }

    /* Clear attributes, then copy from source or set parent */
    atr_free(clone);

    if (key & CLONE_FROM_PARENT)
    {
        s_Parent(clone, thing);
    }
    else
    {
        atr_cpy(player, clone, thing);
    }

    /* Restore name (cleared by atr_free) */
    s_Name(clone, (char *)clone_name);

    /* Set cost (only things have pennies value) */
    if (isThing(clone))
    {
        s_Pennies(clone, OBJECT_ENDOWMENT(cost));
    }

    /* Apply flags: /nostrip preserves all (except WIZARD unless God), default strips per config */
    if (key & CLONE_NOSTRIP)
    {
        s_Flags(clone, God(player) ? Flags(thing) : (Flags(thing) & ~WIZARD));
        s_Flags2(clone, Flags2(thing));
        s_Flags3(clone, Flags3(thing));
        s_Module_flags(clone, Module_flags(thing));
    }
    else
    {
        rmv_flags = mushconf.stripped_flags.word1;

        if ((key & CLONE_INHERIT) && Inherits(player))
        {
            rmv_flags &= ~INHERIT;
        }

        s_Flags(clone, Flags(thing) & ~rmv_flags);
        s_Flags2(clone, Flags2(thing) & ~mushconf.stripped_flags.word2);
        s_Flags3(clone, Flags3(thing) & ~mushconf.stripped_flags.word3);
        s_Module_flags(clone, Module_flags(thing) & ~mushconf.stripped_flags.module);
    }

    /* These describe the original, not the copy */
    s_Flags(clone, Flags(clone) & ~GOING);
    s_Flags3(clone, Flags3(clone) & ~HAS_REDIRECT);

    /* Notify creator of successful cloning */
    if (!Quiet(player))
    {
        if (arg2 && *arg2)
        {
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%s cloned as %s, new copy is object #%d.", Name(thing), clone_name, clone);
        }
        else
        {
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%s cloned, new copy is object #%d.", Name(thing), clone);
        }
    }

    /* Place clone and re-establish links/dropto as appropriate */
    switch (Typeof(thing))
    {
    case TYPE_THING:
        s_Home(clone, clone_home(player, thing));
        move_via_generic(clone, loc, player, 0);
        break;

    case TYPE_ROOM:
        s_Dropto(clone, NOTHING);

        if (Dropto(thing) != NOTHING)
        {
            _create_link_exit(player, clone, Dropto(thing));
        }

        break;

    case TYPE_EXIT:
        s_Exits(loc, insert_first(Exits(loc), clone));
        s_Exits(clone, loc);
        s_Location(clone, NOTHING);

        if (Location(thing) != NOTHING)
        {
            _create_link_exit(player, clone, Location(thing));
        }

        break;
    }

    /* Trigger Aclone if same owner, otherwise halt; set parent as appropriate */
    if (new_owner == Owner(thing))
    {
        if (!(key & CLONE_FROM_PARENT))
        {
            s_Parent(clone, Parent(thing));
        }

        did_it(player, clone, A_NULL, NULL, A_NULL, NULL, A_ACLONE, 0, (char **)NULL, 0, MSG_MOVE);
    }
    else
    {
        if (!(key & CLONE_FROM_PARENT) && (Controls(player, thing) || Parent_ok(thing)))
        {
            s_Parent(clone, Parent(thing));
        }

        s_Halted(clone);
    }
}

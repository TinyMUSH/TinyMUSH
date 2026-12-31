/**
 * @file space.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Space engine: the commands, the functions and the events that the softcode sees
 * @ingroup modules
 * @version 4.0
 *
 * The physics is in space_motion.c, the lists and the file in space_data.c.
 * docs/Code/SPACE.md has the choices.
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

#include "space.h"

#include <ctype.h>
#include <math.h>
#include <string.h>
#include <time.h>

MODVER mod_space_version;

SPACE_CONFIG mod_space_config;

CONF mod_space_conftable[] = {
    {(char *)"space_max_bodies", cf_int, CA_GOD, CA_WIZARD, &mod_space_config.max_bodies, 100000},
    {(char *)"space_max_steps", cf_int, CA_GOD, CA_WIZARD, &mod_space_config.max_steps, 1000},
    {(char *)"space_max_systems", cf_int, CA_GOD, CA_WIZARD, &mod_space_config.max_systems, 10000},
    {(char *)"space_sublight", cf_int, CA_GOD, CA_PUBLIC, &mod_space_config.sublight, 999},
    {(char *)"space_warp_scale", cf_int, CA_GOD, CA_PUBLIC, &mod_space_config.warp_scale, WARP_NEW},
    {NULL, NULL, 0, 0, NULL, 0}};

static MODULE_POWER mod_space_powers[] = {{"space_builder", CA_WIZARD, CA_PUBLIC, 0}, {NULL, 0, 0, 0}};

#define Space_Builder(p) (Wizard(p) || Has_module_power(p, mod_space_powers[0]))

/** @brief Longest time that a second of the game can be, in microseconds, after the server was blocked */
#define LONGEST_SECOND (10 * SECOND)

static int64_t last_moment = -1;               /**< When the time of the systems passed for the last time */
static double work_now = 0, work_highest = 0; /**< Milliseconds of work for a second */

static const char *const order_names[] = {"none", "thrust", "speed", "warp"};

/* ---- Find ---- */

/** @brief Without the spaces around. Changes the text */
static char *trimmed(char *text)
{
    char *end = NULL;

    text += strspn(text, " ");
    end = text + strlen(text);

    while (end > text && end[-1] == ' ')
    {
        *--end = '\0';
    }

    return text;
}

/** @brief The number in a text that has nothing else, or -1 */
static int plain_number(const char *text)
{
    const size_t size = strspn(text, "0123456789");

    return (size > 0 && size < 10 && text[size] == '\0') ? atoi(text) : -1;
}

/** @brief A system, by its number or its name */
static SPACE_SYSTEM *find_system(const char *text)
{
    SPACE_SYSTEM *system = mod_space_find_system(plain_number(text));

    for (SPACE_SYSTEM *next = mod_space_systems; next && !system; next = next->next)
    {
        system = strcasecmp(next->name, text) ? NULL : next;
    }

    return system;
}

/** @brief Can this player give orders to this body? */
static bool can_control(dbref player, const SPACE_BODY *body)
{
    return Space_Builder(player) || (body->object != NOTHING && Controls(player, body->object));
}

/**
 * @brief A body that the player controls, by its number or its object
 *
 * The same answer for a body of somebody else and for one that does not exist:
 * a player must not learn which numbers are used.
 */
static SPACE_BODY *find_body(dbref player, char *text)
{
    SPACE_BODY *body = NULL;

    text = trimmed(text);

    if (*text)
    {
        const int id = plain_number(text);

        body = (id >= 0) ? mod_space_find_body(id) : mod_space_find_object(match_thing(player, text));
    }

    return (body && can_control(player, body)) ? body : NULL;
}

/** @brief Name of its object, or its own */
static const char *body_name(const SPACE_BODY *body)
{
    return Good_obj(body->object) ? Name(body->object) : body->name;
}

/* ---- What a body has ---- */

/** @brief Write a number with the digits that a double has, and no more */
static void write_number(double value, char *buff, char **bufc)
{
    const int digits = (fabs(value) >= 1) ? (int)log10(fabs(value)) + 1 : 1;

    fval(buff, bufc, value, (digits >= 15) ? 0 : (digits > 5) ? 15 - digits : 10);
}

/** @brief Write numbers with a space between them */
static void write_numbers(const double *values, int count, char *buff, char **bufc)
{
    for (int i = 0; i < count; i++)
    {
        if (i)
        {
            XSAFELBCHR(' ', buff, bufc);
        }

        write_number(values[i], buff, bufc);
    }
}

/** @brief Write x, y and z */
static void write_vector(VECTOR v, char *buff, char **bufc)
{
    write_numbers((const double[]){v.x, v.y, v.z}, 3, buff, bufc);
}

/** @brief What only a builder can change, because it is what the ship is */
typedef struct
{
    const char *name;
    size_t offset;
    double low, high;
    int count;
} SPACE_NUMBER;

static const SPACE_NUMBER body_numbers[] = {
    {"mass", offsetof(SPACE_BODY, mass), 1e-3, 1e20, 1},
    {"radius", offsetof(SPACE_BODY, radius), 1e-3, 1e10, 1},
    {"thrust", offsetof(SPACE_BODY, thrust), 0, 1e20, ENGINE_COUNT},
    {"turnrate", offsetof(SPACE_BODY, turn_rate), 0, 3600, 1},
    {"fuelmax", offsetof(SPACE_BODY, fuel_max), 0, 1e20, 1},
    {"consumption", offsetof(SPACE_BODY, consumption), 0, 1, 1},
    {"maxspeed", offsetof(SPACE_BODY, max_speed), 0, LIGHT_SPEED, 1},
    {"maxwarp", offsetof(SPACE_BODY, max_warp), 0, 100, 1},
    {NULL, 0, 0, 0, 0}};

/** @brief Where a body keeps this number */
static double *number_of(const SPACE_BODY *body, const SPACE_NUMBER *number)
{
    return (double *)((char *)body + number->offset);
}

/** @brief The characteristic that has this name, or NULL */
static const SPACE_NUMBER *find_number(const char *name)
{
    const SPACE_NUMBER *number = body_numbers;

    while (number->name && strcasecmp(number->name, name))
    {
        number++;
    }

    return number->name ? number : NULL;
}

/** @brief Write something about a body. False if there is no such thing */
static bool write_property(const SPACE_BODY *body, const char *what, char *buff, char **bufc)
{
    const SPACE_NUMBER *number = find_number(what);
    const VECTOR velocity = mod_space_velocity(body), position = mod_space_position(body, body->system->clock);
    double angles[3] = {0, 0, 0};

    mod_space_to_angles(body->orientation, &angles[0], &angles[1], &angles[2]);

    const struct
    {
        const char *name;
        double value;
    } values[] = {
        {"id", body->id},
        {"system", body->system->id},
        {"x", position.x},
        {"y", position.y},
        {"z", position.z},
        {"speed", mod_space_length(velocity)},
        {"heading", angles[0]},
        {"pitch", angles[1]},
        {"roll", angles[2]},
        {"fuel", body->fuel},
        {"totalmass", mod_space_total_mass(body)},
        {"power", body->power},
        {"assisted", body->assisted},
        {"turning", body->turning},
        {"warp", (body->order == ORDER_WARP) ? body->wanted[0] : 0},
        {"timeleft", (body->order == ORDER_THRUST) ? body->time_left : 0},
    };

    if (number)
    {
        write_numbers(number_of(body, number), number->count, buff, bufc);
        return true;
    }

    for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); i++)
    {
        if (!strcasecmp(what, values[i].name))
        {
            write_number(values[i].value, buff, bufc);
            return true;
        }
    }

    if (!strcasecmp(what, "position"))
    {
        write_vector(position, buff, bufc);
    }
    else if (!strcasecmp(what, "velocity"))
    {
        write_vector(velocity, buff, bufc);
    }
    else if (!strcasecmp(what, "drift"))
    {
        write_vector(mod_space_to_ship(body->orientation, velocity), buff, bufc);
    }
    else if (!strcasecmp(what, "orientation"))
    {
        write_numbers(angles, 3, buff, bufc);
    }
    else if (!strcasecmp(what, "object"))
    {
        XSAFESPRINTF(buff, bufc, "#%d", body->object);
    }
    else if (!strcasecmp(what, "name"))
    {
        XSAFELBSTR(body_name(body), buff, bufc);
    }
    else if (!strcasecmp(what, "sort"))
    {
        XSAFELBSTR(mod_space_sorts[body->sort], buff, bufc);
    }
    else if (!strcasecmp(what, "order"))
    {
        XSAFELBSTR(body->holding ? "hold" : order_names[body->order], buff, bufc);

        if (body->order != ORDER_NONE)
        {
            XSAFELBCHR(' ', buff, bufc);
            write_numbers(body->wanted, (body->order == ORDER_THRUST) ? 3 : 1, buff, bufc);
        }
    }
    else
    {
        return false;
    }

    return true;
}

/* ---- Changes. Each function gives NULL, or the error ---- */

/** @brief Before a change: a ship that coasts is only computed when somebody looks */
static void settle(SPACE_BODY *body)
{
    if (body->epoch < body->system->clock)
    {
        body->position = mod_space_position(body, body->system->clock);
        body->epoch = body->system->clock;
    }
}

/** @brief Its engines or its speed changed: what it keeps can be wrong */
static void wake(SPACE_BODY *body)
{
    body->holding = false;
}

/** @brief spset(): change something, if the player has the right to do it */
static const char *set_property(dbref player, SPACE_BODY *body, const char *what, const char *value)
{
    const SPACE_NUMBER *number = find_number(what);
    double v[ENGINE_COUNT] = {0};

    settle(body);

    /* What the one who controls the ship can choose */
    if (!strcasecmp(what, "assisted"))
    {
        if (!mod_space_read_number(value, 0, 1, v))
        {
            return "#-1 0 OR 1 EXPECTED";
        }

        body->assisted = v[0] != 0;
        wake(body);
        return NULL;
    }

    if (!strcasecmp(what, "power"))
    {
        if (!mod_space_read_number(value, 0, 1, v))
        {
            return "#-1 A NUMBER FROM 0 TO 1 EXPECTED";
        }

        body->power = v[0];
        wake(body);
        return NULL;
    }

    if (!strcasecmp(what, "fuel"))
    {
        /* Everybody can empty a tank, only a builder can fill it */
        if (!mod_space_read_number(value, 0, body->fuel_max, v))
        {
            return "#-1 BAD FUEL";
        }

        if (v[0] > body->fuel && !Space_Builder(player))
        {
            return "#-1 PERMISSION DENIED";
        }

        body->fuel = v[0];
        return NULL;
    }

    if (number || !strcasecmp(what, "position") || !strcasecmp(what, "velocity") || !strcasecmp(what, "orientation") || !strcasecmp(what, "object"))
    {
        if (!Space_Builder(player))
        {
            return "#-1 PERMISSION DENIED";
        }
    }
    else
    {
        return "#-1 NO SUCH PROPERTY";
    }

    if (number)
    {
        const int count = mod_space_read_numbers(value, number->low, number->high, v, number->count);

        /* One number for the six engines */
        if (count != number->count && !(count == 1 && number->count == ENGINE_COUNT))
        {
            return "#-1 BAD NUMBER";
        }

        for (int i = 0; i < number->count; i++)
        {
            number_of(body, number)[i] = v[(count == 1) ? 0 : i];
        }

        body->fuel = fmin(body->fuel, body->fuel_max);
        body->turning = body->turning && body->turn_rate > 0;

        if (body->order == ORDER_WARP && body->wanted[0] > body->max_warp)
        {
            body->wanted[0] = body->max_warp;
            body->order = (body->max_warp > 0) ? ORDER_WARP : ORDER_NONE;
        }

        wake(body);
        return NULL;
    }

    if (!strcasecmp(what, "object"))
    {
        const dbref object = match_thing(player, (char *)value);

        if (!Good_obj(object) || Going(object) || !Controls(player, object))
        {
            return "#-1 NO SUCH OBJECT";
        }

        if (mod_space_find_object(object) && mod_space_find_object(object) != body)
        {
            return "#-1 ALREADY IN SPACE";
        }

        body->object = object;
        return NULL;
    }

    const double limit = !strcasecmp(what, "position") ? mod_space_system_radius(body->system) : !strcasecmp(what, "velocity") ? mod_space_speed_limit(body) : 3600;

    if (mod_space_read_numbers(value, -limit, limit, v, 3) != 3)
    {
        return "#-1 THREE NUMBERS EXPECTED";
    }

    const VECTOR vector = {v[0], v[1], v[2]};

    if (!strcasecmp(what, "orientation"))
    {
        body->orientation = body->target = mod_space_from_angles(v[0], v[1], v[2]);
        body->turning = false;
    }
    else if (mod_space_length(vector) > limit)
    {
        return "#-1 TOO FAR OR TOO FAST";
    }
    else if (!strcasecmp(what, "position"))
    {
        body->position = vector;
    }
    else
    {
        body->velocity = vector;
    }

    wake(body);
    return NULL;
}

/** @brief sporder(): read the numbers of an order, and give it to the engines */
static const char *give_order(SPACE_BODY *ship, const char *order, char *args[], int count)
{
    double v[4] = {0, 0, 0, -1};
    int numbers = 0;

    /* Numbers in one argument or in several */
    for (int i = 0; i < count; i++)
    {
        const int found = mod_space_read_numbers(args[i], -1e12, 1e12, v + numbers, 4 - numbers);

        if (found < 0)
        {
            return "#-1 BAD NUMBER";
        }

        numbers += found;
    }

    settle(ship);

    if (!strcasecmp(order, "stop"))
    {
        ship->order = ORDER_NONE;
        ship->holding = false;
        ship->turning = false;
        return NULL;
    }

    if (!strcasecmp(order, "thrust"))
    {
        if (numbers < 3 || fabs(v[0]) > 1 || fabs(v[1]) > 1 || fabs(v[2]) > 1 || (numbers == 4 && v[3] < 0))
        {
            return "#-1 THREE NUMBERS FROM -1 TO 1 EXPECTED, AND A TIME";
        }

        ship->order = ORDER_THRUST;
        ship->time_left = v[3];
        XMEMCPY(ship->wanted, v, sizeof(ship->wanted));
    }
    else if (!strcasecmp(order, "speed"))
    {
        if (numbers != 1 || fabs(v[0]) > mod_space_speed_limit(ship))
        {
            return "#-1 BAD SPEED";
        }

        ship->order = ORDER_SPEED;
        ship->wanted[0] = v[0];
    }
    else if (!strcasecmp(order, "warp"))
    {
        if (ship->max_warp <= 0)
        {
            return "#-1 NO WARP ENGINE";
        }

        if (numbers != 1 || v[0] < 0 || v[0] > ship->max_warp)
        {
            return "#-1 BAD WARP FACTOR";
        }

        ship->order = (v[0] > 0) ? ORDER_WARP : ORDER_NONE;
        ship->wanted[0] = v[0];
    }
    else if (!strcasecmp(order, "turn") || !strcasecmp(order, "rotate"))
    {
        if (numbers < 1 || numbers > 3 || fabs(v[0]) > 3600 || fabs(v[1]) > 3600 || fabs(v[2]) > 3600)
        {
            return "#-1 UP TO THREE ANGLES EXPECTED";
        }

        if (ship->turn_rate <= 0)
        {
            return "#-1 IT CANNOT TURN";
        }

        const QUATERNION wanted = mod_space_from_angles(v[0], v[1], v[2]);

        ship->target = strcasecmp(order, "turn") ? mod_space_combine(ship->orientation, wanted) : wanted;
        ship->turning = true;
        ship->holding = false;
        return NULL;
    }
    else
    {
        return "#-1 NO SUCH ORDER";
    }

    ship->holding = ship->told = false;
    return NULL;
}

/** @brief Put an object in space. NULL if it works */
static const char *add_body(dbref player, SPACE_SORT sort, char *name, char *place, SPACE_BODY **added)
{
    const dbref object = match_thing(player, trimmed(name));
    SPACE_SYSTEM *system = find_system(trimmed(place));

    if (!Good_obj(object) || Going(object) || !Controls(player, object))
    {
        return "#-1 NO SUCH OBJECT";
    }

    if (!system)
    {
        return "#-1 NO SUCH SYSTEM";
    }

    if (mod_space_find_object(object))
    {
        return "#-1 ALREADY IN SPACE";
    }

    if (mod_space_count_bodies() >= mod_space_config.max_bodies)
    {
        return "#-1 TOO MANY BODIES";
    }

    *added = mod_space_add_body(-1, system);
    (*added)->object = object;
    (*added)->sort = sort;
    return NULL;
}

/* ---- Functions ---- */

#define SPACE_FUNCTION(name) static void name(char *buff, char **bufc, dbref player __attribute__((unused)), dbref caller __attribute__((unused)), dbref cause __attribute__((unused)), char *fargs[], int nfargs __attribute__((unused)), char *cargs[] __attribute__((unused)), int ncargs __attribute__((unused)))

/** @brief Body of the first argument, or NULL after an error */
static SPACE_BODY *function_body(dbref player, char *text, char *buff, char **bufc)
{
    SPACE_BODY *body = find_body(player, text);

    if (!body)
    {
        XSAFELBSTR("#-1 NO SUCH BODY", buff, bufc);
    }

    return body;
}

/** @brief spget(\<body>, \<what>): something about a body that the player controls */
SPACE_FUNCTION(fun_spget)
{
    const SPACE_BODY *body = function_body(player, fargs[0], buff, bufc);

    if (body && !write_property(body, trimmed(fargs[1]), buff, bufc))
    {
        XSAFELBSTR("#-1 NO SUCH PROPERTY", buff, bufc);
    }
}

/** @brief spset(\<body>, \<what>, \<value>): change it */
SPACE_FUNCTION(fun_spset)
{
    SPACE_BODY *body = function_body(player, fargs[0], buff, bufc);
    const char *error = body ? set_property(player, body, trimmed(fargs[1]), fargs[2]) : NULL;

    XSAFELBSTR(error ? error : "", buff, bufc);
}

/** @brief sporder(\<ship>, \<order>[, \<number>...]): use the engines */
SPACE_FUNCTION(fun_sporder)
{
    SPACE_BODY *body = NULL;

    if (fn_range_check(((FUN *)fargs[-1])->name, nfargs, 2, 6, buff, bufc) && (body = function_body(player, fargs[0], buff, bufc)) != NULL)
    {
        const char *error = give_order(body, trimmed(fargs[1]), fargs + 2, nfargs - 2);

        XSAFELBSTR(error ? error : "", buff, bufc);
    }
}

/** @brief splist([\<system>]): the systems, or the bodies of a system that the player controls */
SPACE_FUNCTION(fun_splist)
{
    const SPACE_SYSTEM *system = NULL;
    bool first = true;

    if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 0, 1, buff, bufc))
    {
        return;
    }

    if (nfargs == 0 || !*trimmed(fargs[0]))
    {
        for (system = mod_space_systems; system; system = system->next, first = false)
        {
            XSAFESPRINTF(buff, bufc, first ? "%d" : " %d", system->id);
        }

        return;
    }

    if ((system = find_system(trimmed(fargs[0]))) == NULL)
    {
        XSAFELBSTR("#-1 NO SUCH SYSTEM", buff, bufc);
        return;
    }

    for (const SPACE_BODY *body = mod_space_bodies; body; body = body->next)
    {
        if (body->system == system && can_control(player, body))
        {
            XSAFESPRINTF(buff, bufc, first ? "%d" : " %d", body->id);
            first = false;
        }
    }
}

/** @brief spsystem(\<system>, \<what>): something about a system */
SPACE_FUNCTION(fun_spsystem)
{
    const SPACE_SYSTEM *system = find_system(trimmed(fargs[0]));
    const char *what = trimmed(fargs[1]);

    if (!system)
    {
        XSAFELBSTR("#-1 NO SUCH SYSTEM", buff, bufc);
    }
    else if (!strcasecmp(what, "id"))
    {
        XSAFESPRINTF(buff, bufc, "%d", system->id);
    }
    else if (!strcasecmp(what, "name"))
    {
        XSAFELBSTR(system->name, buff, bufc);
    }
    else if (!strcasecmp(what, "clock"))
    {
        XSAFESPRINTF(buff, bufc, "%lld.%06lld", (long long)(system->clock / SECOND), (long long)(system->clock % SECOND));
    }
    else if (!strcasecmp(what, "factor"))
    {
        write_number(system->factor, buff, bufc);
    }
    else if (!strcasecmp(what, "stopped"))
    {
        XSAFELBSTR(system->stopped ? "1" : "0", buff, bufc);
    }
    else if (!strcasecmp(what, "place"))
    {
        /* In light years. Empty without a place */
        if (system->placed)
        {
            write_vector(system->place, buff, bufc);
        }
    }
    else if (!strcasecmp(what, "radius"))
    {
        write_number(mod_space_system_radius(system), buff, bufc);
    }
    else
    {
        XSAFELBSTR("#-1 NO SUCH PROPERTY", buff, bufc);
    }
}

/** @brief spwarp(\<factor>): the speed of a warp factor, in m/s */
SPACE_FUNCTION(fun_spwarp)
{
    double factor = 0;

    if (mod_space_read_number(fargs[0], 0, 100, &factor))
    {
        write_number(mod_space_warp_speed(factor, mod_space_config.warp_scale), buff, bufc);
    }
    else
    {
        XSAFELBSTR("#-1 BAD WARP FACTOR", buff, bufc);
    }
}

/* ---- Command ---- */

/** @brief What \@space does */
enum
{
    SPACE_SHOW,
    SPACE_NEW,
    SPACE_DELETE,
    SPACE_FACTOR,
    SPACE_PAUSE,
    SPACE_RESUME,
    SPACE_PLACE,
    SPACE_SHIP,
    SPACE_STATION,
    SPACE_REMOVE,
    SPACE_MOVE,
    SPACE_SET,
};

/** @brief The sum of what there is, for a builder */
static void show_space(dbref player)
{
    notify(player, "  No Name                      Factor       Clock (s) Bodies");

    for (const SPACE_SYSTEM *system = mod_space_systems; system; system = system->next)
    {
        int count = 0;

        for (const SPACE_BODY *body = mod_space_bodies; body; body = body->next)
        {
            count += (body->system == system);
        }

        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "%4d %-24s %7g %15.1f %6d%s", system->id, system->name, system->factor, (double)system->clock / SECOND, count, system->stopped ? " stopped" : "");
    }

    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "Work for the last second: %.3f ms (highest: %.3f ms).", work_now, work_highest);
}

/** @brief All about a body */
static void show_body(dbref player, const SPACE_BODY *body)
{
    static const char *const names[] = {"system", "position", "velocity", "drift", "speed", "orientation", "order", "mass", "totalmass", "radius", "thrust", "turnrate", "power", "fuel", "fuelmax", "consumption", "assisted", "maxspeed", "maxwarp"};
    char *line = XMALLOC(LBUF_SIZE, "line");

    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "%s %d: %s (#%d)", mod_space_sorts[body->sort], body->id, body_name(body), body->object);

    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++)
    {
        char *end = line;

        write_property(body, names[i], line, &end);
        *end = '\0';
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "  %-12s %s", names[i], line);
    }

    XFREE(line);
}

/** @brief A new system. The message tells its number */
static const char *add_system(dbref player, const char *name, const char *value)
{
    double factor = 1;

    if (!*name || strlen(name) >= SPACE_NAME_SIZE || plain_number(name) >= 0 || strpbrk(name, "\r\n\033"))
    {
        return "#-1 BAD NAME";
    }

    if (find_system(name))
    {
        return "#-1 NAME ALREADY USED";
    }

    if (*value && !mod_space_read_number(value, MIN_FACTOR, MAX_FACTOR, &factor))
    {
        return "#-1 BAD FACTOR";
    }

    if (mod_space_count_systems() >= mod_space_config.max_systems)
    {
        return "#-1 TOO MANY SYSTEMS";
    }

    SPACE_SYSTEM *system = mod_space_add_system(-1, name);

    system->factor = factor;
    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "System %d created: %s.", system->id, system->name);
    return NULL;
}

/** @brief Change or delete a system */
static const char *change_system(SPACE_SYSTEM *system, int key, const char *value)
{
    double v[3] = {0, 0, 0};

    switch (key)
    {
    case SPACE_FACTOR:
        if (!mod_space_read_number(value, MIN_FACTOR, MAX_FACTOR, v))
        {
            return "#-1 BAD FACTOR";
        }

        system->factor = v[0];
        return NULL;

    case SPACE_PAUSE:
    case SPACE_RESUME:
        system->stopped = (key == SPACE_PAUSE);
        return NULL;

    case SPACE_PLACE:
        if (system->id == DEEP_SPACE)
        {
            return "#-1 IT IS EVERYWHERE";
        }

        if (!*value)
        {
            system->placed = false;
            return NULL;
        }

        if (mod_space_read_numbers(value, -5e4, 5e4, v, 3) != 3)
        {
            return "#-1 THREE NUMBERS EXPECTED";
        }

        for (const SPACE_SYSTEM *other = mod_space_systems; other; other = other->next)
        {
            const VECTOR place = {v[0], v[1], v[2]};

            if (other != system && other->placed && mod_space_length(mod_space_subtract(other->place, place)) * LIGHT_YEAR < 3 * SYSTEM_RADIUS)
            {
                return "#-1 TOO CLOSE TO ANOTHER SYSTEM";
            }
        }

        system->placed = true;
        system->place = (VECTOR){v[0], v[1], v[2]};
        return NULL;

    default:
        if (system->id == DEEP_SPACE)
        {
            return "#-1 IT CANNOT BE DELETED";
        }

        for (const SPACE_BODY *body = mod_space_bodies; body; body = body->next)
        {
            if (body->system == system)
            {
                return "#-1 NOT EMPTY";
            }
        }

        mod_space_remove_system(system);
        return NULL;
    }
}

/** @brief \@space: what a builder does by hand */
static void do_space(dbref player, dbref cause __attribute__((unused)), int key, char *what, char *value)
{
    SPACE_SYSTEM *system = NULL;
    SPACE_BODY *body = NULL;
    const char *error = NULL;
    char *property = NULL;

    what = trimmed(what);
    value = trimmed(value);

    if (!Space_Builder(player) && ((key != SPACE_SHOW && key != SPACE_SET) || !*what))
    {
        notify(player, NOPERM_MESSAGE);
        return;
    }

    switch (key)
    {
    case SPACE_SHOW:
        if (!*what)
        {
            show_space(player);
            return;
        }

        body = find_body(player, what);

        if (body)
        {
            show_body(player, body);
            return;
        }

        error = "#-1 NO SUCH BODY";
        break;

    case SPACE_NEW:
        error = add_system(player, what, value);

        if (!error)
        {
            return;
        }

        break;

    case SPACE_SHIP:
    case SPACE_STATION:
        error = add_body(player, (key == SPACE_SHIP) ? SORT_SHIP : SORT_STATION, what, value, &body);

        if (!error)
        {
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "%s is in space, with the number %d.", body_name(body), body->id);
            return;
        }

        break;

    case SPACE_REMOVE:
    case SPACE_MOVE:
        body = find_body(player, what);
        system = find_system(value);

        if (!body)
        {
            error = "#-1 NO SUCH BODY";
        }
        else if (key == SPACE_REMOVE)
        {
            mod_space_remove_body(body);
        }
        else if (!system)
        {
            error = "#-1 NO SUCH SYSTEM";
        }
        else
        {
            /* In the middle of its new system, and stopped */
            body->system = system;
            body->epoch = system->clock;
            body->position = body->velocity = (VECTOR){0, 0, 0};
            body->order = ORDER_NONE;
            wake(body);
        }

        break;

    case SPACE_SET:
        property = strrchr(what, '/');

        if (property)
        {
            *property++ = '\0';
            body = find_body(player, what);
        }

        error = !property ? "#-1 USE @SPACE/SET <BODY>/<PROPERTY>=<VALUE>" : !body ? "#-1 NO SUCH BODY" : set_property(player, body, trimmed(property), value);
        break;

    default:
        system = find_system(what);
        error = system ? change_system(system, key, value) : "#-1 NO SUCH SYSTEM";
        break;
    }

    /* The errors are those of the functions, without their number */
    notify(player, error ? error + 4 : "Done.");
}

/* ---- Time ---- */

/** @brief Tell the object of a body what happened to it */
static void tell(const SPACE_BODY *body, int happened, SPACE_ORDER order, const SPACE_SYSTEM *before)
{
    const char *result = (happened & HAPPENED_FUEL) ? "fuel" : (happened & HAPPENED_LIMIT) ? "limit" : (happened & HAPPENED_STUCK) ? "impossible" : (happened & HAPPENED_EDGE) ? "edge" : "done";

    if (!Good_obj(body->object) || Going(body->object))
    {
        return;
    }

    if (happened & HAPPENED_TURNED)
    {
        run_object_event(body->object, NOTHING, "SPACE`DONE", "turn\ndone");
    }

    if (happened & HAPPENED_ARRIVED)
    {
        run_object_event(body->object, NOTHING, "SPACE`SYSTEM", "%d\n%d", body->system->id, before->id);
    }

    if (happened & HAPPENED_FUEL)
    {
        run_object_event(body->object, NOTHING, "SPACE`FUEL", "0");
    }

    if (happened & (HAPPENED_DONE | HAPPENED_FUEL | HAPPENED_LIMIT | HAPPENED_STUCK | HAPPENED_EDGE))
    {
        run_object_event(body->object, NOTHING, "SPACE`DONE", "%s\n%s", order_names[order], result);
    }
}

/**
 * @brief Let the time pass in every system
 *
 * @param elapsed Real time, in microseconds
 */
static void pass_time(int64_t elapsed)
{
    for (SPACE_SYSTEM *system = mod_space_systems; system; system = system->next)
    {
        system->before = system->clock;

        if (!system->stopped)
        {
            system->clock += (int64_t)((double)elapsed * system->factor);
            system->clock = (system->clock > MAX_CLOCK) ? MAX_CLOCK : system->clock;
        }
    }

    for (SPACE_BODY *body = mod_space_bodies; body; body = body->next)
    {
        SPACE_SYSTEM *system = body->system;
        const SPACE_ORDER order = body->order;

        if (system->clock == system->before)
        {
            continue;
        }

        const VECTOR before = mod_space_position(body, (body->epoch > system->before) ? body->epoch : system->before);
        int happened = mod_space_is_active(body) ? mod_space_advance(body, system->clock) : 0;

        happened |= mod_space_cross(body, before);

        if (happened)
        {
            tell(body, happened, order, system);
        }
    }
}

/** @brief Moment and time of the computer, in microseconds */
static int64_t moment(clockid_t clock)
{
    struct timespec now;

    clock_gettime(clock, &now);
    return now.tv_sec * SECOND + now.tv_nsec / 1000;
}

/** @brief Called by the server each second: the time passes in space */
void mod_space_do_second(void)
{
    static time_t last_warning = 0;
    const int64_t now = moment(CLOCK_MONOTONIC), start = moment(CLOCK_PROCESS_CPUTIME_ID);
    const int64_t elapsed = (last_moment < 0) ? 0 : now - last_moment;

    last_moment = now;
    pass_time((elapsed > LONGEST_SECOND) ? LONGEST_SECOND : elapsed);
    work_now = (double)(moment(CLOCK_PROCESS_CPUTIME_ID) - start) / 1000;
    work_highest = fmax(work_highest, work_now);

    if (work_now > 100 && mushstate.now - last_warning > 60)
    {
        last_warning = mushstate.now;
        log_write(LOG_ALWAYS, "SPC", "SLOW", "The space engine worked %.0f ms for a second: see space_max_bodies and space_max_steps", work_now);
    }
}

/* ---- Module ---- */

/** @brief An object is destroyed: its number will be used again */
void mod_space_destroy_obj(dbref player __attribute__((unused)), dbref obj)
{
    SPACE_BODY *body = mod_space_find_object(obj);

    if (body)
    {
        mod_space_remove_body(body);
    }
}

static NAMETAB space_switches[] = {
    {(char *)"delete", 1, CA_PUBLIC, SPACE_DELETE},
    {(char *)"factor", 1, CA_PUBLIC, SPACE_FACTOR},
    {(char *)"move", 1, CA_PUBLIC, SPACE_MOVE},
    {(char *)"new", 1, CA_PUBLIC, SPACE_NEW},
    {(char *)"pause", 2, CA_PUBLIC, SPACE_PAUSE},
    {(char *)"place", 2, CA_PUBLIC, SPACE_PLACE},
    {(char *)"remove", 3, CA_PUBLIC, SPACE_REMOVE},
    {(char *)"resume", 3, CA_PUBLIC, SPACE_RESUME},
    {(char *)"set", 2, CA_PUBLIC, SPACE_SET},
    {(char *)"ship", 2, CA_PUBLIC, SPACE_SHIP},
    {(char *)"station", 2, CA_PUBLIC, SPACE_STATION},
    {NULL, 0, 0, 0}};

static CMDENT mod_space_cmdtable[] = {
    {(char *)"@space", space_switches, CA_NO_SLAVE | CA_NO_GUEST, 0, CS_TWO_ARG | CS_INTERP, NULL, NULL, NULL, {do_space}},
    {(char *)NULL, NULL, 0, 0, 0, NULL, NULL, NULL, {NULL}}};

static FUN mod_space_functable[] = {
    {"SPGET", fun_spget, 2, 0, CA_PUBLIC, NULL},
    {"SPLIST", fun_splist, 0, FN_VARARGS, CA_PUBLIC, NULL},
    {"SPORDER", fun_sporder, 0, FN_VARARGS | FN_DBFX, CA_NO_SLAVE | CA_NO_GUEST, NULL},
    {"SPSET", fun_spset, 3, FN_DBFX, CA_NO_SLAVE | CA_NO_GUEST, NULL},
    {"SPSYSTEM", fun_spsystem, 2, 0, CA_PUBLIC, NULL},
    {"SPWARP", fun_spwarp, 1, 0, CA_PUBLIC, NULL},
    {NULL, NULL, 0, 0, 0, NULL}};

/** @brief Start of the module: settings, power, command and functions */
void mod_space_init(void)
{
    use_server_version(&mod_space_version, "Space engine: ships and navigation");
    mod_space_config.max_systems = 100;
    mod_space_config.max_bodies = 1000;
    mod_space_config.max_steps = 100;
    mod_space_config.sublight = 250;
    mod_space_config.warp_scale = WARP_NEW;
    register_powers("space", mod_space_powers);
    register_commands(mod_space_cmdtable);
    register_functions(mod_space_functable);
    mod_space_add_system(DEEP_SPACE, "Deep space");
}

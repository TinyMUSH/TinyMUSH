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

MODULE_FUNCTIONS(space);

MODVER mod_space_version;

SPACE_CONFIG mod_space_config;

CONF mod_space_conftable[] = {
    {(char *)"space_max_bodies", cf_int, CA_GOD, CA_WIZARD, &mod_space_config.max_bodies, 100000},
    {(char *)"space_max_steps", cf_int, CA_GOD, CA_WIZARD, &mod_space_config.max_steps, 1000},
    {(char *)"space_max_systems", cf_int, CA_GOD, CA_WIZARD, &mod_space_config.max_systems, 10000},
    {(char *)"space_sublight", cf_int, CA_GOD, CA_PUBLIC, &mod_space_config.sublight, 999},
    {(char *)"space_warp_distance", cf_int, CA_GOD, CA_PUBLIC, &mod_space_config.warp_distance, 1000},
    {(char *)"space_warp_scale", cf_int, CA_GOD, CA_PUBLIC, &mod_space_config.warp_scale, WARP_NEW},
    {NULL, NULL, 0, 0, NULL, 0}};

static MODULE_POWER mod_space_powers[] = {{"space_builder", CA_WIZARD, CA_PUBLIC, 0}, {NULL, 0, 0, 0}};

#define Space_Builder(p) (Wizard(p) || Has_module_power(p, mod_space_powers[0]))

/** @brief Longest time that a second of the game can be, in microseconds, after the server was blocked */
#define LONGEST_SECOND (10 * SECOND)

static int64_t last_moment = -1;               /**< When the time of the systems passed for the last time */
static double work_now = 0, work_highest = 0; /**< Milliseconds of work for a second */

#define PLAN_STEPS 20000   /**< Work of one plan: about 30 milliseconds */
#define SECOND_STEPS 40000 /**< The same, for all the plans of a second */

#define MOST_HAILS 3 /**< Messages of a ship in a second */

/** @brief What ends an order */
#define ENDS (HAPPENED_DONE | HAPPENED_FUEL | HAPPENED_LIMIT | HAPPENED_STUCK | HAPPENED_FIELD | HAPPENED_GROUND | HAPPENED_TURNED)

static const char *const order_names[] = {"none", "thrust", "speed", "warp", "goto", "dock", "jump", "match", "intercept", "orbit", "land"};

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

/** @brief Name of its object, or its own */
static const char *body_name(const SPACE_BODY *body)
{
    return Good_obj(body->object) ? Name(body->object) : body->name;
}

/** @brief Can this player know where this body is? The planets are on every map, the ships are a secret, and the builder chooses for a station */
static bool can_see(dbref player, const SPACE_BODY *body)
{
    return body->sort >= SORT_GATE || body->public > 0 || can_control(player, body);
}

/** @brief A body, by its number, the name of a planet, or its object. NULL if this player cannot see it */
static SPACE_BODY *see_body(dbref player, char *text)
{
    SPACE_BODY *body = NULL;

    text = trimmed(text);

    if (*text)
    {
        const int id = plain_number(text);

        body = mod_space_bodies;

        while (body && ((id >= 0) ? body->id != id : ((body->sort <= SORT_GATE && body->public <= 0) || strcasecmp(body_name(body), text) != 0)))
        {
            body = body->next;
        }

        body = (body || id >= 0) ? body : mod_space_find_object(match_thing(player, text));
    }

    return (body && can_see(player, body)) ? body : NULL;
}

/**
 * @brief A body that the player controls
 *
 * The same answer for a body of somebody else and for one that does not exist:
 * a player must not learn which numbers are used.
 */
static SPACE_BODY *find_body(dbref player, char *text)
{
    SPACE_BODY *body = see_body(player, text);

    return (body && can_control(player, body)) ? body : NULL;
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
    {"mass", offsetof(SPACE_BODY, mass), 1e-3, 1e35, 1},
    {"radius", offsetof(SPACE_BODY, radius), 1e-3, 1e10, 1},
    {"thrust", offsetof(SPACE_BODY, thrust), 0, 1e20, ENGINE_COUNT},
    {"turnrate", offsetof(SPACE_BODY, turn_rate), 0, 3600, 1},
    {"fuelmax", offsetof(SPACE_BODY, fuel_max), 0, 1e20, 1},
    {"consumption", offsetof(SPACE_BODY, consumption), 0, 1, 1},
    {"maxspeed", offsetof(SPACE_BODY, max_speed), 0, LIGHT_SPEED, 1},
    {"maxwarp", offsetof(SPACE_BODY, max_warp), 0, 100, 1},
    {"drag", offsetof(SPACE_BODY, drag), 0, 1e9, 1},
    {"landspeed", offsetof(SPACE_BODY, land_speed), 0, 1e6, 1},
    {"dockrange", offsetof(SPACE_BODY, dock_range), 0, 1e9, 1},
    {"public", offsetof(SPACE_BODY, public), 0, 1, 1},
    {"exit", offsetof(SPACE_BODY, exit), 0, INT32_MAX, 1},
    {"warntime", offsetof(SPACE_BODY, warn_time), 0, 1e6, 1},
    {"hull", offsetof(SPACE_BODY, hull), 0, 1e29, 1},
    {"damage", offsetof(SPACE_BODY, damage), 0, 1e29, 1},
    {"sensors", offsetof(SPACE_BODY, sensors), 0, 1e20, 1},
    {"signature", offsetof(SPACE_BODY, signature), 0, 1e20, 1},
    {"glow", offsetof(SPACE_BODY, glow), 0, 1e20, 1},
    {"hide", offsetof(SPACE_BODY, hide), 0, 1, 1},
    {"dust", offsetof(SPACE_BODY, dust), 0, 1e5, 1},
    {"inner", offsetof(SPACE_BODY, inner), 0, 1e14, 1},
    {"height", offsetof(SPACE_BODY, height), 0, 1e14, 1},
    {"rotation", offsetof(SPACE_BODY, rotation), -1e12, 1e12, 1},
    {"airdensity", offsetof(SPACE_BODY, air_density), 0, 1e5, 1},
    {"airheight", offsetof(SPACE_BODY, air_height), 0, 1e8, 1},
    {NULL, 0, 0, 0, 0}};

/** @brief What a device has */
static const SPACE_NUMBER device_numbers[] = {
    {"share", offsetof(SPACE_DEVICE, share), 0, 100, 1},
    {"health", offsetof(SPACE_DEVICE, health), 0, 1, 1},
    {"demand", offsetof(SPACE_DEVICE, demand), 0, 1e25, 1},
    {"output", offsetof(SPACE_DEVICE, output), 0, 1e25, 1},
    {"capacity", offsetof(SPACE_DEVICE, capacity), 0, 1e25, 1},
    {"charge", offsetof(SPACE_DEVICE, charge), 0, 1e25, 1},
    {"energy", offsetof(SPACE_DEVICE, energy), 0, 1e25, 1},
    {"range", offsetof(SPACE_DEVICE, range), 0, 1e14, 1},
    {"heading", offsetof(SPACE_DEVICE, heading), -360, 360, 1},
    {"pitch", offsetof(SPACE_DEVICE, pitch), -90, 90, 1},
    {"angle", offsetof(SPACE_DEVICE, angle), 0, 180, 1},
    {"ammo", offsetof(SPACE_DEVICE, ammo), 0, 1e6, 1},
    {"push", offsetof(SPACE_DEVICE, push), 0.01, 1e6, 1},
    {"side", offsetof(SPACE_DEVICE, side), -1, ENGINE_COUNT - 1, 1},
    {"front", offsetof(SPACE_DEVICE, sides[0]), 0, 1e25, 1},
    {"back", offsetof(SPACE_DEVICE, sides[1]), 0, 1e25, 1},
    {"left", offsetof(SPACE_DEVICE, sides[2]), 0, 1e25, 1},
    {"right", offsetof(SPACE_DEVICE, sides[3]), 0, 1e25, 1},
    {"top", offsetof(SPACE_DEVICE, sides[4]), 0, 1e25, 1},
    {"bottom", offsetof(SPACE_DEVICE, sides[5]), 0, 1e25, 1},
    {"level", offsetof(SPACE_DEVICE, level), 1, 0, 1}, /* Only to read */
    {NULL, 0, 0, 0, 0}};

/** @brief The number of a device that has this name, or NULL */
static double *device_number(SPACE_DEVICE *device, const char *name, const SPACE_NUMBER **number)
{
    for (const SPACE_NUMBER *next = device_numbers; next->name; next++)
    {
        if (!strcasecmp(next->name, name))
        {
            *number = next;
            return (double *)((char *)device + next->offset);
        }
    }

    return NULL;
}

/** @brief "\<device>/\<what>": the device, and `what` becomes the end. NULL if there is no such device */
static SPACE_DEVICE *split_device(const SPACE_BODY *body, const char **what)
{
    char name[DEVICE_NAME_SIZE] = "";
    const size_t size = strcspn(*what, "/");

    if (size >= DEVICE_NAME_SIZE)
    {
        return NULL;
    }

    XMEMCPY(name, *what, size);
    *what += size + 1;
    return mod_space_find_device(body, name);
}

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
    const SPACE_BODY *primary = body->primary;
    const int64_t clock = body->system->clock;
    const QUATERNION direction = mod_space_direction(body, clock);
    double angles[3] = {0, 0, 0}, horizon[3] = {0, 0, 0};
    VECTOR position, velocity, place, motion, wind;

    if (strchr(what, '/'))
    {
        const SPACE_NUMBER *part = NULL;
        SPACE_DEVICE *device = split_device(body, &what);
        const double *found = device ? device_number(device, what, &part) : NULL;

        if (found)
        {
            write_number(*found, buff, bufc);
        }
        else if (device && !strcasecmp(what, "sort"))
        {
            XSAFELBSTR(mod_space_device_sorts[device->sort], buff, bufc);
        }

        return device && (found || !strcasecmp(what, "sort"));
    }

    mod_space_far(body, clock, &position, &velocity);
    mod_space_near(body, clock, &place, &motion);
    mod_space_to_angles(direction, &angles[0], &angles[1], &angles[2]);

    /* From the primary. Without one, it is alone in the middle of nothing */
    const double distance = mod_space_length(place), gravity = primary ? primary->gravity : 0;
    const double longitude = remainder(atan2(place.y, place.x) * 180 / M_PI - (primary ? mod_space_angle(primary, clock) : 0), 360);
    const SPACE_ORBIT orbit = (gravity > 0 && distance > 0 && !body->holder) ? mod_space_describe_orbit(gravity, place, motion) : (SPACE_ORBIT){0};

    wind = primary ? mod_space_subtract(motion, mod_space_ground_speed(primary, place)) : (VECTOR){0, 0, 0};

    if (primary)
    {
        /* The horizon has its north where the ship has the heading 180: see mod_space_upright() */
        const QUATERNION level = mod_space_upright(place, 180, 0, 0);

        mod_space_to_angles(mod_space_combine((QUATERNION){level.w, -level.x, -level.y, -level.z}, direction), &horizon[0], &horizon[1], &horizon[2]);
        horizon[0] = fmod(540 - horizon[0], 360);
    }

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
        {"speed", mod_space_length(motion)},
        {"heading", angles[0]},
        {"pitch", angles[1]},
        {"roll", angles[2]},
        {"fuel", body->fuel},
        {"totalmass", mod_space_total_mass(body)},
        {"power", body->power},
        {"assisted", body->assisted},
        {"turning", body->turning},
        {"warp", (body->order == ORDER_WARP) ? body->wanted[0] : 0},
        {"primary", primary ? primary->id : 0},
        {"region", body->region},
        {"energymade", body->energy_made},
        {"energyused", body->energy_used},
        {"holder", body->holder ? body->holder->id : 0},
        {"altitude", primary ? distance - primary->radius : 0},
        {"latitude", primary ? atan2(place.z, hypot(place.x, place.y)) * 180 / M_PI : 0},
        {"longitude", primary ? longitude : 0},
        {"gravity", (gravity > 0) ? gravity / (distance * distance) : 0},
        {"air", primary ? mod_space_air(primary, distance) : 0},
        {"airspeed", mod_space_length(wind)},
        {"climb", (primary && distance > 0) ? mod_space_dot(motion, place) / distance : 0},
        {"lowest", (orbit.period > 0) ? orbit.nearest - primary->radius : 0},
        {"highest", (orbit.period > 0) ? (isfinite(orbit.farthest) ? orbit.farthest - primary->radius : -1) : 0},
        {"period", isfinite(orbit.period) ? orbit.period : -1},
        {"eccentricity", orbit.eccentricity},
        {"inclination", orbit.inclination},
        {"sphere", (body->gravity > 0) ? fmin(body->sphere, mod_space_system_radius(body->system)) : 0},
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

    if (!strcasecmp(what, "transponder"))
    {
        XSAFELBSTR(body->label, buff, bufc);
    }
    else if (!strcasecmp(what, "devices"))
    {
        for (int i = 0; i < body->device_count; i++)
        {
            XSAFESPRINTF(buff, bufc, i ? " %s" : "%s", body->devices[i].name);
        }
    }
    else if (!strcasecmp(what, "position"))
    {
        write_vector(position, buff, bufc);
    }
    else if (!strcasecmp(what, "velocity"))
    {
        write_vector(velocity, buff, bufc);
    }
    else if (!strcasecmp(what, "drift"))
    {
        write_vector(mod_space_to_ship(direction, motion), buff, bufc);
    }
    else if (!strcasecmp(what, "relposition"))
    {
        write_vector(place, buff, bufc);
    }
    else if (!strcasecmp(what, "relvelocity"))
    {
        write_vector(motion, buff, bufc);
    }
    else if (!strcasecmp(what, "horizon"))
    {
        write_numbers(horizon, 3, buff, bufc);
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
        XSAFELBSTR(mod_space_sorts[body->sort].name, buff, bufc);
    }
    else if (!strcasecmp(what, "order"))
    {
        XSAFELBSTR((body->order == ORDER_SPEED && body->assisted && body->told) ? "hold" : order_names[body->order], buff, bufc);

        if (body->order >= ORDER_GOTO && body->goal_contact)
        {
            /* The number of a stranger is a secret */
            XSAFESPRINTF(buff, bufc, " c%d", body->goal_contact);
        }
        else if (body->order >= ORDER_GOTO)
        {
            XSAFESPRINTF(buff, bufc, " %d", body->goal ? body->goal->id : 0);
        }
        else if (body->order != ORDER_NONE)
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

/** @brief Its engines or its speed changed: what it keeps can be wrong */
static void wake(SPACE_BODY *body)
{
    body->holding = false;
    body->safe = body->epoch;
}

/** @brief Compute all the ships of a system again, before one of its planets changes */
static void settle_system(const SPACE_SYSTEM *system)
{
    for (SPACE_BODY *body = mod_space_bodies; body; body = body->next)
    {
        if (body->system == system && body->sort == SORT_SHIP)
        {
            mod_space_settle(body, system->clock);
        }
    }
}

/** @brief Read "\<planet> \<numbers>": the name can have spaces. Gives how many numbers, or -1 */
static int read_place(dbref player, const SPACE_BODY *body, const char *value, SPACE_BODY **planet, double *v, int count)
{
    char *text = XSTRDUP(value + strspn(value, " "), "text");
    int found = -1;

    *planet = NULL;

    for (char *rest = strchr(text, ' '); rest && found < 0; rest = strchr(rest + 1, ' '))
    {
        const int numbers = mod_space_read_numbers(rest, -1e15, 1e15, v, count);

        if (numbers > 0)
        {
            *rest = '\0';
            *planet = see_body(player, text);
            *rest = ' ';
            found = *planet ? numbers : -1;
        }
    }

    XFREE(text);

    /* Another body with gravity, in the same system, and not itself around this one */
    for (const SPACE_BODY *next = *planet; next; next = next->primary)
    {
        *planet = (next == body) ? NULL : *planet;
    }

    return (*planet && (*planet)->gravity > 0 && (*planet)->system == body->system) ? found : -1;
}

/** @brief spset(\<body>, orbit, ...): a planet moves on it forever, a ship starts on it */
static const char *set_orbit(dbref player, SPACE_BODY *body, const char *value)
{
    double v[6] = {0, 0, 0, 0, 0, 0};
    SPACE_BODY *center = NULL;

    if (read_place(player, body, value, &center, v, 6) < 1 || v[0] <= 0 || v[1] < 0 || v[1] > 0.99)
    {
        return "#-1 A BODY OF THE SYSTEM, THEN UP TO SIX NUMBERS EXPECTED";
    }

    if (body == body->system->center)
    {
        return "#-1 IT IS THE CENTER OF ITS SYSTEM";
    }

    const double sphere = mod_space_is_heavy(body) ? v[0] * pow(body->mass / center->mass, 0.4) : 0;

    if (v[0] * (1 - v[1]) <= center->radius + (mod_space_is_heavy(body) ? body->radius : 0))
    {
        return "#-1 TOO LOW";
    }

    if (v[0] * (1 + v[1]) + sphere >= fmin(center->sphere, SYSTEM_RADIUS) || (mod_space_is_heavy(body) && body->mass > center->mass))
    {
        return "#-1 TOO FAR OR TOO HEAVY FOR THIS BODY";
    }

    settle_system(body->system);
    mod_space_from_elements(center->gravity, v, &body->position, &body->velocity);
    body->primary = center;
    body->holder = NULL;

    /* The place of a planet is the one of the moment 0, so that its orbit does not depend on when it was made */
    body->epoch = (body->sort == SORT_SHIP) ? body->system->clock : 0;
    body->order = ORDER_NONE;
    body->in_air = mod_space_air(center, mod_space_length(body->position)) > 0;
    mod_space_prepare(body->system);
    wake(body);
    return NULL;
}

/** @brief spset(\<body>, ground, ...): put it on a planet, with its front to the north */
static const char *set_ground(dbref player, SPACE_BODY *body, const char *value)
{
    double v[2] = {0, 0};
    SPACE_BODY *planet = NULL;

    if (mod_space_is_heavy(body) || read_place(player, body, value, &planet, v, 2) != 2 || fabs(v[0]) > 90 || fabs(v[1]) > 360)
    {
        return "#-1 A PLANET, A LATITUDE AND A LONGITUDE EXPECTED";
    }

    const double latitude = v[0] * M_PI / 180, longitude = v[1] * M_PI / 180;

    body->position = mod_space_scale((VECTOR){cos(latitude) * cos(longitude), cos(latitude) * sin(longitude), sin(latitude)}, planet->radius);
    body->velocity = (VECTOR){0, 0, 0};
    body->orientation = body->target = mod_space_upright(body->position, 0, 0, 0);
    body->primary = body->holder = planet;
    body->epoch = body->system->clock;
    body->order = ORDER_NONE;
    body->turning = body->in_air = false;
    wake(body);
    return NULL;
}

/** @brief spset(\<ship>, install, \<name> \<sort>) */
static const char *install(SPACE_BODY *body, const char *value)
{
    char name[DEVICE_NAME_SIZE] = "";
    const size_t size = strcspn(value, " ");
    const char *sort = value + size + strspn(value + size, " ");

    if (body->sort > SORT_STATION)
    {
        return "#-1 IT IS NOT A SHIP";
    }

    if (size == 0 || size >= DEVICE_NAME_SIZE || strcspn(value, "/%[]{}()\\,;\r\n\033") < size)
    {
        return "#-1 BAD NAME";
    }

    XMEMCPY(name, value, size);

    if (mod_space_find_device(body, name))
    {
        return "#-1 NAME ALREADY USED";
    }

    for (int i = 0; i < DEVICE_COUNT; i++)
    {
        if (!strcasecmp(sort, mod_space_device_sorts[i]))
        {
            return mod_space_add_device(body, name, (SPACE_DEVICE_SORT)i) ? NULL : "#-1 TOO MANY DEVICES";
        }
    }

    return "#-1 NO SUCH SORT OF DEVICE";
}

/** @brief spset(\<ship>, \<device>/\<what>, \<value>) */
static const char *set_device(dbref player, SPACE_BODY *body, const char *what, const char *value)
{
    const SPACE_NUMBER *number = NULL;
    SPACE_DEVICE *device = split_device(body, &what);
    double *place = device ? device_number(device, what, &number) : NULL, v = 0;

    if (!device)
    {
        return "#-1 NO SUCH DEVICE";
    }

    if (!place || number->low > number->high)
    {
        return "#-1 NO SUCH PROPERTY";
    }

    /* The crew shares the energy. The rest is what the ship is */
    if (place != &device->share && !Space_Builder(player))
    {
        return "#-1 PERMISSION DENIED";
    }

    if (!mod_space_read_number(value, number->low, number->high, &v) || (place == &device->side && v != floor(v)))
    {
        return "#-1 BAD NUMBER";
    }

    *place = v;
    device->charge = fmin(device->charge, (device->sort == DEVICE_BATTERY) ? device->capacity : 1);

    for (int i = 0; i < ENGINE_COUNT; i++)
    {
        device->sides[i] = fmin(device->sides[i], device->capacity);
    }

    device->level = fmin(device->level, device->health);
    device->level = (place == &device->health) ? device->health : device->level;
    mod_space_use_devices(body);
    wake(body);
    return NULL;
}

/** @brief spset(): change something, if the player has the right to do it */
static const char *set_property(dbref player, SPACE_BODY *body, const char *what, const char *value)
{
    const SPACE_NUMBER *number = find_number(what);
    double v[ENGINE_COUNT] = {0};

    /* A planet keeps its orbit from the moment 0 */
    if (body->sort == SORT_SHIP || !body->primary)
    {
        mod_space_settle(body, body->system->clock);
    }

    if (strchr(what, '/'))
    {
        return set_device(player, body, what, value);
    }

    if (!strcasecmp(what, "install") || !strcasecmp(what, "uninstall"))
    {
        SPACE_DEVICE *device = mod_space_find_device(body, value);

        if (!Space_Builder(player))
        {
            return "#-1 PERMISSION DENIED";
        }

        if (!strcasecmp(what, "install"))
        {
            return install(body, value);
        }

        if (!device)
        {
            return "#-1 NO SUCH DEVICE";
        }

        mod_space_remove_device(body, device);
        return NULL;
    }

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

    if (!strcasecmp(what, "transponder"))
    {
        if (strlen(value) >= SPACE_NAME_SIZE || strpbrk(value, "\r\n\033"))
        {
            return "#-1 BAD TEXT";
        }

        XSTRNCPY(body->label, value, SPACE_NAME_SIZE - 1);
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

    if (number || !strcasecmp(what, "position") || !strcasecmp(what, "velocity") || !strcasecmp(what, "relvelocity") || !strcasecmp(what, "orientation") || !strcasecmp(what, "object") || !strcasecmp(what, "orbit") || !strcasecmp(what, "ground"))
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

        if (!strcasecmp(what, "rotation") && v[0] != 0 && fabs(v[0]) < 1)
        {
            return "#-1 IT CANNOT TURN SO FAST";
        }

        if (!strcasecmp(what, "exit") && v[0] != 0)
        {
            const SPACE_BODY *out = mod_space_find_body((int)v[0]);

            if (body->sort != SORT_GATE || !out || out == body || out->sort != SORT_GATE)
            {
                return "#-1 TWO GATES EXPECTED";
            }

            v[0] = out->id;
        }

        if (mod_space_is_heavy(body))
        {
            /* Its mass would change the orbits that were given around it */
            if (!strcasecmp(what, "mass") && !mod_space_is_alone(body))
            {
                return "#-1 THERE ARE BODIES AROUND IT";
            }

            settle_system(body->system);
        }

        for (int i = 0; i < number->count; i++)
        {
            number_of(body, number)[i] = v[(count == 1) ? 0 : i];
        }

        if (mod_space_is_heavy(body))
        {
            /* What is on its ground stays there */
            for (SPACE_BODY *next = mod_space_bodies; next; next = next->next)
            {
                if (next->holder == body)
                {
                    next->position = mod_space_scale(next->position, body->radius / fmax(1e-3, mod_space_length(next->position)));
                }
            }

            mod_space_prepare(body->system);
            return NULL;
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

    if (!strcasecmp(what, "orbit"))
    {
        return set_orbit(player, body, value);
    }

    if (!strcasecmp(what, "ground"))
    {
        return set_ground(player, body, value);
    }

    if (mod_space_is_heavy(body) || (body->sort != SORT_SHIP && body->primary && strcasecmp(what, "position") != 0))
    {
        return "#-1 IT ONLY HAS AN ORBIT";
    }

    if (body->holder && strcasecmp(what, "position") != 0)
    {
        return mod_space_is_docked(body) ? "#-1 DOCKED" : "#-1 ON THE GROUND";
    }

    const double limit = !strcasecmp(what, "position") ? mod_space_system_radius(body->system) : strcasecmp(what, "orientation") ? mod_space_speed_limit(body) : 3600;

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
        VECTOR position, velocity;

        mod_space_far(body, body->system->clock, &position, &velocity);
        body->orientation = body->target = mod_space_direction(body, body->system->clock);
        mod_space_attach(body, body->system, vector, body->holder ? (VECTOR){0, 0, 0} : velocity);
    }
    else
    {
        body->velocity = vector;

        if (!strcasecmp(what, "velocity") && body->primary)
        {
            VECTOR position, velocity;

            mod_space_far(body->primary, body->system->clock, &position, &velocity);
            body->velocity = mod_space_subtract(vector, velocity);
        }
    }

    wake(body);
    return NULL;
}

/** @brief The goal of an order: a body that the player sees, or a contact of the ship, as "c3" */
static SPACE_BODY *see_goal(dbref player, const SPACE_BODY *ship, char *text, int *number)
{
    text = trimmed(text);
    *number = ((*text == 'c' || *text == 'C') && plain_number(text + 1) > 0) ? plain_number(text + 1) : 0;

    const SPACE_CONTACT *contact = *number ? mod_space_find_contact(ship, *number) : NULL;

    *number = contact ? *number : 0;
    return contact ? contact->body : see_body(player, text);
}

/**
 * @brief Give an order to the autopilot
 *
 * @param player Who gives it: a player can only go to what they see
 * @param ship   Ship
 * @param order  One of the orders from ORDER_GOTO
 * @param args   Body, then numbers
 * @param count  How many
 * @return NULL, or the error
 */
static const char *give_goal(dbref player, SPACE_BODY *ship, SPACE_ORDER order, char *args[], int count)
{
    const int64_t clock = ship->system->clock;
    double v[3] = {0, 0, 0};
    int numbers = 0;
    SPACE_BODY *goal = NULL;
    bool found = false, high = false;
    int contact = 0;

    if (order >= ORDER_ORBIT && (count == 0 || (order == ORDER_ORBIT && count == 1 && mod_space_read_number(args[0], -DEEP_RADIUS, DEEP_RADIUS, v))))
    {
        /* Around the planet that attracts it, or on it */
        goal = ship->primary;
    }
    else if (order == ORDER_GOTO && (count == 3 || (count == 1 && strchr(trimmed(args[0]), ' ') && !see_body(player, args[0]))))
    {
        /* A point of the system. It moves with the planet that is there */
        found = true;
    }
    else if (count > 0)
    {
        goal = see_goal(player, ship, args[0], &contact);
        found = true;
        args++;
        count--;
    }

    for (int i = 0; i < count; i++)
    {
        const int more = mod_space_read_numbers(args[i], -DEEP_RADIUS, DEEP_RADIUS, v + numbers, 3 - numbers);

        if (more < 0)
        {
            return "#-1 BAD NUMBER";
        }

        numbers += more;
    }

    if (ship->thrust[ENGINE_FORWARD] <= 0 || ship->turn_rate <= 0)
    {
        return "#-1 IT NEEDS A MAIN ENGINE AND A TURN RATE";
    }

    if (goal && (goal == ship || goal->system != ship->system))
    {
        return "#-1 IT CANNOT GO THERE";
    }

    if (order == ORDER_GOTO && !goal && found && numbers == 3)
    {
        VECTOR place = {0, 0, 0}, speed;

        goal = ship->primary;

        if (goal)
        {
            mod_space_far(goal, clock, &place, &speed);
        }

        ship->goal_point = mod_space_subtract((VECTOR){v[0], v[1], v[2]}, place);
        ship->goal_distance = 0;
    }
    else if (!goal)
    {
        return "#-1 NO SUCH BODY";
    }
    else if (order == ORDER_DOCK && (goal->sort > SORT_STATION || goal->dock_range <= 0))
    {
        return "#-1 IT HAS NO DOCK";
    }
    else if (order == ORDER_JUMP && (goal->sort != SORT_GATE || goal->exit <= 0))
    {
        return "#-1 IT IS NOT A GATE THAT GOES SOMEWHERE";
    }
    else if (order == ORDER_DOCK && goal->holder && !mod_space_in_reach(ship, goal))
    {
        return (goal->holder == ship->holder) ? "#-1 TOO FAR" : "#-1 IT IS ON THE GROUND OR DOCKED";
    }
    else if (order >= ORDER_ORBIT && goal->gravity <= 0)
    {
        return "#-1 IT IS NOT A PLANET";
    }
    else
    {
        const double air = (goal->air_density > 0) ? goal->air_height * AIR_LAYERS : 0;

        high = mod_space_is_heavy(goal);

        /* Without a distance: out of the air, and not far */
        const double usual = high ? fmax(air * 1.2, goal->radius * ((order == ORDER_ORBIT) ? 0.05 : 0.5)) : (order == ORDER_INTERCEPT) ? ship->radius : 100 + ship->radius;

        if ((numbers > 0 && order != ORDER_LAND && v[0] < 0) || (order == ORDER_LAND && (fabs(v[0]) > 90 || fabs(v[1]) > 360)))
        {
            return "#-1 BAD NUMBER";
        }

        ship->goal_point = (VECTOR){0, 0, 0};
        ship->goal_distance = goal->radius + ((order == ORDER_DOCK || order == ORDER_JUMP) ? ship->radius + goal->dock_range / 2 : (numbers > 0 && order != ORDER_LAND) ? v[0] : usual);
    }

    if (order == ORDER_LAND)
    {
        VECTOR place, speed;

        /* Without a place: under the ship, or on the side that it sees */
        mod_space_far(ship, clock, &place, &speed);

        VECTOR center;

        mod_space_far(goal, clock, &center, &speed);
        place = mod_space_to_ship(mod_space_direction(goal, clock), mod_space_subtract(place, center));

        const double latitude = v[0] * M_PI / 180, longitude = v[1] * M_PI / 180;

        ship->goal_site = (numbers >= 2) ? (VECTOR){cos(latitude) * cos(longitude), cos(latitude) * sin(longitude), sin(latitude)} : mod_space_scale(place, 1 / fmax(1e-3, mod_space_length(place)));
        ship->goal_distance = goal->radius * 1.5;
    }

    if (order != ORDER_MATCH && goal && !(order == ORDER_DOCK && goal->holder))
    {
        /* The autopilot flies straight: it cannot save fuel as a real rocket, that turns around the planet for hours */
        const SPACE_BODY *planet = (goal->gravity > 0) ? goal : goal->primary;
        VECTOR place, speed;

        mod_space_near(goal, clock, &place, &speed);

        const double distance = !planet ? INFINITY : (planet != goal) ? mod_space_length(place) : (order == ORDER_LAND) ? planet->radius : fmax(planet->radius, ship->goal_distance + mod_space_length(ship->goal_point));

        if (planet && ship->thrust[ENGINE_FORWARD] / mod_space_total_mass(ship) < 1.2 * planet->gravity / (distance * distance))
        {
            return "#-1 ITS ENGINE IS TOO WEAK FOR THIS PLANET";
        }
    }

    ship->goal = goal;
    ship->goal_id = 0;
    ship->goal_contact = contact;
    ship->order = order;
    ship->turning = false;
    ship->holding = ship->told = false;
    ship->safe = ship->epoch;
    ship->goal_until = mod_space_pilot_limit(ship);
    return NULL;
}

/** @brief sporder(): read the numbers of an order, and give it to the engines */
static const char *give_order(dbref player, SPACE_BODY *ship, const char *order, char *args[], int count)
{
    double v[4] = {0, 0, 0, -1};
    int numbers = 0;

    if (ship->sort != SORT_SHIP)
    {
        return "#-1 IT IS NOT A SHIP";
    }

    if (mod_space_is_docked(ship))
    {
        return "#-1 DOCKED";
    }

    for (int i = ORDER_GOTO; i < ORDER_COUNT; i++)
    {
        if (!strcasecmp(order, order_names[i]))
        {
            mod_space_settle(ship, ship->system->clock);
            return give_goal(player, ship, (SPACE_ORDER)i, args, count);
        }
    }

    if (!strcasecmp(order, "face"))
    {
        SPACE_BODY *goal = (count == 1) ? see_goal(player, ship, args[0], &numbers) : NULL;
        VECTOR from, to, speed;
        double heading = 0, pitch = 0;

        if (!goal || goal == ship || goal->system != ship->system)
        {
            return "#-1 NO SUCH BODY";
        }

        mod_space_far(ship, ship->system->clock, &from, &speed);
        mod_space_far(goal, ship->system->clock, &to, &speed);
        to = mod_space_subtract(to, from);
        heading = atan2(to.y, to.x) * 180 / M_PI;
        pitch = atan2(to.z, hypot(to.x, to.y)) * 180 / M_PI;
        v[0] = heading;
        v[1] = pitch;
        numbers = 2;
        order = "turn";
        count = 0;
    }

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

    /* With a good order, the pilot takes the controls back */
    const bool alone = ship->order >= ORDER_GOTO;

    if (ship->holder && (!strcasecmp(order, "turn") || !strcasecmp(order, "rotate") || !strcasecmp(order, "horizon") || !strcasecmp(order, "warp")))
    {
        return "#-1 ON THE GROUND";
    }

    mod_space_settle(ship, ship->system->clock);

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

        if (v[0] > 0 && ship->primary && mod_space_length(ship->position) <= ship->primary->radius * mod_space_config.warp_distance * 1.001)
        {
            return "#-1 TOO CLOSE TO A PLANET";
        }

        ship->order = (v[0] > 0) ? ORDER_WARP : ORDER_NONE;
        ship->wanted[0] = v[0];
    }
    else if (!strcasecmp(order, "turn") || !strcasecmp(order, "rotate") || !strcasecmp(order, "horizon"))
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

        if (!strcasecmp(order, "horizon"))
        {
            if (!ship->primary)
            {
                return "#-1 NO PLANET HERE";
            }

            ship->target = mod_space_upright(ship->position, v[0], v[1], v[2]);
        }
        else
        {
            ship->target = strcasecmp(order, "turn") ? mod_space_combine(ship->orientation, wanted) : wanted;
        }

        ship->order = alone ? ORDER_NONE : ship->order;
        ship->turning = true;
        ship->holding = false;
        return NULL;
    }
    else
    {
        return "#-1 NO SUCH ORDER";
    }

    ship->turning = ship->turning && !alone;
    ship->holding = ship->told = false;
    ship->safe = ship->epoch;
    return NULL;
}

/** @brief Put a body in a system, without any speed: far enough from what is in the middle */
static void place_body(SPACE_BODY *body, SPACE_SYSTEM *system)
{
    mod_space_attach(body, system, (VECTOR){system->center ? system->center->radius * 10 : 0, 0, 0}, (VECTOR){0, 0, 0});

    if (body->primary)
    {
        body->velocity.y = sqrt(body->primary->gravity / mod_space_length(body->position));
    }
}

/** @brief Create what has no object: a star, a planet, a nebula... The first one that attracts ships in a system
 * is its center. NULL if it works */
static const char *add_planet(SPACE_SORT sort, const char *name, char *place, SPACE_BODY **added)
{
    SPACE_SYSTEM *system = find_system(trimmed(place));

    if (!*name || strlen(name) >= SPACE_NAME_SIZE || plain_number(name) >= 0 || *name == '#' || strpbrk(name, "\r\n\033"))
    {
        return "#-1 BAD NAME";
    }

    for (const SPACE_BODY *body = mod_space_bodies; body; body = body->next)
    {
        if (body->sort > SORT_GATE && !strcasecmp(body_name(body), name))
        {
            return "#-1 NAME ALREADY USED";
        }
    }

    if (!system || system->id == DEEP_SPACE)
    {
        return "#-1 NO SUCH SYSTEM";
    }

    if (mod_space_count_bodies() >= mod_space_config.max_bodies)
    {
        return "#-1 TOO MANY BODIES";
    }

    settle_system(system);
    *added = mod_space_add_body(-1, system);
    (*added)->sort = sort;
    XSTRNCPY((*added)->name, name, SPACE_NAME_SIZE - 1);

    (*added)->mass = mod_space_sorts[sort].mass;
    (*added)->radius = mod_space_sorts[sort].radius;
    (*added)->hide = (sort == SORT_NEBULA) ? 0.9 : (sort == SORT_BELT) ? 0.5 : 0;
    (*added)->inner = (sort == SORT_BELT) ? (*added)->radius * 0.6 : 0;
    (*added)->height = (sort == SORT_BELT) ? (*added)->radius * 0.05 : 0;
    system->center = (system->center || !mod_space_is_heavy(*added)) ? system->center : *added;
    mod_space_prepare(system);

    /* The ships that were there now fall toward it */
    for (SPACE_BODY *body = mod_space_bodies; body && system->center == *added; body = body->next)
    {
        if (body->system == system && body->sort == SORT_SHIP && !body->holder)
        {
            VECTOR position, velocity;

            mod_space_far(body, system->clock, &position, &velocity);
            mod_space_attach(body, system, position, velocity);
        }
    }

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
    (*added)->mass = mod_space_sorts[sort].mass;
    (*added)->radius = mod_space_sorts[sort].radius;
    (*added)->land_speed = 10;
    (*added)->dock_range = (sort == SORT_GATE) ? 1000 : 0;
    place_body(*added, system);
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

/** @brief Can this player know this about a body that they see? Only a map is public: not the state of a station */
static bool can_read(dbref player, const SPACE_BODY *body, const char *what)
{
    static const char *const map[] = {"id", "name", "object", "sort", "system", "public", "transponder", "radius", "dockrange", "primary", "holder", "position", "x", "y", "z", "velocity", "relposition", "relvelocity", "speed", "orientation", "heading", "pitch", "roll", "altitude", "latitude", "longitude", "climb", "lowest", "highest", "period", "eccentricity", "inclination"};
    bool found = body->sort >= SORT_GATE || can_control(player, body);

    for (size_t i = 0; i < sizeof(map) / sizeof(map[0]) && !found; i++)
    {
        found = !strcasecmp(map[i], what);
    }

    return found;
}

/** @brief spget(\<body>, \<what>): something about a body that the player sees */
SPACE_FUNCTION(fun_spget)
{
    const SPACE_BODY *body = see_body(player, fargs[0]);

    if (!body)
    {
        XSAFELBSTR("#-1 NO SUCH BODY", buff, bufc);
    }
    else if (!can_read(player, body, trimmed(fargs[1])))
    {
        XSAFELBSTR("#-1 PERMISSION DENIED", buff, bufc);
    }
    else if (!write_property(body, trimmed(fargs[1]), buff, bufc))
    {
        XSAFELBSTR("#-1 NO SUCH PROPERTY", buff, bufc);
    }
}

/** @brief spset(\<body>, \<what>, \<value>): change it */
SPACE_FUNCTION(fun_spset)
{
    SPACE_BODY *body = function_body(player, fargs[0], buff, bufc);
    const char *error = body ? set_property(player, body, trimmed(fargs[1]), fargs[2]) : NULL;

    mod_space_follow();
    XSAFELBSTR(error ? error : "", buff, bufc);
}

/** @brief Tell an object that something docked to it, or left it */
static void tell_guest(const SPACE_BODY *holder, const SPACE_BODY *ship, bool docked)
{
    if (Good_obj(holder->object) && !Going(holder->object))
    {
        run_object_event(holder->object, NOTHING, "SPACE`GUEST", "%d\n%d", ship->id, docked);
    }
}

/** @brief sporder(..., undock[, \<number>]): leave, or send away the ship that has this number */
static const char *undock(dbref player __attribute__((unused)), SPACE_BODY *body, const char *guest)
{
    SPACE_BODY *ship = *guest ? mod_space_find_body(plain_number(guest)) : body, *holder = ship ? ship->holder : NULL;

    if (!holder || !mod_space_is_docked(ship) || (*guest && holder != body))
    {
        return "#-1 NOT DOCKED";
    }

    mod_space_undock(ship);
    tell_guest(holder, ship, false);

    if (Good_obj(ship->object) && !Going(ship->object))
    {
        run_object_event(ship->object, NOTHING, "SPACE`UNDOCK", "%d", holder->id);
    }

    return NULL;
}

/** @brief sporder(\<ship>, \<order>[, \<number>...]): use the engines */
SPACE_FUNCTION(fun_sporder)
{
    SPACE_BODY *body = NULL;

    if (fn_range_check(((FUN *)fargs[-1])->name, nfargs, 2, 6, buff, bufc) && (body = function_body(player, fargs[0], buff, bufc)) != NULL)
    {
        const char *order = trimmed(fargs[1]), *error = !strcasecmp(order, "undock") ? undock(player, body, (nfargs > 2) ? trimmed(fargs[2]) : "") : give_order(player, body, order, fargs + 2, nfargs - 2);

        XSAFELBSTR(error ? error : "", buff, bufc);
    }
}

/**
 * @brief spplan(\<ship>, \<order>[, \<number>...]): what an order would do
 *
 * The same calculation as the real flight, on a copy of the ship. So a plan
 * costs as much as this flight: each second has a limit.
 */
SPACE_FUNCTION(fun_spplan)
{
    static time_t second = 0;
    static int work = 0;
    SPACE_BODY *body = NULL;

    if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 2, 6, buff, bufc) || (body = function_body(player, fargs[0], buff, bufc)) == NULL)
    {
        return;
    }

    work = (second == mushstate.now) ? work : 0;
    second = mushstate.now;

    if (work > SECOND_STEPS - PLAN_STEPS)
    {
        XSAFELBSTR("#-1 TOO MANY PLANS: TRY AGAIN IN A SECOND", buff, bufc);
        return;
    }

    SPACE_BODY copy = *body;
    const char *error = give_order(player, &copy, trimmed(fargs[1]), fargs + 2, nfargs - 2);
    const int64_t start = copy.changed = copy.epoch;
    const double fuel = copy.fuel;
    int happened = 0, steps = 0;

    if (error)
    {
        XSAFELBSTR(error, buff, bufc);
        return;
    }

    if ((copy.order == ORDER_DOCK || copy.order == ORDER_JUMP) && mod_space_in_reach(&copy, copy.goal))
    {
        XSAFELBSTR("0 0 done", buff, bufc);
        return;
    }

    bool landed = false;

    for (int i = 0; i < 300 && steps < PLAN_STEPS && !(happened & ENDS) && (copy.order != ORDER_NONE || copy.turning); i++)
    {
        SPACE_REPORT report = {0};
        const double time = (copy.order >= ORDER_GOTO) ? fmax(5, mod_space_pilot_step(&copy) * 20) : (copy.order == ORDER_THRUST && copy.time_left >= 0) ? copy.time_left : 100;

        happened |= mod_space_advance(&copy, copy.epoch + (int64_t)(fmin(fmax(time, 0.01), 1e9) * SECOND), &report);
        steps += report.steps + 1;
        landed = landed || (nfargs > 1 && !strcasecmp(trimmed(fargs[1]), "land") && report.ground && report.ground == copy.goal && report.speed <= copy.land_speed);
    }

    work += steps;

    write_number((double)(((happened & ENDS) ? copy.changed : copy.epoch) - start) / SECOND, buff, bufc);
    XSAFELBCHR(' ', buff, bufc);
    write_number(fuel - copy.fuel, buff, bufc);
    XSAFELBSTR((happened & (HAPPENED_FUEL | HAPPENED_STUCK)) ? " impossible" : ((happened & HAPPENED_GROUND) && !landed) ? " ground" : (happened & ENDS) ? " done" : " long", buff, bufc);
}

/** @brief spcontacts(\<ship>): the numbers of what it detects, the strongest first */
SPACE_FUNCTION(fun_spcontacts)
{
    const SPACE_BODY *ship = function_body(player, fargs[0], buff, bufc);
    double last = INFINITY;
    int after = 0;
    bool first = true;

    while (ship)
    {
        const SPACE_CONTACT *best = NULL;

        for (int i = 0; i < ship->contact_count; i++)
        {
            const SPACE_CONTACT *next = &ship->contacts[i];
            const bool later = next->strength < last || (next->strength == last && next->number > after);

            if (!next->lost && later && (!best || next->strength > best->strength || (next->strength == best->strength && next->number < best->number)))
            {
                best = next;
            }
        }

        if (!best)
        {
            return;
        }

        last = best->strength;
        after = best->number;
        XSAFESPRINTF(buff, bufc, first ? "%d" : " %d", best->number);
        first = false;
    }
}

#define KNOWN_STRENGTH 10 /**< From this strength, a contact has a size and a sort */

/** @brief spcontact(\<ship>, \<number>, \<what>): something about what it detects */
SPACE_FUNCTION(fun_spcontact)
{
    const SPACE_BODY *ship = function_body(player, fargs[0], buff, bufc);
    char *number = trimmed(fargs[1]), *what = trimmed(fargs[2]);
    VECTOR from, place, speed, motion;

    if (!ship)
    {
        return;
    }

    number += (*number == 'c' || *number == 'C');

    const SPACE_CONTACT *contact = mod_space_find_contact(ship, plain_number(number));

    if (!contact || contact->body->system != ship->system)
    {
        XSAFELBSTR("#-1 NO SUCH CONTACT", buff, bufc);
        return;
    }

    const SPACE_BODY *body = contact->body;
    const int64_t clock = ship->system->clock;

    mod_space_far(ship, clock, &from, &speed);
    mod_space_far(body, clock, &place, &motion);
    place = mod_space_subtract(place, from);
    motion = mod_space_subtract(motion, speed);

    const VECTOR side = mod_space_to_ship(mod_space_direction(ship, clock), place);
    const double distance = mod_space_length(place);
    const struct
    {
        const char *name;
        double value;
    } values[] = {
        {"strength", contact->strength},
        {"distance", distance},
        {"heading", atan2(place.y, place.x) * 180 / M_PI},
        {"pitch", atan2(place.z, hypot(place.x, place.y)) * 180 / M_PI},
        {"speed", mod_space_length(motion)},
        {"closing", (distance > 0) ? -mod_space_dot(motion, place) / distance : 0},
    };

    for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); i++)
    {
        if (!strcasecmp(what, values[i].name))
        {
            write_number(values[i].value, buff, bufc);
            return;
        }
    }

    if (!strcasecmp(what, "bearing"))
    {
        write_numbers((const double[]){atan2(side.y, side.x) * 180 / M_PI, atan2(side.z, hypot(side.x, side.y)) * 180 / M_PI}, 2, buff, bufc);
    }
    else if (!strcasecmp(what, "position"))
    {
        write_vector(place, buff, bufc);
    }
    else if (!strcasecmp(what, "velocity"))
    {
        write_vector(motion, buff, bufc);
    }
    else if (!strcasecmp(what, "transponder"))
    {
        XSAFELBSTR(body->label, buff, bufc);
    }
    else if (!strcasecmp(what, "sort") || !strcasecmp(what, "radius"))
    {
        if (contact->strength < KNOWN_STRENGTH)
        {
            XSAFELBSTR("#-1 TOO WEAK", buff, bufc);
        }
        else if (!strcasecmp(what, "sort"))
        {
            XSAFELBSTR((body->missile > 0) ? "missile" : mod_space_sorts[body->sort].name, buff, bufc);
        }
        else
        {
            write_number(body->radius, buff, bufc);
        }
    }
    else
    {
        XSAFELBSTR("#-1 NO SUCH PROPERTY", buff, bufc);
    }
}

/* ---- Weapons ---- */

/** @brief Tell a ship what a shot did to it, and forget a missile that has no hull any more */
static void tell_hit(SPACE_BODY *body, const SPACE_HIT *hit, const SPACE_BODY *from)
{
    const dbref object = body->object;
    int number = 0;

    for (int i = 0; i < body->contact_count && from; i++)
    {
        number = (body->contacts[i].body == from && !body->contacts[i].lost) ? body->contacts[i].number : number;
    }

    if (!Good_obj(object) || Going(object))
    {
        return;
    }

    run_object_event(object, NOTHING, "SPACE`HIT", "%.0f\n%s\n%.0f\n%.0f\n%d", hit->energy, mod_space_sides[hit->side], hit->shield, hit->hull, number);

    for (int i = 0; i < hit->broken_count; i++)
    {
        const SPACE_DEVICE *device = &body->devices[hit->broken[i]];

        run_object_event(object, NOTHING, "SPACE`DAMAGE", "%s\n%.3f", device->name, device->health);
    }

    if (hit->destroyed)
    {
        run_object_event(object, NOTHING, "SPACE`DESTROYED", "%d", number);
    }
}

/** @brief The end of a missile: tell who sent it */
static void tell_missile(const SPACE_BODY *missile, const char *result, double hull)
{
    const SPACE_BODY *owner = mod_space_find_body(missile->missile_of);

    if (owner && Good_obj(owner->object) && !Going(owner->object))
    {
        run_object_event(owner->object, NOTHING, "SPACE`MISSILE", "%d\n%s\n%.0f", missile->id, result, hull);
    }
}

/** @brief A missile leaves the ship toward its goal. NULL if there is no place for it */
static SPACE_BODY *launch(SPACE_BODY *ship, const SPACE_DEVICE *weapon, SPACE_BODY *goal, VECTOR way)
{
    SPACE_SYSTEM *system = ship->system;
    const int64_t clock = system->clock;
    VECTOR place, speed;

    if (mod_space_count_bodies() >= mod_space_config.max_bodies)
    {
        return NULL;
    }

    SPACE_BODY *missile = mod_space_add_body(-1, system);

    mod_space_far(ship, clock, &place, &speed);
    missile->mass = 100;
    missile->radius = 1;
    missile->hull = 1;
    missile->signature = 0.1;
    missile->glow = 0.4;
    missile->turn_rate = 180;
    missile->missile = weapon->energy;
    missile->missile_of = ship->id;
    missile->thrust[ENGINE_FORWARD] = missile->mass * weapon->push;

    /* Outside of the ship, already in the right direction */
    mod_space_attach(missile, system, mod_space_add(place, mod_space_scale(way, ship->radius + missile->radius + 1)), mod_space_add(speed, mod_space_scale(way, 10)));
    missile->orientation = missile->target = mod_space_from_angles(atan2(way.y, way.x) * 180 / M_PI, atan2(way.z, hypot(way.x, way.y)) * 180 / M_PI, 0);
    missile->order = ORDER_INTERCEPT;
    missile->goal = goal;
    missile->goal_distance = goal->radius + missile->radius + 5;
    missile->goal_until = clock + (int64_t)(fmin(1e9, 30 + 4 * sqrt(2 * weapon->range / weapon->push)) * SECOND);
    return missile;
}

/** @brief spfire(\<ship>, \<weapon>, \<contact>): aim and shoot */
SPACE_FUNCTION(fun_spfire)
{
    SPACE_BODY *ship = function_body(player, fargs[0], buff, bufc);
    SPACE_DEVICE *weapon = ship ? mod_space_find_device(ship, trimmed(fargs[1])) : NULL;
    char *number = trimmed(fargs[2]);
    const SPACE_CONTACT *contact = NULL, *first = NULL;
    const char *error = NULL;
    VECTOR from, place, speed;
    double distance = 0;

    if (!ship)
    {
        return;
    }

    number += (*number == 'c' || *number == 'C');
    contact = mod_space_find_contact(ship, plain_number(number));

    if (!weapon || (weapon->sort != DEVICE_BEAM && weapon->sort != DEVICE_LAUNCHER))
    {
        error = "#-1 NO SUCH WEAPON";
    }
    else if (!contact || contact->body->system != ship->system)
    {
        error = "#-1 NO SUCH CONTACT";
    }
    else if (mod_space_is_wreck(ship) || weapon->health <= 0 || weapon->share <= 0)
    {
        error = "#-1 IT DOES NOT WORK";
    }
    else if (mod_space_is_docked(ship) || ship->order == ORDER_WARP)
    {
        error = "#-1 NOT WHILE DOCKED OR IN WARP";
    }
    else if (weapon->energy <= 0 || weapon->charge < 0.999)
    {
        error = "#-1 NOT CHARGED";
    }
    else if (weapon->sort == DEVICE_LAUNCHER && weapon->ammo < 1)
    {
        error = "#-1 NO MORE MISSILES";
    }

    if (error)
    {
        XSAFELBSTR(error, buff, bufc);
        return;
    }

    SPACE_BODY *goal = contact->body;
    const int64_t clock = ship->system->clock;

    mod_space_far(ship, clock, &from, &speed);
    mod_space_far(goal, clock, &place, &speed);
    place = mod_space_subtract(place, from);

    const VECTOR side = mod_space_to_ship(mod_space_direction(ship, clock), place);
    const double heading = weapon->heading * M_PI / 180, pitch = weapon->pitch * M_PI / 180, length = fmax(1e-3, mod_space_length(place));
    const VECTOR middle = {cos(heading) * cos(pitch), sin(heading) * cos(pitch), sin(pitch)};

    if (mod_space_dot(side, middle) / length < cos(weapon->angle * M_PI / 180) - 1e-9)
    {
        XSAFELBSTR("#-1 IT CANNOT AIM THERE", buff, bufc);
        return;
    }

    if (length - goal->radius > weapon->range)
    {
        XSAFELBSTR("#-1 TOO FAR", buff, bufc);
        return;
    }

    if (weapon->sort == DEVICE_LAUNCHER)
    {
        const SPACE_BODY *missile = launch(ship, weapon, goal, mod_space_scale(place, 1 / length));

        if (!missile)
        {
            XSAFELBSTR("#-1 TOO MANY BODIES", buff, bufc);
            return;
        }

        weapon->charge = 0;
        weapon->ammo--;
        XSAFESPRINTF(buff, bufc, "launched %d", missile->id);
        return;
    }

    weapon->charge = 0;

    /* A weak contact is hard to aim at: one chance in two at the limit of the sensors */
    if (mod_space_chance() > contact->strength / (contact->strength + 1) && contact->strength < 1000)
    {
        XSAFELBSTR("miss", buff, bufc);
        return;
    }

    const SPACE_BODY *planet = mod_space_line(ship, side, length, 0, &first, &distance);

    if (planet)
    {
        XSAFESPRINTF(buff, bufc, "blocked %d", planet->id);
        return;
    }

    /* Something can be in between: it gets the shot */
    if (first)
    {
        contact = first;
        goal = contact->body;
    }

    const double part = distance / fmax(1, weapon->range), energy = weapon->energy * weapon->health / (1 + part * part);
    SPACE_HIT hit;

    mod_space_settle(goal, clock);
    mod_space_hurt(goal, energy, mod_space_to_ship(mod_space_direction(goal, clock), mod_space_scale(place, -1)), &hit);
    XSAFESPRINTF(buff, bufc, "hit c%d %.0f", contact->number, hit.energy);
    tell_hit(goal, &hit, ship);

    if (goal->missile > 0)
    {
        tell_missile(goal, "shot", 0);
        mod_space_remove_body(goal);
    }
}

/** @brief spdamage(\<ship>, \<energy>[, \<heading>, \<pitch>]): the softcode hurts a ship: a shock, a fire, a mine... */
SPACE_FUNCTION(fun_spdamage)
{
    SPACE_BODY *ship = NULL;
    double v[3] = {0, 0, 0};
    SPACE_HIT hit;

    if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 2, 4, buff, bufc))
    {
        return;
    }

    if (!Space_Builder(player))
    {
        XSAFELBSTR("#-1 PERMISSION DENIED", buff, bufc);
        return;
    }

    if ((ship = function_body(player, fargs[0], buff, bufc)) == NULL)
    {
        return;
    }

    for (int i = 1; i < nfargs; i++)
    {
        if (ship->sort > SORT_STATION || !mod_space_read_number(fargs[i], (i == 1) ? 0 : -360, (i == 1) ? 1e29 : 360, &v[i - 1]))
        {
            XSAFELBSTR("#-1 BAD NUMBER", buff, bufc);
            return;
        }
    }

    const double heading = v[1] * M_PI / 180, pitch = v[2] * M_PI / 180;

    mod_space_settle(ship, ship->system->clock);
    mod_space_hurt(ship, v[0], (VECTOR){cos(heading) * cos(pitch), sin(heading) * cos(pitch), sin(pitch)}, &hit);
    XSAFESPRINTF(buff, bufc, "%s %.0f %.0f", mod_space_sides[hit.side], hit.shield, hit.hull);
    tell_hit(ship, &hit, NULL);
}

/** @brief sphail(\<ship>, \<contact>|all, \<text>): speak to those that the ship detects. Gives how many hear it */
SPACE_FUNCTION(fun_sphail)
{
    SPACE_BODY *ship = function_body(player, fargs[0], buff, bufc);
    char *number = trimmed(fargs[1]), *text = fargs[2];
    const bool all = !strcasecmp(number, "all");
    int heard = 0;
    bool sent = false;

    if (!ship)
    {
        return;
    }

    number += (*number == 'c' || *number == 'C');

    /* What the others hear comes in their queue: nobody can fill it */
    if (ship->hails >= MOST_HAILS)
    {
        XSAFELBSTR("#-1 TOO MANY MESSAGES", buff, bufc);
        return;
    }

    if (!all && !mod_space_find_contact(ship, plain_number(number)))
    {
        XSAFELBSTR("#-1 NO SUCH CONTACT", buff, bufc);
        return;
    }

    /* The values of an event are separated by the ends of lines */
    for (char *next = text; *next; next++)
    {
        *next = (*next == '\n' || *next == '\r') ? ' ' : *next;
    }

    for (int i = 0; i < ship->contact_count; i++)
    {
        const SPACE_CONTACT *contact = &ship->contacts[i];
        const SPACE_BODY *body = contact->body;
        int from = 0;

        if (contact->lost || (!all && contact->number != plain_number(number)) || !Good_obj(body->object) || Going(body->object))
        {
            continue;
        }

        for (int j = 0; j < body->contact_count; j++)
        {
            from = (body->contacts[j].body == ship && !body->contacts[j].lost) ? body->contacts[j].number : from;
        }

        sent = true;
        run_object_event(body->object, NOTHING, "SPACE`HAIL", "%d\n%s", from, text);
        heard++;
    }

    ship->hails += sent;
    XSAFESPRINTF(buff, bufc, "%d", heard);
}

/** @brief spline(\<ship>, \<heading>, \<pitch>, \<range>[, \<width>]): the first thing in this direction, from the front of the ship */
SPACE_FUNCTION(fun_spline)
{
    const SPACE_BODY *ship = NULL, *planet = NULL;
    const SPACE_CONTACT *contact = NULL;
    double v[4] = {0, 0, 0, 0}, distance = 0;

    if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 4, 5, buff, bufc) || (ship = function_body(player, fargs[0], buff, bufc)) == NULL)
    {
        return;
    }

    for (int i = 1; i < nfargs; i++)
    {
        const double low[] = {-3600, -90, 0, 0}, high[] = {3600, 90, 1e14, 45};

        if (!mod_space_read_number(fargs[i], low[i - 1], high[i - 1], &v[i - 1]))
        {
            XSAFELBSTR("#-1 BAD NUMBER", buff, bufc);
            return;
        }
    }

    const double heading = v[0] * M_PI / 180, pitch = v[1] * M_PI / 180;

    planet = mod_space_line(ship, (VECTOR){cos(heading) * cos(pitch), sin(heading) * cos(pitch), sin(pitch)}, v[2], v[3], &contact, &distance);

    if (contact || planet)
    {
        XSAFESPRINTF(buff, bufc, contact ? "c%d " : "%d ", contact ? contact->number : planet->id);
        write_number(distance, buff, bufc);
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
        if (body->system == system && can_see(player, body))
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
    SPACE_REMOVE,
    SPACE_MOVE,
    SPACE_SET,
    SPACE_ADD, /**< The last one: then the sort of body is added to it */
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
    static const char *const names[] = {"system", "primary", "altitude", "lowest", "highest", "period", "position", "velocity", "drift", "speed", "orientation", "order", "mass", "totalmass", "radius", "thrust", "turnrate", "power", "fuel", "fuelmax", "consumption", "assisted", "maxspeed", "maxwarp", "drag", "landspeed", "rotation", "airdensity", "airheight"};
    char *line = XMALLOC(LBUF_SIZE, "line");

    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "%s %d: %s (#%d)", mod_space_sorts[body->sort].name, body->id, body_name(body), body->object);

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

    if (key >= SPACE_ADD)
    {
        const SPACE_SORT sort = (SPACE_SORT)(key - SPACE_ADD);

        error = (sort <= SORT_GATE) ? add_body(player, sort, what, value, &body) : add_planet(sort, what, value, &body);
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, error ? "%s" : "%s is in space, with the number %d.%s", error ? error + 4 : body_name(body), error ? 0 : body->id, (error || sort <= SORT_GATE) ? "" : (body == body->system->center) ? " It is the center of the system." : mod_space_is_heavy(body) ? " It needs an orbit." : " It needs a position or an orbit.");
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

    case SPACE_REMOVE:
    case SPACE_MOVE:
        body = find_body(player, what);
        system = find_system(value);

        if (!body)
        {
            error = "#-1 NO SUCH BODY";
        }
        else if (!mod_space_is_alone(body) || (key == SPACE_MOVE && mod_space_is_heavy(body)))
        {
            error = (key == SPACE_REMOVE) ? "#-1 THERE ARE BODIES AROUND IT" : "#-1 IT CANNOT MOVE";
        }
        else if (key == SPACE_REMOVE)
        {
            settle_system(body->system);
            mod_space_remove_body(body);
        }
        else if (!system)
        {
            error = "#-1 NO SUCH SYSTEM";
        }
        else
        {
            body->orientation = body->target = mod_space_direction(body, body->system->clock);
            body->order = ORDER_NONE;
            place_body(body, system);
            wake(body);
        }

        break;

    case SPACE_SET:
        property = strchr(what, '/');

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

    mod_space_follow();

    /* The errors are those of the functions, without their number */
    notify(player, error ? error + 4 : "Done.");
}

/* ---- Time ---- */

/** @brief Its number, or 0: after a sphere, a ship can also leave the system in the same second */
static int id_of(const SPACE_BODY *body)
{
    return body ? body->id : 0;
}

/** @brief Tell the object of a ship what happened to it */
static void tell(const SPACE_BODY *body, int happened, SPACE_ORDER order, const SPACE_SYSTEM *before, const SPACE_REPORT *report)
{
    static const struct
    {
        int happened;
        const char *result;
    } results[] = {{HAPPENED_FUEL, "fuel"}, {HAPPENED_LIMIT, "limit"}, {HAPPENED_STUCK, "impossible"}, {HAPPENED_EDGE, "edge"}, {HAPPENED_FIELD, "planet"}, {HAPPENED_GROUND, "ground"}, {HAPPENED_DONE, "done"}};
    const dbref object = body->object;
    const char *result = NULL;

    if (!Good_obj(object) || Going(object))
    {
        return;
    }

    if (happened & HAPPENED_LIFTED)
    {
        run_object_event(object, NOTHING, "SPACE`LEAVE", "%d", id_of(body->primary));
    }

    if (happened & HAPPENED_TURNED)
    {
        run_object_event(object, NOTHING, "SPACE`DONE", "turn\ndone");
    }

    if (happened & HAPPENED_ARRIVED)
    {
        run_object_event(object, NOTHING, "SPACE`SYSTEM", "%d\n%d", body->system->id, before->id);
    }

    if ((happened & HAPPENED_SPHERE) && report->before != body->primary)
    {
        run_object_event(object, NOTHING, "SPACE`SPHERE", "%d\n%d", id_of(body->primary), id_of(report->before));
    }

    for (int i = 0; i < 2; i++)
    {
        /* Both can happen in a second when the time is fast: the last one is the present state */
        const bool entered = (i == 1) == body->in_air;

        if (happened & (entered ? HAPPENED_AIR : HAPPENED_NO_AIR))
        {
            run_object_event(object, NOTHING, "SPACE`AIR", "%d\n%d", entered ? 1 : 0, id_of(body->primary));
        }
    }

    if (happened & HAPPENED_GROUND)
    {
        run_object_event(object, NOTHING, (report->speed <= body->land_speed) ? "SPACE`LAND" : "SPACE`COLLISION", "%d\n%.3f\n%.0f", id_of(report->ground), report->speed, 0.5 * mod_space_total_mass(body) * report->speed * report->speed);
    }

    if (happened & HAPPENED_FUEL)
    {
        run_object_event(object, NOTHING, "SPACE`FUEL", "0");
    }

    for (size_t i = 0; i < sizeof(results) / sizeof(results[0]) && !result; i++)
    {
        result = (happened & results[i].happened) ? results[i].result : NULL;
    }

    if (order == ORDER_LAND && (happened & HAPPENED_GROUND) && report->ground == body->goal && report->speed <= body->land_speed)
    {
        result = "done";
    }

    if (result && order != ORDER_NONE)
    {
        run_object_event(object, NOTHING, "SPACE`DONE", "%s\n%s", order_names[order], result);
    }
}

/** @brief Tell an object that it touched another one, or that it will */
static void tell_shock(const SPACE_FLIGHT *flight)
{
    SPACE_BODY *body = flight->body;
    const int alert = flight->alert ? flight->alert->id : 0;

    if (Good_obj(body->object) && !Going(body->object))
    {
        if (flight->hit)
        {
            run_object_event(body->object, NOTHING, "SPACE`COLLISION", "%d\n%.3f\n%.0f", flight->hit->id, flight->hit_speed, flight->hit_energy);
        }

        if (alert && alert != body->alert)
        {
            run_object_event(body->object, NOTHING, "SPACE`ALERT", "%d\n%.1f\n%.3f", alert, flight->alert_time, flight->alert_speed);
        }
    }

    body->alert = alert;
}

/** @brief A ship is in a nebula or in a belt, or leaves it */
static void enter_region(SPACE_BODY *body, const SPACE_SYSTEM *before)
{
    const SPACE_BODY *region = (body->sort <= SORT_STATION) ? mod_space_region(body) : NULL;
    const int left = body->region;

    if (region && body->sort == SORT_SHIP && body->system == before)
    {
        mod_space_dust(body, region, (double)(before->clock - before->before) / SECOND);
    }

    body->region = id_of(region);

    if (body->region != left && Good_obj(body->object) && !Going(body->object))
    {
        run_object_event(body->object, NOTHING, "SPACE`REGION", "%d\n%d", body->region, left);
    }
}

/** @brief Tell a ship that something appears on its screens, or disappears */
static void tell_contact(const SPACE_BODY *ship, const SPACE_CONTACT *contact, const char *what)
{
    if (Good_obj(ship->object) && !Going(ship->object))
    {
        run_object_event(ship->object, NOTHING, "SPACE`CONTACT", "%d\n%s\n%.3g", contact->number, what, contact->strength);
    }
}

/** @brief A missile explodes, or is lost */
static void explode(SPACE_BODY *missile)
{
    SPACE_BODY *goal = missile->arrived_at ? mod_space_find_body(missile->arrived_at) : NULL;
    SPACE_HIT hit = {0};

    if (goal && goal->sort <= SORT_STATION)
    {
        mod_space_settle(goal, goal->system->clock);
        mod_space_hurt(goal, missile->missile, mod_space_to_ship(mod_space_direction(goal, goal->system->clock), missile->blast), &hit);
        tell_hit(goal, &hit, mod_space_find_body(missile->missile_of));
    }

    tell_missile(missile, goal ? "hit" : "miss", hit.hull);

    if (goal && goal->missile > 0)
    {
        /* Two missiles that meet */
        tell_missile(goal, "shot", 0);
        mod_space_remove_body(goal);
    }

    mod_space_remove_body(missile);
}

/** @brief Did a missile arrive during this second? It explodes at the end of it */
static void follow_missile(SPACE_FLIGHT *flight)
{
    SPACE_BODY *missile = flight->body;
    const SPACE_BODY *goal = flight->hit ? flight->hit : ((flight->happened & HAPPENED_DONE) && flight->order == ORDER_INTERCEPT) ? missile->goal : NULL;
    VECTOR from, place, speed;

    if (goal)
    {
        mod_space_far(&flight->before, missile->system->before, &from, &speed);
        mod_space_far(goal, missile->system->before, &place, &speed);
        missile->blast = mod_space_subtract(from, place);
    }

    if (goal || missile->order != ORDER_INTERCEPT || missile->system != flight->before.system)
    {
        missile->arrived = ORDER_INTERCEPT;
        missile->arrived_at = goal ? goal->id : 0;
    }
}

/** @brief A ship is at its station or its gate: ask the lock of this one, then dock or jump */
static void arrive(SPACE_BODY *ship)
{
    const SPACE_ORDER order = ship->arrived;
    const int id = ship->id, at = ship->arrived_at;
    SPACE_BODY *goal = mod_space_find_body(at);
    const dbref object = ship->object;
    const char *result = "impossible";
    bool passes = false;

    ship->arrived = ORDER_NONE;

    if (!goal || !Good_obj(object) || Going(object))
    {
        return;
    }

    passes = !Good_obj(goal->object) || could_doit(object, goal->object, (order == ORDER_DOCK) ? A_LENTER : A_LUSE);

    /* The lock can have moved or removed them */
    ship = mod_space_find_body(id);
    goal = mod_space_find_body(at);

    if (!ship || ship->object != object)
    {
        return;
    }

    if (!passes)
    {
        result = "refused";
    }
    else if (goal && order == ORDER_DOCK && goal->sort <= SORT_STATION && mod_space_dock(ship, goal))
    {
        result = "done";
        run_object_event(object, NOTHING, "SPACE`DOCK", "%d", goal->id);
        tell_guest(goal, ship, true);
    }
    else if (goal && order == ORDER_JUMP && goal->system == ship->system && !ship->holder)
    {
        const SPACE_BODY *out = mod_space_find_body((int)goal->exit);
        const SPACE_SYSTEM *before = ship->system;

        if (out && out->sort == SORT_GATE)
        {
            result = "done";
            mod_space_jump(ship, goal, out);
            run_object_event(object, NOTHING, "SPACE`JUMP", "%d\n%d", out->id, goal->id);

            if (ship->system != before)
            {
                run_object_event(object, NOTHING, "SPACE`SYSTEM", "%d\n%d", ship->system->id, before->id);
            }
        }
    }

    run_object_event(object, NOTHING, "SPACE`DONE", "%s\n%s", order_names[order], result);
}

/**
 * @brief Let the time pass in every system
 *
 * @param elapsed Real time, in microseconds
 */
static void pass_time(int64_t elapsed)
{
    const int most = mod_space_count_bodies();
    SPACE_FLIGHT *flights = XCALLOC(most + 1, sizeof(SPACE_FLIGHT), "flights");
    int count = 0;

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
        if (body->system->clock == body->system->before || mod_space_is_heavy(body))
        {
            continue;
        }

        SPACE_FLIGHT *flight = &flights[count++];
        const bool contact = body->order == ORDER_DOCK || body->order == ORDER_JUMP;

        flight->body = body;
        flight->order = body->order;

        mod_space_run_devices(body, (double)(body->system->clock - body->system->before) / SECOND);

        flight->before = *body;

        if (flight->order == ORDER_WARP && body->order == ORDER_NONE)
        {
            flight->happened = HAPPENED_STUCK;
        }

        if (contact && body->goal && mod_space_in_reach(body, body->goal))
        {
            mod_space_settle(body, body->system->clock);
            flight->happened = HAPPENED_DONE;
        }
        else if (body->sort == SORT_SHIP)
        {
            flight->happened |= mod_space_advance(body, body->system->clock, &flight->report);
        }
    }

    mod_space_find_shocks(flights, count);

    for (int i = 0; i < count; i++)
    {
        SPACE_FLIGHT *flight = &flights[i];
        SPACE_BODY *body = flight->body;
        const SPACE_SYSTEM *system = body->system;

        if ((flight->order == ORDER_DOCK || flight->order == ORDER_JUMP) && (flight->happened & HAPPENED_DONE) && body->goal)
        {
            /* The locks can run softcode, that can change anything: wait until nothing here is used any more */
            flight->happened &= ~HAPPENED_DONE;
            body->order = ORDER_NONE;
            body->arrived = flight->order;
            body->arrived_at = body->goal->id;
        }

        flight->happened |= mod_space_cross(body);

        if (body->missile > 0)
        {
            follow_missile(flight);
        }

        enter_region(body, system);

        if (flight->happened)
        {
            tell(body, flight->happened, flight->order, system, &flight->report);
        }

        tell_shock(flight);
    }

    XFREE(flights);
    mod_space_follow();
    mod_space_detect(tell_contact);

    for (SPACE_BODY *body = mod_space_bodies, *next = NULL; body; body = next)
    {
        next = body->next;

        if (body->arrived)
        {
            (body->missile > 0) ? explode(body) : arrive(body);
            next = mod_space_bodies;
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

    for (SPACE_BODY *body = mod_space_bodies; body; body = body->next)
    {
        body->hails = 0;
    }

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

    if (body && mod_space_is_heavy(body))
    {
        /* The planet stays, with its name */
        XSTRNCPY(body->name, *body->name ? body->name : Name(obj), SPACE_NAME_SIZE - 1);
        body->object = NOTHING;
    }
    else if (body)
    {
        settle_system(body->system);
        mod_space_remove_body(body);
    }
}

static NAMETAB space_switches[] = {
    {(char *)"asteroid", 1, CA_PUBLIC, SPACE_ADD + SORT_ASTEROID},
    {(char *)"belt", 2, CA_PUBLIC, SPACE_ADD + SORT_BELT},
    {(char *)"blackhole", 2, CA_PUBLIC, SPACE_ADD + SORT_BLACK_HOLE},
    {(char *)"comet", 1, CA_PUBLIC, SPACE_ADD + SORT_COMET},
    {(char *)"delete", 1, CA_PUBLIC, SPACE_DELETE},
    {(char *)"factor", 1, CA_PUBLIC, SPACE_FACTOR},
    {(char *)"gate", 1, CA_PUBLIC, SPACE_ADD + SORT_GATE},
    {(char *)"moon", 3, CA_PUBLIC, SPACE_ADD + SORT_MOON},
    {(char *)"move", 3, CA_PUBLIC, SPACE_MOVE},
    {(char *)"nebula", 3, CA_PUBLIC, SPACE_ADD + SORT_NEBULA},
    {(char *)"new", 3, CA_PUBLIC, SPACE_NEW},
    {(char *)"pause", 2, CA_PUBLIC, SPACE_PAUSE},
    {(char *)"place", 4, CA_PUBLIC, SPACE_PLACE},
    {(char *)"planet", 4, CA_PUBLIC, SPACE_ADD + SORT_PLANET},
    {(char *)"remove", 3, CA_PUBLIC, SPACE_REMOVE},
    {(char *)"resume", 3, CA_PUBLIC, SPACE_RESUME},
    {(char *)"set", 2, CA_PUBLIC, SPACE_SET},
    {(char *)"ship", 2, CA_PUBLIC, SPACE_ADD + SORT_SHIP},
    {(char *)"star", 4, CA_PUBLIC, SPACE_ADD + SORT_STAR},
    {(char *)"station", 5, CA_PUBLIC, SPACE_ADD + SORT_STATION},
    {NULL, 0, 0, 0}};

static CMDENT mod_space_cmdtable[] = {
    {(char *)"@space", space_switches, CA_NO_SLAVE | CA_NO_GUEST, 0, CS_TWO_ARG | CS_INTERP, NULL, NULL, NULL, {.two_args = do_space}},
    {(char *)NULL, NULL, 0, 0, 0, NULL, NULL, NULL, {NULL}}};

static FUN mod_space_functable[] = {
    {"SPCONTACT", fun_spcontact, 3, 0, CA_NO_SLAVE | CA_NO_GUEST, NULL},
    {"SPCONTACTS", fun_spcontacts, 1, 0, CA_NO_SLAVE | CA_NO_GUEST, NULL},
    {"SPDAMAGE", fun_spdamage, 0, FN_VARARGS | FN_DBFX, CA_NO_SLAVE | CA_NO_GUEST, NULL},
    {"SPFIRE", fun_spfire, 3, FN_DBFX, CA_NO_SLAVE | CA_NO_GUEST, NULL},
    {"SPGET", fun_spget, 2, 0, CA_PUBLIC, NULL},
    {"SPHAIL", fun_sphail, 3, FN_DBFX, CA_NO_SLAVE | CA_NO_GUEST, NULL},
    {"SPLIST", fun_splist, 0, FN_VARARGS, CA_PUBLIC, NULL},
    {"SPORDER", fun_sporder, 0, FN_VARARGS | FN_DBFX, CA_NO_SLAVE | CA_NO_GUEST, NULL},
    {"SPLINE", fun_spline, 0, FN_VARARGS, CA_NO_SLAVE | CA_NO_GUEST, NULL},
    {"SPPLAN", fun_spplan, 0, FN_VARARGS, CA_NO_SLAVE | CA_NO_GUEST, NULL},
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
    mod_space_config.warp_distance = 3;
    mod_space_config.warp_scale = WARP_NEW;
    register_powers("space", mod_space_powers);
    register_commands(mod_space_cmdtable);
    register_functions(mod_space_functable);
    mod_space_add_system(DEEP_SPACE, "Deep space");
}

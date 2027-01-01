/**
 * @file space_data.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Space engine: the systems, the bodies and their file
 * @ingroup modules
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

#include "space.h"

#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <string.h>

MODULE_FUNCTIONS(space);

#define DEVICE_NUMBERS 21 /**< For a device, in the file */
#define FILE_FORMAT 1 /**< Number of the format of the file */

SPACE_SYSTEM *mod_space_systems = NULL;
SPACE_BODY *mod_space_bodies = NULL;
SPACE_BODY *mod_space_places = NULL;

/* The Sun, the Earth, the Moon, Ceres, the comet of Halley, and a star of ten Suns that fell on itself */
const SPACE_SORT_DATA mod_space_sorts[] = {
    {"ship", 1000, 1},
    {"station", 1e6, 100},
    {"gate", 1e6, 100},
    {"nebula", 1, 1e12},
    {"belt", 1, 5e11},
    {"star", 1.989e30, 6.957e8},
    {"planet", 5.972e24, 6.371e6},
    {"moon", 7.342e22, 1.7374e6},
    {"asteroid", 9.384e20, 4.73e5},
    {"comet", 2.2e14, 5.5e3},
    {"blackhole", 1.989e31, 2.954e4}};

/* ---- Lists ---- */

/** @brief The system that has this number, or NULL */
SPACE_SYSTEM *mod_space_find_system(int id)
{
    SPACE_SYSTEM *system = mod_space_systems;

    while (system && system->id != id)
    {
        system = system->next;
    }

    return system;
}

/** @brief A new system, at the end of the list. With an id of -1, it takes the first free number */
SPACE_SYSTEM *mod_space_add_system(int id, const char *name)
{
    SPACE_SYSTEM *system = XCALLOC(1, sizeof(SPACE_SYSTEM), "space system"), **end = &mod_space_systems;

    for (int next = 0; id < 0; next++)
    {
        id = mod_space_find_system(next) ? -1 : next;
    }

    system->id = id;
    system->factor = 1;
    XSTRNCPY(system->name, name, SPACE_NAME_SIZE - 1);

    while (*end)
    {
        end = &(*end)->next;
    }

    *end = system;
    return system;
}

/** @brief How many systems, with the space between them */
int mod_space_count_systems(void)
{
    int count = 0;

    for (SPACE_SYSTEM *system = mod_space_systems; system; system = system->next)
    {
        count++;
    }

    return count;
}

/** @brief The body that has this number, or NULL */
SPACE_BODY *mod_space_find_body(int id)
{
    SPACE_BODY *body = mod_space_bodies;

    while (body && body->id != id)
    {
        body = body->next;
    }

    return body;
}

/** @brief The body of an object of the game, or NULL */
SPACE_BODY *mod_space_find_object(int object)
{
    SPACE_BODY *body = mod_space_bodies;

    while (body && (body->object != object || object == NOTHING))
    {
        body = body->next;
    }

    return body;
}

/** @brief How many bodies */
int mod_space_count_bodies(void)
{
    int count = 0;

    for (SPACE_BODY *body = mod_space_bodies; body; body = body->next)
    {
        count++;
    }

    return count;
}

/** @brief A new body, stopped at the origin. With an id of -1, it takes the number after the highest one */
SPACE_BODY *mod_space_add_body(int id, SPACE_SYSTEM *system)
{
    SPACE_BODY *body = XCALLOC(1, sizeof(SPACE_BODY), "space body"), **end = &mod_space_bodies;
    int highest = 0;

    while (*end)
    {
        highest = ((*end)->id > highest) ? (*end)->id : highest;
        end = &(*end)->next;
    }

    body->id = (id < 0) ? highest + 1 : id;
    body->object = NOTHING;
    body->system = system;
    body->mass = 1000;
    body->radius = 1;
    body->power = 1;
    body->signature = 1;

    for (int i = 0; i < DEVICE_COUNT; i++)
    {
        body->work[i] = 1;
    }

    body->epoch = system->clock;
    body->orientation = body->target = (QUATERNION){1, 0, 0, 0};
    body->time_left = -1;
    *end = body;
    return body;
}

/** @brief Take a body out of space, and free it. Nothing but ships can be around it: see mod_space_is_alone() */
void mod_space_remove_body(SPACE_BODY *body)
{
    SPACE_SYSTEM *system = body->system;

    /* The ships that it attracts or holds go on without it */
    for (SPACE_BODY *other = mod_space_bodies; other; other = other->next)
    {
        if (other != body && (other->holder == body || (other->primary == body && !mod_space_is_docked(other))))
        {
            VECTOR position, velocity;

            mod_space_settle(other, system->clock);
            mod_space_far(other, system->clock, &position, &velocity);
            other->orientation = other->target = mod_space_direction(other, system->clock);
            other->holder = NULL;
            other->primary = NULL;
            other->position = position;
            other->velocity = velocity;
            other->primary_id = -1;
        }
    }

    for (SPACE_BODY *other = mod_space_bodies; other; other = other->next)
    {
        /* Its number can be given to another one */
        other->missile_of = (other->missile_of == body->id) ? 0 : other->missile_of;
        other->exit = (other->exit == body->id) ? 0 : other->exit;

        if (other->goal == body)
        {
            /* The autopilot stops, and says so */
            other->goal = NULL;
            other->goal_id = -1;
        }
    }

    system->center = (system->center == body) ? NULL : system->center;

    for (SPACE_BODY **link = &mod_space_bodies; *link; link = &(*link)->next)
    {
        if (*link == body)
        {
            *link = body->next;
            mod_space_forget(body);
            XFREE(body->contacts);
            XFREE(body->devices);
            XFREE(body);
            break;
        }
    }

    mod_space_prepare(system);

    for (SPACE_BODY *other = mod_space_bodies; other; other = other->next)
    {
        if (other->primary_id == -1)
        {
            other->primary_id = 0;
            mod_space_attach(other, system, other->position, other->velocity);
        }
    }

    mod_space_follow();
}

/** @brief Is there nothing around this body, except ships? */
bool mod_space_is_alone(const SPACE_BODY *body)
{
    for (const SPACE_BODY *other = mod_space_bodies; other; other = other->next)
    {
        if (other != body && other->sort != SORT_SHIP && (other->primary == body || other->holder == body))
        {
            return false;
        }
    }

    return true;
}

/** @brief It must be empty */
void mod_space_remove_system(SPACE_SYSTEM *system)
{
    for (SPACE_SYSTEM **link = &mod_space_systems; *link; link = &(*link)->next)
    {
        if (*link == system)
        {
            *link = system->next;
            XFREE(system);
            return;
        }
    }
}

/* ---- Numbers ---- */

/**
 * @brief Read some numbers separated by spaces
 *
 * @param text   Text
 * @param low    Lowest value
 * @param high   Highest one
 * @param values Results
 * @param count  Most numbers to read
 * @return How many, or -1 if the text has something else, too many, or one out of the limits
 */
int mod_space_read_numbers(const char *text, double low, double high, double *values, int count)
{
    int found = 0;

    while (*(text += strspn(text, " ")))
    {
        char *end = NULL;

        /* Not "inf", "nan", nor base 16 */
        if (found == count || text[strspn(text, "+-0123456789.eE")] == 'x' || strspn(text, "+-0123456789.eE") == 0)
        {
            return -1;
        }

        errno = 0;
        const double value = strtod(text, &end);

        if (end == text || (*end && *end != ' ') || !isfinite(value) || value < low || value > high)
        {
            return -1;
        }

        values[found++] = value;
        text = end;
    }

    return found;
}

/** @brief Read one number, and nothing else, within limits */
bool mod_space_read_number(const char *text, double low, double high, double *value)
{
    return mod_space_read_numbers(text, low, high, value, 1) == 1;
}

/* ---- File ---- */

/** @brief Write some numbers with all their digits */
static void write_numbers(FILE *f, const char *name, const double *values, int count)
{
    fputs(name, f);

    for (int i = 0; i < count; i++)
    {
        fprintf(f, " %.17g", values[i]);
    }

    fputc('\n', f);
}

/** @brief Write everything: called by the server */
void mod_space_dump_database(FILE *f)
{
    fprintf(f, "space %d\n", FILE_FORMAT);

    for (const SPACE_SYSTEM *system = mod_space_systems; system; system = system->next)
    {
        fprintf(f, "system %d\nname %s\nclock %lld\n", system->id, system->name, (long long)system->clock);
        write_numbers(f, "factor", &system->factor, 1);
        fprintf(f, "stopped %d\nplaced %d\n", system->stopped, system->placed);
        write_numbers(f, "place", (const double[]){system->place.x, system->place.y, system->place.z}, 3);
        fputs("end\n", f);
    }

    for (const SPACE_BODY *body = mod_space_bodies; body; body = body->next)
    {
        const QUATERNION o = body->orientation, t = body->target;

        fprintf(f, "body %d\nobject %d\nin %d\nsort %s\nname %s\nepoch %lld\n", body->id, body->object, body->system->id, mod_space_sorts[body->sort].name, body->name, (long long)body->epoch);
        write_numbers(f, "mass", &body->mass, 1);
        write_numbers(f, "radius", &body->radius, 1);
        write_numbers(f, "thrust", body->thrust, ENGINE_COUNT);
        write_numbers(f, "turnrate", &body->turn_rate, 1);
        write_numbers(f, "fuel", &body->fuel, 1);
        write_numbers(f, "fuelmax", &body->fuel_max, 1);
        write_numbers(f, "consumption", &body->consumption, 1);
        write_numbers(f, "maxspeed", &body->max_speed, 1);
        write_numbers(f, "maxwarp", &body->max_warp, 1);
        write_numbers(f, "power", &body->power, 1);
        write_numbers(f, "rotation", &body->rotation, 1);
        write_numbers(f, "airdensity", &body->air_density, 1);
        write_numbers(f, "airheight", &body->air_height, 1);
        write_numbers(f, "drag", &body->drag, 1);
        write_numbers(f, "landspeed", &body->land_speed, 1);
        write_numbers(f, "dockrange", &body->dock_range, 1);
        write_numbers(f, "exit", &body->exit, 1);
        write_numbers(f, "public", &body->public, 1);
        write_numbers(f, "sensors", &body->sensors, 1);
        write_numbers(f, "signature", &body->signature, 1);
        write_numbers(f, "glow", &body->glow, 1);
        write_numbers(f, "hull", &body->hull, 1);
        write_numbers(f, "damage", &body->damage, 1);
        write_numbers(f, "missile", &body->missile, 1);
        fprintf(f, "missileof %d\n", body->missile_of);

        for (int i = 0; i < body->device_count; i++)
        {
            const SPACE_DEVICE *d = &body->devices[i];
            const double numbers[DEVICE_NUMBERS] = {d->sort, d->health, d->demand, d->share, d->output, d->capacity, d->charge, d->sides[0], d->sides[1], d->sides[2], d->sides[3], d->sides[4], d->sides[5], d->energy, d->range, d->heading, d->pitch, d->angle, d->ammo, d->push, d->side};

            fprintf(f, "device %s", d->name);
            write_numbers(f, "", numbers, DEVICE_NUMBERS);
        }

        write_numbers(f, "hide", &body->hide, 1);
        write_numbers(f, "dust", &body->dust, 1);
        write_numbers(f, "inner", &body->inner, 1);
        write_numbers(f, "height", &body->height, 1);
        fprintf(f, "label %s\nregion %d\ngoalcontact %d\nlastcontact %d\n", body->label, body->region, body->goal_contact, body->last_contact);

        for (int i = 0; i < body->contact_count; i++)
        {
            fprintf(f, "contact %d %d %d %d\n", body->contacts[i].number, body->contacts[i].body->id, body->contacts[i].level, body->contacts[i].lost);
        }

        write_numbers(f, "warntime", &body->warn_time, 1);
        fprintf(f, "around %d\nholder %d\ncenter %d\n", body->primary ? body->primary->id : 0, body->holder ? body->holder->id : 0, body->system->center == body);
        write_numbers(f, "goaldistance", &body->goal_distance, 1);
        write_numbers(f, "goalpoint", (const double[]){body->goal_point.x, body->goal_point.y, body->goal_point.z}, 3);
        write_numbers(f, "goalsite", (const double[]){body->goal_site.x, body->goal_site.y, body->goal_site.z}, 3);
        write_numbers(f, "position", (const double[]){body->position.x, body->position.y, body->position.z}, 3);
        write_numbers(f, "velocity", (const double[]){body->velocity.x, body->velocity.y, body->velocity.z}, 3);
        write_numbers(f, "orientation", (const double[]){o.w, o.x, o.y, o.z}, 4);
        write_numbers(f, "target", (const double[]){t.w, t.x, t.y, t.z}, 4);
        write_numbers(f, "wanted", body->wanted, 3);
        write_numbers(f, "timeleft", &body->time_left, 1);
        fprintf(f, "goal %d\nuntil %lld\nstate %d %d %d %d %d %d\nend\n", body->goal ? body->goal->id : 0, (long long)body->goal_until, (int)body->order, body->assisted, body->turning, body->holding, body->told, body->in_air);
    }
}

/** @brief One line of a body. A name that is not known is ignored */
static bool read_body_line(SPACE_BODY *body, const char *name, const char *value)
{
    double v[ENGINE_COUNT] = {0};
    const struct
    {
        const char *name;
        double *values, low, high;
        int count;
    } numbers[] = {
        {"mass", &body->mass, 1e-6, 1e40, 1},
        {"radius", &body->radius, 1e-6, 1e13, 1},
        {"thrust", body->thrust, 0, 1e30, ENGINE_COUNT},
        {"turnrate", &body->turn_rate, 0, 3600, 1},
        {"fuel", &body->fuel, 0, 1e30, 1},
        {"fuelmax", &body->fuel_max, 0, 1e30, 1},
        {"consumption", &body->consumption, 0, 1e6, 1},
        {"maxspeed", &body->max_speed, 0, LIGHT_SPEED, 1},
        {"maxwarp", &body->max_warp, 0, 100, 1},
        {"power", &body->power, 0, 1, 1},
        {"wanted", body->wanted, -LIGHT_SPEED, LIGHT_SPEED, 3},
        {"timeleft", &body->time_left, -1, 1e12, 1},
        {"goaldistance", &body->goal_distance, 0, 1e21, 1},
        {"rotation", &body->rotation, -1e12, 1e12, 1},
        {"airdensity", &body->air_density, 0, 1e6, 1},
        {"airheight", &body->air_height, 0, 1e9, 1},
        {"drag", &body->drag, 0, 1e12, 1},
        {"landspeed", &body->land_speed, 0, LIGHT_SPEED, 1},
        {"dockrange", &body->dock_range, 0, 1e9, 1},
        {"exit", &body->exit, 0, INT32_MAX, 1},
        {"public", &body->public, 0, 1, 1},
        {"sensors", &body->sensors, 0, 1e21, 1},
        {"signature", &body->signature, 0, 1e30, 1},
        {"glow", &body->glow, 0, 1e30, 1},
        {"hull", &body->hull, 0, 1e30, 1},
        {"damage", &body->damage, 0, 1e30, 1},
        {"missile", &body->missile, 0, 1e30, 1},
        {"hide", &body->hide, 0, 1, 1},
        {"dust", &body->dust, 0, 1e6, 1},
        {"inner", &body->inner, 0, 1e14, 1},
        {"height", &body->height, 0, 1e14, 1},
        {"warntime", &body->warn_time, 0, 1e6, 1},
    };

    for (size_t i = 0; i < sizeof(numbers) / sizeof(numbers[0]); i++)
    {
        if (!strcmp(name, numbers[i].name))
        {
            if (mod_space_read_numbers(value, numbers[i].low, numbers[i].high, v, numbers[i].count) != numbers[i].count)
            {
                return false;
            }

            XMEMCPY(numbers[i].values, v, numbers[i].count * sizeof(double));
            return true;
        }
    }

    if (!strcmp(name, "object"))
    {
        body->object = atoi(value);
    }
    else if (!strcmp(name, "name"))
    {
        XSTRNCPY(body->name, value, SPACE_NAME_SIZE - 1);
    }
    else if (!strcmp(name, "label"))
    {
        XSTRNCPY(body->label, value, SPACE_NAME_SIZE - 1);
    }
    else if (!strcmp(name, "region") || !strcmp(name, "goalcontact") || !strcmp(name, "lastcontact") || !strcmp(name, "missileof"))
    {
        *((*name == 'r') ? &body->region : (*name == 'm') ? &body->missile_of : (*name == 'g') ? &body->goal_contact : &body->last_contact) = atoi(value);
    }
    else if (!strcmp(name, "device"))
    {
        char label[DEVICE_NAME_SIZE] = "";
        const size_t size = strcspn(value, " ");
        double n[DEVICE_NUMBERS] = {0};

        if (size == 0 || size >= DEVICE_NAME_SIZE || mod_space_read_numbers(value + size, -1e30, 1e30, n, DEVICE_NUMBERS) != DEVICE_NUMBERS || n[0] < 0 || n[0] >= DEVICE_COUNT)
        {
            return false;
        }

        XMEMCPY(label, value, size);

        SPACE_DEVICE *d = mod_space_find_device(body, label) ? NULL : mod_space_add_device(body, label, (SPACE_DEVICE_SORT)n[0]);

        if (!d)
        {
            return false;
        }

        for (int i = 1; i < DEVICE_NUMBERS; i++)
        {
            /* Only the direction and the side can be negative */
            n[i] = (i == 15 || i == 16 || i == 20) ? n[i] : fmax(0, n[i]);
        }

        d->health = fmin(1, n[1]);
        d->demand = n[2];
        d->share = n[3];
        d->output = n[4];
        d->capacity = n[5];
        d->charge = fmin(n[6], (d->sort == DEVICE_BATTERY) ? d->capacity : 1);

        for (int i = 0; i < ENGINE_COUNT; i++)
        {
            d->sides[i] = fmin(n[7 + i], d->capacity);
        }

        d->energy = n[13];
        d->range = n[14];
        d->heading = n[15];
        d->pitch = n[16];
        d->angle = n[17];
        d->ammo = n[18];
        d->push = n[19];
        d->side = fmax(-1, fmin(ENGINE_COUNT - 1, n[20]));
        d->level = d->health;
        mod_space_use_devices(body);
    }
    else if (!strcmp(name, "contact"))
    {
        SPACE_CONTACT *contact = NULL;

        /* The other body can be on a later line of the file: keep its number until the end */
        if (mod_space_read_numbers(value, 0, INT32_MAX, v, 4) != 4 || v[0] < 1 || (contact = mod_space_add_contact(body, NULL, (int)v[0])) == NULL)
        {
            return false;
        }

        contact->strength = v[1];
        contact->level = (int)v[2];
        contact->lost = (int)v[3];
    }
    else if (!strcmp(name, "sort"))
    {
        for (int i = 0; i < SORT_COUNT; i++)
        {
            body->sort = strcmp(value, mod_space_sorts[i].name) ? body->sort : (SPACE_SORT)i;
        }
    }
    else if (!strcmp(name, "epoch"))
    {
        body->epoch = strtoll(value, NULL, 10);
    }
    else if (!strcmp(name, "around"))
    {
        body->primary_id = atoi(value);
    }
    else if (!strcmp(name, "holder"))
    {
        body->holder_id = atoi(value);
    }
    else if (!strcmp(name, "center"))
    {
        /* The system is on a line before this one */
        body->system->center = (atoi(value) && !body->system->center) ? body : body->system->center;
    }
    else if (!strcmp(name, "in"))
    {
        SPACE_SYSTEM *system = mod_space_find_system(atoi(value));

        body->system = system ? system : body->system;
        return system != NULL;
    }
    else if (!strcmp(name, "until"))
    {
        body->goal_until = strtoll(value, NULL, 10);
    }
    else if (!strcmp(name, "goal"))
    {
        body->goal_id = atoi(value);
    }
    else if (!strcmp(name, "position") || !strcmp(name, "velocity") || !strcmp(name, "goalpoint") || !strcmp(name, "goalsite"))
    {
        if (mod_space_read_numbers(value, -DEEP_RADIUS, DEEP_RADIUS, v, 3) != 3)
        {
            return false;
        }

        *(!strcmp(name, "goalpoint") ? &body->goal_point : !strcmp(name, "goalsite") ? &body->goal_site : (*name == 'p') ? &body->position : &body->velocity) = (VECTOR){v[0], v[1], v[2]};
    }
    else if (!strcmp(name, "orientation") || !strcmp(name, "target"))
    {
        if (mod_space_read_numbers(value, -1.001, 1.001, v, 4) != 4 || fabs(v[0] * v[0] + v[1] * v[1] + v[2] * v[2] + v[3] * v[3] - 1) > 1e-6)
        {
            return false;
        }

        *((*name == 'o') ? &body->orientation : &body->target) = (QUATERNION){v[0], v[1], v[2], v[3]};
    }
    else if (!strcmp(name, "state"))
    {
        if (mod_space_read_numbers(value, 0, ORDER_COUNT - 1, v, 6) < 5)
        {
            return false;
        }

        body->order = (SPACE_ORDER)v[0];
        body->assisted = v[1] != 0;
        body->turning = v[2] != 0;
        body->holding = v[3] != 0;
        body->told = v[4] != 0;
        body->in_air = v[5] != 0;
    }

    return true;
}

/** @brief Cut the circles that a wrong file can have: a body that would turn around itself. Gives how many */
static int untie(void)
{
    int cut = 0;

    for (SPACE_BODY *body = mod_space_bodies; body; body = body->next)
    {
        const SPACE_BODY *next = body;
        int depth = 0;

        while (next && ++depth <= MAX_DEPTH)
        {
            next = next->holder ? next->holder : next->primary;
        }

        if (next)
        {
            body->holder = body->primary = NULL;
            cut++;
        }
    }

    return cut;
}

/** @brief Read what mod_space_dump_database() wrote. A wrong line is ignored, and the log tells it */
void mod_space_load_database(FILE *f)
{
    char *line = XMALLOC(LBUF_SIZE, "line");
    SPACE_SYSTEM *system = NULL;
    SPACE_BODY *body = NULL;
    int wrong = 0, dropped = 0;

    while (fgets(line, LBUF_SIZE, f))
    {
        line[strcspn(line, "\r\n")] = '\0';

        char *value = strchr(line, ' ');
        value = value ? (*value = '\0', value + 1) : line + strlen(line);

        if (!strcmp(line, "space"))
        {
            if (atoi(value) != FILE_FORMAT)
            {
                log_write(LOG_ALWAYS, "SPC", "LOAD", "Unknown format of the file of space: %s", value);
                break;
            }
        }
        else if (!strcmp(line, "system"))
        {
            const int id = atoi(value);

            /* The space between the systems is always there: the file only has its clock */
            system = mod_space_find_system(id);
            system = (id < 0 || (system && id != DEEP_SPACE)) ? NULL : system ? system : mod_space_add_system(id, "");
            body = NULL;
            wrong += (system == NULL);
        }
        else if (!strcmp(line, "body"))
        {
            const int id = atoi(value);

            system = NULL;
            body = (id < 1 || mod_space_find_body(id) || !mod_space_systems) ? NULL : mod_space_add_body(id, mod_space_systems);
            wrong += (body == NULL);
        }
        else if (!strcmp(line, "end"))
        {
            system = NULL;
            body = NULL;
        }
        else if (body)
        {
            wrong += !read_body_line(body, line, value);
        }
        else if (system)
        {
            double v[3] = {0};

            if (!strcmp(line, "name"))
            {
                XSTRNCPY(system->name, value, SPACE_NAME_SIZE - 1);
            }
            else if (!strcmp(line, "clock"))
            {
                const long long clock = strtoll(value, NULL, 10);

                system->clock = (clock < 0) ? 0 : (clock > MAX_CLOCK) ? MAX_CLOCK : clock;
            }
            else if (!strcmp(line, "factor"))
            {
                system->factor = mod_space_read_number(value, MIN_FACTOR, MAX_FACTOR, v) ? v[0] : (wrong++, 1);
            }
            else if (!strcmp(line, "stopped"))
            {
                system->stopped = atoi(value) != 0;
            }
            else if (!strcmp(line, "placed"))
            {
                system->placed = atoi(value) != 0;
            }
            else if (!strcmp(line, "place"))
            {
                if (mod_space_read_numbers(value, -1e5, 1e5, v, 3) == 3)
                {
                    system->place = (VECTOR){v[0], v[1], v[2]};
                }
                else
                {
                    wrong++;
                }
            }
        }
    }

    XFREE(line);

    for (SPACE_BODY *b = mod_space_bodies; b; b = b->next)
    {
        for (int i = b->contact_count - 1; i >= 0; i--)
        {
            SPACE_CONTACT *contact = &b->contacts[i];

            contact->body = mod_space_find_body((int)contact->strength);
            contact->strength = 1;

            if (!contact->body || contact->body == b)
            {
                *contact = b->contacts[--b->contact_count];
                wrong++;
            }
        }
    }

    /* The database can be older than this file, or changed by hand */
    for (SPACE_BODY *next = NULL, *b = mod_space_bodies; b; b = next)
    {
        next = b->next;

        /* Never two bodies for an object */
        const bool twice = b->object != NOTHING && mod_space_find_object(b->object) != b;

        const bool lost = twice || (!mushstate.standalone && b->object != NOTHING && (!Good_obj(b->object) || Going(b->object)));

        if (lost && mod_space_is_heavy(b))
        {
            /* A planet does not need any object, and others can be around it */
            b->object = NOTHING;
        }
        else if (lost)
        {
            mod_space_remove_body(b);
            dropped++;
            continue;
        }

        SPACE_BODY *primary = b->primary_id ? mod_space_find_body(b->primary_id) : NULL, *holder = b->holder_id ? mod_space_find_body(b->holder_id) : NULL;

        /* The first lines are those of the systems: each body is in the right one now */
        b->primary = (primary && primary != b && mod_space_is_heavy(primary) && primary->system == b->system) ? primary : NULL;
        b->holder = (holder && holder != b && holder->system == b->system) ? holder : NULL;
        b->goal = (b->goal_id > 0) ? mod_space_find_body(b->goal_id) : NULL;
        b->order = ((b->goal_id && !b->goal) || ((b->order == ORDER_DOCK || b->order == ORDER_JUMP) && !b->goal) || (b->holder && !mod_space_is_heavy(b->holder)) || (b->order >= ORDER_ORBIT && (!b->goal || !mod_space_is_heavy(b->goal)))) ? ORDER_NONE : b->order;
        b->goal_id = 0;
        wrong += (b->primary_id != 0 && !b->primary) + (b->holder_id != 0 && !b->holder);
        b->epoch = (b->epoch > b->system->clock || b->epoch < 0) ? b->system->clock : b->epoch;
        b->turning = b->turning && b->turn_rate > 0;
        b->rotation = (fabs(b->rotation) < 1) ? 0 : b->rotation;
        b->fuel_max = fmax(b->fuel, b->fuel_max);
    }

    wrong += untie();

    for (SPACE_SYSTEM *s = mod_space_systems; s; s = s->next)
    {
        s->center = (s->center && mod_space_is_heavy(s->center) && !s->center->primary) ? s->center : NULL;
        mod_space_prepare(s);
    }

    mod_space_follow();

    if (wrong || dropped)
    {
        log_write(LOG_ALWAYS, "SPC", "LOAD", "File of space: %d wrong lines ignored, %d bodies without object dropped", wrong, dropped);
    }
}

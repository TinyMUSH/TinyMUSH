/**
 * @file space_sensor.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Space engine: what a ship detects, and the nebulae and belts that hide it
 * @ingroup modules
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 * Nothing here knows the game: space.c runs the events.
 *
 * A ship whose sensors have a range of R detects a signature of 1 at R metres,
 * and a signature of S at R times the square root of S. The strength of a
 * contact is S (R/d)^2: it appears at 1.
 */

#include "config.h"
#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"

#include "space.h"

#include <math.h>

#define LOST_BELOW 0.8       /**< A contact stays down to this strength: it does not blink */
#define KEEP_LOST 60         /**< Seconds of the game during which a lost contact keeps its number */
#define MOST_CONTACTS 200    /**< For a ship */
#define MOST_NEWS 20         /**< New contacts of a ship in a second: the others wait */
#define MOST_LOOKS 200000    /**< Pairs in a second, for the whole game: the other ships look at the next one */

/** @brief A body as the sensors need it, computed once for everybody */
typedef struct
{
    SPACE_BODY *body;
    VECTOR place;
    double signature; /**< With its engines, and what hides it */
    double clear;     /**< What the nebula where it is lets through, from 0 to 1 */
} SEEN;

/* ---- Nebulae and belts ---- */

/** @brief Is this place of its system inside a nebula or a belt? */
static bool is_inside(const SPACE_BODY *region, int64_t when, VECTOR place)
{
    VECTOR center, speed;

    mod_space_far(region, when, &center, &speed);
    place = mod_space_subtract(place, center);

    if (region->sort == SORT_NEBULA)
    {
        return mod_space_length(place) <= region->radius;
    }

    /* A flat ring around its center */
    const double distance = hypot(place.x, place.y);

    return distance <= region->radius && distance >= region->inner && fabs(place.z) <= region->height / 2;
}

/** @brief The nebula or the belt where a body is, or NULL */
SPACE_BODY *mod_space_region(const SPACE_BODY *body)
{
    const int64_t clock = body->system->clock;
    VECTOR place, speed;
    bool known = false;

    for (SPACE_BODY *region = mod_space_places; region; region = region->next_place)
    {
        if ((region->sort == SORT_NEBULA || region->sort == SORT_BELT) && region->system == body->system)
        {
            if (!known)
            {
                mod_space_far(body, clock, &place, &speed);
                known = true;
            }

            if (is_inside(region, clock, place))
            {
                return region;
            }
        }
    }

    return NULL;
}

/** @brief The dust of a nebula or of a belt brakes a ship during a second. It turns with its planet or its star, as a belt does */
void mod_space_dust(SPACE_BODY *ship, const SPACE_BODY *region, double time)
{
    const int64_t clock = ship->system->clock;
    VECTOR place, speed, center, wind = {0, 0, 0};

    if (region->dust <= 0 || ship->drag <= 0 || ship->holder || ship->order == ORDER_WARP)
    {
        return;
    }

    mod_space_settle(ship, clock);

    if (region->sort == SORT_BELT && region->primary)
    {
        /* Each rock of a belt has its own orbit */
        const double gravity = region->primary->gravity;

        mod_space_far(ship, clock, &place, &speed);
        mod_space_far(region->primary, clock, &center, &wind);
        place = mod_space_subtract(place, center);

        const double distance = fmax(1, hypot(place.x, place.y)), round = sqrt(gravity / distance) / distance;

        wind = mod_space_add(wind, (VECTOR){-place.y * round, place.x * round, 0});
    }
    else
    {
        mod_space_far(region, clock, &center, &wind);
    }

    if (ship->primary)
    {
        mod_space_far(ship->primary, clock, &center, &speed);
        wind = mod_space_subtract(wind, speed);
    }

    /* The exact solution of a braking that grows with the square of the speed */
    const VECTOR from = mod_space_subtract(ship->velocity, wind);
    const double brake = region->dust * ship->drag / (2 * mod_space_total_mass(ship)) * mod_space_length(from) * time;

    ship->velocity = mod_space_add(wind, mod_space_scale(from, 1 / (1 + brake)));
    ship->holding = false;
}

/* ---- Lines ---- */

/** @brief A planet that can hide something: its place is computed once for all the lines of a second */
typedef struct
{
    const SPACE_BODY *body;
    VECTOR place;
} WALL;

/** @brief The planets, stars... of a system, or of all of them with NULL. Free it with XFREE() */
static WALL *find_walls(const SPACE_SYSTEM *system, int *count)
{
    WALL *walls = NULL;
    int most = 1;

    for (const SPACE_BODY *body = mod_space_places; body; body = body->next_place)
    {
        most++;
    }

    walls = XMALLOC(sizeof(WALL) * most, "walls");
    *count = 0;

    for (const SPACE_BODY *body = mod_space_places; body; body = body->next_place)
    {
        if (mod_space_is_heavy(body) && (!system || body->system == system))
        {
            VECTOR speed;

            walls[*count].body = body;
            mod_space_far(body, body->system->clock, &walls[(*count)++].place, &speed);
        }
    }

    return walls;
}

/** @brief The first planet, star... that a line touches, or NULL */
static const SPACE_BODY *first_wall(const WALL *walls, int count, const SPACE_SYSTEM *system, VECTOR from, VECTOR to, double *distance)
{
    const VECTOR way = mod_space_subtract(to, from);
    const double length = mod_space_length(way);
    const SPACE_BODY *found = NULL;

    *distance = length;

    for (int i = 0; i < count && length > 0; i++)
    {
        if (walls[i].body->system != system)
        {
            continue;
        }

        /* A little smaller: what stands on the ground is not under it */
        const VECTOR center = mod_space_subtract(walls[i].place, from);
        const double radius = walls[i].body->radius * 0.9999, along = mod_space_dot(center, way) / length, aside = mod_space_dot(center, center) - along * along, inside = radius * radius - aside;

        if (inside > 0 && along > 0 && along - sqrt(inside) < *distance)
        {
            *distance = fmax(0, along - sqrt(inside));
            found = walls[i].body;
        }
    }

    return found;
}

/** @brief The contact of a ship that has this number, or NULL */
SPACE_CONTACT *mod_space_find_contact(const SPACE_BODY *ship, int number)
{
    for (int i = 0; i < ship->contact_count; i++)
    {
        if (ship->contacts[i].number == number && ship->contacts[i].lost == 0)
        {
            return &ship->contacts[i];
        }
    }

    return NULL;
}

/**
 * @brief What is first on a line: a contact, or a planet
 *
 * @param ship     Who looks
 * @param way      Direction, seen from the ship
 * @param range    Longest distance
 * @param width    Half of the angle of the beam, in degrees
 * @param contact  The contact, or NULL
 * @param distance How far
 * @return The planet, or NULL
 */
const SPACE_BODY *mod_space_line(const SPACE_BODY *ship, VECTOR way, double range, double width, const SPACE_CONTACT **contact, double *distance)
{
    const int64_t clock = ship->system->clock;
    const double length = mod_space_length(way);
    VECTOR from, speed;

    mod_space_far(ship, clock, &from, &speed);

    /* Two ships at the same place: no direction is better than another one */
    way = mod_space_to_system(mod_space_direction(ship, clock), (length > 0) ? mod_space_scale(way, 1 / length) : (VECTOR){1, 0, 0});

    int count = 0;
    WALL *walls = find_walls(ship->system, &count);
    const SPACE_BODY *wall = first_wall(walls, count, ship->system, from, mod_space_add(from, mod_space_scale(way, range)), distance);

    XFREE(walls);
    *contact = NULL;

    for (int i = 0; i < ship->contact_count; i++)
    {
        const SPACE_BODY *body = ship->contacts[i].body;
        VECTOR place;

        if (ship->contacts[i].lost || body->system != ship->system)
        {
            continue;
        }

        mod_space_far(body, clock, &place, &speed);
        place = mod_space_subtract(place, from);

        const double along = mod_space_dot(place, way), aside = sqrt(fmax(0, mod_space_dot(place, place) - along * along));

        if (along > -body->radius && along - body->radius < *distance && aside <= body->radius + along * tan(width * M_PI / 180))
        {
            *distance = fmax(0, along - body->radius);
            *contact = &ship->contacts[i];
        }
    }

    return *contact ? NULL : wall;
}

/* ---- Contacts ---- */

/** @brief Strength of a body for the sensors of a ship. 0 behind a planet */
static double strength_of(const SEEN *ship, const SEEN *other, const WALL *walls, int count)
{
    const VECTOR way = mod_space_subtract(other->place, ship->place);
    const double sensors = ship->body->sensors * ship->body->work[DEVICE_SENSORS], square = fmax(1, mod_space_dot(way, way)), strength = other->signature * ship->clear * sensors * sensors / square;
    double distance;

    if (strength < LOST_BELOW)
    {
        return 0;
    }

    return first_wall(walls, count, ship->body->system, ship->place, other->place, &distance) ? 0 : strength;
}

/** @brief Remove a contact from the list of a ship. An autopilot that followed it stops */
static void drop_contact(SPACE_BODY *ship, int i)
{
    ship->contacts[i] = ship->contacts[--ship->contact_count];
}

/** @brief A body disappears: nobody has it as a contact any more */
void mod_space_forget(const SPACE_BODY *body)
{
    for (SPACE_BODY *ship = mod_space_bodies; ship; ship = ship->next)
    {
        for (int i = ship->contact_count - 1; i >= 0; i--)
        {
            if (ship->contacts[i].body == body)
            {
                drop_contact(ship, i);
            }
        }
    }
}

/** @brief Add a contact at the end of the list of a ship. With a number of 0, it takes the next one */
SPACE_CONTACT *mod_space_add_contact(SPACE_BODY *ship, SPACE_BODY *body, int number)
{
    if (ship->contact_count >= MOST_CONTACTS)
    {
        return NULL;
    }

    ship->contacts = XREALLOC(ship->contacts, sizeof(SPACE_CONTACT) * (ship->contact_count + 1), "contacts");

    SPACE_CONTACT *contact = &ship->contacts[ship->contact_count++];

    ship->last_contact = (number > ship->last_contact) ? number : ship->last_contact;
    *contact = (SPACE_CONTACT){.number = number ? number : ++ship->last_contact, .body = body, .strength = 1};
    return contact;
}

/** @brief A ship looks around */
static void look_around(const SEEN *me, const SEEN *list, int count, const WALL *walls, int wall_count, SPACE_TELL_CONTACT told)
{
    SPACE_BODY *ship = me->body;
    int news = 0, *known = XCALLOC(count + 1, sizeof(int), "known");

    /* First what it knows: 1 for its first contact, 2 for the second one... */
    for (int i = 0; i < ship->contact_count; i++)
    {
        const int slot = ship->contacts[i].body->slot;

        ship->contacts[i].strength = 0;

        if (slot >= 0 && slot < count)
        {
            known[slot] = i + 1;
        }
    }

    for (int j = 0; j < count; j++)
    {
        const SEEN *other = &list[j];

        if (other->body->system != ship->system || other->body == ship || other->body->holder == ship)
        {
            continue;
        }

        SPACE_CONTACT *contact = known[j] ? &ship->contacts[known[j] - 1] : NULL;

        if (!contact && (news >= MOST_NEWS || ship->contact_count >= MOST_CONTACTS))
        {
            continue;
        }

        const double strength = strength_of(me, other, walls, wall_count);

        if (strength <= 0)
        {
            continue;
        }

        if (contact && (contact->lost == 0 || strength >= 1))
        {
            const int level = (int)floor(log10(fmax(1, strength)));
            const char *what = contact->lost ? "back" : (level > contact->level) ? "stronger" : NULL;

            contact->strength = strength;
            contact->lost = 0;

            if (what)
            {
                contact->level = level;
                told(ship, contact, what);
            }
        }
        else if (!contact && strength >= 1 && (contact = mod_space_add_contact(ship, other->body, 0)) != NULL)
        {
            contact->strength = strength;
            contact->level = (int)floor(log10(strength));
            news++;
            told(ship, contact, "new");
        }
    }

    for (int i = ship->contact_count - 1; i >= 0; i--)
    {
        SPACE_CONTACT *contact = &ship->contacts[i];

        if (contact->strength > 0)
        {
            continue;
        }

        if (contact->lost == 0)
        {
            told(ship, contact, "lost");

            if (ship->order >= ORDER_GOTO && ship->goal_contact == contact->number)
            {
                /* The autopilot does not know where to go any more */
                ship->goal = NULL;
                ship->goal_id = -1;
            }
        }

        if (++contact->lost > KEEP_LOST)
        {
            drop_contact(ship, i);
        }
    }

    XFREE(known);
}

/**
 * @brief Every ship with sensors looks around
 *
 * @param told Called for each change
 */
void mod_space_detect(SPACE_TELL_CONTACT told)
{
    static int next = 0;
    const int most = mod_space_count_bodies();
    SEEN *list = XMALLOC(sizeof(SEEN) * (most + 1), "list");
    int count = 0, left = MOST_LOOKS;
    bool eyes = false;

    for (SPACE_BODY *body = mod_space_bodies; body; body = body->next)
    {
        eyes = eyes || body->sensors > 0 || body->contact_count > 0;
        body->slot = -1;
    }

    for (SPACE_BODY *body = mod_space_bodies; body && eyes; body = body->next)
    {
        if (body->sort <= SORT_STATION && !mod_space_is_docked(body))
        {
            const SPACE_BODY *region = body->region ? mod_space_find_body(body->region) : NULL;
            SEEN *seen = &list[count];
            VECTOR speed;

            body->slot = count++;

            seen->body = body;
            seen->clear = region ? 1 - region->hide : 1;
            seen->signature = (body->signature + ((body->order != ORDER_NONE && !body->holding && !body->holder) ? body->glow * mod_space_power(body) : 0)) * seen->clear;
            mod_space_far(body, body->system->clock, &seen->place, &speed);
        }
    }

    int wall_count = 0;
    WALL *walls = find_walls(NULL, &wall_count);

    next = (next < count) ? next : 0;

    /* All of them, unless there are too many: then the rest at the next second */
    for (int i = 0; i < count && left > 0; i++, next = (next + 1) % count)
    {
        SPACE_BODY *ship = list[next].body;

        if (ship->sensors > 0 && ship->system->clock != ship->system->before)
        {
            left -= count;
            look_around(&list[next], list, count, walls, wall_count, told);
        }
        else if (ship->sensors <= 0 && ship->contact_count > 0)
        {
            look_around(&list[next], list, 0, walls, wall_count, told);
        }
    }

    XFREE(walls);
    XFREE(list);
}

/**
 * @file space_contact.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Space engine: ships that touch, dock and jump
 * @ingroup modules
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 * Nothing here knows the game: space.c asks the locks and runs the events.
 *
 * Two bodies are only compared when the same planet attracts them, at the start
 * and at the end of the second: their places are then exact, and their motions
 * almost the same. First a list sorted by x drops those that are far from each
 * other, then a straight line with a margin for the accelerations drops those
 * that pass at a distance. Only the others are flown again, on copies, to the
 * moment when they touch.
 */

#include "config.h"
#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"

#include "space.h"

#include <math.h>
#include <stdlib.h>

#define REBOUND 0.3          /**< Part of the speed that a shock gives back */
#define SOFT_SHOCK 0.1      /**< Slower than this, two bodies touch without any shock, in m/s */
#define MOST_FLIGHTS 10000  /**< Steps of flight for the shocks of a second, for the whole game: after them, ships can pass through each other */
#define PAIR_FLIGHTS 1500   /**< The same, for two ships */
#define MOST_STEPS 60       /**< Moments when two ships are compared in a second */
#define TOUCHING 0.01       /**< Distance, in metres */

/* ---- Docking ---- */

/** @brief Is it docked to a ship or a station? A ship on the ground is not */
bool mod_space_is_docked(const SPACE_BODY *body)
{
    return body->holder && !mod_space_is_heavy(body->holder);
}

/** @brief What is docked follows its holder: planet, system, and mass that the holder must push. Also the list of the planets: call it after each change */
void mod_space_follow(void)
{
    mod_space_places = NULL;

    for (SPACE_BODY *body = mod_space_bodies; body; body = body->next)
    {
        body->load = 0;

        if (body->sort > SORT_GATE)
        {
            body->next_place = mod_space_places;
            mod_space_places = body;
        }
    }

    for (SPACE_BODY *body = mod_space_bodies; body; body = body->next)
    {
        const SPACE_BODY *last = body;

        if (!mod_space_is_docked(body))
        {
            continue;
        }

        for (SPACE_BODY *holder = body->holder; holder && !mod_space_is_heavy(holder); holder = holder->holder)
        {
            holder->load += body->mass + body->fuel;
            last = holder;
        }

        if (body->system != last->system)
        {
            body->system = last->system;
            body->epoch = body->safe = last->system->clock;
        }

        body->primary = last->primary;
    }
}

/**
 * @brief Place and speed of a body, seen from another one of the same system
 *
 * From the same planet when it can: far from the center of the system, the
 * roundings are larger than a door.
 */
static void see_from(const SPACE_BODY *from, const SPACE_BODY *body, int64_t when, VECTOR *position, VECTOR *velocity)
{
    void (*const where)(const SPACE_BODY *, int64_t, VECTOR *, VECTOR *) = (from->primary == body->primary) ? mod_space_near : mod_space_far;
    VECTOR place, speed;

    where(from, when, &place, &speed);
    where(body, when, position, velocity);
    *position = mod_space_subtract(*position, place);
    *velocity = mod_space_subtract(*velocity, speed);
}

/** @brief Is a ship near enough to dock to this body or to use this gate, and slow enough to dock? */
bool mod_space_in_reach(const SPACE_BODY *ship, const SPACE_BODY *goal)
{
    VECTOR place, speed;

    if (ship->system != goal->system)
    {
        return false;
    }

    see_from(goal, ship, ship->system->clock, &place, &speed);
    return mod_space_length(place) <= goal->radius + ship->radius + goal->dock_range && (goal->sort == SORT_GATE || mod_space_length(speed) <= ship->land_speed);
}

/** @brief Fix a ship to another one or to a station, on the side where it is. False if it cannot */
bool mod_space_dock(SPACE_BODY *ship, SPACE_BODY *holder)
{
    const int64_t clock = ship->system->clock;
    const QUATERNION q = mod_space_direction(holder, clock), turn = {q.w, -q.x, -q.y, -q.z};
    int depth = 2;
    VECTOR place, speed;

    /* What is docked to the ship comes with it: no circle, and not a tower without end */
    for (const SPACE_BODY *next = holder; next; next = next->holder ? next->holder : next->primary)
    {
        if (next == ship || ++depth > MAX_DEPTH)
        {
            return false;
        }
    }

    if (ship->system != holder->system || mod_space_is_docked(ship) || (ship->holder && ship->holder != holder->holder))
    {
        return false;
    }

    see_from(holder, ship, clock, &place, &speed);

    const double distance = mod_space_length(place);

    place = (distance > 0) ? mod_space_scale(place, (holder->radius + ship->radius) / distance) : (VECTOR){0, 0, holder->radius + ship->radius};
    ship->orientation = ship->target = mod_space_combine(turn, mod_space_direction(ship, clock));
    ship->position = mod_space_to_system(turn, place);
    ship->velocity = (VECTOR){0, 0, 0};
    ship->holder = holder;
    ship->primary = holder->primary;
    ship->order = ORDER_NONE;
    ship->turning = ship->holding = ship->in_air = false;
    ship->epoch = ship->safe = clock;
    mod_space_follow();
    return true;
}

/** @brief The opposite: it goes away slowly, or stands on the ground next to its holder */
void mod_space_undock(SPACE_BODY *ship)
{
    const SPACE_BODY *holder = ship->holder;
    SPACE_BODY *ground = NULL;
    const int64_t clock = ship->system->clock;
    const VECTOR away = mod_space_to_system(mod_space_direction(holder, clock), ship->position);
    VECTOR position, velocity;

    for (const SPACE_BODY *next = holder; next && !ground; next = next->holder)
    {
        ground = (next->holder && mod_space_is_heavy(next->holder)) ? next->holder : NULL;
    }

    ship->orientation = ship->target = mod_space_direction(ship, clock);

    if (ground)
    {
        mod_space_near(ship, clock, &position, &velocity);
        ship->position = position;
        ship->primary = ground;
        mod_space_put_down(ship, clock);
        ship->epoch = ship->safe = clock;
    }
    else
    {
        SPACE_BODY *primary = ship->primary;

        /* Its place from the planet is exact, and the ship stays around the same one */
        mod_space_near(ship, clock, &position, &velocity);
        ship->holder = NULL;
        ship->primary = primary;
        ship->position = position;
        ship->velocity = mod_space_add(velocity, mod_space_scale(away, 1 / fmax(TOUCHING, mod_space_length(away))));
        ship->epoch = ship->safe = clock;
        ship->in_air = primary && mod_space_air(primary, mod_space_length(position)) > 0;
    }

    mod_space_follow();
}

/** @brief Send a ship from a gate to another one, on the same side of it, with the same speed and direction seen from it */
void mod_space_jump(SPACE_BODY *ship, const SPACE_BODY *gate, const SPACE_BODY *out)
{
    const int64_t clock = ship->system->clock, there = out->system->clock;
    const QUATERNION q = mod_space_direction(gate, clock), turn = mod_space_combine(mod_space_direction(out, there), (QUATERNION){q.w, -q.x, -q.y, -q.z});
    VECTOR place, speed, position, velocity;

    see_from(gate, ship, clock, &place, &speed);
    mod_space_far(out, there, &position, &velocity);
    ship->orientation = ship->target = mod_space_combine(turn, mod_space_direction(ship, clock));
    ship->order = ORDER_NONE;
    ship->turning = ship->holding = false;
    mod_space_attach(ship, out->system, mod_space_add(position, mod_space_to_system(turn, place)), mod_space_add(velocity, mod_space_to_system(turn, speed)));
    mod_space_follow();
}

/* ---- Shocks ---- */

/** @brief Can something touch it? What is on the ground or docked is safe, and a ship with warp is not really there */
static bool can_touch(const SPACE_BODY *body)
{
    return body->sort <= SORT_STATION && !body->holder && body->order != ORDER_WARP;
}

/** @brief Order of the list: by planet, then by x */
static int compare_flights(const void *a, const void *b)
{
    const SPACE_FLIGHT *one = *(SPACE_FLIGHT *const *)a, *two = *(SPACE_FLIGHT *const *)b;

    if (one->body->system != two->body->system)
    {
        return (one->body->system->id < two->body->system->id) ? -1 : 1;
    }

    const int first = one->body->primary ? one->body->primary->id : 0, second = two->body->primary ? two->body->primary->id : 0;

    if (first != second)
    {
        return (first < second) ? -1 : 1;
    }

    return (one->low > two->low) - (one->low < two->low);
}

/** @brief Highest acceleration that can change the distance between two bodies */
static double pull_between(const SPACE_FLIGHT *a, const SPACE_FLIGHT *b, double distance)
{
    const double lowest = fmin(a->lowest, b->lowest), gravity = a->body->primary ? a->body->primary->gravity : 0;

    /* Near each other, they fall almost together */
    const double fall = (gravity > 0) ? fmin(gravity / (a->lowest * a->lowest) + gravity / (b->lowest * b->lowest), 3 * gravity * distance / (lowest * lowest * lowest)) : 0;

    return fall + a->push + b->push;
}

/** @brief Fly a copy to this moment */
static void fly(SPACE_FLIGHT *flight, SPACE_BODY *copy, int64_t when)
{
    if (copy->sort == SORT_SHIP)
    {
        flight->happened |= mod_space_advance(copy, when, &flight->report);
    }
}

/**
 * @brief Do two bodies touch during this second? If they do, give them their new speeds
 *
 * @param a    The first one
 * @param b    The second one
 * @param left Steps that this second still has
 */
static void collide(SPACE_FLIGHT *a, SPACE_FLIGHT *b, int *left)
{
    const SPACE_SYSTEM *system = a->body->system;
    const double touch = a->body->radius + b->body->radius;
    SPACE_FLIGHT one = *a, two = *b;
    int64_t when = system->before;
    VECTOR place, speed;

    int used = 0;

    one.happened = two.happened = 0;
    one.report = two.report = (SPACE_REPORT){0};

    for (int i = 0; i < MOST_STEPS && *left > 0 && used < PAIR_FLIGHTS; i++)
    {
        fly(&one, &one.before, when);
        fly(&two, &two.before, when);

        /* The real work: with engines, a flight takes many steps */
        *left -= 1 + one.report.steps + two.report.steps - used;
        used = one.report.steps + two.report.steps;

        if (!can_touch(&one.before) || !can_touch(&two.before) || one.before.primary != two.before.primary)
        {
            return;
        }

        see_from(&one.before, &two.before, when, &place, &speed);

        const double distance = mod_space_length(place), gap = distance - touch, closing = (distance > 0) ? -mod_space_dot(place, speed) / distance : 0;

        if (gap <= TOUCHING && closing > 1e-6)
        {
            const VECTOR way = mod_space_scale(place, 1 / distance);
            const double lighter = (one.before.sort == SORT_SHIP) ? 1 / mod_space_total_mass(&one.before) : 0, other = (two.before.sort == SORT_SHIP) ? 1 / mod_space_total_mass(&two.before) : 0;
            const double shock = (1 + ((closing > SOFT_SHOCK) ? REBOUND : 0)) * closing / (lighter + other), apart = fmax(0, TOUCHING - gap) / (lighter + other);
            SPACE_FLIGHT *const flights[] = {&one, &two}, *const real[] = {a, b};
            const double part[] = {-lighter, other};

            for (int j = 0; j < 2; j++)
            {
                SPACE_BODY *copy = &flights[j]->before;

                if (copy->sort == SORT_SHIP)
                {
                    mod_space_settle(copy, when);
                    copy->velocity = mod_space_add(copy->velocity, mod_space_scale(way, shock * part[j]));
                    copy->position = mod_space_add(copy->position, mod_space_scale(way, apart * part[j]));
                    copy->holding = false;
                    fly(flights[j], copy, system->clock);
                    *real[j]->body = *copy;
                }

                real[j]->happened = flights[j]->happened;
                real[j]->report = flights[j]->report;
                real[j]->shocked = true;

                if (closing > SOFT_SHOCK)
                {
                    real[j]->hit = real[1 - j]->body;
                    real[j]->hit_speed = closing;
                    real[j]->hit_energy = 0.5 * closing * closing / (lighter + other);
                }
            }

            return;
        }

        if (when >= system->clock)
        {
            return;
        }

        /* Two bodies that touch without coming closer: look again soon */
        const double time = fmax(1e-4, 2 * fmax(gap, TOUCHING) / (mod_space_length(speed) + sqrt(mod_space_dot(speed, speed) + 2 * pull_between(a, b, distance) * fmax(gap, TOUCHING)) + 1e-9));

        when = (time * SECOND >= (double)(system->clock - when)) ? system->clock : when + (int64_t)(time * SECOND) + 1;
    }
}

/** @brief Will a ship touch something soon, if nobody does anything? Keep the first one */
static void warn(SPACE_FLIGHT *flight, const SPACE_FLIGHT *other, VECTOR place, VECTOR speed)
{
    const double square = mod_space_dot(speed, speed), time = (square > 0) ? -mod_space_dot(place, speed) / square : -1;

    if (flight->body->sort == SORT_SHIP && time > 0 && time < flight->body->warn_time && time < flight->alert_time && !(flight->body->order >= ORDER_GOTO && flight->body->goal == other->body) && !(other->body->order >= ORDER_GOTO && other->body->goal == flight->body) && mod_space_length(mod_space_add(place, mod_space_scale(speed, time))) < 2 * (flight->body->radius + other->body->radius))
    {
        flight->alert = other->body;
        flight->alert_time = time;
        flight->alert_speed = sqrt(square);
    }
}

/**
 * @brief Look for the shocks of a second, after all the ships moved
 *
 * @param flights The bodies, with what they were before
 * @param count   How many
 */
void mod_space_find_shocks(SPACE_FLIGHT *flights, int count)
{
    SPACE_FLIGHT **list = XMALLOC(sizeof(SPACE_FLIGHT *) * (count + 1), "list");
    int found = 0, left = MOST_FLIGHTS;

    for (int i = 0; i < count; i++)
    {
        SPACE_FLIGHT *flight = &flights[i];
        const SPACE_BODY *body = flight->body, *before = &flight->before;
        const SPACE_SYSTEM *system = body->system;

        flight->alert_time = INFINITY;

        if (system->clock == system->before || !can_touch(before) || !can_touch(body) || body->primary != before->primary)
        {
            continue;
        }

        VECTOR speed;

        mod_space_near(before, system->before, &flight->start, &speed);
        mod_space_near(body, system->clock, &flight->end, &flight->speed);
        mod_space_strongest(before, &flight->lowest, &flight->push);

        const double time = (double)(system->clock - system->before) / SECOND, gravity = body->primary ? body->primary->gravity : 0;
        const double margin = body->radius * 2 + ((gravity > 0 ? gravity / (flight->lowest * flight->lowest) : 0) + flight->push) * time * time / 8;
        const double later = flight->end.x + flight->speed.x * body->warn_time;

        flight->low = fmin(fmin(flight->start.x, flight->end.x), later) - margin;
        flight->high = fmax(fmax(flight->start.x, flight->end.x), later) + margin;
        list[found++] = flight;
    }

    qsort(list, found, sizeof(SPACE_FLIGHT *), compare_flights);

    for (int i = 0; i < found; i++)
    {
        SPACE_FLIGHT *a = list[i];
        const double time = (double)(a->body->system->clock - a->body->system->before) / SECOND;

        for (int j = i + 1; j < found; j++)
        {
            SPACE_FLIGHT *b = list[j];

            if (b->low > a->high || b->body->system != a->body->system || b->body->primary != a->body->primary)
            {
                break;
            }

            if (a->body->sort != SORT_SHIP && b->body->sort != SORT_SHIP)
            {
                continue;
            }

            const VECTOR first = mod_space_subtract(b->start, a->start), last = mod_space_subtract(b->end, a->end), way = mod_space_subtract(last, first);
            const double square = mod_space_dot(way, way), part = (square > 0) ? fmax(0, fmin(1, -mod_space_dot(first, way) / square)) : 0;
            const double nearest = mod_space_length(mod_space_add(first, mod_space_scale(way, part)));

            if (!a->shocked && !b->shocked && nearest <= a->body->radius + b->body->radius + TOUCHING + pull_between(a, b, fmax(mod_space_length(first), mod_space_length(last))) * time * time / 8)
            {
                collide(a, b, &left);
            }

            if (!a->shocked && !b->shocked)
            {
                const VECTOR speed = mod_space_subtract(b->speed, a->speed);

                warn(a, b, last, speed);
                warn(b, a, last, speed);
            }
        }
    }

    XFREE(list);
}

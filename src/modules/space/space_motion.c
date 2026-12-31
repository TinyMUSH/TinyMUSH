/**
 * @file space_motion.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Space engine: how the bodies move. Nothing here knows the game
 * @ingroup modules
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#include "space.h"

#include <math.h>
#include <stddef.h>

#define DEGREES (180.0 / M_PI)

/** @brief A turn of a ship under thrust is cut in steps of this angle, in degrees, if there are enough of them */
#define STEP_ANGLE 1.0

/** @brief a + b */
VECTOR mod_space_add(VECTOR a, VECTOR b)
{
    return (VECTOR){a.x + b.x, a.y + b.y, a.z + b.z};
}

/** @brief a - b */
VECTOR mod_space_subtract(VECTOR a, VECTOR b)
{
    return (VECTOR){a.x - b.x, a.y - b.y, a.z - b.z};
}

/** @brief A vector multiplied by a number */
VECTOR mod_space_scale(VECTOR a, double factor)
{
    return (VECTOR){a.x * factor, a.y * factor, a.z * factor};
}

/** @brief Dot product: the length of a on the line of b, for a b of length 1 */
double mod_space_dot(VECTOR a, VECTOR b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

/** @brief Length of a vector, exact even for huge numbers */
double mod_space_length(VECTOR a)
{
    return hypot(hypot(a.x, a.y), a.z);
}

/** @brief Cross product: a direction perpendicular to both */
static VECTOR cross(VECTOR a, VECTOR b)
{
    return (VECTOR){a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

/* ---- Orientation ---- */

/** @brief The turn b, then the turn a, both in the directions of the system */
static QUATERNION multiply(QUATERNION a, QUATERNION b)
{
    return (QUATERNION){a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z,
                        a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
                        a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
                        a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w};
}

/** @brief The opposite turn */
static QUATERNION conjugate(QUATERNION q)
{
    return (QUATERNION){q.w, -q.x, -q.y, -q.z};
}

/** @brief Length 1 again, after the errors of the calculations or a wrong file */
static QUATERNION normalize(QUATERNION q)
{
    const double size = sqrt(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);

    return (size > 1e-9 && isfinite(size)) ? (QUATERNION){q.w / size, q.x / size, q.y / size, q.z / size} : (QUATERNION){1, 0, 0, 0};
}

/** @brief A direction of the ship (x forward, y left, z up), in the system */
VECTOR mod_space_to_system(QUATERNION q, VECTOR a)
{
    const VECTOR axis = {q.x, q.y, q.z};
    const VECTOR twice = mod_space_scale(cross(axis, a), 2);

    return mod_space_add(mod_space_add(a, mod_space_scale(twice, q.w)), cross(axis, twice));
}

/** @brief A direction of the system, seen from the ship */
VECTOR mod_space_to_ship(QUATERNION q, VECTOR a)
{
    return mod_space_to_system(conjugate(q), a);
}

/**
 * @brief Orientation from three angles, in degrees
 *
 * @param heading From x (0) toward y (90)
 * @param pitch   Toward the north (90) or the south (-90)
 * @param roll    Around the front, the left side going up
 */
QUATERNION mod_space_from_angles(double heading, double pitch, double roll)
{
    const double h = heading / DEGREES / 2, p = -pitch / DEGREES / 2, r = roll / DEGREES / 2;

    return normalize(multiply(multiply((QUATERNION){cos(h), 0, 0, sin(h)}, (QUATERNION){cos(p), 0, sin(p), 0}), (QUATERNION){cos(r), sin(r), 0, 0}));
}

/** @brief Orientation after the turn b, given in the directions of the ship */
QUATERNION mod_space_combine(QUATERNION a, QUATERNION b)
{
    return normalize(multiply(a, b));
}

/** @brief The three angles of an orientation. Straight to the north or the south, the heading is 0 and the roll has the rest */
void mod_space_to_angles(QUATERNION q, double *heading, double *pitch, double *roll)
{
    const VECTOR front = mod_space_to_system(q, (VECTOR){1, 0, 0}), left = mod_space_to_system(q, (VECTOR){0, 1, 0});
    const double flat = hypot(front.x, front.y);
    const double h = (flat > 1e-9) ? atan2(front.y, front.x) : 0, p = atan2(front.z, flat);

    /* The left side and the top of a ship with the same front, but no roll */
    const VECTOR side = {-sin(h), cos(h), 0}, top = {-sin(p) * cos(h), -sin(p) * sin(h), cos(p)};

    *heading = h * DEGREES;
    *heading += (*heading < 0) ? 360 : 0;
    *pitch = p * DEGREES;
    *roll = atan2(mod_space_dot(left, top), mod_space_dot(left, side)) * DEGREES;
}

/** @brief Angle between two orientations, in degrees */
static double angle_between(QUATERNION a, QUATERNION b)
{
    const QUATERNION turn = multiply(conjugate(a), b);

    return 2 * atan2(sqrt(turn.x * turn.x + turn.y * turn.y + turn.z * turn.z), fabs(turn.w)) * DEGREES;
}

/** @brief Turn from an orientation to another by this angle, in degrees, by the shortest way */
static QUATERNION turn_toward(QUATERNION from, QUATERNION to, double angle)
{
    const double all = angle_between(from, to);

    if (angle >= all || all < 1e-9)
    {
        return to;
    }

    QUATERNION turn = multiply(conjugate(from), to);
    const double size = copysign(sqrt(turn.x * turn.x + turn.y * turn.y + turn.z * turn.z), turn.w), half = angle / DEGREES / 2;

    turn = (QUATERNION){cos(half), turn.x / size * sin(half), turn.y / size * sin(half), turn.z / size * sin(half)};
    return normalize(multiply(from, turn));
}

/* ---- Speeds ---- */

/**
 * @brief Speed of a warp factor, in metres per second
 *
 * The two scales of Star Trek: the cube of the factor in the first series, and
 * factor^(10/3) in the next ones, where it also grows without end near 10. The
 * books give no formula from 9 to 10, only a curve: this one is near the values
 * that they print, such as 3053 times the light for 9.9 (6 % at most, for 9.6).
 */
double mod_space_warp_speed(double factor, int scale)
{
    double power = 3;

    if (factor <= 0)
    {
        return 0;
    }

    if (scale == WARP_NEW)
    {
        power = 10.0 / 3 + ((factor > 9) ? 0.03684678 * pow(-log(10 - fmin(factor, 9.9999)), 1.791275) : 0);
    }

    return LIGHT_SPEED * pow(factor, power);
}

/** @brief The speed that this ship cannot pass without warp */
double mod_space_speed_limit(const SPACE_BODY *body)
{
    const double limit = LIGHT_SPEED * mod_space_config.sublight / 1000;

    return (body->max_speed > 0 && body->max_speed < limit) ? body->max_speed : limit;
}

/** @brief Mass with the fuel, in kg */
double mod_space_total_mass(const SPACE_BODY *body)
{
    return body->mass + body->fuel;
}

/** @brief Its real speed: at warp, that of its field */
VECTOR mod_space_velocity(const SPACE_BODY *body)
{
    return (body->order == ORDER_WARP) ? mod_space_scale(mod_space_to_system(body->orientation, (VECTOR){1, 0, 0}), mod_space_warp_speed(body->wanted[0], mod_space_config.warp_scale))
                                       : body->velocity;
}

/** @brief Where it is at this moment, not before its last change */
VECTOR mod_space_position(const SPACE_BODY *body, int64_t when)
{
    return mod_space_add(body->position, mod_space_scale(mod_space_velocity(body), (double)(when - body->epoch) / SECOND));
}

/** @brief Does it need steps? If not, its path is a line until its next order */
bool mod_space_is_active(const SPACE_BODY *body)
{
    return body->turning || body->order == ORDER_THRUST || (body->order == ORDER_SPEED && !body->holding);
}

/* ---- Engines ---- */

/** @brief Push of the engines in one of the three directions, in newtons. The sign of part tells the side */
static double push(const SPACE_BODY *body, int direction, double part)
{
    return part * body->power * body->thrust[direction * 2 + (part < 0)];
}

/**
 * @brief Time to gain this speed with a push, while the fuel burns
 *
 * @param speed Speed to gain, with the same sign as the push
 * @param force Push in this direction
 * @param mass  Mass now
 * @param burn  Fuel burnt each second
 */
static double time_to_gain(double speed, double force, double mass, double burn)
{
    const double simple = speed * mass / force, part = burn * speed / force;

    /* Rocket equation. expm1() is exact for a small part, but not for 0 */
    return (burn > 0 && part > 1e-12) ? -expm1(-part) * mass / burn : simple;
}

/**
 * @brief Speed and distance given by a push of one newton during this time, while the fuel burns
 *
 * The exact solution for a constant push and a constant consumption: the length
 * of the steps does not change the result.
 */
static void burn_for(double time, double mass, double burn, double *speed, double *distance)
{
    /* A tank can be so heavy that the empty ship has no weight beside it */
    const double part = fmin(burn * time / mass, 1 - 1e-12);

    if (part < 1e-3)
    {
        /* Series of the formulas below, which lose their digits when almost no fuel burns */
        *speed = time / mass * (1 + part / 2 + part * part / 3 + part * part * part / 4 + part * part * part * part / 5);
        *distance = time * time / mass * (1.0 / 2 + part / 6 + part * part / 12 + part * part * part / 20 + part * part * part * part / 30);
    }
    else
    {
        *speed = -log1p(-part) / burn;
        *distance = (time + (mass / burn - time) * log1p(-part)) / burn;
    }
}

/**
 * @brief One step, during which the direction and the push do not change
 *
 * @param body    Ship
 * @param longest Longest time that the step can take, in seconds
 * @param happened What the softcode must know
 * @return Time that it took
 */
static double step(SPACE_BODY *body, double longest, int *happened)
{
    QUATERNION direction = body->orientation;
    double time = longest;

    if (body->turning)
    {
        const double left = angle_between(body->orientation, body->target) / body->turn_rate;

        time = fmin(time, left);
        direction = turn_toward(body->orientation, body->target, body->turn_rate * time / 2);
    }

    const VECTOR speed = mod_space_to_ship(direction, body->velocity);
    const double now[3] = {speed.x, speed.y, speed.z};
    double force[3] = {0, 0, 0}, missing[3] = {0, 0, 0}, burn = 0;
    const double mass = mod_space_total_mass(body);
    int reached = -1;

    for (int i = 0; i < 3; i++)
    {
        if (body->order == ORDER_THRUST)
        {
            force[i] = push(body, i, body->wanted[i]);
        }
        else if (body->order == ORDER_SPEED && (i == 0 || body->assisted))
        {
            missing[i] = ((i == 0) ? body->wanted[0] : 0) - now[i];
            force[i] = (fabs(missing[i]) > 1e-9 * (1 + fabs(body->wanted[0]))) ? push(body, i, (missing[i] < 0) ? -1 : 1) : 0;
        }

        burn += fabs(force[i]) * body->consumption;
    }

    if (burn > 0 && body->fuel <= 0)
    {
        force[0] = force[1] = force[2] = burn = 0;
        *happened |= HAPPENED_FUEL | HAPPENED_DONE;
        body->order = ORDER_NONE;
    }

    if (burn > 0)
    {
        time = fmin(time, body->fuel / burn);
    }

    if (body->order == ORDER_THRUST && body->time_left >= 0)
    {
        time = fmin(time, body->time_left);
    }

    /* The first of the three directions that has its speed */
    for (int i = 0; body->order == ORDER_SPEED && i < 3; i++)
    {
        const double needed = (force[i] != 0) ? time_to_gain(missing[i], force[i], mass, burn) : INFINITY;

        if (needed <= time)
        {
            time = needed;
            reached = i;
        }
    }

    double gained = 0, moved = 0;

    if (force[0] != 0 || force[1] != 0 || force[2] != 0)
    {
        burn_for(time, mass, burn, &gained, &moved);
    }

    const VECTOR pushed = mod_space_to_system(direction, (VECTOR){force[0], force[1], force[2]});
    const VECTOR before = (body->order == ORDER_WARP) ? mod_space_scale(mod_space_to_system(direction, (VECTOR){1, 0, 0}), mod_space_warp_speed(body->wanted[0], mod_space_config.warp_scale))
                                                    : body->velocity;
    VECTOR after = mod_space_add(body->velocity, mod_space_scale(pushed, gained));
    VECTOR way = mod_space_add(mod_space_scale(before, time), mod_space_scale(pushed, moved));

    if (reached >= 0)
    {
        /* Exactly the speed wanted, without the error of the calculation */
        VECTOR exact = mod_space_to_ship(direction, after);

        ((reached == 0) ? &exact.x : (reached == 1) ? &exact.y : &exact.z)[0] = (reached == 0) ? body->wanted[0] : 0;
        after = mod_space_to_system(direction, exact);
    }

    const double limit = fmax(mod_space_speed_limit(body), mod_space_length(body->velocity));

    if (body->order == ORDER_SPEED && mod_space_length(after) > limit)
    {
        /* While it turns, a ship can have too much speed on two sides at once */
        after = mod_space_scale(after, limit / mod_space_length(after));
    }
    else if (gained > 0 && mod_space_length(after) > limit * (1 + 1e-12))
    {
        /* Find the moment when it has this speed: before it, the speed is lower */
        double low = 0;

        for (int i = 0; i < 60; i++)
        {
            const double middle = (low + time) / 2;

            burn_for(middle, mass, burn, &gained, &moved);

            if (mod_space_length(mod_space_add(body->velocity, mod_space_scale(pushed, gained))) > limit)
            {
                time = middle;
            }
            else
            {
                low = middle;
            }
        }

        burn_for(time, mass, burn, &gained, &moved);
        after = mod_space_add(body->velocity, mod_space_scale(pushed, gained));
        after = mod_space_scale(after, limit / mod_space_length(after));
        way = mod_space_add(mod_space_scale(before, time), mod_space_scale(pushed, moved));
        body->order = ORDER_NONE;
        *happened |= HAPPENED_LIMIT;
    }

    body->position = mod_space_add(body->position, way);
    body->velocity = after;
    body->fuel = fmax(0, body->fuel - burn * time);

    if (burn > 0 && body->fuel <= burn * 1e-6)
    {
        /* Less than a microsecond of fuel */
        body->fuel = 0;
        body->order = ORDER_NONE;
        *happened |= HAPPENED_FUEL | HAPPENED_DONE;
    }

    if (body->turning)
    {
        body->orientation = turn_toward(body->orientation, body->target, body->turn_rate * time);

        if (angle_between(body->orientation, body->target) < 1e-6)
        {
            body->orientation = body->target;
            body->turning = false;
            *happened |= HAPPENED_TURNED;
        }
    }

    if (body->order == ORDER_THRUST && body->time_left >= 0)
    {
        body->time_left = fmax(0, body->time_left - time);

        if (body->time_left < 1e-6)
        {
            body->order = ORDER_NONE;
            *happened |= HAPPENED_DONE;
        }
    }

    return time;
}

/**
 * @brief What is left to do for an order of speed
 *
 * @param body  Ship
 * @param stuck Becomes true if the engines cannot reach this speed
 * @return true if nothing is left. A ship without engines on its sides keeps its drift
 */
static bool has_speed(const SPACE_BODY *body, bool *stuck)
{
    const VECTOR speed = mod_space_to_ship(body->orientation, body->velocity);
    const double missing[3] = {body->wanted[0] - speed.x, -speed.y, -speed.z}, small = 2e-9 * (1 + fabs(body->wanted[0]));
    bool done = true;

    for (int i = 0; i < (body->assisted ? 3 : 1); i++)
    {
        const bool can = push(body, i, (missing[i] < 0) ? -1 : 1) != 0;

        *stuck = *stuck || (i == 0 && !can && fabs(missing[i]) > small);
        done = done && (!can || fabs(missing[i]) <= small);
    }

    return done;
}

/**
 * @brief Move a body to this moment
 *
 * @param body Body
 * @param when Moment, not before its last change
 * @return What happened on the way: bits of SPACE_HAPPENED
 */
int mod_space_advance(SPACE_BODY *body, int64_t when)
{
    int happened = 0;

    if (when <= body->epoch)
    {
        return 0;
    }

    const SPACE_BODY before = *body;
    const double limit = mod_space_speed_limit(body);
    double left = (double)(when - body->epoch) / SECOND;

    if (body->order == ORDER_SPEED)
    {
        /* The limit can be lower than when the order was given */
        body->wanted[0] = fmax(-limit, fmin(limit, body->wanted[0]));
    }

    for (int steps = 0; mod_space_is_active(body) && left > 0; steps++)
    {
        double longest = left;

        if (body->turning && body->order != ORDER_NONE && steps < mod_space_config.max_steps)
        {
            /* With thrust or warp, the path depends on the direction at each moment */
            longest = fmax(STEP_ANGLE / body->turn_rate, left / (mod_space_config.max_steps - steps));
        }

        if (body->order == ORDER_SPEED && !body->turning)
        {
            bool stuck = false;
            const bool done = has_speed(body, &stuck);

            if (stuck)
            {
                body->order = ORDER_NONE;
                happened |= HAPPENED_STUCK;
                continue;
            }

            if (done)
            {
                happened |= body->told ? 0 : HAPPENED_DONE;
                body->told = true;
                body->holding = body->assisted;
                body->order = body->assisted ? ORDER_SPEED : ORDER_NONE;
                continue;
            }
        }

        const double took = step(body, fmin(longest, left), &happened);

        left -= took;

        /* Without engines for a direction, or when each step does nothing: the rest is a line */
        if (steps > mod_space_config.max_steps * 4)
        {
            break;
        }
    }

    if (left > 0)
    {
        body->position = mod_space_add(body->position, mod_space_scale(mod_space_velocity(body), left));
    }

    if (!isfinite(mod_space_length(body->position)) || !isfinite(mod_space_length(body->velocity)) || !isfinite(body->fuel))
    {
        /* It must never happen. If it does, the ship stays where it was */
        *body = before;
        body->order = ORDER_NONE;
        body->turning = false;
        happened = HAPPENED_STUCK;
    }

    body->epoch = when;
    return happened;
}

/* ---- From a system to another ---- */

/** @brief Size of a system, in metres */
double mod_space_system_radius(const SPACE_SYSTEM *system)
{
    return (system->id == DEEP_SPACE) ? DEEP_RADIUS : SYSTEM_RADIUS;
}

/** @brief Put a ship in another system: its clock is not the same */
static void change_system(SPACE_BODY *body, SPACE_SYSTEM *system, VECTOR position)
{
    body->system = system;
    body->position = position;
    body->epoch = system->clock;
}

/**
 * @brief Let a ship leave a system, or enter the one that is on its way
 *
 * @param body   Ship, at the present moment of its system
 * @param before Where it was a second ago
 * @return HAPPENED_ARRIVED, HAPPENED_EDGE or 0
 */
int mod_space_cross(SPACE_BODY *body, VECTOR before)
{
    const VECTOR now = mod_space_position(body, body->system->clock);
    SPACE_SYSTEM *found = NULL;
    VECTOR entry = now;
    double first = 2;

    if (body->system->id != DEEP_SPACE)
    {
        if (mod_space_length(now) <= SYSTEM_RADIUS)
        {
            return 0;
        }

        if (body->system->placed)
        {
            change_system(body, mod_space_find_system(DEEP_SPACE), mod_space_add(mod_space_scale(body->system->place, LIGHT_YEAR), now));
            return HAPPENED_ARRIVED;
        }
    }
    else if (mod_space_length(now) <= DEEP_RADIUS)
    {
        const VECTOR way = mod_space_subtract(now, before);
        const double a = mod_space_dot(way, way);

        for (SPACE_SYSTEM *system = mod_space_systems; system && a > 0; system = system->next)
        {
            /* Where does the line of this second enter the sphere of this system? */
            const VECTOR from = mod_space_subtract(before, mod_space_scale(system->place, LIGHT_YEAR));
            const double b = mod_space_dot(from, way), nearest = -b / a;
            const VECTOR closest = mod_space_add(from, mod_space_scale(way, nearest));
            const double inside = SYSTEM_RADIUS * SYSTEM_RADIUS - mod_space_dot(closest, closest);
            const double when = (inside > 0) ? nearest - sqrt(inside / a) : 2;

            /* A ship that just left a system goes away from it: b is positive */
            if (system->id != DEEP_SPACE && system->placed && b < 0 && nearest > 0 && when <= 1 && fmax(when, 0) < first)
            {
                first = fmax(when, 0);
                found = system;
                entry = mod_space_add(from, mod_space_scale(way, first));
            }
        }

        if (!found)
        {
            return 0;
        }

        /* A little inside, so that the roundings do not put it out again */
        const double far = mod_space_length(entry);

        change_system(body, found, (far > SYSTEM_RADIUS * 0.999) ? mod_space_scale(entry, SYSTEM_RADIUS * 0.999 / far) : entry);
        return HAPPENED_ARRIVED;
    }

    /* The end of space */
    change_system(body, body->system, mod_space_scale(now, mod_space_system_radius(body->system) / mod_space_length(now)));
    body->velocity = (VECTOR){0, 0, 0};
    body->order = ORDER_NONE;
    return HAPPENED_EDGE;
}

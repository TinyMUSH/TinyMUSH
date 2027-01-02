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
VECTOR mod_space_cross_product(VECTOR a, VECTOR b)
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
    const VECTOR twice = mod_space_scale(mod_space_cross_product(axis, a), 2);

    return mod_space_add(mod_space_add(a, mod_space_scale(twice, q.w)), mod_space_cross_product(axis, twice));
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
    return body->mass + body->fuel + body->load;
}

/** @brief Part of its engines that works: what the crew chose, and what is not broken */
double mod_space_power(const SPACE_BODY *body)
{
    return body->power * body->work[DEVICE_ENGINE];
}

/** @brief How fast it can turn now, in degrees per second */
double mod_space_turn_rate(const SPACE_BODY *body)
{
    return body->turn_rate * body->work[DEVICE_HELM];
}

/** @brief A body that attracts the others */
bool mod_space_is_heavy(const SPACE_BODY *body)
{
    return body->sort >= SORT_STAR;
}

/** @brief Part of its rotation, in degrees. The longitude 0 is toward x at the moment 0 */
double mod_space_angle(const SPACE_BODY *planet, int64_t when)
{
    return (planet->rotation != 0) ? fmod((double)when / SECOND, fabs(planet->rotation)) / planet->rotation * 360 : 0;
}

/** @brief Density of the air at this distance from the center, in kg/m^3 */
double mod_space_air(const SPACE_BODY *planet, double distance)
{
    const double height = fmax(0, distance - planet->radius);

    return (planet->air_height > 0 && height < planet->air_height * AIR_LAYERS) ? planet->air_density * exp(-height / planet->air_height) : 0;
}

/** @brief Speed of the ground, and of the air, that turn with a planet */
VECTOR mod_space_ground_speed(const SPACE_BODY *planet, VECTOR position)
{
    const double rate = (planet->rotation != 0) ? 2 * M_PI / planet->rotation : 0;

    return (VECTOR){-position.y * rate, position.x * rate, 0};
}

/** @brief Where it points at this moment, in the system */
QUATERNION mod_space_direction(const SPACE_BODY *body, int64_t when)
{
    if (body->holder)
    {
        return multiply(mod_space_direction(body->holder, when), body->orientation);
    }

    return mod_space_is_heavy(body) ? mod_space_from_angles(mod_space_angle(body, when), 0, 0) : body->orientation;
}

/**
 * @brief Orientation of a ship from the horizon of a planet
 *
 * @param position Place, from the center of the planet
 * @param compass  0 toward the north, 90 toward the east
 * @param pitch    Above the horizon
 * @param roll     The left side going up
 */
QUATERNION mod_space_upright(VECTOR position, double compass, double pitch, double roll)
{
    const double longitude = atan2(position.y, position.x) * DEGREES, latitude = atan2(position.z, hypot(position.x, position.y)) * DEGREES;

    /* On the pole at the longitude 0, a ship that points to the heading 180 looks toward the south. Then go down to the latitude */
    const QUATERNION place = multiply(mod_space_from_angles(longitude, 0, 0), mod_space_from_angles(0, latitude - 90, 0));

    return multiply(place, mod_space_from_angles(180 - compass, pitch, roll));
}

/** @brief Its place and its speed at this moment, from what attracts it */
void mod_space_near(const SPACE_BODY *body, int64_t when, VECTOR *position, VECTOR *velocity)
{
    if (body->holder)
    {
        const VECTOR place = mod_space_to_system(mod_space_direction(body->holder, when), body->position);

        if (body->holder == body->primary)
        {
            *position = place;
            *velocity = mod_space_ground_speed(body->holder, place);
        }
        else
        {
            mod_space_near(body->holder, when, position, velocity);
            *position = mod_space_add(*position, place);
        }

        return;
    }

    const double time = (double)(when - body->epoch) / SECOND;

    *position = body->position;
    *velocity = body->velocity;

    if (body->order == ORDER_WARP)
    {
        *velocity = mod_space_scale(mod_space_to_system(body->orientation, (VECTOR){1, 0, 0}), mod_space_warp_speed(body->wanted[0], mod_space_config.warp_scale));
        *position = mod_space_add(*position, mod_space_scale(*velocity, time));
    }
    else
    {
        mod_space_follow_orbit(body->primary ? body->primary->gravity : 0, time, position, velocity);
    }
}

/** @brief The same, in the system */
void mod_space_far(const SPACE_BODY *body, int64_t when, VECTOR *position, VECTOR *velocity)
{
    mod_space_near(body, when, position, velocity);

    for (body = body->primary; body && body->primary; body = body->primary)
    {
        VECTOR place, speed;

        mod_space_near(body, when, &place, &speed);
        *position = mod_space_add(*position, place);
        *velocity = mod_space_add(*velocity, speed);
    }
}

/** @brief Compute its state again, before a change */
void mod_space_settle(SPACE_BODY *body, int64_t when)
{
    if (!body->holder && body->order != ORDER_WARP)
    {
        mod_space_near(body, when, &body->position, &body->velocity);
    }
    else if (!body->holder)
    {
        VECTOR speed;

        mod_space_near(body, when, &body->position, &speed);
    }

    body->epoch = when;
    body->safe = when;
}

/* ---- Gravity ---- */

/**
 * @brief After a change of the planets of a system: their spheres, and the limits of their orbits
 *
 * The sphere of influence of Laplace: a (m/M)^(2/5).
 */
void mod_space_prepare(SPACE_SYSTEM *system)
{
    for (SPACE_BODY *body = mod_space_bodies; body; body = body->next)
    {
        if (body->system == system)
        {
            body->children = body->sibling = NULL;
            body->gravity = (mod_space_is_heavy(body) && (body == system->center || body->primary)) ? GRAVITY_CONSTANT * body->mass : 0;
            body->safe = body->epoch;
        }
    }

    for (SPACE_BODY *body = mod_space_bodies; body; body = body->next)
    {
        if (body->system == system && body->gravity > 0)
        {
            body->sphere = INFINITY;

            if (body->primary)
            {
                const SPACE_ORBIT orbit = mod_space_describe_orbit(body->primary->gravity, body->position, body->velocity);

                body->nearest = orbit.nearest;
                body->farthest = orbit.farthest;
                body->fastest = orbit.fastest;
                body->sphere = (orbit.nearest + orbit.farthest) / 2 * pow(body->mass / body->primary->mass, 0.4);

                /* A small asteroid attracts almost nothing, but a ship can still land on it */
                body->sphere = fmax(body->sphere, body->radius * 2);
                body->sibling = body->primary->children;
                body->primary->children = body;
            }
        }
    }
}

/**
 * @brief Put a body somewhere in a system: it is attracted by the smallest sphere where it is
 *
 * @param body     Body
 * @param system   System
 * @param position Place in the system
 * @param velocity Speed in the system
 */
void mod_space_attach(SPACE_BODY *body, SPACE_SYSTEM *system, VECTOR position, VECTOR velocity)
{
    SPACE_BODY *found = NULL;

    body->system = system;
    body->holder = NULL;
    body->primary = NULL;

    /* What does not fly does not fall either, without an orbit */
    for (SPACE_BODY *next = (body->sort == SORT_SHIP) ? system->center : NULL; next; next = found)
    {
        body->primary = next;
        found = NULL;

        for (SPACE_BODY *child = next->children; child && !found; child = child->sibling)
        {
            VECTOR place, speed;

            mod_space_near(child, system->clock, &place, &speed);
            place = mod_space_subtract(position, place);

            if (mod_space_length(place) < child->sphere)
            {
                found = child;
                position = place;
                velocity = mod_space_subtract(velocity, speed);
            }
        }
    }

    if (body->primary && mod_space_length(position) < 1e-3)
    {
        /* The very center of a planet has no direction */
        position.x = 1e-3;
    }

    body->position = position;
    body->velocity = velocity;
    body->epoch = body->safe = system->clock;
    body->in_air = body->primary && mod_space_air(body->primary, mod_space_length(position)) > 0;
}

/* ---- Engines ---- */

/** @brief Push of the engines in one of the three directions, in newtons. The sign of part tells the side */
static double push(const SPACE_BODY *body, int direction, double part)
{
    return part * mod_space_power(body) * body->thrust[direction * 2 + (part < 0)];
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

/** @brief Gravity that acts on it now: constant times mass, or 0 */
static double pull(const SPACE_BODY *body)
{
    return (body->primary && !body->holder && body->order != ORDER_WARP) ? body->primary->gravity : 0;
}

/** @brief Do its engines work? With warp, the path is a line */
static bool is_pushing(const SPACE_BODY *body)
{
    return body->order == ORDER_THRUST || (body->order == ORDER_SPEED && !body->holding) || body->order >= ORDER_GOTO;
}

/** @brief Does the air brake it? */
static bool is_braked(const SPACE_BODY *body)
{
    return body->in_air && body->drag > 0 && body->order != ORDER_WARP;
}

/**
 * @brief One step, during which the direction and the push do not change
 *
 * Without gravity, the result is exact. With it, the push of the step is given in
 * the middle, between two halves of the orbit: the method of Wisdom and Holman.
 *
 * @param body    Ship
 * @param longest Longest time that the step can take, in seconds
 * @param happened What the softcode must know
 * @return Time that it took, or -1 when the autopilot puts the ship on the ground
 */
static double step(SPACE_BODY *body, double longest, int *happened)
{
    const double gravity = pull(body);
    QUATERNION direction = body->orientation;
    VECTOR coasting = body->velocity;
    double time = longest, force[3] = {0, 0, 0};
    const bool pilot = body->order >= ORDER_GOTO;

    if (pilot)
    {
        const int result = mod_space_pilot(body, time, force);

        if (result == HAPPENED_GROUND)
        {
            return -1;
        }

        if (result)
        {
            /* It takes no time */
            *happened |= result;
            body->changed = body->epoch;
            body->order = ORDER_NONE;
            body->turning = false;
            return 0;
        }
    }

    if (body->turning)
    {
        const double left = angle_between(body->orientation, body->target) / mod_space_turn_rate(body);

        /* With a pilot, the direction only changes a little from a step to the next */
        time = pilot ? time : fmin(time, left);
        direction = turn_toward(body->orientation, body->target, mod_space_turn_rate(body) * time / 2);
    }

    if (gravity > 0 && body->order == ORDER_SPEED)
    {
        /* The engines must also remove what the gravity adds during the step */
        VECTOR place = body->position;

        mod_space_follow_orbit(gravity, time, &place, &coasting);
    }

    const VECTOR speed = mod_space_to_ship(direction, coasting);
    const double now[3] = {speed.x, speed.y, speed.z}, mass = mod_space_total_mass(body);
    double missing[3] = {0, 0, 0}, burn = 0;
    int reached = -1;

    for (int i = 0; i < 3 && is_pushing(body); i++)
    {
        if (pilot)
        {
            /* Already chosen */
        }
        else if (body->order == ORDER_THRUST)
        {
            force[i] = push(body, i, body->wanted[i]);
        }
        else if (i == 0 || body->assisted)
        {
            missing[i] = ((i == 0) ? body->wanted[0] : 0) - now[i];
            force[i] = (fabs(missing[i]) > 1e-9 * (1 + fabs(body->wanted[0]))) ? push(body, i, (missing[i] < 0) ? -1 : 1) : 0;

            if (gravity > 0 && time > 0 && fabs(missing[i]) * mass < fabs(force[i]) * time)
            {
                /* Less than its engines can do: just enough, for the whole step */
                force[i] = missing[i] * mass / time;
            }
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
    for (int i = 0; gravity <= 0 && body->order == ORDER_SPEED && i < 3; i++)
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
    VECTOR after = mod_space_add(body->velocity, mod_space_scale(pushed, gained));

    if (reached >= 0)
    {
        /* Exactly the speed wanted, without the error of the calculation */
        VECTOR exact = mod_space_to_ship(direction, after);

        *((reached == 0) ? &exact.x : (reached == 1) ? &exact.y : &exact.z) = (reached == 0) ? body->wanted[0] : 0;
        after = mod_space_to_system(direction, exact);
    }

    /* The autopilot counts its speed from its goal */
    const double limit = pilot ? LIGHT_SPEED * mod_space_config.sublight / 1000 : fmax(mod_space_speed_limit(body), mod_space_length(body->velocity));

    if ((pilot || body->order == ORDER_SPEED) && mod_space_length(after) > limit)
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
        body->order = ORDER_NONE;
        *happened |= HAPPENED_LIMIT;
    }

    if (body->order == ORDER_WARP)
    {
        body->position = mod_space_add(body->position, mod_space_scale(mod_space_to_system(direction, (VECTOR){1, 0, 0}), time * mod_space_warp_speed(body->wanted[0], mod_space_config.warp_scale)));
    }
    else if (gravity <= 0)
    {
        body->position = mod_space_add(body->position, mod_space_add(mod_space_scale(body->velocity, time), mod_space_scale(pushed, moved)));
        body->velocity = after;
    }
    else
    {
        const VECTOR change = mod_space_subtract(after, body->velocity);
        const VECTOR shift = mod_space_subtract(mod_space_scale(pushed, moved), mod_space_scale(change, time / 2));

        mod_space_follow_orbit(gravity, time / 2, &body->position, &body->velocity);
        body->velocity = mod_space_add(body->velocity, change);

        if (is_braked(body))
        {
            /* The air turns with the planet. This form of the formula never makes the ship go back, even in a long step */
            const VECTOR air = mod_space_ground_speed(body->primary, body->position), wind = mod_space_subtract(body->velocity, air);
            const double brake = mod_space_air(body->primary, mod_space_length(body->position)) * body->drag / (2 * mass);

            body->velocity = mod_space_add(air, mod_space_scale(wind, 1 / (1 + brake * mod_space_length(wind) * time)));
        }

        body->position = mod_space_add(body->position, shift);
        mod_space_follow_orbit(gravity, time / 2, &body->position, &body->velocity);
    }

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
        body->orientation = turn_toward(body->orientation, body->target, mod_space_turn_rate(body) * time);

        if (angle_between(body->orientation, body->target) < 1e-6)
        {
            body->orientation = body->target;
            body->turning = false;
            *happened |= pilot ? 0 : HAPPENED_TURNED;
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
 * @brief Look at an order of speed before a step
 *
 * In assisted mode, it stays active: far from any gravity, the ship only waits for the
 * next turn, and elsewhere its engines fight against the fall. A ship without engines
 * on its sides keeps its drift.
 *
 * @param body Ship with this order
 * @return What happened. Its order is over, or it is holding, if it needs no step
 */
static int check_speed(SPACE_BODY *body)
{
    const VECTOR speed = mod_space_to_ship(body->orientation, body->velocity);
    const double gravity = pull(body), distance = mod_space_length(body->position);
    const double missing[3] = {body->wanted[0] - speed.x, -speed.y, -speed.z};
    const double small = 2e-9 * (1 + fabs(body->wanted[0])) + ((gravity > 0) ? 1e-3 + 0.05 * gravity / (distance * distance) : 0);
    bool done = true;

    for (int i = 0; i < (body->assisted ? 3 : 1); i++)
    {
        const bool can = push(body, i, (missing[i] < 0) ? -1 : 1) != 0;

        if (i == 0 && !can && fabs(missing[i]) > small)
        {
            body->order = ORDER_NONE;
            return HAPPENED_STUCK;
        }

        done = done && (!can || fabs(missing[i]) <= small);
    }

    if (!done)
    {
        return 0;
    }

    const int happened = body->told ? 0 : HAPPENED_DONE;

    body->told = true;
    body->changed = body->epoch;
    body->order = body->assisted ? ORDER_SPEED : ORDER_NONE;
    body->holding = body->assisted && gravity <= 0;
    return happened;
}

/* ---- Meetings ---- */

/** @brief What a ship cannot pass while nobody looks: its present orbit, as far as it is known */
typedef struct
{
    double nearest, farthest, fastest; /**< As in SPACE_ORBIT */
    double push;                       /**< Highest acceleration */
} SPACE_LIMITS;

/** @brief Shortest time to cross this distance */
static double time_to_cross(double gap, double speed, double push)
{
    const double sum = speed + sqrt(speed * speed + 2 * push * gap);

    return (sum > 0) ? 2 * gap / sum : INFINITY;
}

/**
 * @brief Is a ship already at a limit? If not, it can reach it after some time
 *
 * @param gap       Distance to the limit
 * @param tolerance Distance where the ship is there
 * @param faster    As time_to_cross()
 * @param stronger  As time_to_cross()
 * @param soonest   Becomes the time to reach the limit, if it is shorter
 */
static bool is_there(double gap, double tolerance, double faster, double stronger, double *soonest)
{
    if (gap <= tolerance)
    {
        return true;
    }

    *soonest = fmin(*soonest, time_to_cross(gap, faster, stronger));
    return false;
}

/** @brief The limits of a ship: exact while it coasts, only for the present moment when its engines work */
static SPACE_LIMITS find_limits(const SPACE_BODY *body)
{
    SPACE_LIMITS limits = {.farthest = INFINITY};

    if (body->order == ORDER_WARP)
    {
        limits.fastest = mod_space_warp_speed(body->wanted[0], mod_space_config.warp_scale);
    }
    else if (is_pushing(body) || is_braked(body))
    {
        const double distance = mod_space_length(body->position), mass = mod_space_total_mass(body);

        for (int i = 0; i < 3 && is_pushing(body); i++)
        {
            limits.push += fmax(body->thrust[2 * i], body->thrust[2 * i + 1]) * mod_space_power(body) / mass;
        }

        limits.push += pull(body) / (distance * distance);
        limits.fastest = mod_space_length(body->velocity);
    }
    else
    {
        const double gravity = pull(body), distance = mod_space_length(body->position);
        const SPACE_ORBIT orbit = mod_space_describe_orbit(gravity, body->position, body->velocity);
        const double lowest = fmin(distance, fmax(orbit.nearest, body->primary->radius));

        limits.nearest = orbit.nearest;
        limits.farthest = orbit.farthest;
        limits.fastest = sqrt(fmax(0, mod_space_dot(body->velocity, body->velocity) + 2 * gravity * (1 / lowest - 1 / distance)));
    }

    return limits;
}

/** @brief What can bend the way of a body during a second: its lowest distance from the planet, and its engines */
void mod_space_strongest(const SPACE_BODY *body, double *lowest, double *push)
{
    const double distance = mod_space_length(body->position);

    *lowest = distance;
    *push = 0;

    if (is_pushing(body) || is_braked(body))
    {
        const SPACE_LIMITS limits = find_limits(body);

        *push = limits.push + (is_braked(body) ? mod_space_air(body->primary, distance) * body->drag * limits.fastest * limits.fastest / mod_space_total_mass(body) : 0);
    }
    else if (body->primary && body->primary->gravity > 0)
    {
        *lowest = mod_space_describe_orbit(body->primary->gravity, body->position, body->velocity).nearest;
    }

    *lowest = fmax(*lowest, body->primary ? body->primary->radius : 1);
}

/**
 * @brief How long a ship can go before it meets anything
 *
 * @param body   Ship, with a primary
 * @param when   Moment
 * @param limits Limits of its orbit
 * @param met    What it meets at this moment: a bit of SPACE_HAPPENED, or 0
 * @param other  The body of a new sphere
 * @return Seconds
 */
static double look_ahead(const SPACE_BODY *body, int64_t when, const SPACE_LIMITS *limits, int *met, SPACE_BODY **other)
{
    SPACE_BODY *primary = body->primary;
    const bool warp = body->order == ORDER_WARP;
    const double ground = primary->radius, top = (primary->air_density > 0) ? ground + primary->air_height * AIR_LAYERS : 0;
    double soonest = INFINITY;
    VECTOR place, speed;

    mod_space_near(body, when, &place, &speed);

    const double distance = mod_space_length(place);

    /* With its engines, a ship only comes closer to the ground by its own fall, and the round ground goes away from it */
    const double speed_up = (limits->push > 0) ? fabs(mod_space_dot(place, speed)) / distance : limits->fastest;
    const double push_up = (limits->push > 0) ? limits->push + mod_space_dot(speed, speed) / distance : 0;

    *met = 0;
    *other = NULL;

    if (warp && limits->fastest > 0)
    {
        if (is_there(distance - ground * mod_space_config.warp_distance, ground * 1e-3, limits->fastest, 0, &soonest))
        {
            *met = HAPPENED_FIELD;
            return 0;
        }
    }
    else if (limits->nearest <= ground)
    {
        /* On its way up, a ship can touch the ground that it leaves */
        const double height = distance - ground;

        if (height > -1 && mod_space_dot(place, speed) >= 0)
        {
            soonest = fmin(soonest, time_to_cross(fmax(height, 0.1), speed_up, push_up));
        }
        else
        {
            if (is_there(height, 0.1, speed_up, push_up, &soonest))
            {
                *met = HAPPENED_GROUND;
                return 0;
            }
        }
    }

    if (body->in_air)
    {
        if (is_there(top + primary->air_height * 0.1 - distance, 1, speed_up, push_up, &soonest))
        {
            *met = HAPPENED_NO_AIR;
            return 0;
        }
    }
    else if (!warp && limits->nearest < top)
    {
        if (is_there(distance - top, 1, speed_up, push_up, &soonest))
        {
            *met = HAPPENED_AIR;
            return 0;
        }
    }

    /* It leaves a sphere a little farther than where it enters it: it cannot do both without end */
    if (primary->primary && limits->farthest >= primary->sphere)
    {
        if (is_there(primary->sphere * 1.01 - distance, primary->sphere * 1e-4, speed_up, push_up, &soonest))
        {
            *met = HAPPENED_SPHERE;
            return 0;
        }
    }

    for (SPACE_BODY *child = primary->children; child; child = child->sibling)
    {
        if (limits->farthest > child->nearest - child->sphere && limits->nearest < child->farthest + child->sphere)
        {
            VECTOR center;

            mod_space_near(child, when, &center, &speed);
            *other = child;
            if (is_there(mod_space_length(mod_space_subtract(place, center)) - child->sphere, child->sphere * 1e-4, limits->fastest + child->fastest, limits->push, &soonest))
            {
                *met = HAPPENED_SPHERE;
                return 0;
            }
            *other = NULL;
        }
    }
#undef MEET

    return soonest;
}

/** @brief Put a ship on the ground, upright, where it is */
void mod_space_put_down(SPACE_BODY *body, int64_t when)
{
    SPACE_BODY *planet = body->primary;
    const QUATERNION turn = conjugate(mod_space_direction(planet, when));
    const VECTOR up = mod_space_scale(body->position, 1 / mod_space_length(body->position)), front = mod_space_to_system(body->orientation, (VECTOR){1, 0, 0});

    /* Its front, on the horizon: north is z without its vertical part, east is before it */
    const VECTOR north = mod_space_subtract((VECTOR){0, 0, 1}, mod_space_scale(up, up.z)), east = mod_space_cross_product(north, up);
    const double compass = atan2(mod_space_dot(front, east), mod_space_dot(front, north)) * DEGREES;

    body->orientation = body->target = multiply(turn, mod_space_upright(body->position, compass, 0, 0));
    body->position = mod_space_to_system(turn, mod_space_scale(up, planet->radius));
    body->velocity = (VECTOR){0, 0, 0};
    body->holder = planet;
    body->order = ORDER_NONE;
    body->turning = body->holding = body->in_air = false;
}

/** @brief A ship meets something: look_ahead() found it. The ship is computed at this moment */
static void meet(SPACE_BODY *body, int64_t when, int met, SPACE_BODY *other, int *happened, SPACE_REPORT *report)
{
    SPACE_BODY *primary = body->primary;
    VECTOR place = {0, 0, 0}, speed = {0, 0, 0};

    switch (met)
    {
    case HAPPENED_AIR:
    case HAPPENED_NO_AIR:
        body->in_air = (met == HAPPENED_AIR);
        break;

    case HAPPENED_FIELD:
        body->order = ORDER_NONE;
        break;

    case HAPPENED_GROUND:
        report->ground = primary;
        report->speed = mod_space_length(mod_space_subtract(body->velocity, mod_space_ground_speed(primary, body->position)));
        mod_space_put_down(body, when);
        body->changed = when;
        break;

    default:
        report->before = report->before ? report->before : primary;
        mod_space_near(other ? other : primary, when, &place, &speed);

        if (other)
        {
            place = mod_space_scale(place, -1);
            speed = mod_space_scale(speed, -1);
        }

        /* With warp, the real speed follows the field: the ship finds the same one near its next planet */
        body->position = mod_space_add(body->position, place);
        body->velocity = (body->order == ORDER_WARP) ? body->velocity : mod_space_add(body->velocity, speed);
        body->primary = other ? other : primary->primary;
        body->in_air = body->holding = false;
        break;
    }

    *happened |= met;
}

/** @brief A ship on the ground: does it leave it? If not, its engines burn for nothing */
static int stand(SPACE_BODY *body, double time)
{
    const double gravity = body->holder->gravity, mass = mod_space_total_mass(body);
    double lift = 0, burn = 0;
    int happened = 0;

    if (body->holder != body->primary || !is_pushing(body))
    {
        return 0;
    }

    const QUATERNION direction = mod_space_direction(body, body->epoch);
    const VECTOR place = mod_space_to_system(mod_space_direction(body->holder, body->epoch), body->position), up = mod_space_scale(place, 1 / mod_space_length(place));
    const VECTOR sides = mod_space_to_ship(direction, up);
    const double part[3] = {sides.x, sides.y, sides.z};

    for (int i = 0; i < 3; i++)
    {
        /* The autopilot uses all of them */
        const bool thrust = body->order == ORDER_THRUST;
        const double force = thrust ? push(body, i, body->wanted[i]) : (i == 0 || body->assisted || body->order >= ORDER_GOTO) ? push(body, i, part[i]) : 0;

        lift += force * part[i];
        burn += thrust ? fabs(force) * body->consumption : 0;
    }

    if (body->order == ORDER_SPEED && body->wanted[0] * part[0] < 1e-6)
    {
        lift = 0;
    }

    if (lift > gravity * mass / mod_space_dot(place, place) && (burn == 0 || body->fuel > 0))
    {
        /* A little above the ground, so that a rounding does not put it down again at once */
        body->position = mod_space_add(place, mod_space_scale(up, 0.2));
        body->velocity = mod_space_ground_speed(body->holder, place);
        body->orientation = body->target = direction;
        body->in_air = mod_space_air(body->holder, mod_space_length(place)) > 0;
        body->holder = NULL;
        body->safe = body->epoch;
        return HAPPENED_LIFTED;
    }

    if (body->order != ORDER_THRUST)
    {
        body->order = ORDER_NONE;
        return HAPPENED_STUCK;
    }

    body->fuel = fmax(0, body->fuel - burn * time);
    body->time_left = (body->time_left >= 0) ? fmax(0, body->time_left - time) : -1;

    if (burn > 0 && body->fuel <= 0)
    {
        happened = HAPPENED_FUEL | HAPPENED_DONE;
    }
    else if (body->time_left == 0)
    {
        happened = HAPPENED_DONE;
    }

    body->order = happened ? ORDER_NONE : body->order;
    return happened;
}

/** @brief A ship without engines: look for what its orbit meets, as far as this second needs it. True if it met something */
static bool coast(SPACE_BODY *body, int64_t when, int *steps, int *happened, SPACE_REPORT *report)
{
    const SPACE_LIMITS limits = find_limits(body);

    while (body->safe < when && *steps < mod_space_config.max_steps)
    {
        SPACE_BODY *other = NULL;
        int met = 0;
        const double time = look_ahead(body, body->safe, &limits, &met, &other);

        (*steps)++;

        if (met)
        {
            mod_space_settle(body, body->safe);
            meet(body, body->epoch, met, other, happened, report);
            return true;
        }

        body->safe += (time > (double)MAX_CLOCK / SECOND) ? MAX_CLOCK : (int64_t)(time * SECOND) + 1;
    }

    return false;
}

/** @brief Length of the next step of a ship whose engines work, that turns with warp, or that the air brakes */
static double choose_step(const SPACE_BODY *body, double left, int *met, SPACE_BODY **other)
{
    const double gravity = pull(body), speed = mod_space_length(body->velocity), distance = mod_space_length(body->position);
    double longest = (body->order >= ORDER_GOTO) ? fmin(left, mod_space_pilot_step(body)) : left;

    if (body->turning && body->order != ORDER_NONE && body->order < ORDER_GOTO)
    {
        /* With thrust or warp, the path depends on the direction at each moment */
        longest = fmin(longest, STEP_ANGLE / mod_space_turn_rate(body));
    }

    if (body->primary && body->primary->gravity > 0)
    {
        const SPACE_LIMITS limits = find_limits(body);

        longest = fmin(longest, look_ahead(body, body->epoch, &limits, met, other));
    }

    if (gravity > 0)
    {
        longest = fmin(longest, 0.02 * sqrt(distance / gravity) * distance);
    }

    if (is_braked(body))
    {
        const double brake = mod_space_air(body->primary, distance) * body->drag / (2 * mod_space_total_mass(body)) * speed;

        longest = fmin(longest, 0.2 * body->primary->air_height / fmax(speed, 1));
        longest = fmin(longest, (brake > 0) ? 0.2 / brake : INFINITY);
    }

    return longest;
}

/**
 * @brief Move a ship to this moment
 *
 * @param body   Ship
 * @param when   Moment, not before its last change
 * @param report Details of what happened on the way
 * @return Bits of SPACE_HAPPENED
 */
int mod_space_advance(SPACE_BODY *body, int64_t when, SPACE_REPORT *report)
{
    const SPACE_BODY before = *body;
    const double limit = mod_space_speed_limit(body);
    const int most = mod_space_config.max_steps * ((body->order >= ORDER_GOTO) ? 4 : 1);
    int happened = 0, steps = 0;

    if (body->order == ORDER_SPEED)
    {
        /* The limit can be lower than when the order was given */
        body->wanted[0] = fmax(-limit, fmin(limit, body->wanted[0]));
    }

    if (body->holder && when > body->epoch)
    {
        happened = stand(body, (double)(when - body->epoch) / SECOND);
    }

    while (body->epoch < when && !body->holder)
    {
        const double left = (double)(when - body->epoch) / SECOND;
        SPACE_BODY *other = NULL;
        int met = 0;

        if (body->order == ORDER_SPEED && !body->holding && !body->turning)
        {
            happened |= check_speed(body);
        }

        if (!is_pushing(body) && !is_braked(body) && !body->turning)
        {
            /* Its state does not change until it meets something */
            if (!body->primary || body->primary->gravity <= 0 || body->safe >= when || !coast(body, when, &steps, &happened, report))
            {
                break;
            }

            continue;
        }

        double longest = choose_step(body, left, &met, &other);

        if (met)
        {
            meet(body, body->epoch, met, other, &happened, report);
            steps++;

            if (steps < most * 2)
            {
                continue;
            }
        }

        /* As short as needed for the first half of the steps: a take-off or a landing only needs them during a moment.
         * Then long enough to finish */
        if (steps > most / 2)
        {
            longest = fmax(longest, (steps < most) ? left / (most - steps) : left);
        }

        steps++;

        const double took = step(body, fmin(longest, left), &happened);

        if (took < 0)
        {
            /* Do not wait for look_ahead(): without any speed, it would never see that the ship touches the ground */
            meet(body, body->epoch, HAPPENED_GROUND, NULL, &happened, report);
            break;
        }

        if (steps > most * 3)
        {
            /* It must never happen: every step after the last one goes to the end */
            happened |= HAPPENED_STUCK;
            body->order = ORDER_NONE;
            body->turning = false;
            body->epoch = body->safe = when;
            break;
        }

        if (body->order == ORDER_NONE && !body->turning)
        {
            body->changed = body->epoch + llround(took * SECOND);
        }

        if (took >= left)
        {
            body->epoch = when;
        }
        else
        {
            /* The clock has whole microseconds: move the ship to one of them */
            const double exact = took * SECOND;
            const int64_t whole = llround(exact);

            body->position = mod_space_add(body->position, mod_space_scale(body->velocity, ((double)whole - exact) / SECOND));
            body->epoch += whole;
        }

        body->safe = body->epoch;
    }

    if (!isfinite(mod_space_length(body->position)) || !isfinite(mod_space_length(body->velocity)) || !isfinite(body->fuel))
    {
        /* It must never happen. If it does, the ship stays where it was */
        *body = before;
        body->epoch = when;
        body->order = ORDER_NONE;
        body->turning = false;
        happened = HAPPENED_STUCK;
    }

    body->epoch = body->holder ? when : body->epoch;
    report->steps += steps;
    return happened;
}

/* ---- From a system to another ---- */

/** @brief Size of a system, in metres */
double mod_space_system_radius(const SPACE_SYSTEM *system)
{
    return (system->id == DEEP_SPACE) ? DEEP_RADIUS : SYSTEM_RADIUS;
}

/**
 * @brief Let a body leave a system, or enter the one that is on its way
 *
 * @param body Body that no planet attracts, at the present moment of its system
 * @return HAPPENED_ARRIVED, HAPPENED_EDGE or 0
 */
int mod_space_cross(SPACE_BODY *body)
{
    SPACE_SYSTEM *system = body->system, *found = NULL;
    VECTOR now, speed, entry;
    double first = 2;

    if (body->holder || (body->primary && body->primary != system->center))
    {
        return 0;
    }

    mod_space_near(body, system->clock, &now, &speed);

    if (system->id != DEEP_SPACE && mod_space_length(now) <= SYSTEM_RADIUS)
    {
        return 0;
    }

    if (system->id != DEEP_SPACE && system->placed)
    {
        /* At its border: the clock of this system does not count further, and the ship would pass the next one */
        const VECTOR way = mod_space_scale(speed, (double)(system->clock - system->before) / SECOND), from = mod_space_subtract(now, way);
        const double a = mod_space_dot(way, way), b = mod_space_dot(from, way), c = mod_space_dot(from, from) - SYSTEM_RADIUS * SYSTEM_RADIUS;

        if (a > 0 && c < 0)
        {
            now = mod_space_add(from, mod_space_scale(way, fmin(1, (sqrt(b * b - a * c) - b) / a)));
        }

        mod_space_settle(body, system->clock);
        mod_space_attach(body, mod_space_find_system(DEEP_SPACE), mod_space_add(mod_space_scale(system->place, LIGHT_YEAR), now), body->velocity);
        return HAPPENED_ARRIVED;
    }

    if (system->id == DEEP_SPACE && mod_space_length(now) <= DEEP_RADIUS)
    {
        const VECTOR way = mod_space_scale(speed, (double)(system->clock - system->before) / SECOND), before = mod_space_subtract(now, way);
        const double a = mod_space_dot(way, way);

        for (SPACE_SYSTEM *next = mod_space_systems; next && a > 0; next = next->next)
        {
            /* Where does the line of this second enter the sphere of this system? */
            const VECTOR from = mod_space_subtract(before, mod_space_scale(next->place, LIGHT_YEAR));
            const double b = mod_space_dot(from, way), nearest = -b / a;
            const VECTOR closest = mod_space_add(from, mod_space_scale(way, nearest));
            const double inside = SYSTEM_RADIUS * SYSTEM_RADIUS - mod_space_dot(closest, closest);
            const double when = (inside > 0) ? nearest - sqrt(inside / a) : 2;

            /* A ship that just left a system goes away from it: b is positive */
            if (next->id != DEEP_SPACE && next->placed && b < 0 && when <= 1 && fmax(when, 0) < first)
            {
                first = fmax(when, 0);
                found = next;
                entry = mod_space_add(from, mod_space_scale(way, first));
            }
        }

        if (!found)
        {
            return 0;
        }

        /* A little inside, so that the roundings do not put it out again */
        const double far = mod_space_length(entry);

        mod_space_settle(body, system->clock);
        mod_space_attach(body, found, (far > SYSTEM_RADIUS * 0.999) ? mod_space_scale(entry, SYSTEM_RADIUS * 0.999 / far) : entry, body->velocity);
        return HAPPENED_ARRIVED;
    }

    /* The end of space */
    mod_space_settle(body, system->clock);
    body->position = mod_space_scale(now, mod_space_system_radius(system) / mod_space_length(now));
    body->velocity = (VECTOR){0, 0, 0};
    body->order = ORDER_NONE;
    return HAPPENED_EDGE;
}

/**
 * @file space_pilot.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Space engine: the autopilot. It only chooses what the engines do: the ship then flies as with a pilot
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

/** @brief Part of the push kept for the brakes: the rest corrects the errors */
#define BRAKES 0.6

/** @brief What the pilot knows at a moment. Everything is seen from the goal */
typedef struct
{
    VECTOR place;    /**< The ship, from the goal */
    VECTOR speed;    /**< The same for its speed */
    VECTOR fall;     /**< Acceleration of the ship without engines, less the one of the goal */
    VECTOR from;     /**< The ship, in the system */
    double push;     /**< Highest acceleration of the main engine */
    double brake;    /**< The one it counts on to stop */
    double response; /**< Time to correct an error, in seconds */
    double limit;    /**< Highest speed */
    double stop;     /**< Where to stop, from the center of the goal */
    const SPACE_BODY *goal; /**< The one of the order, or the planet around which it is while the ship is far */
} SITUATION;

/** @brief The same direction, with a length of 1 */
static VECTOR direction_of(VECTOR a)
{
    const double size = mod_space_length(a);

    return (size > 0) ? mod_space_scale(a, 1 / size) : (VECTOR){1, 0, 0};
}

/** @brief Acceleration of a body in its system: of its primary on it, of the next one on this primary... */
static VECTOR acceleration_of(const SPACE_BODY *body, int64_t when)
{
    VECTOR sum = {0, 0, 0};

    if (body->holder && body->holder == body->primary)
    {
        /* It turns with the ground */
        VECTOR place, speed;
        const double rate = (body->holder->rotation != 0) ? 2 * M_PI / body->holder->rotation : 0;

        mod_space_near(body, when, &place, &speed);
        sum = mod_space_scale((VECTOR){place.x, place.y, 0}, -rate * rate);
        body = body->holder;
    }

    for (; body && body->primary; body = body->primary)
    {
        VECTOR place, speed;

        mod_space_near(body, when, &place, &speed);

        const double distance = mod_space_length(place);

        sum = mod_space_add(sum, mod_space_scale(place, -body->primary->gravity / (distance * distance * distance)));
    }

    return sum;
}

/** @brief Speed from which it can still stop at this distance, with the time that it needs to turn around */
static double speed_to_stop(const SPACE_BODY *ship, const SITUATION *now, double distance, double closing, VECTOR way)
{
    const VECTOR front = mod_space_to_system(ship->orientation, (VECTOR){1, 0, 0});
    const double angle = acos(fmax(-1, fmin(1, -mod_space_dot(front, way)))) * DEGREES;
    const double turn = (mod_space_turn_rate(ship) > 0) ? angle / mod_space_turn_rate(ship) : 0;
    const double reach = fmax(0, distance - fmax(0, closing) * turn);

    return fmin(now->limit, fmin(sqrt(2 * now->brake * reach), distance / now->response));
}

/**
 * @brief Acceleration to go somewhere and stop there
 *
 * @param ship     Ship
 * @param now      Situation
 * @param way      Direction to go, of length 1
 * @param distance Distance left. Negative: go back
 * @param highest  Highest speed here
 */
static VECTOR go(const SPACE_BODY *ship, const SITUATION *now, VECTOR way, double distance, double highest)
{
    if (distance < 0)
    {
        way = mod_space_scale(way, -1);
        distance = -distance;
    }

    const double closing = mod_space_dot(now->speed, way), stop = speed_to_stop(ship, now, distance, closing, way), speed = fmin(stop, highest);
    const VECTOR side = mod_space_subtract(now->speed, mod_space_scale(way, closing));
    double along = (speed - closing) / now->response;

    if (stop <= highest && stop < now->limit && closing > 0.7 * stop)
    {
        /* It brakes: when it is a little too slow, it only brakes less, and does not turn around again */
        along = fmin(0, along) - now->brake * (closing / fmax(stop, 1e-9)) * fmin(1, closing / fmax(stop, 1e-9));
    }

    return mod_space_add(mod_space_scale(way, along), mod_space_scale(side, -1 / now->response));
}

/** @brief The planet that is the nearest on a line, with all those that turn around this one */
static void find_obstacle(const SPACE_BODY *planet, VECTOR center, int64_t when, VECTOR from, VECTOR to, const SPACE_BODY **found, VECTOR *where, double *nearest)
{
    const VECTOR way = mod_space_subtract(to, from), start = mod_space_subtract(center, from);
    const double size = mod_space_dot(way, way), part = (size > 0) ? mod_space_dot(start, way) / size : 0;
    const double wide = planet->radius * 1.1 + ((planet->air_density > 0) ? planet->air_height * AIR_LAYERS : 0);
    const double ends = fmin(mod_space_length(start), mod_space_length(mod_space_subtract(to, center)));

    /* Between two places near the ground, the way is near the ground too */
    const double clear = fmin(wide, fmax(planet->radius * 1.01, ends * 0.98));
    const VECTOR gap = mod_space_subtract(start, mod_space_scale(way, fmax(0, fmin(1, part))));

    /* What is behind the ship, or behind its goal, is not in the way */
    if (part > 0 && part < 1 && part < *nearest && mod_space_length(gap) < clear)
    {
        *nearest = part;
        *found = planet;
        *where = center;
    }

    for (const SPACE_BODY *child = planet->children; child; child = child->sibling)
    {
        VECTOR place, speed;

        mod_space_near(child, when, &place, &speed);
        find_obstacle(child, mod_space_add(center, place), when, from, to, found, where, nearest);
    }
}

/**
 * @brief Go around the planet that is in the way
 *
 * @param ship    Ship
 * @param now     Situation
 * @param when    Moment
 * @param to      Where it goes, in the system
 * @param goal    Not an obstacle, or NULL
 * @param highest Becomes the highest speed near this planet
 * @return Where to go first
 */
static VECTOR avoid(const SPACE_BODY *ship, const SITUATION *now, int64_t when, VECTOR to, const SPACE_BODY *goal, double *highest)
{
    const SPACE_BODY *planet = NULL;
    VECTOR center = {0, 0, 0};
    double nearest = 2;

    if (ship->system->center)
    {
        find_obstacle(ship->system->center, center, when, now->from, to, &planet, &center, &nearest);
    }

    if (!planet || planet == goal)
    {
        return to;
    }

    const double clear = planet->radius * 1.1 + ((planet->air_density > 0) ? planet->air_height * AIR_LAYERS : 0);
    const VECTOR way = direction_of(mod_space_subtract(to, now->from)), start = mod_space_subtract(now->from, center);
    const double height = mod_space_length(start);
    VECTOR side = mod_space_subtract(start, mod_space_scale(way, mod_space_dot(start, way)));

    if (mod_space_length(side) < height * 1e-3)
    {
        /* Straight behind the planet: every side is as good */
        side = mod_space_cross_product(way, (fabs(way.z) < 0.9) ? (VECTOR){0, 0, 1} : (VECTOR){1, 0, 0});
    }

    side = direction_of(side);

    if (height < clear * 1.5)
    {
        /* Too low to go sideways: up too */
        side = direction_of(mod_space_add(side, direction_of(start)));
        *highest = fmin(*highest, sqrt(now->brake * clear * 0.5));
        return mod_space_add(center, mod_space_scale(side, clear * 2.2));
    }

    *highest = fmin(*highest, sqrt(now->brake * height * 0.5));
    return mod_space_add(center, mod_space_scale(side, clear * 1.4));
}

/** @brief Highest acceleration, by its main engine */
static double main_push(const SPACE_BODY *ship)
{
    return ship->thrust[ENGINE_FORWARD] * mod_space_power(ship) / mod_space_total_mass(ship);
}

/** @brief Look at the ship and its goal */
static SITUATION look(const SPACE_BODY *ship, int64_t when, double time)
{
    SITUATION now = {.push = main_push(ship), .response = fmax(4 * time, 0.2), .limit = mod_space_speed_limit(ship)};
    VECTOR speed, place = {0, 0, 0}, motion = {0, 0, 0};
    VECTOR point = ship->goal_point;
    const SPACE_BODY *goal = ship->goal;

    mod_space_far(ship, when, &now.from, &speed);
    now.fall = acceleration_of(ship, when);
    now.stop = ship->goal_distance;

    /* From far away, what counts is the planet, and not on which side of it its station is now */
    for (const SPACE_BODY *next = goal; next && next->primary && (ship->order <= ORDER_JUMP || ship->order >= ORDER_ORBIT); next = next->primary)
    {
        VECTOR orbit, center;

        mod_space_near(next, when, &orbit, &motion);
        mod_space_far(next->primary, when, &center, &motion);
        orbit = mod_space_add(orbit, (next == ship->goal) ? ship->goal_point : (VECTOR){0, 0, 0});

        if (mod_space_length(mod_space_subtract(now.from, center)) > 3 * mod_space_length(orbit))
        {
            goal = next->primary;
            now.stop = fmax(mod_space_length(orbit), goal->radius * 1.2);
            point = (VECTOR){0, 0, 0};
        }
    }

    now.goal = goal;
    motion = (VECTOR){0, 0, 0};

    if (goal)
    {
        mod_space_far(goal, when, &place, &motion);
        now.fall = mod_space_subtract(now.fall, acceleration_of(goal, when));
    }

    now.place = mod_space_subtract(now.from, mod_space_add(place, point));
    now.speed = mod_space_subtract(speed, motion);
    now.brake = fmax(BRAKES * now.push - mod_space_length(now.fall), 0.1 * now.push);
    return now;
}

/** @brief goto: near a body or a point, and stopped */
static bool pilot_goto(const SPACE_BODY *ship, int64_t when, const SITUATION *now, double time, VECTOR *wanted)
{
    const double left = mod_space_length(now->place) - now->stop;
    double highest = INFINITY;

    if (now->goal == ship->goal && fabs(left) < fmax(1, now->push * time * time) && mod_space_length(now->speed) < fmax(0.5, now->push * time))
    {
        return true;
    }

    const VECTOR to = mod_space_subtract(now->from, now->place), first = avoid(ship, now, when, to, now->goal, &highest);
    VECTOR way = direction_of(mod_space_subtract(first, now->from));

    if (ship->primary && ship->primary != now->goal)
    {
        /* After a take-off, at least 30 degrees above the horizon, unless the goal is there too */
        const double distance = mod_space_length(ship->position), height = distance - ship->primary->radius;
        const VECTOR up = mod_space_scale(ship->position, 1 / distance);
        const double rise = mod_space_dot(way, up);

        if (height < 0.1 * ship->primary->radius && rise < 0.5 && fabs(left) > height)
        {
            way = mod_space_add(mod_space_scale(direction_of(mod_space_subtract(way, mod_space_scale(up, rise))), 0.866), mod_space_scale(up, 0.5));
        }
    }

    *wanted = go(ship, now, way, left, highest);
    return false;
}

/** @brief match: the speed of the goal */
static bool pilot_match(const SITUATION *now, double time, VECTOR *wanted)
{
    *wanted = mod_space_scale(now->speed, -1 / now->response);
    return mod_space_length(now->speed) < fmax(0.1, 0.5 * now->push * time);
}

/** @brief intercept: touch the goal, as fast as possible */
static bool pilot_intercept(const SPACE_BODY *ship, const SITUATION *now, double time, VECTOR *wanted)
{
    const VECTOR way = direction_of(mod_space_scale(now->place, -1));
    const double distance = mod_space_length(now->place), closing = mod_space_dot(now->speed, way);
    const VECTOR side = mod_space_subtract(now->speed, mod_space_scale(way, closing));

    /* Time to go with the push that remains: the speed on the side must be 0 well before */
    const double left = 2 * distance / (fmax(0, closing) + sqrt(closing * closing + 2 * now->push * distance));
    const VECTOR correction = mod_space_scale(side, -4 / fmax(left, 4 * time));
    const double used = fmin(mod_space_length(correction), now->push);

    *wanted = mod_space_add(correction, mod_space_scale(way, (closing < now->limit) ? sqrt(now->push * now->push - used * used) : 0));
    return distance <= fmax(ship->goal_distance, fabs(closing) * time);
}

/** @brief orbit: a circular orbit around the goal, at goal_distance from its center */
static bool pilot_orbit(const SPACE_BODY *ship, int64_t when, const SITUATION *now, double time, VECTOR *wanted)
{
    const double distance = mod_space_length(now->place), gravity = ship->goal->gravity;

    if (ship->primary != ship->goal)
    {
        (void)pilot_goto(ship, when, now, time, wanted);
        return false;
    }

    const VECTOR up = mod_space_scale(now->place, 1 / distance);
    const double climb = mod_space_dot(now->speed, up), round = sqrt(gravity / ship->goal_distance), left = ship->goal_distance - distance;
    VECTOR flat = mod_space_subtract(now->speed, mod_space_scale(up, climb));

    if (mod_space_length(flat) < 0.02 * round)
    {
        /* From rest: toward the east, as the planets turn. Not from the poles */
        flat = mod_space_cross_product((fabs(up.z) < 0.99) ? (VECTOR){0, 0, 1} : (VECTOR){1, 0, 0}, up);
    }

    flat = direction_of(flat);

    /* In the air, go up first */
    const double level = mod_space_dot(now->speed, flat), air = mod_space_air(ship->primary, distance);
    const double target = (air * ship->drag * round * round / (2 * mod_space_total_mass(ship)) > 0.1 * now->push) ? 0 : round;

    /* From 1 near the orbit, where it also has to go around the planet, to 2 far away, where it only brakes. It never asks for more than its brakes */
    const double haste = 2 - ship->goal_distance / (fabs(left) + ship->goal_distance);
    const double fast = copysign(fmin(sqrt(haste * now->brake * fabs(left)), fabs(left) / (2 * now->response)), left);

    *wanted = mod_space_add(mod_space_scale(up, (fast - climb) / now->response - level * level / distance), mod_space_scale(flat, (target - level) / now->response));
    return fabs(left) < fmax(ship->goal_distance * 1e-4, now->push * time * time) && hypot(climb, round - level) < fmax(0.5, now->push * time);
}

/** @brief land: on a place of the goal. The ground itself ends this order */
static bool pilot_land(const SPACE_BODY *ship, int64_t when, const SITUATION *now, double time, VECTOR *wanted)
{
    const SPACE_BODY *planet = ship->goal;
    const double distance = mod_space_length(now->place);

    if (ship->primary != planet || distance > planet->radius * 3)
    {
        (void)pilot_goto(ship, when, now, time, wanted);
        return false;
    }

    /* From the ground, that turns */
    const VECTOR up = mod_space_scale(now->place, 1 / distance), site = mod_space_to_system(mod_space_direction(planet, when), ship->goal_site);
    const VECTOR ground = mod_space_ground_speed(planet, now->place), speed = mod_space_subtract(now->speed, ground);
    const double climb = mod_space_dot(speed, up), height = fmax(0, distance - planet->radius);
    const double angle = acos(fmax(-1, fmin(1, mod_space_dot(up, site)))), far = angle * planet->radius;
    const VECTOR flat = mod_space_subtract(speed, mod_space_scale(up, climb));
    const VECTOR way = direction_of(mod_space_subtract(site, mod_space_scale(up, mod_space_dot(up, site))));

    /* A ship that turns slowly cannot push up and to the side one after the other: it must come more slowly */
    const double brake = now->brake / (1 + 10 / mod_space_turn_rate(ship));

    /* Down only when it is near the place: never under a third of the distance that remains */
    const double near = fmax(50, 8 * now->push * time * time);
    const double wrong = height - ((far > near) ? fmin(near / 2 + (far - near) / 3, planet->radius * 0.2) : 0);
    const double slow = (far > near) ? wrong / now->response : fmax(wrong / (2 * now->response), ship->land_speed * 0.3), fast = sqrt(brake * fabs(wrong));
    const double down = (wrong > 0) ? -fmin(fast, slow) : fmin(fast, -wrong / now->response);
    const double across = fmin(fmin(sqrt(brake * far), far / (2 * now->response)), 0.8 * sqrt((brake + planet->gravity / (distance * distance)) * planet->radius));
    const double level = mod_space_length(mod_space_subtract(now->speed, mod_space_scale(up, mod_space_dot(now->speed, up))));

    /* When it brakes, the speed wanted changes by itself */
    const double braking = (wrong > 0 && climb < 0.7 * down) ? ((fast < slow) ? brake / 2 : -down / (2 * now->response)) : 0;

    *wanted = mod_space_add(mod_space_scale(up, (down - climb) / now->response + braking - level * level / distance), mod_space_scale(mod_space_subtract(mod_space_scale(way, (far > 1) ? across : 0), flat), 1 / now->response));

    /* When the clock is fast, the engines cannot do the last metres */
    return time > 0.5 && far <= near && height < now->push * time * time && mod_space_length(speed) < now->push * time * 2;
}

/**
 * @brief Is the ground too close? Then nothing else counts: go up
 *
 * @param ship   Ship
 * @param now    Situation
 * @param wanted Becomes what the engines must do, from an acceleration without gravity
 */
static bool pull_up(const SPACE_BODY *ship, const SITUATION *now, VECTOR *wanted)
{
    const SPACE_BODY *planet = ship->primary;

    if (!planet || ((ship->order == ORDER_LAND || ship->order == ORDER_INTERCEPT) && ship->goal == planet))
    {
        return false;
    }

    const double distance = mod_space_length(ship->position), height = distance - planet->radius, low = fmin(3000, planet->radius * 0.01);
    const VECTOR up = mod_space_scale(ship->position, 1 / distance);
    const double climb = mod_space_dot(ship->velocity, up), fall = planet->gravity / (distance * distance), brake = fmax(BRAKES * now->push - fall, 0.1 * now->push);

    /* The turn takes time too, and the ship falls more during it */
    const VECTOR front = mod_space_to_system(ship->orientation, (VECTOR){1, 0, 0});
    const double turn = acos(fmax(-1, fmin(1, mod_space_dot(front, up)))) * DEGREES / mod_space_turn_rate(ship);
    const double later = climb - fall * turn, lost = (later < 0) ? -(climb + later) / 2 * turn + later * later / (2 * brake) : 0;

    if (height > low + fmax(0, lost))
    {
        return false;
    }

    *wanted = mod_space_scale(up, fall + ((climb < 200) ? brake : 0));
    return true;
}

/** @brief When an order that starts now has failed: twenty times the time of a straight flight, and some more */
int64_t mod_space_pilot_limit(const SPACE_BODY *ship)
{
    const SITUATION now = look(ship, ship->epoch, 0);
    const double distance = mod_space_length(now.place), time = 2 * sqrt(distance / fmax(now.push, 1e-6)) + distance / now.limit + mod_space_length(now.speed) / fmax(now.push, 1e-6) + 1000;

    return ship->epoch + (int64_t)(fmin(time * 20, (double)MAX_CLOCK / SECOND) * SECOND);
}

/**
 * @brief How long the pilot can keep the same engines
 *
 * @param ship Ship with an order for the autopilot
 * @return Seconds: short near the goal, long far from it
 */
double mod_space_pilot_step(const SPACE_BODY *ship)
{
    if (ship->goal_id < 0)
    {
        return 0.05;
    }

    const SITUATION now = look(ship, ship->epoch, 0);
    double distance = fabs(mod_space_length(now.place) - now.stop);
    const double speed = mod_space_length(now.speed);

    if (ship->order == ORDER_LAND && ship->primary == ship->goal)
    {
        distance = fmin(distance, fmax(1, mod_space_length(now.place) - ship->goal->radius));
    }

    double time = 0.02 * fmin(distance / fmax(speed, 1e-3), sqrt(distance / fmax(now.push, 1e-6)));

    if (ship->order == ORDER_MATCH)
    {
        time = 0.05 * speed / fmax(now.push, 1e-6);
    }
    else if (ship->order == ORDER_ORBIT && ship->primary == ship->goal)
    {
        const double wrong = mod_space_length(mod_space_subtract(now.speed, mod_space_scale(direction_of(now.speed), sqrt(ship->goal->gravity / ship->goal_distance))));

        time = fmax(time, 0.02 * wrong / fmax(now.push, 1e-6));
    }

    if (ship->turning && mod_space_turn_rate(ship) > 0)
    {
        time = fmin(time, 5 / mod_space_turn_rate(ship));
    }

    return fmax(time, 0.02);
}

/**
 * @brief Choose what the engines do during a step
 *
 * @param ship  Ship with an order for the autopilot
 * @param time  Length of the step, in seconds
 * @param force Result: the push in the three directions of the ship, in newtons
 * @return A bit of SPACE_HAPPENED: done, impossible, or on the ground: this order then ends when they touch
 */
int mod_space_pilot(SPACE_BODY *ship, double time, double force[3])
{
    const int64_t when = ship->epoch;

    force[0] = force[1] = force[2] = 0;

    if (ship->goal_id < 0)
    {
        return HAPPENED_STUCK;
    }

    const SITUATION now = look(ship, when, time);
    const double mass = mod_space_total_mass(ship);
    VECTOR wanted = {0, 0, 0};
    bool done = false;

    if (now.push <= 0 || mod_space_turn_rate(ship) <= 0 || when > ship->goal_until || (ship->goal && ship->goal->system != ship->system))
    {
        return HAPPENED_STUCK;
    }

    switch (ship->order)
    {
    case ORDER_MATCH:
        done = pilot_match(&now, time, &wanted);
        break;

    case ORDER_INTERCEPT:
        done = pilot_intercept(ship, &now, time, &wanted);
        break;

    case ORDER_ORBIT:
        done = pilot_orbit(ship, when, &now, time, &wanted);
        break;

    case ORDER_LAND:
        done = pilot_land(ship, when, &now, time, &wanted);
        break;

    default:
        done = pilot_goto(ship, when, &now, time, &wanted);
        break;
    }

    if (done && ship->order == ORDER_LAND)
    {
        /* Just above the ground, and slowly down: it touches it at once */
        const VECTOR up = direction_of(ship->position);

        ship->position = mod_space_scale(up, ship->goal->radius);
        ship->velocity = mod_space_subtract(mod_space_ground_speed(ship->goal, ship->position), mod_space_scale(up, fmin(1, ship->land_speed / 2)));
        return HAPPENED_GROUND;
    }

    if (done && ship->order != ORDER_INTERCEPT)
    {
        /* The rest of the speed is less than what the engines do in a step */
        VECTOR rest = now.speed;

        if (ship->order == ORDER_ORBIT)
        {
            const VECTOR up = direction_of(ship->position), flat = mod_space_subtract(now.speed, mod_space_scale(up, mod_space_dot(now.speed, up)));

            rest = mod_space_subtract(now.speed, mod_space_scale(direction_of(flat), sqrt(ship->goal->gravity / mod_space_length(ship->position))));
        }

        ship->velocity = mod_space_subtract(ship->velocity, rest);
        return HAPPENED_DONE;
    }

    if (done)
    {
        return HAPPENED_DONE;
    }

    if (!pull_up(ship, &now, &wanted))
    {
        /* The engines must also fight against the gravity, and first of all: with what remains, the ship goes where it wants */
        const double a = mod_space_dot(wanted, wanted), b = mod_space_dot(wanted, now.fall), c = mod_space_dot(now.fall, now.fall) - now.push * now.push;
        const double part = (a > 0 && c < 0) ? (b + sqrt(b * b - a * c)) / a : 1;

        wanted = mod_space_subtract(mod_space_scale(wanted, fmin(1, part)), now.fall);
    }

    const double size = mod_space_length(wanted);

    if (size > now.push)
    {
        wanted = mod_space_scale(wanted, now.push / size);
    }

    const VECTOR sides = mod_space_to_ship(ship->orientation, wanted);
    const double parts[3] = {sides.x, sides.y, sides.z};

    for (int i = 0; i < 3; i++)
    {
        const double strongest = ship->thrust[2 * i + (parts[i] < 0)] * mod_space_power(ship);

        force[i] = copysign(fmin(fabs(parts[i]) * mass, strongest), parts[i]);
    }

    /* Point the main engine where the push is needed: the shortest turn from the present front */
    if (size > 0.02 * now.push)
    {
        const VECTOR front = {1, 0, 0}, axis = mod_space_cross_product(front, sides);
        const double cosine = mod_space_dot(front, sides) / mod_space_length(sides), sine = mod_space_length(axis);
        const double half = acos(fmax(-1, fmin(1, cosine))) / 2;
        const VECTOR around = (sine > 1e-12 * size) ? direction_of(axis) : (VECTOR){0, 0, 1};

        ship->target = mod_space_combine(ship->orientation, (QUATERNION){cos(half), around.x * sin(half), around.y * sin(half), around.z * sin(half)});
        ship->turning = half * 2 * DEGREES > 0.01;
    }

    return 0;
}

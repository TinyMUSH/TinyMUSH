/**
 * @file space_orbit.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Space engine: orbits around one body, by formulas. Nothing here knows the game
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

#define RADIANS (M_PI / 180.0)

/**
 * @brief The functions of Stumpff, C and S, that give the same formulas to every sort of orbit
 *
 * z is positive for an ellipse, 0 for a parabola, and negative for a hyperbola.
 */
static void stumpff(double z, double *c, double *s)
{
    if (fabs(z) < 0.1)
    {
        /* Near 0, the formulas below subtract almost equal numbers. Horner form of 1/2! - z/4! + z^2/6!... */
        *c = 0;
        *s = 0;

        for (int n = 8; n >= 0; n--)
        {
            *c = 1 - *c * z / ((2 * n + 3) * (2 * n + 4));
            *s = 1 - *s * z / ((2 * n + 4) * (2 * n + 5));
        }

        *c /= 2;
        *s /= 6;
    }
    else if (z > 0)
    {
        const double root = sqrt(z), half = sin(root / 2);

        *c = 2 * half * half / z;
        *s = (root - sin(root)) / (z * root);
    }
    else
    {
        const double root = sqrt(-z), half = sinh(root / 2);

        *c = 2 * half * half / -z;
        *s = (sinh(root) - root) / (-z * root);
    }
}

/**
 * @brief Where a body without thrust is after some time, around a body that attracts it
 *
 * Kepler's equation with the universal variable, as in Bate, Mueller and White,
 * Fundamentals of Astrodynamics, chapter 4. The equation always grows, so its
 * only solution is kept between two limits: Newton's method cannot lose it.
 *
 * @param gravity  Gravitational constant times the mass of the center
 * @param time     Seconds, also negative
 * @param position Place from the center. Changed
 * @param velocity Speed. Changed
 */
void mod_space_follow_orbit(double gravity, double time, VECTOR *position, VECTOR *velocity)
{
    const VECTOR r0 = *position, v0 = *velocity;
    const double distance = mod_space_length(r0), root = sqrt(gravity);

    if (time == 0)
    {
        return;
    }

    if (gravity <= 0 || distance <= 0)
    {
        *position = mod_space_add(r0, mod_space_scale(v0, time));
        return;
    }

    /* 1/a: positive for an ellipse */
    const double radial = mod_space_dot(r0, v0) / root, alpha = 2 / distance - mod_space_dot(v0, v0) / gravity;

    if (alpha > 0)
    {
        /* Whole turns change nothing */
        time = remainder(time, 2 * M_PI / (root * alpha * sqrt(alpha)));
    }

    const double wanted = root * time, side = (time < 0) ? -1 : 1;
    double x = (alpha > 0) ? wanted * alpha : wanted / distance, low = 0, high = INFINITY, c = 0, s = 0, z = 0, far = distance;

    if (alpha < 0)
    {
        /* A hyperbola: this guess is right after a long time, where the other one is much too big */
        const double size = sqrt(-1 / alpha);
        const double guess = -2 * wanted * alpha * side / (radial * side + size * (1 - distance * alpha));

        if (guess > 1 && isfinite(guess))
        {
            x = side * size * log(guess);
        }
    }

    /* |x| is between low and high */
    for (int i = 0; i < 200; i++)
    {
        z = alpha * x * x;
        stumpff(z, &c, &s);

        const double value = radial * x * x * c + (1 - alpha * distance) * x * x * x * s + distance * x - wanted;

        far = x * x * c + radial * x * (1 - z * s) + distance * (1 - z * c);

        if (!isfinite(value) || value * side > 0)
        {
            high = fabs(x);
        }
        else
        {
            low = fabs(x);
        }

        double next = x - value / far;

        /* Far from the solution of a hyperbola, Newton's method only comes back slowly: cut in the middle now and then */
        if (!isfinite(next) || fabs(next) > high || fabs(next) < low || next * side < 0 || (i % 4 == 3 && isfinite(high) && high > 2 * low))
        {
            next = side * (isfinite(high) ? (low + high) / 2 : 2 * low + 1);
        }

        const double change = fabs(next - x);

        x = next;

        if (change <= 1e-15 * fabs(x) || (isfinite(high) && high - low <= 1e-15 * high))
        {
            break;
        }
    }

    z = alpha * x * x;
    stumpff(z, &c, &s);

    const double f = 1 - x * x * c / distance, g = time - x * x * x * s / root;
    const VECTOR r = mod_space_add(mod_space_scale(r0, f), mod_space_scale(v0, g));

    far = mod_space_length(r);

    const double df = root * x * (z * s - 1) / (far * distance), dg = 1 - x * x * c / far;

    *position = r;
    *velocity = mod_space_add(mod_space_scale(r0, df), mod_space_scale(v0, dg));
}

/**
 * @brief The limits of an orbit: they tell what the ship can never meet
 *
 * @param gravity  Gravitational constant times the mass of the center
 * @param position Place from the center
 * @param velocity Speed
 * @return Nearest and farthest distances, highest speed, period, angles
 */
SPACE_ORBIT mod_space_describe_orbit(double gravity, VECTOR position, VECTOR velocity)
{
    const double distance = mod_space_length(position), squared = mod_space_dot(velocity, velocity);
    const VECTOR turn = mod_space_cross_product(position, velocity);
    const double momentum = mod_space_dot(turn, turn) / gravity, alpha = 2 / distance - squared / gravity;
    const double radial = mod_space_dot(position, velocity);

    /* Vector toward the nearest point, as long as the eccentricity */
    const VECTOR axis = mod_space_subtract(mod_space_scale(position, squared / gravity - 1 / distance), mod_space_scale(velocity, radial / gravity));
    const double eccentricity = mod_space_length(axis), flat = mod_space_length(turn);

    SPACE_ORBIT orbit = {.nearest = momentum / (1 + eccentricity), .eccentricity = eccentricity, .farthest = INFINITY, .period = INFINITY};

    if (alpha > 0)
    {
        orbit.farthest = 2 / alpha - orbit.nearest;
        orbit.period = 2 * M_PI / (sqrt(gravity * alpha) * alpha);
    }

    /* The inverse: on a line toward the center, the nearest point is the center itself */
    orbit.fastest = sqrt(fmax(0, squared + 2 * gravity * (1 / fmax(orbit.nearest, distance * 1e-9) - 1 / distance)));
    orbit.inclination = (flat > 0) ? acos(fmax(-1, fmin(1, turn.z / flat))) / RADIANS : 0;
    return orbit;
}

/**
 * @brief Place and speed on an orbit given by its usual elements
 *
 * @param gravity  Gravitational constant times the mass of the center
 * @param elements Half of the great axis in metres, eccentricity under 1, then in degrees: inclination, longitude of the
 *                 ascending node, argument of the nearest point, mean anomaly
 * @param position Result
 * @param velocity Result
 */
void mod_space_from_elements(double gravity, const double elements[6], VECTOR *position, VECTOR *velocity)
{
    const double a = elements[0], e = elements[1], i = elements[2] * RADIANS, node = elements[3] * RADIANS, near = elements[4] * RADIANS;
    const double mean = remainder(elements[5] * RADIANS, 2 * M_PI);
    double low = -M_PI, high = M_PI, anomaly = mean;

    /* Kepler's equation, between two limits as above */
    for (int n = 0; n < 100; n++)
    {
        const double value = anomaly - e * sin(anomaly) - mean;

        *((value > 0) ? &high : &low) = anomaly;

        double next = anomaly - value / (1 - e * cos(anomaly));

        next = (next > high || next < low) ? (low + high) / 2 : next;

        if (fabs(next - anomaly) < 1e-15)
        {
            break;
        }

        anomaly = next;
    }

    const double side = sqrt((1 - e) * (1 + e)), rate = sqrt(gravity / a) / (1 - e * cos(anomaly));
    const double x = a * (cos(anomaly) - e), y = a * side * sin(anomaly), vx = -rate * sin(anomaly), vy = rate * side * cos(anomaly);

    /* The directions of the nearest point, and of the orbit there */
    const VECTOR p = {cos(node) * cos(near) - sin(node) * sin(near) * cos(i), sin(node) * cos(near) + cos(node) * sin(near) * cos(i), sin(near) * sin(i)};
    const VECTOR q = {-cos(node) * sin(near) - sin(node) * cos(near) * cos(i), -sin(node) * sin(near) + cos(node) * cos(near) * cos(i), cos(near) * sin(i)};

    *position = mod_space_add(mod_space_scale(p, x), mod_space_scale(q, y));
    *velocity = mod_space_add(mod_space_scale(p, vx), mod_space_scale(q, vy));
}

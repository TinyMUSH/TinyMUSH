/**
 * @file space_device.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Space engine: the devices of a ship, their energy, and the damage
 * @ingroup modules
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 * Nothing here knows the game: space.c has the rights and runs the events.
 *
 * A ship without any device works as before: its engines, its sensors and its
 * helm are always at their best. A device limits what it controls.
 */

#include "config.h"
#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"

#include "space.h"

#include <math.h>
#include <string.h>

#define MOST_DEVICES 50 /**< For a ship */
#define SLOWEST_HELM 0.02 /**< A ship without helm still turns a little: the autopilot divides by it */

const char *const mod_space_device_sorts[DEVICE_COUNT] = {"reactor", "battery", "engine", "warp", "helm", "sensors", "shield", "beam", "launcher", "other"};
const char *const mod_space_sides[ENGINE_COUNT] = {"front", "back", "left", "right", "top", "bottom"};

/* ---- List ---- */

/** @brief The device of a ship that has this name, or NULL */
SPACE_DEVICE *mod_space_find_device(const SPACE_BODY *ship, const char *name)
{
    for (int i = 0; i < ship->device_count; i++)
    {
        if (!strcasecmp(ship->devices[i].name, name))
        {
            return &ship->devices[i];
        }
    }

    return NULL;
}

/** @brief Add a device to a ship. NULL if it has too many of them */
SPACE_DEVICE *mod_space_add_device(SPACE_BODY *ship, const char *name, SPACE_DEVICE_SORT sort)
{
    if (ship->device_count >= MOST_DEVICES)
    {
        return NULL;
    }

    ship->devices = XREALLOC(ship->devices, sizeof(SPACE_DEVICE) * (ship->device_count + 1), "devices");

    SPACE_DEVICE *device = &ship->devices[ship->device_count++];

    *device = (SPACE_DEVICE){.sort = sort, .health = 1, .share = 1, .level = 1, .angle = 180, .push = 100, .side = -1};
    XSTRNCPY(device->name, name, DEVICE_NAME_SIZE - 1);
    return device;
}

/** @brief Take a device out of a ship */
void mod_space_remove_device(SPACE_BODY *ship, SPACE_DEVICE *device)
{
    const int i = (int)(device - ship->devices);

    XMEMMOVE(device, device + 1, sizeof(SPACE_DEVICE) * (ship->device_count - i - 1));
    ship->device_count--;
    mod_space_use_devices(ship);
}

/** @brief Is there nothing left of its hull? */
bool mod_space_is_wreck(const SPACE_BODY *body)
{
    return body->hull > 0 && body->damage >= body->hull;
}

/** @brief What the devices let the ship do: the mean of those of the same sort */
void mod_space_use_devices(SPACE_BODY *ship)
{
    double sum[DEVICE_COUNT] = {0};
    int count[DEVICE_COUNT] = {0};

    for (int i = 0; i < ship->device_count; i++)
    {
        sum[ship->devices[i].sort] += ship->devices[i].level;
        count[ship->devices[i].sort]++;
    }

    for (int i = 0; i < DEVICE_COUNT; i++)
    {
        ship->work[i] = mod_space_is_wreck(ship) ? 0 : count[i] ? sum[i] / count[i] : 1;
    }

    ship->work[DEVICE_HELM] = fmax(SLOWEST_HELM, ship->work[DEVICE_HELM]);
}

/* ---- Energy ---- */

/** @brief Energy that a device wants now, in watts. A full weapon or shield wants nothing */
static double wants(const SPACE_BODY *ship, const SPACE_DEVICE *device)
{
    double missing = 0;

    if (device->health <= 0 || device->share <= 0)
    {
        return 0;
    }

    switch (device->sort)
    {
    case DEVICE_REACTOR:
    case DEVICE_BATTERY:
        return 0;

    case DEVICE_ENGINE:
        return (ship->order != ORDER_NONE && ship->order != ORDER_WARP && !ship->holding) ? device->demand : 0;

    case DEVICE_WARP:
        return (ship->order == ORDER_WARP) ? device->demand : 0;

    case DEVICE_HELM:
        return (ship->turning || ship->order >= ORDER_GOTO) ? device->demand : 0;

    case DEVICE_BEAM:
    case DEVICE_LAUNCHER:
        return (device->charge < 1) ? device->demand : 0;

    case DEVICE_SHIELD:
        for (int i = 0; i < ENGINE_COUNT; i++)
        {
            missing += device->capacity - device->sides[i];
        }

        return (missing > 0) ? device->demand : 0;

    default:
        return device->demand;
    }
}

/** @brief Give a shield its energy: the same for each side that needs it */
static void fill_shield(SPACE_DEVICE *shield, double energy)
{
    for (int turn = 0; turn < ENGINE_COUNT && energy > 0; turn++)
    {
        int open = 0;
        const double before = energy;

        for (int i = 0; i < ENGINE_COUNT; i++)
        {
            open += shield->sides[i] < shield->capacity;
        }

        for (int i = 0; i < ENGINE_COUNT && open; i++)
        {
            const double given = fmin(before / open, fmax(0, shield->capacity - shield->sides[i]));

            shield->sides[i] += given;
            energy -= given;
        }

        energy = open ? energy : 0;
    }
}

/**
 * @brief Share the energy of a ship between its devices, during some time
 *
 * With too little of it, each device gets a part that follows its share, but
 * never more than what it wants: the rest goes to the others. A ship without
 * reactor nor battery does not count its energy.
 *
 * @param ship Ship
 * @param time Seconds
 */
void mod_space_run_devices(SPACE_BODY *ship, double time)
{
    double wanted[MOST_DEVICES], given[MOST_DEVICES] = {0};
    double made = 0, stored = 0, needed = 0;
    bool counted = false;

    if (ship->device_count == 0 || time <= 0)
    {
        return;
    }

    for (int i = 0; i < ship->device_count; i++)
    {
        const SPACE_DEVICE *device = &ship->devices[i];

        wanted[i] = mod_space_is_wreck(ship) ? 0 : wants(ship, device);
        needed += wanted[i];
        made += (device->sort == DEVICE_REACTOR) ? device->output * device->health * fmin(1, device->share) : 0;
        stored += (device->sort == DEVICE_BATTERY && device->health > 0) ? device->charge : 0;
        counted = counted || device->sort == DEVICE_REACTOR || device->sort == DEVICE_BATTERY;
    }

    double left = counted ? fmin(needed, made + stored / time) : needed;
    const double used = left;

    if (left >= needed)
    {
        XMEMCPY(given, wanted, sizeof(double) * ship->device_count);
        left = 0;
    }

    /* Each turn, at least one device has all that it wants, or nothing is left */
    for (int turn = 0; turn < ship->device_count && left > 1e-9 * needed; turn++)
    {
        const double before = left;
        double shares = 0;

        for (int i = 0; i < ship->device_count; i++)
        {
            shares += (given[i] < wanted[i]) ? ship->devices[i].share : 0;
        }

        for (int i = 0; i < ship->device_count && shares > 0; i++)
        {
            const double more = (given[i] < wanted[i]) ? fmin(wanted[i] - given[i], before * ship->devices[i].share / shares) : 0;

            given[i] += more;
            left -= more;
        }
    }

    /* What the reactors do not give comes from the batteries, and what is too much goes there */
    double balance = (made - used) * time;

    ship->energy_made = made;
    ship->energy_used = used;

    for (int i = 0; i < ship->device_count; i++)
    {
        SPACE_DEVICE *device = &ship->devices[i];
        const double energy = given[i] * time * device->health;

        device->level = (device->share <= 0 && device->demand > 0) ? 0 : device->health * ((wanted[i] > 0) ? given[i] / wanted[i] : 1);

        if (device->sort == DEVICE_BATTERY && device->health > 0)
        {
            const double after = fmax(0, fmin(device->capacity, device->charge + balance));

            balance -= after - device->charge;
            device->charge = after;
        }
        else if (device->sort == DEVICE_BEAM || device->sort == DEVICE_LAUNCHER)
        {
            /* Without any energy to count, a weapon is always ready */
            device->charge = (device->energy <= 0 || device->demand <= 0) ? 1 : fmin(1, device->charge + energy / device->energy);
        }
        else if (device->sort == DEVICE_SHIELD)
        {
            fill_shield(device, energy);
        }
    }

    mod_space_use_devices(ship);

    if (ship->order == ORDER_WARP && ship->wanted[0] > ship->max_warp * ship->work[DEVICE_WARP])
    {
        mod_space_settle(ship, ship->system->before);
        ship->wanted[0] = ship->max_warp * ship->work[DEVICE_WARP];
        ship->order = (ship->wanted[0] > 0) ? ORDER_WARP : ORDER_NONE;
    }
}

/* ---- Damage ---- */

/** @brief A number from 0 to 1 that nobody can predict */
double mod_space_chance(void)
{
    return (double)random_range(0, 1000000) / 1000000;
}

/**
 * @brief Something hits a ship: its shields, then its hull, then its devices
 *
 * @param ship   Ship
 * @param energy In joules
 * @param from   Where it comes from, in the directions of the ship
 * @param hit    What it did
 */
void mod_space_hurt(SPACE_BODY *ship, double energy, VECTOR from, SPACE_HIT *hit)
{
    const double part[3] = {from.x, from.y, from.z};
    int axis = 0;
    const bool wreck = mod_space_is_wreck(ship);

    for (int i = 1; i < 3; i++)
    {
        axis = (fabs(part[i]) > fabs(part[axis])) ? i : axis;
    }

    /* Never something that is not a number: the ship would keep it */
    energy = (energy > 0) ? fmin(energy, 1e30) : 0;
    *hit = (SPACE_HIT){.energy = energy, .side = axis * 2 + (part[axis] < 0)};

    for (int i = 0; i < ship->device_count && energy > 0; i++)
    {
        SPACE_DEVICE *shield = &ship->devices[i];

        if (shield->sort == DEVICE_SHIELD && shield->health > 0 && shield->share > 0 && !wreck)
        {
            const double taken = fmin(energy, shield->sides[hit->side]);

            shield->sides[hit->side] -= taken;
            hit->shield += taken;
            energy -= taken;
        }
    }

    hit->hull = energy;
    ship->damage = fmin(1e30, ship->damage + energy);

    if (ship->hull > 0 && energy > 0 && !wreck)
    {
        const double strength = fmin(1, energy / ship->hull);

        /* A stronger shot breaks more things */
        for (int blow = 0; blow < 1 + (int)(strength * 5) && ship->device_count > 0 && hit->broken_count < MOST_BROKEN; blow++)
        {
            double sum = 0, chosen = 0;
            int i = 0;

            for (int pass = 0; pass < 2; pass++)
            {
                for (i = 0; i < ship->device_count; i++)
                {
                    const int side = ship->devices[i].side;
                    const double weight = (ship->devices[i].health <= 0) ? 0 : (side == hit->side) ? 5 : (side < 0) ? 2 : 1;

                    if (pass == 0)
                    {
                        sum += weight;
                    }
                    else if ((chosen -= weight) < 0)
                    {
                        break;
                    }
                }

                chosen = (pass == 0) ? mod_space_chance() * sum * 0.999999 : chosen;
            }

            if (sum <= 0 || i >= ship->device_count)
            {
                break;
            }

            SPACE_DEVICE *device = &ship->devices[i];

            device->health = fmax(0, device->health - strength * (0.5 + 1.5 * mod_space_chance()));
            device->health = (device->health < 0.01) ? 0 : device->health;
            device->level = fmin(device->level, device->health);

            /* Each device once in the list, even if it was hit twice */
            int place = 0;

            while (place < hit->broken_count && hit->broken[place] != i)
            {
                place++;
            }

            hit->broken[place] = i;
            hit->broken_count += (place == hit->broken_count);
        }
    }

    hit->destroyed = !wreck && mod_space_is_wreck(ship);
    mod_space_use_devices(ship);
    ship->holding = false;
}

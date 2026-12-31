/**
 * @file space.h
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Space engine: systems, bodies and what each file gives to the others
 * @ingroup modules
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#define LIGHT_SPEED 299792458.0   /**< Metres per second */
#define LIGHT_YEAR 9460730472580800.0 /**< Metres */
#define SYSTEM_RADIUS 1e14        /**< Size of a system, in metres. A double has a precision of 16 mm there */
#define DEEP_RADIUS 1e21          /**< Size of the space between the systems */
#define DEEP_SPACE 0              /**< Number of the system that is between the others */
#define SECOND 1000000LL          /**< The clocks are in microseconds: a difference between two moments is exact */
#define MAX_CLOCK (INT64_MAX / 4) /**< 73000 years */
#define MAX_FACTOR 1e6            /**< Fastest time of a system */
#define MIN_FACTOR 1e-3           /**< Slowest one */
#define SPACE_NAME_SIZE 64        /**< Name of a system or a body, with its end */

/** @brief Place, speed or direction: x and y in the plane of the system, z to the north */
typedef struct
{
    double x, y, z;
} VECTOR;

/** @brief Orientation: turns the directions of the ship (x forward, y left, z up) to those of the system */
typedef struct
{
    double w, x, y, z;
} QUATERNION;

/** @brief What a ship is asked to do with its engines */
typedef enum
{
    ORDER_NONE,   /**< It coasts */
    ORDER_THRUST, /**< Part of the thrust in three directions */
    ORDER_SPEED,  /**< Reach a speed toward the front */
    ORDER_WARP,   /**< Faster than light, straight ahead */
} SPACE_ORDER;

/** @brief Sort of body */
typedef enum
{
    SORT_SHIP,
    SORT_STATION,
    SORT_COUNT,
} SPACE_SORT;

/** @brief Something that happened during a step, for the softcode */
typedef enum
{
    HAPPENED_DONE = 1,  /**< The order of the engines is finished */
    HAPPENED_TURNED = 2, /**< The ship has its new direction */
    HAPPENED_FUEL = 4,  /**< No more fuel */
    HAPPENED_LIMIT = 8, /**< The ship cannot go faster: its order is over */
    HAPPENED_ARRIVED = 32, /**< It went into another system */
    HAPPENED_EDGE = 64,  /**< It is stopped by the end of space */
    HAPPENED_STUCK = 16, /**< Its engines cannot do what was asked: its order is over */
} SPACE_HAPPENED;

/** @brief Directions of the engines, in the order of `thrust` */
enum
{
    ENGINE_FORWARD,
    ENGINE_BACK,
    ENGINE_LEFT,
    ENGINE_RIGHT,
    ENGINE_UP,
    ENGINE_DOWN,
    ENGINE_COUNT
};

/** @brief A star system, or the space between them */
typedef struct space_system
{
    int id;
    char name[SPACE_NAME_SIZE];
    bool placed;    /**< It has a place in the galaxy: ships can come and go without a gate */
    VECTOR place;   /**< In the galaxy, in light years */
    int64_t clock;  /**< Its time, in microseconds */
    int64_t before; /**< The same, a second ago */
    double factor;  /**< Seconds of space for one second of the game */
    bool stopped;   /**< Its time does not pass */
    struct space_system *next;
} SPACE_SYSTEM;

/** @brief A ship, a station... */
typedef struct space_body
{
    int id;
    int object; /**< Object of the game, or NOTHING */
    SPACE_SORT sort;
    SPACE_SYSTEM *system;
    char name[SPACE_NAME_SIZE]; /**< Used without an object */

    double mass;   /**< Without its fuel, in kg */
    double radius; /**< In metres */

    /* What its engines can do: only a builder gives it */
    double thrust[ENGINE_COUNT]; /**< In newtons */
    double turn_rate;            /**< In degrees per second */
    double fuel, fuel_max;       /**< In kg */
    double consumption;          /**< Fuel for a push of one newton during one second, in kg. 0: it never needs any */
    double max_speed;            /**< Slower than light, in m/s. 0: the limit of the game */
    double max_warp;             /**< 0: never faster than light */

    /* What the ship chooses */
    double power;  /**< Part of the engines that works, from 0 to 1 */
    bool assisted; /**< It goes where it points, and brakes by itself */

    /* Motion: true at the moment `epoch`. A ship that coasts does not change it */
    int64_t epoch;
    VECTOR position, velocity;
    QUATERNION orientation;

    SPACE_ORDER order;
    double wanted[3];  /**< Parts of the thrust (forward, left, up), speed, or warp factor */
    double time_left;  /**< For ORDER_THRUST, in seconds. Negative: no end */
    bool holding;      /**< Assisted, with the speed asked: nothing to do until it turns */
    bool told;         /**< The softcode knows that this order is done */
    bool turning;
    QUATERNION target; /**< Direction wanted */

    struct space_body *next;
} SPACE_BODY;

/** @brief Parameters of the module */
typedef struct
{
    int max_systems, max_bodies;
    int warp_scale;      /**< WARP_NEW or WARP_OLD */
    int sublight;        /**< Limit without warp, in thousandths of the speed of light */
    int max_steps;       /**< Steps of a ship in a second */
} SPACE_CONFIG;

/** @brief Scales of the warp factors */
enum
{
    WARP_OLD, /**< Cube of the factor, as in the first series */
    WARP_NEW, /**< Factor to the power 10/3, infinite at 10, as in the next ones */
};

extern SPACE_CONFIG mod_space_config;
extern SPACE_SYSTEM *mod_space_systems;
extern SPACE_BODY *mod_space_bodies;

/* space_motion.c: no access to the game */
extern VECTOR mod_space_add(VECTOR a, VECTOR b);
extern VECTOR mod_space_subtract(VECTOR a, VECTOR b);
extern VECTOR mod_space_scale(VECTOR a, double factor);
extern double mod_space_dot(VECTOR a, VECTOR b);
extern double mod_space_length(VECTOR a);
extern VECTOR mod_space_to_system(QUATERNION q, VECTOR a);
extern VECTOR mod_space_to_ship(QUATERNION q, VECTOR a);
extern QUATERNION mod_space_from_angles(double heading, double pitch, double roll);
extern void mod_space_to_angles(QUATERNION q, double *heading, double *pitch, double *roll);
extern QUATERNION mod_space_combine(QUATERNION a, QUATERNION b);
extern double mod_space_warp_speed(double factor, int scale);
extern double mod_space_speed_limit(const SPACE_BODY *body);
extern double mod_space_total_mass(const SPACE_BODY *body);
extern VECTOR mod_space_velocity(const SPACE_BODY *body);
extern VECTOR mod_space_position(const SPACE_BODY *body, int64_t when);
extern bool mod_space_is_active(const SPACE_BODY *body);
extern int mod_space_advance(SPACE_BODY *body, int64_t when);
extern int mod_space_cross(SPACE_BODY *body, VECTOR before);
extern double mod_space_system_radius(const SPACE_SYSTEM *system);

/* space_data.c */
extern SPACE_SYSTEM *mod_space_find_system(int id);
extern SPACE_SYSTEM *mod_space_add_system(int id, const char *name);
extern SPACE_BODY *mod_space_find_body(int id);
extern SPACE_BODY *mod_space_find_object(int object);
extern SPACE_BODY *mod_space_add_body(int id, SPACE_SYSTEM *system);
extern void mod_space_remove_body(SPACE_BODY *body);
extern void mod_space_remove_system(SPACE_SYSTEM *system);
extern bool mod_space_read_number(const char *text, double low, double high, double *value);
extern int mod_space_read_numbers(const char *text, double low, double high, double *values, int count);
extern const char *const mod_space_sorts[];
extern int mod_space_count_bodies(void);
extern int mod_space_count_systems(void);

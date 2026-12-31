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
#define GRAVITY_CONSTANT 6.6743e-11 /**< m^3/(kg s^2) */
#define AIR_LAYERS 12             /**< Nothing is left of the air above this many times its airheight */
#define MAX_CLOCK (INT64_MAX / 4) /**< 73000 years */
#define MAX_FACTOR 1e6            /**< Fastest time of a system */
#define MAX_DEPTH 8               /**< A moon around a planet around a star, and what stands on it */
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
    ORDER_GOTO,   /**< This one and the next ones are for the autopilot: go near a body or a point, and stop */
    ORDER_DOCK,   /**< The same, then fix the ship to this body */
    ORDER_JUMP,   /**< The same with a gate, then go through it */
    ORDER_MATCH,  /**< Take the speed of a body */
    ORDER_INTERCEPT, /**< Touch it, as fast as possible */
    ORDER_ORBIT,  /**< A circular orbit */
    ORDER_LAND,
    ORDER_COUNT,
} SPACE_ORDER;

/** @brief Sort of body */
typedef enum
{
    SORT_SHIP,
    SORT_STATION,
    SORT_GATE,
    SORT_NEBULA, /**< A cloud: a region, not something that a ship can touch */
    SORT_BELT,   /**< A ring of rocks and dust around its primary */
    SORT_STAR,   /**< This one and the next ones attract the ships */
    SORT_PLANET,
    SORT_MOON,
    SORT_ASTEROID,
    SORT_COMET,
    SORT_BLACK_HOLE,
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
    HAPPENED_SPHERE = 128, /**< Another body attracts it now */
    HAPPENED_AIR = 256,  /**< It entered the air */
    HAPPENED_NO_AIR = 512, /**< It left the air */
    HAPPENED_GROUND = 1024, /**< It touched the ground, or fell on it */
    HAPPENED_LIFTED = 2048, /**< It left the ground */
    HAPPENED_FIELD = 4096, /**< Its warp stopped, too close to a body */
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

struct space_body;

#define DEVICE_NAME_SIZE 32 /**< Name of a device, with its end */
#define MOST_BROKEN 8       /**< Devices that a shot can break */

/** @brief Sort of device: what it does for the ship */
typedef enum
{
    DEVICE_REACTOR,  /**< Makes energy */
    DEVICE_BATTERY,  /**< Keeps it */
    DEVICE_ENGINE,   /**< The thrust */
    DEVICE_WARP,
    DEVICE_HELM,     /**< How fast the ship turns */
    DEVICE_SENSORS,
    DEVICE_SHIELD,
    DEVICE_BEAM,     /**< A weapon that hits at once */
    DEVICE_LAUNCHER, /**< A weapon that sends missiles */
    DEVICE_OTHER,    /**< Only for the softcode: life support, doors... */
    DEVICE_COUNT,
} SPACE_DEVICE_SORT;

/** @brief A device of a ship */
typedef struct
{
    char name[DEVICE_NAME_SIZE];
    SPACE_DEVICE_SORT sort;
    double health;   /**< From 0, destroyed, to 1 */
    double demand;   /**< Energy that it wants, in watts */
    double share;    /**< Its priority when there is not enough. 0: switched off */
    double level;    /**< What it gives now, from 0 to 1 */
    double output;   /**< Of a reactor, in watts */
    double capacity; /**< Of a battery, or of each side of a shield, in joules */
    double charge;   /**< Of a battery, in joules. Of a weapon, from 0 to 1 */
    double sides[ENGINE_COUNT]; /**< What each side of a shield still has, in joules */
    double energy;   /**< Of a shot, in joules */
    double range;    /**< Of a weapon, in metres */
    double heading, pitch, angle; /**< Middle of what a weapon can aim at, and how far from it, in degrees */
    double ammo;     /**< Missiles left */
    double push;     /**< Acceleration of its missiles, in m/s^2 */
    double side;     /**< Where it is: a shot there breaks it more often. -1: in the middle */
} SPACE_DEVICE;

/** @brief What a shot did */
typedef struct
{
    double energy, shield, hull; /**< What came, what the shields took, and the rest, in joules */
    int side;
    bool destroyed;              /**< This shot was the last one */
    int broken[MOST_BROKEN], broken_count; /**< Places of the devices in the list */
} SPACE_HIT;

/** @brief What a ship detects. Its number is only valid for this ship */
typedef struct
{
    int number;
    struct space_body *body;
    double strength; /**< 1: just enough to detect it */
    int level;       /**< Power of ten of the strength that was told */
    int lost;        /**< Seconds since it was lost, or 0 */
} SPACE_CONTACT;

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
    struct space_body *center; /**< What the others turn around, or NULL */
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

    /* Only for a star, a planet or a moon */
    double rotation;    /**< Seconds for a turn, negative to the west. 0: none */
    double air_density; /**< On the ground, in kg/m^3 */
    double air_height;  /**< Where it is divided by 2.718, in metres */

    /* Only for a ship */
    double drag;       /**< How much it brakes in the air: its area times its drag coefficient, in m^2 */
    double land_speed; /**< Above it, a landing is an accident, in m/s */

    /* Meetings */
    double dock_range; /**< Up to there, a ship can dock to it, or use it if it is a gate. 0: never */
    double public;     /**< 1: on every map, as a planet */
    double exit;       /**< Number of the gate where this one goes, or 0 */
    double warn_time;  /**< Seconds before a shock when its softcode is told. 0: never */
    double load;       /**< Mass of what is docked to it: see mod_space_follow() */
    int alert;         /**< The body of the last warning, or 0 */
    SPACE_ORDER arrived; /**< The autopilot is there: dock or jump at the end of the second */
    int arrived_at;    /**< Number of the station or of the gate */

    /* Detection */
    double sensors;   /**< Where they detect a signature of 1, in metres. 0: blind */
    double signature; /**< How well it is seen */
    double glow;      /**< Added when its engines work */
    char label[SPACE_NAME_SIZE]; /**< What it tells to those who detect it: true or not */
    SPACE_CONTACT *contacts;
    int contact_count, last_contact;
    int hails;        /**< Messages that it sent since the last second */
    int goal_contact; /**< The autopilot follows this contact, or 0 */
    int slot;         /**< Place in the list of the sensors, only while they work */
    int region;       /**< Number of the nebula or belt where it is, or 0 */

    /* Devices */
    SPACE_DEVICE *devices;
    int device_count;
    double work[DEVICE_COUNT];     /**< What the devices of each sort let it do, from 0 to 1 */
    double energy_made, energy_used; /**< In watts */
    double hull;                   /**< Energy that destroys it, in joules. 0: nothing can */
    double damage;                 /**< What it already took */
    double missile;                /**< Energy of its explosion. 0: it is not a missile */
    int missile_of;                /**< Who sent it */
    VECTOR blast;                  /**< Where a missile comes from, for its goal */

    /* Only for a nebula or a belt */
    double hide;          /**< Part of the signatures that it hides, from 0 to 1 */
    double dust;          /**< Brakes the ships, in kg/m^3 */
    double inner, height; /**< For a belt: its hole, and how thick it is */

    /* Motion: true at the moment `epoch`, from the primary. What coasts does not change it: a formula gives the rest.
     * With a holder, the place and the orientation are in its own directions, and turn with it */
    struct space_body *primary; /**< The only body that attracts it, or NULL: a straight line */
    struct space_body *holder;  /**< What it stands on, or NULL */
    int primary_id, holder_id;  /**< Only while the file is read */
    int64_t epoch;
    int64_t changed; /**< Moment of the last end of an order */
    VECTOR position, velocity;
    QUATERNION orientation;

    SPACE_ORDER order;
    double wanted[3];  /**< Parts of the thrust (forward, left, up), speed, or warp factor */
    double time_left;  /**< For ORDER_THRUST, in seconds. Negative: no end */
    struct space_body *goal; /**< For the autopilot, or NULL: a point of the system */
    int goal_id;             /**< While the file is read. -1: the goal does not exist any more */
    int64_t goal_until;      /**< When the autopilot gives up: much later than any normal flight */
    double goal_distance;    /**< From the center of the goal */
    VECTOR goal_point;       /**< Added to the place of the goal */
    VECTOR goal_site;        /**< Where to land: direction from the center, in those of the planet */
    bool holding;      /**< Assisted, with the speed asked: nothing to do until it turns */
    bool told;         /**< The softcode knows that this order is done */
    bool turning;
    QUATERNION target; /**< Direction wanted */
    bool in_air;
    int64_t safe;      /**< Before this moment, it cannot meet anything */

    /* Computed by mod_space_prepare(). The gravity is 0 for a body that does not attract the others */
    double gravity;                       /**< Constant times mass */
    double sphere;                        /**< Up to there, only its gravity counts */
    double nearest, farthest, fastest;    /**< Limits of its own orbit */
    struct space_body *children, *sibling; /**< Bodies with gravity around it */

    struct space_body *next, *next_place;
} SPACE_BODY;

/** @brief What an orbit is, without where the ship is on it */
typedef struct
{
    double nearest, farthest; /**< Distances from the center. farthest is INFINITY for a parabola or a hyperbola */
    double fastest;           /**< Speed at the nearest point */
    double period;            /**< Seconds, or INFINITY */
    double eccentricity, inclination;
} SPACE_ORBIT;

/** @brief What the softcode must know about a step, with the bits of SPACE_HAPPENED */
typedef struct
{
    SPACE_BODY *before; /**< What attracted it before HAPPENED_SPHERE */
    SPACE_BODY *ground; /**< What it touched */
    double speed;       /**< At this moment, from the ground */
    int steps;          /**< Work that it took */
} SPACE_REPORT;

/** @brief A body during a second */
typedef struct
{
    SPACE_BODY *body;
    SPACE_BODY before; /**< What it was at the start */
    SPACE_ORDER order;
    int happened;
    SPACE_REPORT report;

    /* For the shocks, from its planet */
    VECTOR start, end, speed;
    double low, high; /**< Between them, its x during this second */
    double lowest;    /**< Shortest distance from the center of the planet */
    double push;      /**< Acceleration of its engines */
    bool shocked;     /**< Only one shock in a second */
    SPACE_BODY *hit;  /**< What it touched, or NULL */
    double hit_speed, hit_energy;
    SPACE_BODY *alert; /**< What it will touch, or NULL */
    double alert_time, alert_speed;
} SPACE_FLIGHT;

/** @brief Parameters of the module */
typedef struct
{
    int max_systems, max_bodies;
    int warp_scale;      /**< WARP_NEW or WARP_OLD */
    int sublight;        /**< Limit without warp, in thousandths of the speed of light */
    int warp_distance;   /**< Nearest distance of a body with warp, in times its radius */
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
extern SPACE_BODY *mod_space_places; /**< The planets, the nebulae... : what is not a ship, by `next_place` */

/* space_motion.c: no access to the game */
extern VECTOR mod_space_add(VECTOR a, VECTOR b);
extern VECTOR mod_space_subtract(VECTOR a, VECTOR b);
extern VECTOR mod_space_scale(VECTOR a, double factor);
extern double mod_space_dot(VECTOR a, VECTOR b);
extern double mod_space_length(VECTOR a);
extern VECTOR mod_space_cross_product(VECTOR a, VECTOR b);
extern VECTOR mod_space_to_system(QUATERNION q, VECTOR a);
extern VECTOR mod_space_to_ship(QUATERNION q, VECTOR a);
extern QUATERNION mod_space_from_angles(double heading, double pitch, double roll);
extern void mod_space_to_angles(QUATERNION q, double *heading, double *pitch, double *roll);
extern QUATERNION mod_space_combine(QUATERNION a, QUATERNION b);
extern double mod_space_warp_speed(double factor, int scale);
extern double mod_space_speed_limit(const SPACE_BODY *body);
extern double mod_space_total_mass(const SPACE_BODY *body);
extern double mod_space_angle(const SPACE_BODY *planet, int64_t when);
extern double mod_space_air(const SPACE_BODY *planet, double distance);
extern bool mod_space_is_heavy(const SPACE_BODY *body);
extern QUATERNION mod_space_direction(const SPACE_BODY *body, int64_t when);
extern void mod_space_near(const SPACE_BODY *body, int64_t when, VECTOR *position, VECTOR *velocity);
extern void mod_space_far(const SPACE_BODY *body, int64_t when, VECTOR *position, VECTOR *velocity);
extern VECTOR mod_space_ground_speed(const SPACE_BODY *planet, VECTOR position);
extern QUATERNION mod_space_upright(VECTOR position, double compass, double pitch, double roll);
extern void mod_space_prepare(SPACE_SYSTEM *system);
extern void mod_space_settle(SPACE_BODY *body, int64_t when);
extern void mod_space_attach(SPACE_BODY *body, SPACE_SYSTEM *system, VECTOR position, VECTOR velocity);
extern int mod_space_advance(SPACE_BODY *body, int64_t when, SPACE_REPORT *report);
extern int mod_space_cross(SPACE_BODY *body);
extern double mod_space_system_radius(const SPACE_SYSTEM *system);

extern void mod_space_strongest(const SPACE_BODY *body, double *lowest, double *push);
extern void mod_space_put_down(SPACE_BODY *body, int64_t when);

/* space_contact.c: no access to the game */
extern bool mod_space_is_docked(const SPACE_BODY *body);
extern void mod_space_follow(void);
extern bool mod_space_in_reach(const SPACE_BODY *ship, const SPACE_BODY *goal);
extern bool mod_space_dock(SPACE_BODY *ship, SPACE_BODY *holder);
extern void mod_space_undock(SPACE_BODY *ship);
extern void mod_space_jump(SPACE_BODY *ship, const SPACE_BODY *gate, const SPACE_BODY *out);
extern void mod_space_find_shocks(SPACE_FLIGHT *flights, int count);

/** @brief Something changed: "new", "stronger", "lost" or "back" */
typedef void (*SPACE_TELL_CONTACT)(const SPACE_BODY *ship, const SPACE_CONTACT *contact, const char *what);

/* space_sensor.c: no access to the game */
extern SPACE_BODY *mod_space_region(const SPACE_BODY *body);
extern void mod_space_dust(SPACE_BODY *ship, const SPACE_BODY *region, double time);
extern SPACE_CONTACT *mod_space_find_contact(const SPACE_BODY *ship, int number);
extern SPACE_CONTACT *mod_space_add_contact(SPACE_BODY *ship, SPACE_BODY *body, int number);
extern void mod_space_forget(const SPACE_BODY *body);
extern const SPACE_BODY *mod_space_line(const SPACE_BODY *ship, VECTOR way, double range, double width, const SPACE_CONTACT **contact, double *distance);
extern void mod_space_detect(SPACE_TELL_CONTACT told);

extern double mod_space_power(const SPACE_BODY *body);
extern double mod_space_turn_rate(const SPACE_BODY *body);

/* space_device.c: no access to the game */
extern const char *const mod_space_device_sorts[];
extern const char *const mod_space_sides[];
extern SPACE_DEVICE *mod_space_find_device(const SPACE_BODY *ship, const char *name);
extern SPACE_DEVICE *mod_space_add_device(SPACE_BODY *ship, const char *name, SPACE_DEVICE_SORT sort);
extern void mod_space_remove_device(SPACE_BODY *ship, SPACE_DEVICE *device);
extern bool mod_space_is_wreck(const SPACE_BODY *body);
extern void mod_space_use_devices(SPACE_BODY *ship);
extern void mod_space_run_devices(SPACE_BODY *ship, double time);
extern double mod_space_chance(void);
extern void mod_space_hurt(SPACE_BODY *ship, double energy, VECTOR from, SPACE_HIT *hit);

/* space_pilot.c: no access to the game */
extern int64_t mod_space_pilot_limit(const SPACE_BODY *ship);
extern double mod_space_pilot_step(const SPACE_BODY *ship);
extern int mod_space_pilot(SPACE_BODY *ship, double time, double force[3]);

/* space_orbit.c: no access to the game */
extern void mod_space_follow_orbit(double gravity, double time, VECTOR *position, VECTOR *velocity);
extern SPACE_ORBIT mod_space_describe_orbit(double gravity, VECTOR position, VECTOR velocity);
extern void mod_space_from_elements(double gravity, const double elements[6], VECTOR *position, VECTOR *velocity);

/* space_data.c */
extern SPACE_SYSTEM *mod_space_find_system(int id);
extern SPACE_SYSTEM *mod_space_add_system(int id, const char *name);
extern SPACE_BODY *mod_space_find_body(int id);
extern SPACE_BODY *mod_space_find_object(int object);
extern SPACE_BODY *mod_space_add_body(int id, SPACE_SYSTEM *system);
extern void mod_space_remove_body(SPACE_BODY *body);
extern bool mod_space_is_alone(const SPACE_BODY *body);
extern void mod_space_remove_system(SPACE_SYSTEM *system);
extern bool mod_space_read_number(const char *text, double low, double high, double *value);
extern int mod_space_read_numbers(const char *text, double low, double high, double *values, int count);
/** @brief A sort of body, and what a new one has: as a real one that everybody knows */
typedef struct
{
    const char *name;
    double mass, radius;
} SPACE_SORT_DATA;

extern const SPACE_SORT_DATA mod_space_sorts[];
extern int mod_space_count_bodies(void);
extern int mod_space_count_systems(void);

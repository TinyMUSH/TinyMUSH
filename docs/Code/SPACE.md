# The Space Engine

A module, `space`, that simulates ships and planets. **The module does the physics and the navigation. The softcode does the ship**: its rooms, consoles, crew and texts. The energy, the weapons and the damage are shared: the module calculates them, the softcode decides what they mean.

The choices of [Decided](#decided) are approved. All the [steps](#steps) are written.

- [Decided](#decided)
- [Where This Engine Stands](#where-this-engine-stands)
- [What the Module Knows](#what-the-module-knows)
- [The Physics](#the-physics)
- [Navigation](#navigation)
- [Contacts Between Bodies](#contacts-between-bodies)
- [Detection](#detection)
- [What the Softcode Sees](#what-the-softcode-sees)
- [The Ship](#the-ship)
- [Combat](#combat)
- [Rights](#rights)
- [Data](#data)
- [Load of the Server](#load-of-the-server)
- [Steps](#steps)
- [Tests](#tests)
- [Risks](#risks)
- [Not in the First Version](#not-in-the-first-version)

## Decided

| Question | Choice |
|---|---|
| Flight | Real inertia. A ship can have the **assisted** mode: it brakes by itself and has a maximum speed |
| Scale | Star systems apart from each other. A ship goes from one to the other with a jump that the softcode permits |
| Time | Each system has a **factor**: with 60, a minute of the game is an hour of space |
| Server stopped | Space stops too, and starts again where it was |
| Place and direction | Each ship has x, y and z, and can be steered: heading, pitch and roll |
| Space or atmosphere | The engine knows where a ship is, and the air changes its flight |
| Speed | As in Star Trek: always slower than light with the normal engines, faster with warp. Each ship has its own highest factor, and 0, as for an Eagle, means never faster than light |

## Where This Engine Stands

HSpace and ASpace, made for PennMUSH, are examples of what exists. Both come with their own consoles, engines, weapons and messages: a game that wants something else must change their C code. Here, a game changes its softcode.

**No code comes from them.** We only read their help, the names of their commands and parameters, and their licenses. Who writes this module does not open their source. The formulas come from books and papers on orbits and rigid bodies, and the source comments name them.

## What the Module Knows

- **A system**: a name, a clock, a time factor, and the bodies in it. It has its own origin.
- **A body**: something at a place in a system. It can be linked to an object of the game (`#123`), that receives its events. Sorts of bodies:

| Sort | Moves | Examples |
|---|---|---|
| Star, planet, moon | On a fixed orbit, given by a formula | Earth, Moon |
| Station | On a fixed orbit, or fixed to a planet | Base, beacon |
| Ship | By its engines and gravity | Eagle, missile, pod |
| Gate | As a station | Where jumps are permitted |

- **What a body has**: mass, radius, position, speed, orientation, rotation.
- **What a ship has too**: thrust in the six directions, how fast it can turn, reserve of fuel and consumption, signature, range of its sensors, assisted mode and maximum speed.

The softcode translates the rest: a cloak is a smaller signature, a cargo is more mass. [The Ship](#the-ship) and [Combat](#combat) tell what the module knows about systems and weapons.

**Units**: metres, seconds, kilograms, newtons, degrees. The softcode shows what it wants. In each system, x and y are the plane of the orbits, and z is north.

## The Physics

**Numbers.** `double`, in metres from the origin of the system. At 10^13 m, beyond the orbit of Neptune, the smallest difference is 2 mm. A system is limited to 10^14 m, where it is 16 mm. This is one more reason for systems apart.

**One gravity at a time.** Each planet has a sphere where only its gravity counts; outside, that of the body it turns around. So the path of a ship without thrust is always an ellipse, a parabola or a hyperbola, that a formula gives for any moment:

- it never drifts, whatever the time factor;
- a ship that coasts costs nothing between two events: the module computes in advance when it leaves the sphere, enters another one, or hits something;
- a wizard can stop the server for a month: nothing to catch up.

The price: no Lagrange points, and a small error near the limit of a sphere. The alternative, adding the gravity of every body, needs small steps for each ship all the time, and orbits that drift.

**With thrust**, the motion is integrated in steps (velocity Verlet), with the same gravity. The length of the step depends on the acceleration and on the distance to the nearest body, with a maximum number of steps for each second.

**Fuel** has a mass: a ship accelerates better when it is almost empty. At zero, the thrust stops and the softcode is told. A ship with a consumption of 0 never needs any.

**Orientation** is a quaternion: no direction where the commands lock. The softcode sees heading, pitch and roll.

**Assisted mode** is not another physics. The module computes the thrust that brings the ship to the speed asked, within what its engines can do. Near a planet, "stopped" means that it turns with it.

**Warp** is apart from the normal engines. The ship goes straight ahead, at the speed of its factor, and finds its real speed again when it stops: no energy comes from it. Two scales, as in the series: the cube of the factor, or its power 10/3 with a limit at 10. The normal engines cannot pass `space_sublight`, a quarter of the speed of light, or the lower limit of the ship.

**Between the systems** is a system of its own, number 0, 10^21 m wide. A system that has a place in the galaxy, in light years, is open: a ship that flies out of it arrives there, and can enter another one. A system without a place is closed: only the softcode takes a ship out of it. At 10^17 m, a few light years, the smallest difference is 16 m, enough for a place where there is nothing.

**Atmosphere.** Each planet can have air: a density on the ground, and the height where it is divided by 2.7. It brakes the ships with a drag that depends on their shape, and the softcode is told when a ship enters or leaves it. No wings in the first version.

**Time factor.** A flight from the Earth to the Moon as Apollo did lasts 72 hours, or 72 minutes with a factor of 60. The factor is the same for everybody in the system: two players in the same place must live at the same moment. A high factor makes a docking by hand difficult: the autopilot does not mind, since it works in the time of space.

## Navigation

A ship has one order at a time, or none. The softcode gives it, the module executes it and tells when it is done, or impossible. These orders are in the module because a softcode that answers once per second cannot fly well, above all with a time factor.

| Order | Effect |
|---|---|
| `thrust` | This thrust, in the directions of the ship, for this time or until another order |
| `turn` | Turn to a direction, or toward a body |
| `speed` | Reach this speed. In assisted mode, keep it |
| `match` | Take the speed of another body |
| `goto` | Go to a point or near a body, and stop there: accelerate, turn around, brake |
| `intercept` | Reach a body that moves, without stopping |
| `orbit` | Enter a circular orbit at this altitude |
| `dock`, `land` | The last approach, if the target permits it |
| `stop` | Cut the engines. The ship keeps its speed |

A function gives, without moving anything, how long an order would take, the fuel it needs, and the path at a later time.

The module flies around a planet that is in the way. It does not avoid the other ships: it tells the softcode that a collision is coming.

## Contacts Between Bodies

- **Collision**: the bodies are spheres, and the test is on the whole path of the second, not only on its end: two fast ships cannot pass through each other. Only two bodies around the same planet are compared: a shock in the second when one of them changes of planet is not seen. The module gives the speed and the energy of the shock, and makes them bounce. The softcode decides the damage.
- **Docking**: possible under a distance and a speed that the target chooses, if its enter lock accepts: a lock can call softcode, and every builder knows it. The ship then moves with the target, and adds its mass to it.
- **Landing**: the same with a planet or a moon. The ship has a latitude and a longitude, and turns with the ground. Above the permitted speed, it is a collision. What is on the ground is not an obstacle: a ship lands on the pad of a base.
- **Jump**: to another system, from a gate or anywhere, always with the agreement of the softcode: for a gate, its use lock. The module keeps the speed, or takes the one that it is given.

## Detection

A ship detects another one when the signature of the target, divided by the square of the distance, passes the limit of its sensors. A planet in between hides it. The engines that run can add to the signature.

- Each ship has its own **contacts**, with a number that is only valid for it. The softcode of a ship never gets the `#dbref` of a stranger: this number does not say who it is.
- A contact has a distance, a direction, a speed and a strength. The strength lets the softcode decide what it shows: "an echo", "a small ship", "Eagle Two".
- A **nebula** or a **belt** hides a part of the signatures inside, blinds the sensors that are inside, and its dust brakes the ships.
- A contact that comes, changes or goes gives an event. A margin between the two limits avoids a contact that blinks.

## What the Softcode Sees

Functions that begin with `sp`, the command `@space` for the builders, and events that run an attribute `` SPACE`<EVENT> `` of the object of the ship, like the [events of the game](DESIGN.md#events). `help space engine` and `wizhelp @space` have all of them.

An event is in the queue of the owner, with their limits: it comes a second or two after what it tells. Nothing in the physics waits for the softcode, except a lock when a ship docks or uses a gate.

## The Ship

A ship is an object that is in space, and a **zone**: all its rooms, exits and consoles are in the zone of this object (`@chzone`). So a console finds its ship with `zone()`, and nothing has to be written in each room.

**A console** is an object in a room of the ship. Its attribute `ROLES` is the list of what it can do: `helm`, `sensors`, `tactical`, `engineering`, `communications`... A console has one or more roles, and this only depends on how the ship was built:

- an Eagle has two consoles that each do everything: one person flies it;
- a big ship has one console for each role: a crew flies it well, and one person alone runs from one to another.

**A system** of the ship is what can work, be damaged and need energy: reactor, engines, warp, sensors, shields, weapons, life support... The module keeps the numbers of all of them and applies them each second, because they change the physics: a damaged engine pushes less, a sensor without energy sees nothing. The softcode chooses their names, tells the crew, and decides who can touch them.

| Number of a system | Meaning |
|---|---|
| `health` | From 0, destroyed, to 1 |
| `demand` | Energy that it wants, in watts |
| `share` | Its priority when there is not enough |
| `level` | What it really gives: health, energy received, and nothing else |

## Combat

The module tells what is hit and how strongly. The softcode decides what it does to people, and shows it.

- **A weapon** is a system with a direction, an angle, a range, an energy and a time to charge. A **beam** hits at once what is on its line, if nothing is in between, weaker with the distance. A **missile** is a small ship with an order to intercept.
- **A shield** is a system that takes the energy first, for each of the six sides.
- **What passes** damages the hull, then systems chosen at random, more often those on the side that was hit.
- **A ship without devices works too**: its engines are always at their best. A small game does not need to count the energy.
- **The softcode repairs**, and hurts by itself with `spdamage()`: a shock, a mine, a fire.
- The chance comes from the random generator of the server. Nobody can predict it.

A ship can only aim at one of its contacts: what it does not see, it cannot hit by a number.

## Rights

- A power, `space_builder`, permits to create systems, planets, gates and ships.
- Who controls the object of a ship can change it and give it orders, if a wizard gave it its engines. Otherwise a player would write a thrust of 10^30.
- **The exact place of another ship is a secret.** `spget()` refuses it: only its contacts are given. The wizards and the owner of the system see everything.
- Every number from the softcode is checked: not infinite, not `NaN`, and within limits. The same goes for what is read in the database.

## Data

One file for the module, as the mail and the bulletin board: text, with a format number. The server writes it at each commit (`db_commit_interval`, 5 seconds) if it changed, replaces the old one at once, and puts it in the backups and the flatfiles.

- The first idea was a record of the database for each body. The measure decided: 300 KB for 1000 ships, which the server writes in a few milliseconds, and it already waits longer when a file is slow. Records would need more code, for nothing that a game can see.
- After a crash, space is at most a few seconds behind, like the rest of the game.
- A body whose object does not exist any more is dropped when the file is read.
- When the object of a ship is destroyed, the body goes with it: object numbers are used again.

## Load of the Server

The module works in the server, in `mod_space_do_second()`, once per second. A slave beside the game would not block it, but each function would then wait for an answer.

Measures on the Release build, for each second:

| Game | Work |
|---|---|
| 1000 ships that coast | 0.25 ms |
| 800 ships, 200 of them under autopilot | 1.7 ms |
| 1000 ships on low orbits, that can touch each other | 5 ms with a factor of 60, 37 ms with 1000 |
| 200 ships that have more than 100 contacts each | 10 ms |
| 300 ships with 9 devices each, that shoot | 15 ms |
| 50 ships that land in the same second | 114 ms, once |

The expensive work has a limit for the whole game: the shocks, the sensors and the plans of a second. Past it, some shocks are not seen, and the last ships look around at the next second. A second of more than 100 ms is written in the log, and `@space` shows the last one. Parameters limit the systems, the bodies and the steps.

## Steps

1. **Bodies and motion**: systems and clocks, thrust, rotation and fuel, file and flatfiles, rights.
2. **Planets and orbits**: fixed orbits, orbits of the ships, spheres of gravity, time factor.
3. **Navigation**: the orders, `spplan()`, the assisted mode, the end of an order.
4. **Contacts between bodies**: collisions, warnings, docking, landing, gates and jumps.
5. **Detection**: signatures, contacts, hidden ships, line of sight.
6. **Systems and combat**: energy, health and level of the devices, beams, missiles, shields and damage.
7. **Demonstration**: a [small world](../../src/modules/space/demo/README.md), with a big ship and a small one that use the same parents.

A ship that already exists in softcode can keep its rooms, commands and texts. For the Eagle of Moonbase Alpha, tried on a copy of this game, only the `@wait` of a flight was replaced: by an order of `sporder()`, and by `` SPACE`DONE `` for its end. `spplan()` refuses a flight without enough fuel, and `` SPACE`DONE `` with another result than `done` sends a tow, so that nobody stays lost in space.

## Tests

The physics has right answers. They are computed by an independent program in the tests, not by the module:

| Test | Expected |
|---|---|
| Constant thrust, with and without fuel | Uniform acceleration, then the rocket equation |
| Circular orbit, 400 km above the Earth | A period of 5554 s |
| 1000 orbits, elliptic, hyperbolic, almost parabolic | Same energy and angular momentum, back to the same point |
| The same flight with a factor of 1 and of 1000 | The same place |
| Stop and restart at any moment, both databases, flatfile | The same place, the same clock |
| Two ships at 100 km/s toward each other | A collision |
| Each order, from random places | It arrives, with the duration of `spplan()`, and its fuel within 5 % |
| Contacts | The same as a direct computation; nothing about a hidden ship in any answer |

Then random calls on the AddressSanitizer build, with infinite, `NaN` and huge numbers, and the three platforms: the last digits of `sin()` can be different on Arm and macOS, so the tests compare with a margin.

## Risks

| Risk | Answer |
|---|---|
| The entry into a sphere of gravity, or a collision, is missed | Search on the whole path with a limit on the distance covered, compared with small steps in the tests |
| The autopilot never finishes: it oscillates or lacks thrust | Each order has an end: done, impossible, or too long |
| Too many events for the queue | Limited for each ship: 20 new contacts and 3 messages in a second |
| A softcode finds a hidden ship through another function | All the answers about a stranger go through its contact, in one place of the code |
| A time factor that does not suit everybody | One for each system, chosen by the game; a system for combat can stay at 1 |
| Real distances are boring | The factor, the thrust and the size of the systems are data: a game can put its Moon 1000 km away |

## Not in the First Version

- Wings, relativity, the gravity of several bodies at once.
- Shapes other than spheres.
- Economy and trade: these are softcode, and stay so.
- A map in the web client. The [panels](../PANELS.md) can already show one from the softcode.

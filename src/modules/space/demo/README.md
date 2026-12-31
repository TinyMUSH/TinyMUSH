# Demonstration of the Space Module

A small world to try the [space module](../README.md), and softcode to copy and to change. The module does the physics; everything that the players see and type is here.

| File | Content |
|------|---------|
| `parents.mush` | The parent of the ships with all the commands, those of the airlock and of the ramp |
| `world.mush` | The Earth, the Moon, a station, a gate, a nebula, a belt, and two ships |
| `load.py` | Puts them in a game |

## Try It

In a new game, with `module space` in its configuration, as a wizard:

```bash
python3 src/modules/space/demo/load.py game/netmush.sock Wizard
```

The socket is the one of the module `agent`. Then `@tel me=<pad>`, `board`, `+use left`, `+ship` for the list of the commands, and `+dock Gateway`.

## A Ship

The object of a ship is its body in space, the **zone** of its rooms, and where its commands are: the players inside can type them, and those outside cannot.

A **console** is a thing in a room of the ship. Its attribute `ROLES` tells what it does: `helm`, `sensors`, `tactical`, `engineering`, `communications`. A player sits at one console at a time, with `+use`:

- `Eagle One` has two consoles with all the roles. One person flies it.
- `Endeavour` has one console for each role, except the science console that has two, in two rooms. One person alone must run.

The module tells the ship what happens, with its attributes `SPACE\`...`. The parent says it to those who sit at a console with the right role, or in the room if nobody does.

To make another ship: a child of the parent, with `ENTRANCE` (its first room) and `AWAY` (where the object goes in flight), its rooms in its zone, consoles, an airlock, then `@trigger <ship>/REFIT`. The ship needs the flag `COMMANDS`, the use lock `INSIDE/1`, and the power `space_builder` for its repairs. [world.mush](world.mush) has two examples.

The time factor also counts for the weapons: at 60, a laser that needs five minutes to charge shoots every five seconds.

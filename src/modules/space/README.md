# Space Module

This module moves ships in space: place, speed, direction, engines, fuel, travels between star systems. The consoles, the crew, the weapons and the texts are softcode. The functions are in `help space engine`, the command and the parameters in `wizhelp @space`.

| File | Content |
|------|---------|
| `space.c` | What the softcode sees: command, functions, rights, events |
| `space_motion.c` | The physics. Nothing in it knows the game |
| `space_orbit.c` | The orbits: where a body without engine will be |
| `space_pilot.c` | The autopilot. It only chooses the thrust and the direction |
| `space_contact.c` | Shocks, docking and gates |
| `space_sensor.c` | What the ships detect, nebulae and belts |
| `space_device.c` | Devices, energy, shields and damage |
| `space_data.c` | Systems, bodies, and their file |
| `space.h` | What they share |

[SPACE.md](../../../docs/Code/SPACE.md) has the choices, and what remains to do. The tests are `space`, `spaceorbits`, `spacepilot`, `spacelanding`, `spaceorders`, `spacecontacts`, `spacesensors` and `spacecombat` in `scripts/server_tests.py`: they compare the ships with formulas that they compute themselves.

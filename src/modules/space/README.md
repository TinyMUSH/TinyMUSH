# Space Module

This module moves ships in space: place, speed, direction, engines, fuel, travels between star systems. The consoles, the crew, the weapons and the texts are softcode. The functions are in `help space engine`, the command and the parameters in `wizhelp @space`.

| File | Content |
|------|---------|
| `space.c` | What the softcode sees: command, functions, rights, events |
| `space_motion.c` | The physics. Nothing in it knows the game |
| `space_data.c` | Systems, bodies, and their file |
| `space.h` | What they share |

[SPACE.md](../../../docs/Code/SPACE.md) has the choices, and what remains to do. The test is `space` in `scripts/server_tests.py`: it compares the ships with formulas that it computes itself.

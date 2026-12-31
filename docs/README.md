# Documentation

Every document of TinyMUSH, by what you want to do. In the game, `help` describes the commands and functions, and `wizhelp` those of the wizards and the configuration.

## Run a Game

| Document | Content |
|---|---|
| [INSTALL.md](../INSTALL.md) | Installation, configuration, SSH, TLS, SQL, IPv6, backups, upgrades |
| [SECURITY.md](../SECURITY.md) | How to protect a game, and to report a vulnerability |
| [FAQ.md](FAQ.md) | Lost password, log files, guests, marker flags and other questions |
| [CONVERTING.md](CONVERTING.md) | Conversion of a game of TinyMUX, PennMUSH, RhostMUSH or TinyMUSH 2.2, and the way back |
| [docker/README.md](../docker/README.md) | The game in a container |
| [KNOWN_BUGS.md](../KNOWN_BUGS.md) | The open problems |
| [CHANGELOG.md](../CHANGELOG.md) | What is new, and what each version changed |

## Program in a Game

| Document | Content |
|---|---|
| [API.md](API.md) | The web client, and the API for programs and web pages |
| [PANELS.md](PANELS.md) | The panels of the web client: gauges, buttons, map |
| [SOUNDS.md](SOUNDS.md) | The sounds and the music of the web client |

The softcode is described in the game: start with `help`. `help PennMUSH` is for those who come from there.

## Modules

| Module | Content | Loaded in a new game |
|---|---|---|
| `mail` | Mail: `help @mail` in the game | yes |
| `comsys` | Channels: `help comsys` | yes |
| [agent](../src/modules/agent/README.md) | AI agents and programs of the same computer | no |
| [bbs](../src/modules/bbs/README.md) | Bulletin board | no |
| [space](../src/modules/space/README.md) | Ships in space | no |
| [space/demo](../src/modules/space/demo/README.md) | A small world for it: two ships and their consoles | - |
| [sql](../src/modules/sql/README.md) | SQL for the softcode | no |
| [skeleton](../src/modules/skeleton/README.md) | An example to copy, for your own module | not compiled |

## Change the Server

| Document | Content |
|---|---|
| [CONTRIBUTING.md](../CONTRIBUTING.md) | Code guidelines, tests, pull requests. **Start here** |
| [MODULES.md](Code/MODULES.md) | How to write a module |
| [COMMANDS.md](Code/COMMANDS.md) | How to add a command, function, flag, power or attribute |
| [MEMORY.md](Code/MEMORY.md) | Allocation, strings, how to find memory errors |
| [FLATFILE_FORMAT.md](Code/FLATFILE_FORMAT.md) | What a flatfile contains, line by line |
| [DESIGN.md](Code/DESIGN.md) | Why the server is made as it is, by subject |
| [PLAN.md](Code/PLAN.md) | What remains to do |
| [SPACE.md](Code/SPACE.md) | The space engine: its choices, its physics, its measures |
| [AGENTS.md](../AGENTS.md) | Instructions for AI assistants |
| [Source code documentation](https://tinymush.github.io/TinyMUSH/) | Made by Doxygen from the source code |

## History and People

| Document | Content |
|---|---|
| [CHANGELOG-OLD.md](CHANGELOG-OLD.md) | TinyMUSH 2 and 3, TinyMUX 1 |
| [AUTHORS.md](../AUTHORS.md) | Everybody who took part |
| [CODE_OF_CONDUCT.md](../CODE_OF_CONDUCT.md) | How we work together |
| [COPYING.md](../COPYING.md) | The license |

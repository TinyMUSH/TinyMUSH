# TinyMUSH 4.0 News

The main new features. [KNOWN_BUGS.md](KNOWN_BUGS.md#fixed-by-version) has the details of each version, with the security fixes.

## Installation

- Several games can share one server, its modules and its texts, and each game can replace the texts that it wants: see [Several Games on One Computer](INSTALL.md#several-games-on-one-computer).

## Database

- LMDB is the default database. GDBM still works, but it is at the end of its life: see [how to change](INSTALL.md#change-the-database).
- The flatfiles have a [new format](docs/Code/FLATFILE_FORMAT.md) with a checksum. The mail and the channels have their own flatfiles, written and loaded with that of the game. The older formats can still be loaded.
- `dbconvert` exports and converts databases while the server is stopped.

## Modules

- Players can use the game with a web browser, on a computer or a telephone. The game gives the page itself, once the public API is on. See [Web Client](docs/API.md#web-client).
- With the web client, Mudlet and others, a click on an exit, an object or a topic of the help types its command: see `help CLICKS`.
- The softcode can show panels in the web client: gauges, buttons, lists, a map. See [Panels](docs/PANELS.md).
- The web client also has the mail and the bulletin board, and plays the sounds that the softcode chooses. See [Sounds](docs/SOUNDS.md).
- A channel can keep its last messages, if its owner wants it, and its members can read them again: see `help @channel4`.
- The public API lets programs and web pages use the game from other computers, with WebSocket. It is off by default. See [its documentation](docs/API.md).
- The new `agent` module, not loaded by default, lets local programs use the game without Telnet, and read or change attributes, objects and the list of players as data. See [its documentation](src/modules/agent/README.md).
- `scripts/tinymush_mcp.py` is an MCP server that lets an AI assistant play a character. It is a character made for an AI, with `@pcreate/agent`: the players can see it, and which model plays. See [Characters of the AI](src/modules/agent/README.md#characters-of-the-ai).
- Modules can watch descriptors, open sessions with their own protocol, and do something when the server stops. See the [module guide](docs/Code/MODULES_DEVELOPMENT.md#network-modules).

## Logins

- The game goes on while the server checks or changes a password.
- On macOS, passwords are as strong as on Linux.

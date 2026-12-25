# TinyMUSH 4.0 NEWS

## Database
- LMDB backend added (default at configure time), with optional GDBM fallback
- New `dbconvert` utility to migrate databases between GDBM and LMDB

## Modules
- New `api` module, not loaded by default: local programs can use the game without Telnet, and read or change attributes, objects and the list of players as data. See [its documentation](src/modules/api/README.md)
- New `scripts/tinymush_mcp.py`: an MCP server that lets an AI assistant play an ordinary character
- Modules can watch descriptors and open sessions with their own protocol, and have a `shutdown` hook. See the [module guide](docs/Code/MODULES_DEVELOPMENT.md#network-modules)

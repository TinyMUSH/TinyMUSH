# Agent Module

Lets AI agents, and other programs on the same computer, use the game without Telnet: bots, administration scripts, tests. A program logs in as a player and sends the commands that this player could type. It gets the output of each command separately from what happens around the player.

## Setup

In `netmush.conf`:

```
module agent
```

| Directive | Default | Meaning |
|-----------|---------|---------|
| `agent_socket` | `netmush.sock` | Unix socket. A relative path starts from the game directory. The name must end with `.sock`. An existing file with this name is replaced. |
| `agent_max_sessions` | `16` | Sessions open at the same time |

Restart the server after adding the module.

This module was called `api`. The old names, `module api`, `api_socket` and `api_max_sessions`, still work.

**Security:**
- Only the system account that runs the server, and root, can open the socket. It is not reachable from the network: for this, the game has the [public API](../../../docs/API.md).
- A session needs the name and password of a player. It has the permissions, quotas and idle timeout of this player, nothing more.
- Passwords go through the socket in clear text. Do not forward it to a network without encryption.

## Python Client

[scripts/tinymush_client.py](../../../scripts/tinymush_client.py) only needs Python 3:

```python
from tinymush_client import TinyMUSH

with TinyMUSH("game/netmush.sock") as game:
    game.login("Joe", "password")
    print(game.command("look"))            # ['Limbo', 'You see nothing special.']

    print(game.eval("[name(here)]"))       # Limbo
    game.set("me", "NOTE", "100% [raw]")   # nothing is evaluated
    print(game.get("me", "NOTE"))          # 100% [raw]
    print(game.examine("here")["exits"])   # ['#12', '#15']
    print([player["name"] for player in game.who()])

    for event in game.events(timeout=10):  # what happens in the next 10 seconds
        print(event)                       # {'event': 'text', 'text': 'Ann says "Hi"'}
```

The [protocol](../../../docs/API.md#protocol) is the same as the one of the public API: use it to write a client in another language.

From a shell. The password is asked, or read from `TINYMUSH_PASSWORD`:

```bash
scripts/tinymush_client.py --name Joe game/netmush.sock look "say Hello"
```

## AI Assistants

[scripts/tinymush_mcp.py](../../../scripts/tinymush_mcp.py) is an MCP server: it lets an AI assistant such as Claude play a character. It only needs Python 3, on the same computer and with the same account as the game.

1. Load the agent module, then create an ordinary character for the assistant: `@pcreate Robot=<password>`
2. Put the password in a file that only you can read:

   ```bash
   install -m 600 /dev/null ~/.tinymush-robot
   nano ~/.tinymush-robot
   ```

3. Add the server to the configuration of the assistant. For Claude Code, in the file `.mcp.json` of your project:

   ```json
   {
     "mcpServers": {
       "tinymush": {
         "command": "/path/to/TinyMUSH/scripts/tinymush_mcp.py",
         "args": ["--name", "Robot", "--password-file", "~/.tinymush-robot", "/path/to/TinyMUSH/game/netmush.sock"]
       }
     }
   }
   ```

The assistant gets the tools `command`, `events`, `eval`, `examine`, `get`, `set` and `who`. It logs in at the first use of a tool, and logs out when the assistant closes.

**Security:**
- The assistant can do all that the character can do. Wizards, royalty and `#1` are refused, unless you add `--allow-wizard`.
- The assistant reads what players write, and some could try to give it instructions. Take care if it also has access to your files or other tools.
- Tell your players that an AI plays this character.


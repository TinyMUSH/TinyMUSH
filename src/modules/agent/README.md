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
- Only the system account that runs the server, and root, can open the socket. It is not reachable from the network.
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

## Protocol

Both sides send JSON objects encoded in UTF-8, one by line. The server starts with:

```json
{"event":"hello","protocol":1,"game":"AnonyMUSH"}
```

`protocol` only changes if older clients would stop working. Ignore the fields and events that you do not know: new ones can appear at any time.

### Requests

| Request | Effect |
|---------|--------|
| `{"id":1,"op":"login","name":"Joe","password":"..."}` | Log in. A name such as `#12` works too. |
| `{"id":2,"op":"command","text":"look"}` | Run a command |
| `{"id":5,"op":"eval","text":"[name(here)]"}` | Evaluate a text, like `think` |
| `{"id":6,"op":"get","object":"me","attribute":"NOTE"}` | Read an attribute |
| `{"id":7,"op":"set","object":"me","attribute":"NOTE","value":"..."}` | Change an attribute, or clear it with an empty value |
| `{"id":8,"op":"examine","object":"#12"}` | Describe an object |
| `{"id":9,"op":"who"}` | List the players online |
| `{"id":3,"op":"ping"}` | Do nothing, but answer |
| `{"id":4,"op":"quit"}` | Close the session |

- `id` is optional: a number or a string, at most 64 characters. The response repeats it.
- Requests are handled in order. You can send several without waiting for the responses.
- A request has no objects or arrays inside, and at most 65536 bytes.
- The text of a command is a single line, like on Telnet. So is the text of `eval`. The value of `set` can have several lines.
- The game always writes UTF-8. It only accepts characters outside of ASCII if its parameter `charset` is `utf-8`: otherwise the answer is the error `invalid_text`. They are normalized (NFC), and the hidden codes are removed.
- At most 1 MiB of requests can wait for the previous ones.

### Responses

Each request gets one response:

```json
{"id":1,"ok":true,"player":"#12","name":"Joe","output":["Limbo","You see nothing special."]}
{"id":2,"ok":true,"output":["Limbo","You see nothing special."]}
{"id":2,"ok":false,"error":"not_logged_in","message":"Use the 'login' operation first."}
```

- For `command`, `ok` tells that the game ran the command, not that the command succeeded: read `output` for that.
- `output` has the lines sent while the command ran, with their ANSI colors. What the command puts in the queue (`@wait`, `@dolist`, `$commands`...) runs later, and arrives as events.
- `"truncated":true` appears if the output is longer than 1 MiB.
- `message` is for people. Programs should test `error`:

| Error | Meaning |
|-------|---------|
| `invalid_json`, `invalid_id`, `missing_field`, `unknown_op` | The request is wrong |
| `invalid_text` | The command has a character that is not allowed |
| `too_long` | The command or request is too long. After a request that is too long, the session closes. |
| `not_logged_in`, `already_logged_in` | The operation does not fit the state of the session |
| `login_failed` | Wrong name or password, or the game refuses this login |
| `closed` | The session was closed before this request ran, or by it |
| `not_found` | No object matches this name, or several do |
| `invalid_attribute` | This cannot be the name of an attribute |
| `no_permission` | The player cannot do this |

### Structured Operations

`eval`, `get`, `set`, `examine` and `who` give values instead of text to parse. They work like the commands of the game:

- They count in the command quota, and appear in the command log.
- Each one needs access to the matching command: `think` for `eval`, `examine` for `get` and `examine`, `&` for `set`, `WHO` for `who`. The `access` directive of `netmush.conf` applies to both. The hooks of `@hook` that run before or after a command do not run.
- `object` is a name, `me`, `here`, `#12` or `*Joe`, as in a command.
- Lines are separated by `\n` in values. Objects are strings such as `"#12"`, or `null` if there is none.
- `output` has the messages sent while the operation ran, usually none.

They add these fields to the response:

| Operation | Fields |
|-----------|--------|
| `eval` | `value`. It can have ANSI colors. |
| `get` | `object`, `value`. The value is not evaluated. It is `null` if the attribute is not set, or if the player cannot see it. It can come from the parent of the object. |
| `set` | `object` |
| `examine` | `object`, `type` (`room`, `thing`, `exit` or `player`), `owner`, `examinable`, `attributes` (the names that this player can read), and `name` if the player can see it |
| `who` | `players`: for each connection `player`, `name`, `connected` and `idle` in seconds, `doing`. With the `see_hidden` power, `hidden` too. With the `expanded_who` power, or for wizards and royalty, `location`, `commands` and `host`, `via` (`Telnet`, `SSH`, or `Agent` for this module) too. |

If `examinable` is true, `examine` also gives `flags`, `parent`, `zone`, `money`, `created` and `modified` (Unix times), and:

- for a room: `dropto`, `contents`, `exits`
- for a thing or player: `location`, `home`, `contents`, `exits`
- for an exit: `source`, `destination`

Otherwise, it gives `location` if the player can find the object.

### Events

| Event | Meaning |
|-------|---------|
| `{"event":"text","text":"Ann says \"Hi\""}` | A line that is not the output of a command of this session |
| `{"event":"logout"}` | The player logged out (`LOGOUT`). The session stays open for another login. |
| `{"event":"closed","reason":"quit"}` | Last message of the session. The reason is `full` if there are too many sessions. |

A restart (`@restart`) closes all the sessions: connect and log in again. After a crash the connection closes without the `closed` event. A client that leaves more than 4 MiB of messages unread is disconnected.

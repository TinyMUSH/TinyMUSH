# API Module

Lets programs on the same computer use the game without Telnet: bots, web gateways, administration scripts, tests. A program logs in as a player and sends the commands that this player could type. It gets the output of each command separately from what happens around the player.

## Setup

In `netmush.conf`:

```
module api
```

| Directive | Default | Meaning |
|-----------|---------|---------|
| `api_socket` | `netmush.sock` | Unix socket. A relative path starts from the game directory. The name must end with `.sock`. An existing file with this name is replaced. |
| `api_max_sessions` | `16` | Sessions open at the same time |

Restart the server after adding the module.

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

    for event in game.events(timeout=10):  # what happens in the next 10 seconds
        print(event)                       # {'event': 'text', 'text': 'Ann says "Hi"'}
```

From a shell. The password is asked, or read from `TINYMUSH_PASSWORD`:

```bash
scripts/tinymush_client.py --name Joe game/netmush.sock look "say Hello"
```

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
| `{"id":3,"op":"ping"}` | Do nothing, but answer |
| `{"id":4,"op":"quit"}` | Close the session |

- `id` is optional: a number or a string, at most 64 characters. The response repeats it.
- Requests are handled in order. You can send several without waiting for the responses.
- A request has no objects or arrays inside, and at most 65536 bytes.
- The text of a command is a single line of ASCII characters, like on Telnet.

### Responses

Each request gets one response:

```json
{"id":1,"ok":true,"player":"#12","name":"Joe","output":["Limbo","You see nothing special."]}
{"id":2,"ok":true,"output":["Limbo","You see nothing special."]}
{"id":2,"ok":false,"error":"not_logged_in","message":"Use the 'login' operation first."}
```

- `ok` tells that the game ran the command, not that the command succeeded: read `output` for that.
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
| `closed` | The session was closed before this request ran |

### Events

| Event | Meaning |
|-------|---------|
| `{"event":"text","text":"Ann says \"Hi\""}` | A line that is not the output of a command of this session |
| `{"event":"logout"}` | The player logged out (`LOGOUT`). The session stays open for another login. |
| `{"event":"closed","reason":"quit"}` | Last message of the session. The reason is `full` if there are too many sessions. |

A restart (`@restart`) closes all the sessions: connect and log in again. After a crash the connection closes without the `closed` event. A client that leaves more than 4 MiB of messages unread is disconnected.

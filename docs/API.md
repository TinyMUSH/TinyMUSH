# API

Lets programs use the game without Telnet. A program logs in as a player and sends the commands that this player could type. It gets the output of each command separately from what happens around the player, and can also read or change objects as data.

There are two ways in, with the same messages:

| Access | For | Where |
|---|---|---|
| Public API | Players with a web browser, programs of other computers, web pages | WebSocket, on the port `api_port` |
| [Agent module](../src/modules/agent/README.md) | AI agents, and other programs of the same computer | The Unix socket `netmush.sock` |

## Public API

It is off by default. The installation must have the program `netmush-api`: CMake makes it when OpenSSL is there.

1. Get a certificate, as for [Telnet with TLS](../INSTALL.md#telnet-with-tls): the same one is for both.
2. Add to `configs/netmush.conf`, then `@restart`:

   ```
   api_port 6224
   tls_certificate tls/fullchain.pem
   tls_key tls/privkey.pem
   ```

3. Open this port in [your firewall](../INSTALL.md#open-the-firewall).

The address is then `wss://your.game.address:6224` for programs, and `https://your.game.address:6224` for the [web client](#web-client).

| Parameter | Default | Meaning |
|---|---|---|
| `api_port` | `0` | Port, or 0 for no public API |
| `api_operations` | `yes` | Accept `eval`, `get`, `set` and `examine`. With `no`, a client only has the commands of the game, `who`, and the operations of the [mail and the bulletin board](#mail-and-bulletin-board) |
| `api_sounds` | | Directory of the sounds of the web client: see [Sounds](SOUNDS.md) |
| `api_proxy` | | Address of the web server in front of the API: see below |

**Without `tls_certificate`**, nothing is encrypted, so the port only accepts the programs of the same computer, at `ws://127.0.0.1:6224`.

### Web Client

The public API gives a web page with which the players use the game, without installing anything. Open its address in a browser, on a computer or a telephone: `https://your.game.address:6224`. It has:

- the login screen, the creation of characters and the guests, when the game allows them;
- the colors, and links for the addresses `http` and `https`;
- a click on an exit, an object or a topic of the help types its command. The page shows this command first, and a setting removes these links;
- a history of the commands with the arrows Up and Down, and Shift+Enter for a new line. The commands that hold a password are not kept;
- the mail and the bulletin board beside the text, when the modules `mail` and `bbs` are loaded: read, write, answer and delete, with the number of unread messages. There is nothing to install in the game;
- panels beside the text, when the softcode of the game sends some: gauges, timers, lists, buttons, a map. See [Panels](PANELS.md);
- sounds and music, when the softcode sends some and the player turns them on. See [Sounds](SOUNDS.md);
- the size of the text, a dark or a light page, and a setting for the screen readers, all kept in the browser.

As with Telnet, a character sees colors only with its flags: `@set me=ansi`, then `color256` or `color24bit`.

The page is a part of `netmush-api`, which only reads the sounds of `api_sounds`. It loads nothing from other sites, and the browser refuses any other script. Its source is in `src/netmush/slaves/client/`: build and install the game again after a change.

### Behind a Web Server

Your web server can give the API and the web client to its visitors, with its own certificate and without a port in the address. Set `api_proxy 127.0.0.1`: the game then takes the address of each client in the header `X-Forwarded-For`. Without this, all the clients have the address of the web server, and the rules on the sites are useless. For nginx:

```nginx
location /game/ {
    proxy_pass http://127.0.0.1:6224;
    proxy_http_version 1.1;
    proxy_set_header Upgrade $http_upgrade;
    proxy_set_header Connection "upgrade";
    proxy_set_header X-Forwarded-For $remote_addr;
    proxy_read_timeout 1h;
}
```

The web client is then at `https://your.site/game/`, with the last `/`. With `location /`, the whole site is the web client.

If the game has a `tls_certificate`, for `tls_port` for example, the port of the API uses it too: write `proxy_pass https://127.0.0.1:6224;`. This port then accepts other computers, so do not open it in the firewall.

The game believes this header only from the address in `api_proxy`. It reads the last address of the list.

### Security

- A session needs the name and password of a player. It has the permissions, quotas and idle timeout of this player, nothing more.
- The site rules, `retry_limit`, `login_fail_limit`, `create_limit`, `conn_timeout` and `max_players` apply, as with Telnet.
- The connection has 10 seconds to ask for WebSocket or for the page. Until then, the game does not know it, and one address can have 20 of them.
- There is no cookie: another web site cannot use the session of a visitor.
- The texts of the game come from its players. **A web page must never write them as HTML**: use `textContent`.

### In a Web Page

```javascript
const game = new WebSocket("wss://your.game.address:6224");

game.onmessage = ({data}) => console.log(JSON.parse(data));
game.onopen = () => {
    game.send(JSON.stringify({id: 1, op: "login", name: "Joe", password: "..."}));
    game.send(JSON.stringify({id: 2, op: "command", text: "look"}));
};
```

A browser does not send anything by itself on a quiet connection, and some networks close those. Send `{"op":"ping"}` from time to time.

### In Python

[scripts/tinymush_client.py](../scripts/tinymush_client.py) only needs Python 3, and accepts both ways in:

```python
from tinymush_client import TinyMUSH

with TinyMUSH("wss://your.game.address:6224") as game:
    game.login("Joe", "password")
    print(game.command("look"))
```

The [agent module](../src/modules/agent/README.md#python-client) shows what else it can do.

### WebSocket

- The version is 13, without extensions or subprotocols. Any path is accepted.
- A message is one JSON object in a text frame, of at most 65536 bytes. It can come in several frames.
- A wrong message closes the connection: 1002 for the protocol, 1003 for binary data, 1007 for a text that is not in UTF-8, 1009 if it is too long.

## Protocol

Both sides send JSON objects encoded in UTF-8: one by message of WebSocket, or one by line on the socket of the agent module. The server starts with:

```json
{"event":"hello","protocol":1,"game":"AnonyMUSH"}
```

`protocol` only changes if older clients would stop working. Ignore the fields and events that you do not know: new ones can appear at any time.

### Requests

| Request | Effect |
|---------|--------|
| `{"id":1,"op":"login","name":"Joe","password":"..."}` | Log in. A name such as `#12` works too. |
| `{"id":1,"op":"login","name":"Robot","password":"...","ai":"Claude Opus 5.6"}` | The same, for an AI, which gives its model: with the [agent module](../src/modules/agent/README.md#characters-of-the-ai) only |
| `{"id":2,"op":"command","text":"look"}` | Run a command |
| `{"id":5,"op":"eval","text":"[name(here)]"}` | Evaluate a text, like `think` |
| `{"id":6,"op":"get","object":"me","attribute":"NOTE"}` | Read an attribute |
| `{"id":7,"op":"set","object":"me","attribute":"NOTE","value":"..."}` | Change an attribute, or clear it with an empty value |
| `{"id":8,"op":"examine","object":"#12"}` | Describe an object |
| `{"id":9,"op":"who"}` | List the players online |
| `{"id":3,"op":"ping"}` | Do nothing, but answer |
| `{"id":10,"op":"welcome"}` | Give the login screen |
| `{"id":11,"op":"create","name":"Joe","password":"..."}` | Create a player, and log in |
| `{"id":12,"op":"guest"}` | Log in as a guest |
| `{"id":13,"op":"client","name":"MyClient","width":80}` | Describe the client |
| `{"id":14,"op":"data","name":"Core.Hello","value":{"a":1}}` | Send data to the softcode |
| `{"id":4,"op":"quit"}` | Close the session |

- `id` is optional: a number or a string, at most 64 characters with its quotes. The response repeats it.
- Requests are handled in order. You can send several without waiting for the responses.
- A request has at most 65536 bytes, and no objects or arrays inside, except in the `value` of `data`.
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
- `"prompt":true` appears if the last line of `output` waits for an answer, as with `@program`.
- `"truncated":true` appears if the output is longer than 1 MiB.
- `message` is for people. Programs should test `error`:

| Error | Meaning |
|-------|---------|
| `invalid_json`, `invalid_id`, `missing_field`, `unknown_op` | The request is wrong |
| `invalid_text` | The command has a character that is not allowed |
| `too_long` | The command or request is too long. After a request that is too long, the session closes. |
| `not_logged_in`, `already_logged_in` | The operation does not fit the state of the session |
| `login_failed` | Wrong name or password, or the game refuses this login |
| `create_failed` | This name or password is not accepted, or nobody can create a player from there. `output` can tell why |
| `invalid_field` | A field of `client` or `data` has a value that is not accepted. Nothing changed |
| `not_sent`, `full`, `busy` | The mail or the bulletin board cannot do it. `output` can tell why |
| `too_many` | Too many `data` for the command quota: wait a moment |
| `closed` | The session was closed before this request ran, or by it |
| `not_found` | No object matches this name, or several do |
| `invalid_attribute` | This cannot be the name of an attribute |
| `no_permission` | The player cannot do this |
| `not_allowed` | The parameter `api_operations` refuses this operation |

### Clients for Players

A client for people needs more than a program:

- **Login screen:** `welcome` gives its text in `output`, and tells what to propose: `"create":true` if a visitor can create a player, `"guests":true` if there are guests. After `LOGOUT`, ask for it again.
- **Passwords:** ask for them in a hidden field, and send them with `login` or `create`. Never show them, nor keep them in the history of the commands.
- **Time:** a session without a player closes after `conn_timeout` (2 minutes by default). Connect again when the player is ready.
- **Prompts:** a text with `"prompt":true` waits for an answer on the same line.

`client` tells the game what the client is. All its fields are optional, and those that are not there stay as they were. Send it before the login, and again when the size changes.

| Field | Meaning | For the softcode |
|---|---|---|
| `name` | Name and version, at most 40 characters: letters, digits and `-._/+` | `terminfo()` |
| `width`, `height` | Size of the screen in characters, 0 if it is not known | `width()`, `height()` |
| `colors` | `none`, `ansi`, `256` or `truecolor` | `terminfo()` |
| `screen_reader` | `true` if a screen reader reads the text | `terminfo()` |
| `links` | `true` to receive the commands in the text: see [below](#commands-in-the-text) | `terminfo()` |
| `data` | `true` to receive the data of the softcode | `oob()` |

`data` is for a map or bars of health, for example. It is the same as GMCP with Telnet: `help GMCP` explains the side of the softcode. `name` has letters, digits and `-._`, and `value`, which is optional, can be any JSON. The data sent before the login wait for it. After it, each one counts in the command quota.

### Commands in the Text

With `links`, some parts of the text have the command that a click types, as an OSC 8 link:

```
ESC ]8;;send:goto%20North ESC \ North ESC ]8;; ESC \
```

`send:` types the command, and `prompt:` must only write it in the line of the player, who reads it first. The command has `%XX` for everything except letters, digits and `-_.`. The softcode makes both with the function `clickable()`, and the server itself only `send:`. Always show it before the click, and ignore any other kind of address.

With Telnet, the clients say that they want them with the option NEW-ENVIRON: `OSC_HYPERLINKS_SEND` and `OSC_HYPERLINKS_PROMPT` are `1`. Mudlet does it since its version 4.20.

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
| `who` | `players`: for each connection `player`, `name`, `connected` and `idle` in seconds, `doing`. With the `see_hidden` power, `hidden` too. With the `expanded_who` power, or for wizards and royalty, `location`, `commands` and `host`, `via` (`Telnet`, `SSH`, `TLS`, `API`, or `Agent` for the agent module) too. |

If `examinable` is true, `examine` also gives `flags`, `parent`, `zone`, `money`, `created` and `modified` (Unix times), and:

- for a room: `dropto`, `contents`, `exits`
- for a thing or player: `location`, `home`, `contents`, `exits`
- for an exit: `source`, `destination`

Otherwise, it gives `location` if the player can find the object.

### Mail and Bulletin Board

The modules `mail` and `bbs` add their own operations. Without the module, the error is `unknown_op`. They do no more than the commands of the game, and need access to the one in the last column, so `api_operations` does not refuse them. The texts are kept as they are: nothing is evaluated. The signature of the player (`@signature`) follows the text of a mail.

| Operation | Fields of the request | Fields of the response | Command |
|---|---|---|---|
| `mail_list` | `before`, optional | `folder` (the current one), `count`, `unread`, `messages`, `more` | `@mail` |
| `mail_read` | `mail` | Those of a message except `mail` and `number`, and `to`, `cc`, `text`. The message is then read | `@mail` |
| `mail_send` | `to`, `subject`, `text` | `recipients`: how many players received it | `@mail` |
| `mail_clear`, `mail_unclear` | `mail` | A cleared message goes away when the player disconnects | `@mail` |
| `board_groups` | | `groups`: for each one `group` (its number), `name`, `count`, `unread`, `joined`, `writable` | `@bbread` |
| `board_list` | `group`, and `before`, optional | `name`, `count`, `writable`, `messages`, `more` | `@bbread` |
| `board_read` | `group`, `post` | Those of a message except `post`, and `days` before it goes away (0 for never), `own` if the player can remove it, `text`. The message is then read | `@bbread` |
| `board_catchup` | `group` | Marks all the messages of the group as read | `@bbcatchup` |
| `board_post` | `group`, `title`, `text` | `post`, `number` | `@bbpost` |
| `board_remove` | `group`, `post` | | `@bbremove` |

```json
{"id":20,"op":"mail_send","to":"Ann \"Big Ben\"","subject":"Tonight","text":"At the harbor.\nJoe"}
{"id":21,"op":"board_read","group":1,"post":17}
```

- A message of the mail has `mail`, `number`, `from` (`null` if the player does not exist any more), `name`, `subject`, `sent`, `read`, `urgent` and `cleared`. One of the board has `post`, `number`, `title`, `name`, `posted` and `read`. The times are Unix times.
- `mail` and `post` name a message in the requests, and never change while the game runs. `number` is the one that the commands use: it changes when a message before it goes away. After a restart of the game, ask for the lists again.
- A list has at most 100 messages, the last ones first. If `more` is true, `before` with the last `mail` or `post` gives the next ones.
- `to` is written as for `@mail`: names between spaces, `"names with spaces"`, `*aliases` and `#12`.
- `text` can have several lines. It can have ANSI colors in a response, but not in a request.

A client that accepts data receives `Mail.Changed` with `{"unread":3}` when its mail changes, and `Board.Changed` with `{"group":1}` when a message arrives in a group that the player follows, or when they read one: it is the time to ask for the list again. The clients of Telnet receive the same with GMCP.

### Events

| Event | Meaning |
|-------|---------|
| `{"event":"text","text":"Ann says \"Hi\""}` | A line that is not the output of a command of this session |
| `{"event":"text","text":"> ","prompt":true}` | The same, but it waits for an answer on the same line |
| `{"event":"data","name":"Char.Vitals","value":{"hp":3}}` | Data of the softcode or of a module, for a client that accepts them. `value` is not always there |
| `{"event":"logout"}` | The player logged out (`LOGOUT`). The session stays open for another login. |
| `{"event":"closed","reason":"quit"}` | Last message of the session. The reason is `full` if there are too many sessions, or `refused` if a site rule refuses this address. |

A restart (`@restart`) closes all the sessions: connect and log in again. After a crash the connection closes without the `closed` event. A client that leaves more than 4 MiB of messages unread is disconnected.

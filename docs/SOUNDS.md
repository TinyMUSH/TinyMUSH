# Sounds in the Web Client

The [web client](API.md#web-client) can play sounds and music. The softcode chooses them, with `oob()`, and the files come from the game itself. In the game, `help SOUNDS` is a summary of this page.

The messages are those of the [MUD Client Media Protocol](https://wiki.mudlet.org/w/Standards:MUD_Client_Media_Protocol), `Client.Media`, so Mudlet and other clients can play the same sounds: see [below](#other-clients).

## For the Players

- A button, **Sound off**, appears with the first sound of the game. **Nothing plays before a click on it.** The browser keeps this choice.
- The settings have the volume. They can also describe the sounds in the text, for those who do not hear them: `[A bell]`.

## Files

Put the files in a directory, such as `sounds` in the directory of the game, and give its name in `netmush.conf`:

```
api_sounds sounds
```

Then restart the game with `@restart`. A new file in this directory needs no restart.

- The names end with `.mp3`, `.ogg`, `.opus`, `.wav`, `.m4a` or `.flac`. All the browsers play MP3; some do not play the others. The other files of the directory are never given.
- A name has letters, digits and `._-`, at most 128 characters, and does not start with a point. It can have directories: `weather/rain.mp3`. The symbolic links are refused.
- A file has at most 16 MiB. Prefer short ones: the page loads the whole file, and a music of 5 minutes takes about 100 MB of memory in the browser.
- **Anybody can download these files**, also without a character: only put there what you may distribute.
- The browser keeps a file for an hour. To change a sound at once, give it another name.

The game never sends the players to another site: the page ignores `url`. Otherwise, whoever chooses an address could learn the addresses of the players.

## Examples

A bell that everybody in the room hears:

```mush
@create Bell
@set Bell=inherit
@set Bell=commands
&RING Bell=$ring bell:@emit The bell rings.;think oob(lcon(loc(me)),Client.Media.Play,json(object,name,json(string,bell.mp3),caption,json(string,A bell)))
drop Bell
```

Music that depends on the place. Type these lines as `#1`, one by one. **If `#1` already has a `@startup`** (`examine me/STARTUP`), add the `@hook` to it instead of replacing it:

```mush
@create Music
@set Music=inherit
&PLACE Music=json(object,name,json(string,get(%0/MUSIC)),type,json(string,music),loops,json(number,-1),key,json(string,place),volume,json(number,30))
&SEND Music=ifelse(hasattr(%0,MUSIC),oob(%#,Client.Media.Play,u(PLACE,%0)),oob(%#,Client.Media.Stop,json(object,key,json(string,place))))
&ARRIVES Music=u(SEND,loc(%#))
@aclientdata Music=@switch %0=Core.Supports.Set,think u(ARRIVES)
think set(me,STARTUP:@hook/after internalgoto=[num(Music)]/ARRIVES)
@trigger me/STARTUP
@tel Music=[config(master_room)]
```

Then give a file to each room. The music goes on between two rooms that have the same one, and stops in a room without music:

```mush
&MUSIC here=weather/rain.mp3
```

- **`INHERIT`** is necessary, here and for the bell. Without it, the object does not control the players, and `oob()` sends nothing.
- The object reads the name with `get()`, which does not evaluate it. Never use `u()` there: the owner of the room could run softcode with the rights of `#1`.
- A command has one hook of each kind. If your game already has one, such as the one of the [panels](PANELS.md#a-complete-example), call `u()` with `ARRIVES` from it.

## Messages

After the login, the client sends `Core.Supports.Set ["Panel 1", "Client.Media 1"]`, which runs `@aclientdata`. It says so even when the player turned the sounds off.

### Client.Media.Play

| Field | Usual value | Meaning |
|---|---|---|
| `name` | | The file. The only field that is necessary |
| `type` | `sound` | `sound` or `music`. The page has no `video` |
| `volume` | 50 | 1 to 100, under the volume of the player |
| `loops` | 1 | How many times, or -1 without end |
| `fadein`, `fadeout` | 0 | The volume goes up at the start, and down at the end, during this time |
| `start`, `finish` | the whole file | Only plays this part |
| `key` | | Stops what plays with the same key and another name |
| `tag` | | A word of your choice, for `Stop` |
| `priority` | | 1 to 100. Stops what has a lower priority, and refuses it until the end |
| `continue` | `true` | For a music that already plays with the same name and key: `true` lets it go on, `false` starts it again |
| `caption` | | Text for those who asked for a description |

All the times are in milliseconds. Music without end starts when the player turns the sounds on; a sound that came before is lost. At most 16 play at the same time.

### Client.Media.Stop

Without a value, it stops everything. With `name`, `type`, `tag`, `key` or `priority` (this one and those below), it only stops what has all of them. With `"fadeaway":true`, the volume goes down first, during the `fadeout` of the sound, or the one of this message, or 5 seconds.

### Client.Media.Load

Loads the file `name` without playing it, so that it is ready.

### Client.Media.Default

The page ignores it: see below.

## Other Clients

Mudlet and the clients of this protocol download the files. They need their address, which ends with `/`. If your game has the web client at `https://your.game.address:6224`, it already gives them:

```mush
think oob(<player>,Client.Media.Default,json(object,url,json(string,https://your.game.address:6224/sounds/)))
```

Send it from `@aclientdata`, before the first sound. `terminfo()` tells which client the player has.

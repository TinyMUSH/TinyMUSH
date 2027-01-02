# Changes in TinyMUSH 4

What is new since TinyMUSH 3, then what each version changed. [CHANGELOG-OLD.md](docs/CHANGELOG-OLD.md) has the older versions, and [KNOWN_BUGS.md](KNOWN_BUGS.md) the open problems.

A version is `4.0.0.<number of commits>`: some numbers are missing, because only the versions that change something for the games are published. The entries that start with **Security** are a reason to upgrade.

- [What Is New Since TinyMUSH 3](#what-is-new-since-tinymush-3)
- [Versions](#versions)

## What Is New Since TinyMUSH 3

**For the players**

- The game works in a web browser, on a computer or a telephone, with panels, mail, bulletin board, sounds and links to click. See [Web Client](docs/API.md#web-client).
- The connections can be encrypted, with [SSH](INSTALL.md#ssh) or [TLS](INSTALL.md#telnet-with-tls).
- Texts can have all the characters of Unicode, and colors 24 bits.
- A channel can keep its last messages, if its owner wants it: see `help @channel4`.
- The game suggests a command or a function when a name is not written correctly.

**For the authors of softcode**

- Many functions and commands come from TinyMUX and PennMUSH, such as `@hook/override`, `@retry`, `@message`, `@follow` or `reswitch()`. `help PennMUSH` is for those who come from there.
- [Panels](docs/PANELS.md), [sounds](docs/SOUNDS.md) and commands in the text (`help CLICKS`) for the web client, Mudlet and others.
- The game can run an attribute when something happens: see `wizhelp event_handler`.
- [SQL](INSTALL.md#sql), with SQLite, PostgreSQL or MariaDB.
- A [space engine](src/modules/space/README.md): ships, planets and combat, in a module.
- `@snapshot` keeps the attributes of an object before you change them, and gives them back.
- `@warnings` and `@wcheck` find what is missing or wrong in what you built.

**For those who run a game**

- `@recover` gives back an object, a room or a player that was destroyed.
- The database is in LMDB, or entirely in memory, and saved every few seconds. GDBM still works, but it is at the end of its life: see [how to change](INSTALL.md#change-the-database).
- The [flatfiles](docs/Code/FLATFILE_FORMAT.md) have a checksum, and the mail and the channels have their own. Those of TinyMUSH 3 can still be loaded, and those of TinyMUX and PennMUSH [converted](docs/CONVERTING.md).
- [Several games](INSTALL.md#several-games-on-one-computer) can share one installation, each with the texts that it wants.
- [IPv6](INSTALL.md#ipv6).
- A bulletin board, in a [module](src/modules/bbs/README.md).
- The game goes on while a password is checked, and the connections are in programs apart.

**For the programs**

- A [public API](docs/API.md) by WebSocket, for web pages and programs of other computers.
- The [module `agent`](src/modules/agent/README.md), for the programs of the same computer, with an MCP server that lets an AI assistant play a character. The players can see that it is one.
- [Modules](docs/Code/MODULES.md) can have their own flags, powers, help, operations of the API, network protocols, and programs beside the server.

## Versions

### v4.0.0.1786

- A `FIXED` player with the power `tel_anywhere` cannot go home with `@teleport` or `tel()`, as with `home`. Only wizards, royalty and those with the power `tel_anything` can teleport somebody else who is `FIXED`: the owner of the room could. `@dig/teleport` respects this flag too.
- The power `see_all` is enough for `inzone()` and `zwho()`, as for `children()`.

### v4.0.0.1784

- The channels, the mail and the board are saved again within a minute after a write that was slow. The server waited 100 times as long as this write: 17 minutes after a disk that stopped for 10 seconds.

### v4.0.0.1762

- **Security**: `@teleport` of an exit checks the OpenLock of its destination, as `@open` does. Somebody could bring an exit to a place that was `OPEN_OK` and locked. The power `open_anywhere` does not put exits in God any more.
- **Security**: nothing tells that a `DARK` player is connected, except to those who have the power `see_hidden`, to this player and to their objects. `andflags()`, `orflags()`, `keepflags()` and `@search flags=c` always told it. `flags()`, `hasflag()`, `conn()`, `examine` and `page` told it when the player did not have the power `hide`.
- `conn()` and `idle()` see a player at once. They could answer -1, as for somebody who is not connected, during the first second.

### v4.0.0.1730

- A server whose database is damaged in the names of the attributes, or in the objects, refuses to start and says it: restore the last backup. It could start with wrong names, and write them over the good ones.

### v4.0.0.1725

- **Security**: with TLS, the server reads a limited part at a time of what a client sends after the end of its connection.

### v4.0.0.1722

- `regedit()` does not take a group whose number is too large for another one: `$4294967297` gave the first group.
- For the authors of modules: a module includes only `module.h`, and its table of commands says what each function receives, as in `{.two_args = do_x}`. A module written for an older version needs this change: see [MODULES.md](docs/Code/MODULES.md).

### v4.0.0.1707

- A program that uses the public API always learns why it is disconnected. When its message was too long, the connection could be cut before it received the reason (1009).

### v4.0.0.1704

- The softcode that reads many objects is faster with LMDB, the default database: the server reads one attribute without a copy of all the others. Reading 400 objects of 60 attributes takes 5 milliseconds and not 26, and `lattr()` half of the time.
- With the database in memory, an object that is read again and again is as fast after a restart as with LMDB.
- A server that waits for its port gives up after 10 seconds, as its log says. On some systems it took more than 40.

### v4.0.0.1699

- **The whole database can be in memory**, without LMDB or GDBM, as in the first versions of TinyMUSH: build the server with `-DUSE_LMDB=OFF -DUSE_MEMORY=ON`. The disk receives the changes every few seconds, so a crash does not lose more than with LMDB. It is faster when the softcode reads many objects. LMDB stays the default: see [the three engines, and how to change](INSTALL.md#change-the-database).
- A server that finds the database of another engine refuses to start, and says why. It could start with a new empty game.
- `@list memory` shows the size of the database, when it is in memory.

### v4.0.0.1696

- A client that does not read its text is closed at most 30 seconds after the game disconnects it, with `@boot` for example: its network connection could stay open as long as it wanted. Its player was already out of the game.
- `tinymush_client.py` and `tinymush_mcp.py` work with Python 3.9, the one of macOS: waiting for events without receiving any was an error.

### v4.0.0.1691

- The server erases what the players type, and the passwords of the login screen, before it frees their memory: a crash can no longer write them in a file.
- With a forgotten quote, as in `connect "Bob password`, the log no longer shows the password. The logs already written can have some: look for `Failed connect to` and `Create of`.

### v4.0.0.1687

- **A line stops after 5 seconds of work by default**, not 60: everybody waits while the server runs it. To keep the old limit, write `function_cpu_limit 60` in `netmush.conf`.
- `rebuild.sh` is removed: it stopped all the games of the computer. Use `tinymush update`, or the steps of [INSTALL.md](INSTALL.md).

### v4.0.0.1683

- **Security: upgrade.** A player could stop or block the server ([GHSA-w6jf-58vw-f3vv](https://github.com/TinyMUSH/TinyMUSH/security/advisories/GHSA-w6jf-58vw-f3vv)).
- `function_cpu_limit` counts the time of a line with all the commands that it runs at once, and a regular expression that takes too long is stopped.
- **Nothing can go inside of itself**, or of something that it contains: `@teleport`, `enter`, `get`, `give`, `home` and the exits refuse it. Who carries their own home goes to the home of its owner. `@dbck` repairs the places that are already like this.
- A message no longer follows an object that moves when it hears it: players of another room could receive it, and those of the first room miss it.
- An empty message goes nowhere, as in TinyMUSH 3: no more lines with only the name of a puppet, the prefix of an exit or the header of NOSPOOF. `think` still shows an empty line.
- A `$`-command with the flag `now` no longer stops the search of the next commands of its object.
- `function_cpu_limit` and `status_file` are used: the server always took 60 seconds and its own name of file.
- **Softcode is faster**: 10 to 14 times for the functions inside one another or with many arguments, 30 % for the simple ones. The server keeps 2 MB more of memory for it.
- A player who receives too much money keeps the greatest number, instead of a debt.
- The flag NOSPOOF shows, on a channel, which object made another one speak.
- After a crash caused by a full stack, the server saves its file and starts again.
- The server starts with a damaged file of the bulletin board, or an old file of the channels that names an object that no longer exists.
- Help: new pages `WILDCARDS`, `HEARER` and `@ofail`; the default values of the configuration are corrected.
- The server starts when `max_command_arguments`, `hash_factor` or `player_name_minlength` have a value that makes no sense.
- `@wait` and the queue go on working after January 2038.
- Help: 16 signatures, 4 examples and about 90 words were wrong, and no line is wider than a terminal of 80 columns; `@stats/me` and `@malias/status` are described.
- The locks of the channels and of the board that name an internal attribute by its number no longer make the server refuse its own file.
- Games imported from TinyMUX and RhostMUSH keep the colors of the background written as `%X<navy>` in their softcode.
- `parse_stack_limit` is 16384 at most: a huge number stopped the game.
- Imported games of PennMUSH keep the attribute `DESTINATION` of the objects that are not exits, and `FORWARD` becomes `IMPORTED_FORWARD`.
- In the configuration, a `#` inside a word belongs to the value: a password such as `abc#def` lost its end. A comment can follow the number of an object, as in `player_starting_room #0 # the start`: this line was refused. The installer reads the comments the same way when it adopts a game.
- The path of a game can have spaces. In a directory such as `My game`, the help files were not found, the archive of a backup could not be written, and `divert_log` wrote to another file.
- The server emptied the files of `divert_log` when it started. It now keeps them with the date in their name, as the main log.
- In the Python client, `events()` without a time to wait never saw the events already received, and the tool `events` of the MCP program said that nothing happened.
- Docker: the game stops properly with its container. It did not receive the signal, and was killed ten seconds later: its last seconds were lost. The image is built with optimisation, and [its page](docker/README.md) tells how to update.
- In the examples of `netmush.conf`, `help_users`, `help_wizards` and `help_quick` had the extension `.txt`: who removed the `#` lost the help.
- Without `backup_extension` in the configuration, the archives of `@backup` now end with `.tgz`, which is what they are, and not `.tbz`. The installer accepts both, and `.tar`.
- What a destroyed player carried, other players included, stayed in an object that does not exist any more until the next `@dbck`. The same happened with `@destroy/instant` to the contents of a thing that was also the home of its owner. They now go home at once. A player whose home was just destroyed goes to the default home: `home` did nothing, and the destruction of the object around them left them nowhere.

### v4.0.0.1627

- **The installer can manage a game that was installed by hand**: its third choice gives this game the command `tinymush`, to start, stop, configure and update it. The game stays in its place, and nothing changes in it before the first update. See [A Game Installed by Hand](INSTALL.md#a-game-installed-by-hand).
- `./tinymush update` no longer replaces a game by an older version, when the game is newer than the last published one.
- Typed from the directory `game`, `../tinymush stop` stopped itself and not the game, and `start` answered that the game already ran.

### v4.0.0.1625

- **The command of the installation also updates a game**: when this account already has one from the installer, the first choice is to update it. The other changes are corrections of the installer and of the command `tinymush`, that `./tinymush update` installs.
- It no longer stops for ever when it is started in the background of a terminal.
- After an update where the installer did not change, it lost the number of the installed version.
- Two accounts can each start a game with the computer from a directory with the same name: the second one replaced the service of the first.
- Installed as root without a terminal, it remembers that the game starts with the computer.
- `./tinymush boot off` tells what an administrator must type, when the account of the game is not one.

### v4.0.0.1621

- **An installer in one command**: `curl -fsSL https://raw.githubusercontent.com/TinyMUSH/TinyMUSH/master/install.sh | sh`. It makes a new game, with or without MudCore, or imports one from TinyMUSH 2, 3 and 4, TinyMUX, PennMUSH or RhostMUSH, without a change to the old game.
- It leaves the command `tinymush` in the directory of the game, to start it, change its settings, give a new password to God, and update it. An update that does not work gives back the previous version and its data. See [the installer](INSTALL.md#the-installer).

### v4.0.0.1618

- `./netmush --reset-password` gives a new password to God (#1) when it is lost. The game must be stopped, and nothing else changes in the database, except the SSH keys of #1, which are removed. It is no longer necessary to compile a special server or to edit a flatfile. See the [FAQ](docs/FAQ.md#how-do-i-recover-a-lost-password-for-god-1).

### v4.0.0.1615

- `import_flatfile.py --help` and `export_flatfile.py --help` tell which files to give for each server, the names of those that they write, how to load the result, and what to check, with examples. [CONVERTING.md](docs/CONVERTING.md#reference-of-the-two-programs) has their reference.

### v4.0.0.1613

- **The server only reads the flatfiles of TinyMUSH 3 and 4.** It refuses the others, leaves the current database untouched, and tells how to [convert them](docs/CONVERTING.md) with `scripts/import_flatfile.py`, which does it better: with the softcode, the channels and the mail. Until now, the server read those of TinyMUX 1.x and TinyMUSH 2 itself. It also took the older files of TinyMUX 2 for them, and lost all the flags of the oldest files of TinyMUSH 2.
- The same for the mail before the version 5 of its format, which no TinyMUSH 3 ever wrote.

### v4.0.0.1611

- **One program converts all the old games**: `scripts/import_flatfile.py` also reads the files of TinyMUX 1.x, with the option `--tinymux1`, and of TinyMUSH 2.2: database, functions that changed their name, channels and mail. See [CONVERTING.md](docs/CONVERTING.md#tinymux-1x-and-tinymush-22). It replaces `cvtmux`, `cvt22` and `convert_comsys.pl`, which are removed. They lost the members of a channel with a space in its name, and changed `%%c` and names such as `setlist()`.
- **The mail older than 14 days was deleted when an imported game started.** The program now warns about it, and [CONVERTING.md](docs/CONVERTING.md#old-mail-is-deleted) says how to keep it.
- The builders of a TinyMUSH 2.2 game keep the power `builder`. The server gave them `quota` instead, so that they could change the quotas of the others.

### v4.0.0.1608

- **A game can leave TinyMUSH**: `scripts/export_flatfile.py` converts the database for TinyMUX, PennMUSH or RhostMUSH, with the channels and the mail for the first two, and lists what has no equivalent. See [CONVERTING.md](docs/CONVERTING.md#leaving-tinymush-4). It was tried with TinyMUX 2.14, PennMUSH 1.8.8 and RhostMUSH 4. Thanks to the teams of these servers for their formats.
- `import_flatfile.py` keeps the variable exits of RhostMUSH, which lead where their attribute `EXITTO` says.

### v4.0.0.1605

- **Games of RhostMUSH**: `scripts/import_flatfile.py` converts their database, and lists what has no equivalent. See [CONVERTING.md](docs/CONVERTING.md). Its format was studied with the sources of RhostMUSH: thanks to its team. The code is ours.
- The server refuses the flatfiles of RhostMUSH. It took them for those of TinyMUSH 2, and loaded a damaged game.

### v4.0.0.1603

- **Five small functions**: `pgrep()` is `grep()` with the attributes of the parents; `keepflags()` and `remflags()` choose the objects of a list by their flags; `safebuff()` removes the last element of a list that the server cut; `singletime()` gives a duration in one unit, such as `3h`.
- They are ideas from RhostMUSH; TinyMUX also has `singletime()`, and PennMUSH `pgrep()`: thanks to their teams. The code is ours.

### v4.0.0.1600

- **What a command costs**: with the flag `COST` on an object, its owner sees the time, the functions and the attributes read of each command that it runs. See `help cost`. An idea from RhostMUSH, whose toggle `CPUTIME` does the same: thanks to its team. The code is ours.

### v4.0.0.1597

- **Time zones**: `time()`, `timefmt()`, `convsecs()` and `convtime()` take a time zone: `utc`, a number of hours, a place such as `America/Montreal`, or an object, for the zone of its `TZ` attribute. See `help time zones`.
- **Pronouns chosen by the game**: the parameter `pronouns` adds words for `@sex`, with their own pronouns, and `@list pronouns` shows them.
- Both are ideas from RhostMUSH, and the time zones are those of PennMUSH and TinyMUX too: thanks to their teams. The code is ours.

### v4.0.0.1594

- **An address can only create 10 characters in an hour** at the login screen. `create_limit` and `create_limit_period` change it, and 0 removes the limit, as before. `@pcreate` has none.
- **Long lists of addresses in a file**: `forbid_site_file`, `register_site_file` and `guest_site_file` read the public lists of addresses to refuse, with IPv4 and IPv6 networks. `@readcache` reads them again. See `wizhelp forbid_site_file`.
- Both are ideas from RhostMUSH: thanks to its team. The code is ours.

### v4.0.0.1591

- **`@recover` gives back a destroyed object.** The game keeps a copy of each object that is destroyed, for 30 days and up to 50 megabytes. A wizard can list them and give one back, with its number if it is still free, its name, flags, attributes, locks, owner and place. A room comes back with its exits, and a player with their password. See `wizhelp @recover`, and `recover_days`: with 0, nothing is kept, as before.
- **`@snapshot` keeps the attributes and the locks of an object**, for all those who control it: make one before you change your code, `/compare` tells what changed, and `/load` gives them back. See `help @snapshot`.
- Both are ideas from RhostMUSH: thanks to its team. The code is ours.

### v4.0.0.1585

- **Games of TinyMUX 2 and PennMUSH can come to TinyMUSH 4**: `scripts/import_flatfile.py` converts the database, the channels and the mail, with the colors, the locks and the zones, and lists what has no equivalent. The players keep their passwords. See [CONVERTING.md](docs/CONVERTING.md#tinymux-2-pennmush-and-rhostmush). It was tried with TinyMUX 2.14, by Brazilofmux and the TinyMUX team, and PennMUSH 1.8.8: thanks to them for formats that are well documented.
- `--load-flatfile` refuses the files of TinyMUX 2.7 and newer, and names the converter. It loaded them without an error, but with wrong flags, powers, locks and attributes.

### v4.0.0.1579

- `grepi()` searches for a text again: it took it for a regular expression, so `grepi(me,*,$cost)` found nothing. `regrep()` sees the case again, as its help says. Both were wrong since the change to PCRE2.

### v4.0.0.1576

- The calculations no longer see the colors of the numbers: `add(ansi(r,10),1)` gave 1, and `ladd()` forgot the first number of a colored list. This is for all the functions of numbers, bits, vectors and logic, `lnum()` and `spellnum()`.
- **Fixes a defect of v4.0.0.1572:** `whentrue()`, `whenfalse()` and those like them cut the end of the text when it had colors, and `firstof()` and `allof()` lost the colors.
- The [MUSH manual](src/docs/mushman.txt) of Lydia Leong (`man`) now describes the servers of today: TinyMUSH 4.0, TinyMUX 2.14 and PennMUSH 1.8.8, in place of TinyMUSH 2.0, 2.2 and PennMUSH 1.50. What it says of them was checked on the servers or in their help. The update is ours, with the permission of the author, whose credits, notice and opinions stay as they were: see `man edition`.

### v4.0.0.1572

- **The functions that compare texts no longer see their colors.** `switch(ansi(r,foo),foo,yes)` gave nothing, as in TinyMUSH 3: the codes of the colors were a part of the text.
  - `comp()`, `streq()`, `strmatch()`, `match()`, `matchall()`, `member()`, `isword()`, `isnum()`, `isdbref()`, `eq()`, `gt()` and those like them; the truth of `ifelse()`, `t()` or `not()`; `switch()`, `case()` and `@switch`; `grab()`, `remove()`, `ledit()`, `splice()`, `unique()`, `setunion()` and the other sets, `alphamin()`, `alphamax()`, `trim()`, `index()`; `wildmatch()`, `wildparse()`, and the functions with regular expressions.
  - What they give back keeps its colors, even when a color covers several words: `sort(ansi(r,b a) c)` lost the red of `a`, and gave it to `b` only.
  - `foreach()` ran for each character of the codes. It now runs for the characters of the text, and each answer has the color of its character.
  - See `help ansi5`.

### v4.0.0.1569

- **A space engine, in the new module `space`.** The module does the physics and the navigation. The ship itself, with its rooms, consoles, crew and texts, is softcode. It is not loaded by default: add `module space` to the configuration, then see `help space engine` and `wizhelp @space`.
  - Star systems with stars, planets, moons, asteroids, comets, black holes, nebulae and belts. Each system has its own speed of time.
  - Real inertia, gravity, orbits, air and ground, or an assisted mode that brakes for the pilot. Warp, for the ships that have it.
  - An autopilot that goes to a place, enters an orbit, lands, docks, intercepts another ship or takes its speed. `spplan()` tells the time and the fuel before the departure.
  - Sensors that only show what a ship can detect, devices that share the energy, beams, missiles, shields and damage.
  - Events that run the attributes `` SPACE`... `` of the ship.
  - A [small world](src/modules/space/demo/README.md) to try it, with two ships and their consoles.
- A module can run an attribute of any object when something happens to it: `run_object_event()`.
- The help of `dbconvert` no longer shows the option `-D`, that changes nothing: the directory is the one of the database that is given.

### v4.0.0.1549

- **The colors are the same for everybody, and closer to what was written.**
  - `ansi()` used the flags of the player who runs the code: from a player without colors, nobody saw the color, and from one with 16 colors, everybody saw one of the 16. It now keeps the exact color, as `%x` did, and each reader gets the closest one that their client can show.
  - The letters are the colors of the terminal for all the clients. With `COLOR24BIT`, `%xb` was always `#000080`, almost impossible to read on black. With `COLOR256`, `%xr` and `ansi(r)` were two different reds. `@colormap` now changes them for these clients too.
  - `NOBLEED` and `@colormap` no longer reduce everything to 16 colors.
  - With 16 colors, a clear color no longer becomes a gray or white: orange is yellow, and sky blue is cyan. A wrong number in the formula of the distance between colors is corrected too, for the blues.
  - A number or a name no longer makes the text bold: `ansi(208,...)` did, `ansi(#ff8700,...)` did not. `+` makes it bold.
  - `h` no longer makes the background bright, as in TinyMUSH 3: `ansi(hwB,...)` is white on dark blue.
  - `h` before an exact color keeps this color.
- `ansi()` and `%x` accept `#f80` for `#ff8800`, and `ansi()` accepts effects before a number: `ansi(u#ff0000,...)`, that `ansipos()` already returned.
- The names of exits can have any color. The semicolon in the code of an exact or a bright color was taken for the end of the name: an orange exit was shown as `[38`.
- `sort()`, `isort()` and `sortkey()` compared the codes of the colors: a red `b` came before a green `a`, and colored numbers were sorted as texts.
- Several codes of color that follow each other take less room in an attribute.

### v4.0.0.1542

- `help credits` names those who wrote TinyMUSH 4 and TinyMUSH 3, and `help credits2` has four more names. [AUTHORS.md](AUTHORS.md) now tells who did what in 3.2, 3.3 and 4.0.

### v4.0.0.1511

- **Security: the links of `@function`, `@addcommand` and `@hook` outlived their object.** The number of a destroyed object is used again: if an administrator destroyed an object and left such a link, it went to the next object with this number, and could run the softcode of any player, with the rights of the caller for `@function`. These links now stop with their object: the function gives nothing, the hook does nothing, and a command with `@hook/permit` is refused to everybody but #1.

### v4.0.0.1509

- **`@hook/override` and `@hook/extend`** replace a command, or give it new switches, with a `$`-command. The idea comes from PennMUSH.
- **`help PennMUSH`** tells those who come from PennMUSH what is different here.

### v4.0.0.1507
- Each player can choose the form of the pages (`@pageformat`, `@outpageformat`) and of the messages of the channels (`@chatformat`). The attributes have the names of PennMUSH and TinyMUX: `Chatformat` starts with the three arguments of TinyMUX.
- New command `@message` and function `message()`: each recipient gets the result of an attribute, its own or the one of an object.
- New command `@follow`, with `/stop`, `/dismiss` and `/desert`, functions `followers()` and `following()`, and `@lock/follow`. Those who follow you take the same exits. `follow`, `unfollow`, `dismiss` and `desert` are in `alias.conf`, which an update does not change: the softcode of a game that has these commands still works.
- New commands `@grep`, which looks for a text in the attributes of an object, and `@whereis`.

### v4.0.0.1504
- Names of PennMUSH for what is already here. Functions: `playermem()`, `randword()`, `soundslike()`, `trimtiny()`. Switches: `/inline` of `@dolist`, `@force`, `@switch` and `@trigger`; `/preserve` of `@chown`, `@chownall` and `@chzone`; `/silent` of `@boot` and `give`.
- New functions `urlencode()` and `urldecode()`: they write a space as `%20`, and `url_escape()` as `+`.
- `@trigger/inline` shares the registers with the caller, and `@trigger/now` does not.
- In `alias.conf`: `semipose`, `@atrchown`, the flags `color`, `debug`, `dest_ok`, `tel_ok` and `trust`, the power `quotas`. An update keeps the `alias.conf` of a game: copy these lines there if you want them.

### v4.0.0.1501
- New functions that come from PennMUSH, for dates and durations: `timecalc()` and `secscalc()`, which add to a date or find the start of a month, `timestring()` and `stringsecs()`.
- For numbers and texts: `ordinal()`, `fraction()`, `brackets()`, `colors()`, and `decompose()`, the softcode that gives a text with its colors and its spaces.

### v4.0.0.1498
- New functions that come from PennMUSH, for conditions: `cond()`, `condall()`, `ncond()`, `ncondall()`.
- For regular expressions: `reswitch()`, `reglmatch()`, `reglmatchall()` and their variants, `isregexp()`, `reglattrp()`. In the result of `reswitch()`, `$0` to `$9` and `$<name>` are what the expression matched, and are never evaluated.
- For lists: `setsymdiff()`, `lsymdiff()`, `randextract()`, `namegrab()`, `namegraball()`. For vectors: `vmin()`, `vmax()`.

### v4.0.0.1493
- New command `@retry`, which starts a list of actions again while a condition is true, with new arguments. It comes from PennMUSH, as the functions below.
- New functions `testlock()` and `lockfilter()`: would this object, or these objects, pass a lock with this key?
- New function `scan()`: the attributes that would answer to a command. New functions `lpids()` and `pidinfo()`: the commands that wait in the queue.
- `ldelete()` removes several words at once, counts from the end with negative positions, and takes an output delimiter. It only used the first position before.

### v4.0.0.1487
- **Security: any player could read the commands of others in the queue** ([GHSA-7qp2-pc9q-7mjf](https://github.com/TinyMUSH/TinyMUSH/security/advisories/GHSA-7qp2-pc9q-7mjf)). `ps(<PID>)` follows the same rule as the list of the queue: you must control the object that runs the command, or have the See_Queue power.
- The test program removes the semaphores that LMDB leaves on macOS.

### v4.0.0.1481
- The web client plays sounds and music: the softcode sends them with `oob()`, as `Client.Media` of GMCP, which Mudlet also knows. The files come from the directory of the new parameter `api_sounds`, empty by default. Nothing plays before the player clicks on "Sound off", and the settings have the volume and a description of the sounds in the text. See [docs/SOUNDS.md](docs/SOUNDS.md), `help SOUNDS` and `wizhelp api_sounds`.

### v4.0.0.1478
- The web client has the mail and the bulletin board beside the text of the game: read, write, answer and delete, with the number of unread messages. They appear when the modules `mail` and `bbs` are loaded, with nothing to install in the game.
- The API has the operations `mail_list`, `mail_read`, `mail_send`, `mail_clear`, `mail_unclear`, `board_groups`, `board_list`, `board_read`, `board_catchup`, `board_post` and `board_remove`: see [docs/API.md](docs/API.md). A module can add its own operations with `register_operations()`.
- The clients that accept data (GMCP) receive `Mail.Changed` and `Board.Changed` when there is something new.

### v4.0.0.1474
- After a crash or a power failure, the server could refuse to start, and say that it already runs: another program had received the number written in `netmush.pid`. This program must now also work in the directory of the game.

### v4.0.0.1466
- New functions from TinyMUX: `connlog()` shows the last connections of a player, and `addrlog()` those that come from an address. The commands `@connlog` and `@addrlog` show the same in columns. Players only see their own connections, wizards see them all. Thanks to Brazilofmux, the author of TinyMUX.
- **Off by default**, because addresses are personal data. `connection_log yes` turns this history on, and `connection_log_days` says how long to keep it: 30 days by default. See `wizhelp connection_log`.

### v4.0.0.1460
- `@alias`: a player lost all their aliases when one name of the new list was refused, and anybody could then take them. The old aliases now stay.
- `@alias me`, without `=`, shows the aliases. It removed them. To remove them, type `@alias me=`.
- `@name`: a player can take one of their own aliases as a name. The old name becomes an alias in its place, so that nobody else can take it.

### v4.0.0.1454
- New functions from TinyMUX: `route()` finds the shortest path between two rooms, and `lrooms()` lists the rooms around another one.
- New commands from TinyMUX: `@walk` sends an object to a room, one exit per second, and `@patrol` makes it go around several rooms. `@halt` stops them.
- New flag `NAVIGABLE`: these paths only go through the rooms that have it. Thanks to Brazilofmux, the author of TinyMUX.

### v4.0.0.1451
- **Other names of functions**, for softcode that comes from TinyMUX: `if()` is `ifelse()`, `strdelete()` is `delete()`, `textfile()` is `helptext()`, `listq()` is `lregs()`, and `lpad()`, `rpad()` and `cpad()` are `ljust()`, `rjust()` and `center()`.
- **New functions** that come from TinyMUX too: `ctime()` and `mtime()`, `exptime()` and `writetime()`, `lplayers()`, `lthings()`, `nplayers()`, `nthings()` and `ncon()`, and `strip()`. Thanks to its author, Brazilofmux.

### v4.0.0.1448
- **36 small functions** that come from TinyMUX. Thanks to its author, Brazilofmux. See their help.
  - Lists: `linsert()`, `delextract()`, `zip()`, `pickrand()`, `caplist()`, `lmath()`, `distribute()`.
  - Characters: `strreplace()`, `strunique()`, `strdiff()`, `strinter()`, `stripaccents()`, `vwidth()`, `wrapcolumns()`, `garble()`, `soundex()`, `soundlike()`, `isalpha()`, `isdigit()`.
  - Numbers: `between()`, `bxor()`, `fmod()`, `atan2()`, `vcross()`, `pack()`, `unpack()`, `roman()`, `moon()`.
  - Attributes, registers and others: `reglattr()`, `lattrp()`, `crc32obj()`, `unsetq()`, `caseall()`, `subnetmatch()`, `motd()`, `poll()`.
- **New switches**: `page/blind` does not tell who else is paged, `@oemit/list` and `@teleport/list` take several objects, `@dolist/now/break` stops the loop at a `@break`, and `@trigger/notify` queues a `@notify`. `tel()` has options for `/quiet` and `/list`.

### v4.0.0.1444
- After a crash, the game could refuse to start on a busy computer, because the connection program of the old game still used the port. It now waits for the port, 10 seconds at most, and tells it in the log.
- On Linux, the log showed the errors of the system as "Unknown error 98" instead of their text, such as "Address already in use".

### v4.0.0.1440
- **`@scan <command>`** tells which objects have a `$-command` that matches, without running it, and why some of them do not answer: no flag `COMMANDS`, flag `HALT`, or a `UseLock` that refuses. See `help @scan`.
- **`@hook/list`** shows the hooks of all the commands.
- **New functions**: `lcmds()` lists the commands of an object, `parenmatch()` shows the brackets of a text or of an attribute in color, `lockencode()` and `lockdecode()` check a key and convert it. These tools come from TinyMUX. Thanks to its author, Brazilofmux.
- A zone object with the flag `ORPHAN` whose `UseLock` refused a player swallowed the commands of this player: the commands of the master room did not work, and an unknown command had no answer.

### v4.0.0.1434
- **Functions for the mail**: `maillist()`, `mailcount()`, `mailinfo()` and `mailsubj()` read a mailbox, and `mailsend()` sends a message. Only #1 reads the text of somebody else's message, as with `mail()`.
- **Functions for the channels**: `channels()`, `chaninfo()`, `chanusers()` and `chanuser()`. They show what the player already sees with `@clist` and `<alias> who`.
- These functions come from TinyMUX. Thanks to its author, Brazilofmux. Two differences: `mailsend()` sends in the name of the object that calls it, not in the name of its owner; and `chanusers()` only shows those who listen, unless you own the channel or have the power `comm_all`.

### v4.0.0.1431
- **A module that was compiled for another version is refused**, and the log tells why. The server used to load it, then crashed. This happened after an upgrade to v4.0.0.1427 of a game with the line `module api`, when an old `modules/libapi.so` was still there: write `module agent`, and remove this file.
- `install-upgrade` tells which files of the directory of the modules it did not write.
- The modules `agent`, `bbs` and `sql` have the version of the server in `@version`, as `mail` and `comsys`: they are parts of the same distribution.

### v4.0.0.1427
- **Functions for the bulletin board**: `bbgroups()`, `bbgroup()`, `bbmessages()` and `bbmessage()` read it, and `bbpost()` posts a message. See `help bbs functions`.
- **The signature of the bulletin board is now in the board**: set it with `@bbsig <text>`, see it with `@bbsig`, remove it with `@bbsig/clear`. The attribute `BB_SIG` is not used any more: copy its text in `@bbsig`. The softcode of a signature still works, but the functions with side effects return `#-1 PERMISSION DENIED`.
- **`nofx()` and `sandbox()` stop all the functions that they must stop.** With `D`: `write()`, which writes an attribute, and the functions of SQL. With `D` or `O`: `force()`, whose command does anything at once. With `V`: the functions for grids. With `O`: `benchmark()`.
- The old names of the module `agent` do not work any more: write `module agent`, `agent_socket` and `agent_max_sessions` in place of `module api`, `api_socket` and `api_max_sessions`. The parameters of the public API, such as `api_port`, do not change.

### v4.0.0.1420
A review of the whole server, with commands and functions called at random.
- **Security: any player could crash the server** ([GHSA-p67g-2f27-87qg](https://github.com/TinyMUSH/TinyMUSH/security/advisories/GHSA-p67g-2f27-87qg)), with softcode that runs commands in the middle of another command, such as `force()` in a function, a lock or a signature.
- **Softcode is about twice as fast** on usual lists, tables and texts: the server finds its blocks of memory with a table, and does not clear buffers that it will write.
- `sortby()` took many seconds on a long list of equal elements, and nobody could play meanwhile. It is now as fast as with other lists.
- A function that runs a command with `force()` keeps its own limits after it. `function_cpu_limit` counts the time of the whole command that the player typed.
- **`whisper <player>=:<pose>` reaches the player.** Only its author saw it. And a player who has `@idle`, `@away` or `@reject` is told when somebody receives this message, as in TinyMUSH 3.
- An object that is destroyed leaves its place, as in TinyMUSH 3: the others see that it has left, and `@leave`, `@oleave` and `@aleave` work.
- The signature of a `@mail` can send another `@mail`: the two texts were the same.
- `shl()` and `shr()` with a negative or huge number, and `gridset()` with a huge position, have a defined result.
- `crecall()` accepts any number of messages.
- `@readcache` makes the indexes of the help again, as it says.
- Telnet: the end of a line works when it comes in two packets. The bytes of a connection are right after 2 GB.
- SQL: a long result is read faster, a new SQLite database opens without an error, and the memory of the procedures of MySQL is freed.
- `install-upgrade` also installs the help of a module when its file is new.
- `qhelp modules` lists the modules that are loaded, and says where their help is.

### v4.0.0.1398
- **New module `bbs`: a bulletin board**, with commands like those of Myrddin's BBS, but with a `@` (`@bbread`, `@bbpost`, `@bbscan`...): the commands with a `+` stay free for the softcode. It has groups with locks, anonymous groups, messages that go away after some days, and tells the unread messages at the connection. It is compiled, but not loaded: add `module bbs` to `netmush.conf`, then see `help bbs` and `wizhelp bbs`. It does not convert the messages of a board in softcode. See [its page](src/modules/bbs/README.md)

### v4.0.0.1396
- A player who is destroyed (`@nuke`, `@destroy/override`) is disconnected at once, and cannot log in any more. Before, they could play until the next cleaning of the database
- **`create <name>` asks for the password twice, and hides it**, as `cn` does for a login. If the two are not the same, the game asks again; an empty line cancels. `create <name> <password>` works as before. See `help login create`

### v4.0.0.1393
- The line `This world is Pueblo 1.0 enhanced` is no longer the first thing that the clients of SSH, of the web and of the module `agent` see. Pueblo, which needs it, uses Telnet

### v4.0.0.1389
- **The login screen can have a part for each protocol.** After `connect.txt`, which everybody sees, comes `connect_telnet.txt`, `connect_tls.txt`, `connect_ssh.txt`, `connect_web.txt` or `connect_agent.txt`, if the game has this file. It is the same for `register.txt`. Nothing changes for a game that does not have them. See `wizhelp login screens`

### v4.0.0.1386
- The help of the modules is no longer in the main help: `help @mail`, `help comsys`, `help @sql` and the others only exist while their module is loaded. Each module has its own files, such as `help_mail.txt` and `wizhelp_mail.txt`, next to `help.txt`. A module of your own can do the same: see [the guide](docs/Code/MODULES.md#help). If you changed the text of `help.txt`, check your changes after the upgrade
- `help Modules` says what each module adds. The parameters of the modules are in new pages of `wizhelp`: `PARAM AGENT`, `PARAM COMSYS`, `PARAM MAIL` and `PARAM SQL`
- A page of the help whose title is the beginning of another title could be hidden by it

### v4.0.0.1384
- **The MUSH Manual is corrected for TinyMUSH 4.0** (`man`). The manual of Lydia Leong (Amberyl) is from 1995. With her permission, it now says what to use when a command does not exist here, its examples work, and its links go to the right pages. `man edition` says what was changed.
- Two links of the help lead to the right pages: `help regexp syntax8` and `help 3.0 upgrade mux6`.

### v4.0.0.1381
- `edit()` and `@edit` find a text written with a color such as `%xr`. They only found those written with `ansi()`.
- The help is compared with the server: all the functions, commands, settings and powers have a page, and the examples give the results of today. The pages about Tcl are gone, because the server does not have it. So are those of `@purge` and `module()`, which do not exist.

### v4.0.0.1378
- **Help for the typing errors.** When a topic of the help, a function or a command does not exist, the answer gives the names that look like it: `Did you mean '@dolist'?`. The exits of the room are named too. A player only gets the names that they can use and see. The error of a function still starts with the same text. The idea comes from [PennMUSH](https://github.com/pennmush/pennmush).

### v4.0.0.1375
- **Eight new functions.** `tr()` replaces characters by others, `strinsert()` puts a text inside another one, `spellnum()` writes a number in words, `wrap()` cuts a text in lines, `letq()` gives values to registers for one expression, `isjson()` and `json_mod()` check and change JSON, and `textsearch()` searches the texts of the help. They come from [PennMUSH](https://github.com/pennmush/pennmush) and [TinyMUX](https://github.com/brazilofmux/tinymux). A game that already has an `@function` with one of these names now uses the one of the server. See their help.

### v4.0.0.1372
- **Security: any player could crash the server** ([GHSA-rf3g-mj9x-wgvc](https://github.com/TinyMUSH/TinyMUSH/security/advisories/GHSA-rf3g-mj9x-wgvc)), with `json()` or `json_query()` without an argument.

### v4.0.0.1370
- **A parent can lock its children.** `@lock/inherit <parent>=<key>` gives a lock to all the children that have none, such as the exits of a base. It also works for nine other locks, such as `@lock/inherit/use`. The lock of the parent still protects only the parent. Nothing changes for a game that does not use it. See `help @lock inherit`.

### v4.0.0.1368
- `@wcheck` no longer says that an object has a lock when only its parent has one: the locks are not inherited.

### v4.0.0.1365
- **Look for what is missing in a building.** `@wcheck` lists the rooms, things and exits without a description or a message, the exits without a way back, and the locks that name something that does not exist. It changes nothing. `@warnings` chooses what it tells. See `help @wcheck`. The idea and the names come from [PennMUSH](https://github.com/pennmush/pennmush).
- New events for the softcode: `` OBJECT`RENAME ``, and `` OBJECT`FLAG `` for the flags and the powers. See `wizhelp events2`.
- **A dump that fails no longer loses changes.** With LMDB, if the disk refused the writes during `@dump`, the server forgot that these changes were still to be written. They were lost at the next stop, even if the disk had room again. Only the writes between two dumps were kept and written again.
- `@dump` says when the database is not saved, in place of `Done`, and runs `` DUMP`ERROR ``. In v4.0.0.1361, it ran `` DUMP`COMPLETE ``.

### v4.0.0.1361
- **Events of the game.** A softcode can act when something happens: a player is created, connects or leaves, a password is wrong, an object is created or destroyed, a dump or a backup ends or fails. The new parameter `event_handler` names one object, and each event is an attribute of it, such as `` PLAYER`CONNECT ``. There is none by default. See `wizhelp events`. The idea and the names come from [PennMUSH](https://github.com/pennmush/pennmush).
- The help of `digest()`, `hmac()` and `unique()` says how they differ from those of PennMUSH.

### v4.0.0.1358
- **New functions**, with the names of [TinyMUX](https://github.com/brazilofmux/tinymux), by Brazilofmux, so that a softcode can go from one server to the other. Each one has its help:
  - texts: `chr()`, `ord()`, `printf()`, `strdistance()`;
  - lists and choices: `sortkey()`, much faster than `sortby()` for a long list, `unique()`, `firstof()`, `allof()`, `strfirstof()`, `strallof()`;
  - statistics: `mean()`, `median()`, `stddev()`;
  - exchanges with other programs: `digest()`, `hmac()`, `crc32()`, `encode64()`, `decode64()`. They need no other library.
- `printf()` never cuts a value that is longer than its width. TinyMUX does.
- If your game already defines one of these names with `@function`, the server now refuses this definition and uses its own function. Compare the two, or give another name to yours.
- Equal elements keep their order in `sort()` on every system, not only on Linux.

### v4.0.0.1356
- **History of the channels.** The owner of a channel can keep its last messages: `@channel/history <channel>=<number>`. The members who can receive then read them with `<alias> last [<count>]`, even those sent before they joined. A channel keeps nothing by default, its members see when its history starts or stops, and `@clist/full` shows an `H`. The softcode has `crecall()` and `cbuffer()`, with the names of [TinyMUX](https://github.com/brazilofmux/tinymux). The new parameter `channel_history_limit` is the most messages that a channel can keep: 200 by default. See `help @channel4`.
- `<alias> last` and `<alias> last 5` no longer send this text to the channel, as `<alias> who` already did not.
- An older version of the server cannot read the file of the channels once one of them keeps its messages. To go back to an older version, stop all the histories first, with `@channel/history <channel>=0`.

### v4.0.0.1354
- **Limit for the wrong passwords of an address.** After 10 wrong passwords in a minute, on all its connections (Telnet, SSH and the web), the server refuses the passwords of an address and says how long to wait: about 6 seconds for each new one. Before, `retry_limit` only closed the connection, and a program could connect again. The players who are connected, the guests and the SSH keys are not concerned. If many players share one address, use a higher `login_fail_limit`. See `wizhelp login_fail_limit`. The idea comes from [TinyMUX](https://github.com/brazilofmux/tinymux), by Brazilofmux.

### v4.0.0.1352
- **Security:** `rand()`, `die()`, `lrand()`, `shuffle()`, `scramble()`, `choose()` and the other random choices of the game now use the random numbers of the system. Before, they started from the time of the last start and the address of a variable. A player could find this start in a few seconds, with `starttime()` and a few results of `lrand()`, then know all the next numbers. If your softcode made passwords with these functions, change them. The passwords of the players were never made this way.
- The parameter `rng_seed` and the variable `TINYMUSH_RNG_SEED` no longer exist. If your configuration has `rng_seed`, the log says that it is not found, and the server starts.
- `rand()` and `lrand()` accept numbers of 64 bits. Before, `rand(4294967297)` always gave 0, and `lrand(-2147483648,2147483647)` always gave its first number. `die()` refuses a number of sides over 2147483647.

### v4.0.0.1350
- **Commands in the text, for the softcode**: `clickable(<command>[, <text>])` makes a text that types a command when the player clicks on it. The links of a wizard, and of the objects of a wizard with the flag `INHERIT`, type it at once. Those of the others write it in the line of the player, who reads it first. `strlen()`, `mid()`, `ljust()`, `align()` and the others read a link as a color. See `help clickable()`.
- `table()` and `tables()` sometimes added a code of color after the last word, or not, for the same call.
- The output of a text with many colors takes less time.

### v4.0.0.1347
- **Security:** Only the codes of colors go to the clients. The players with the flag `COLOR24BIT`, and everybody with `ansi_colors no`, also received the other codes of terminal that somebody typed in a text: such a code can clear the screen, change the title of the window, or make a false link. In v4.0.0.1345, a click on a false link could send a command.

### v4.0.0.1345
- **Commands in the text**: with the web client, and with the clients that say so such as Mudlet, a click on an exit, a player or an object of `look`, or on a topic of the help, types its command. The other clients receive the same text as before. See `help CLICKS`. A room with an `@exitformat` or a `@conformat` has no links for now.
- `terminfo()` has the word `links` for these clients. The API has the field `links`: see [docs/API.md](docs/API.md#commands-in-the-text).
- The Telnet server asks for the option NEW-ENVIRON, and only for two values: whether the client has these links.

### v4.0.0.1343
- **Security**: the links that `look` sends to Pueblo had the names of the exits and objects as they are. The builder of an exit could give it a name that runs code with the rights of the player who clicks. A link now has the name only if it is plain, otherwise the number of the object, and the exits use `goto`. Only the players with a Pueblo client, or the flag `HTML`, were concerned.
- **Security**: the example of `docs/PANELS.md` and the advice of `help PANELS2` had the same problem. **If you copied this example from v4.0.0.1340**, change its attribute `ITEMS`: the command must end with `##`, not with `[name(##)]`.

### v4.0.0.1340
- **Panels in the web client**: gauges, timers, values, lists, buttons and a map, beside the text. The softcode sends them with `oob()`, and a click types a command for the player, who sees it. Without panels, the page does not change. See `help PANELS`, and [docs/PANELS.md](docs/PANELS.md) for the format and an example for any game.
- The web client now says that it accepts the data of GMCP: `terminfo()` has the word `gmcp` for it.

### v4.0.0.1336
- **Characters of the AI**: `@pcreate/agent` creates a character that an artificial intelligence plays, with the flag `AGENT`. The program of the AI must give its model, which everybody can read in the attribute `AI_MODEL` and with `look`. Nobody can play it with Telnet, SSH or the web, and it cannot be a wizard or a royalty. See `help AGENT` and the [agent module](src/modules/agent/README.md#characters-of-the-ai).
- `hastype(<player>, AGENT)`, `search(type=agents)` and `@search type=agents` find them. `type()` still returns `PLAYER`.
- **To do after the update, if an AI already plays in your game**: `#1` must type `@set *<player>=agent`, otherwise the MCP server is refused. The assistant then gives its model with the new tool `identify`, or you write it with the option `--model`. The option `--allow-wizard` no longer does anything.
- `scripts/tinymush_client.py` has the option `--ai <model>`.
- New parameter `agent_ai_notice`, the text for who looks at such a character.

### v4.0.0.1333
- **Web client**: players can use the game with a web browser, on a computer or a telephone, without installing anything. `netmush-api` gives the page itself, on the port of the public API. It has the login screen, the creation of characters, the guests, the colors, a history of the commands and a setting for the screen readers. See [Web Client](docs/API.md#web-client).
- **The public API has what a client for players needs**: login screen, creation of a character, guests, prompts, size and colors of the screen, and the data of GMCP in both directions. See [docs/API.md](docs/API.md#clients-for-players).
- A web server such as nginx can be in front of the API when the game has a certificate too.

### v4.0.0.1328
- **Public API, by WebSocket**, for the programs of other computers and for web pages: log in as a player, send commands, read and change objects as data. It is off by default. New parameters `api_port`, `api_operations` and `api_proxy`. The new program `netmush-api` carries these connections. See [docs/API.md](docs/API.md).
- It uses the certificate of `tls_certificate`. Without one, only the programs of the same computer can use it.
- **The module `api` is now called `agent`**: it is for AI agents and local programs. The old names `module api`, `api_socket` and `api_max_sessions` worked until v4.0.0.1420. In the `WHO` of the wizards, its sessions show `Agent` and `local` in the place of `API` and `api`.
- The Python client `scripts/tinymush_client.py` accepts the address of a public API.
- The profile for the firewall UFW has the port of the API.
- Fixed: a certificate replaced in the same second as the previous one was not seen.

### v4.0.0.1318
- **Data for the game clients (GMCP)**, to draw a map or bars of health for example. The function `oob()` sends them, and the new attribute `@aclientdata` runs when a client sends some. The server only carries them: each game decides what they are. See `help GMCP`.
- New functions `json()` and `json_query()`, to write and read these data.
- `terminfo()` has the word `gmcp` for the clients that accept them.
- An object that already has an attribute of its own named `ACLIENTDATA` must give it another name.

### v4.0.0.1316
- **Telnet with TLS**, for the players whose client does not have SSH: everything is encrypted, also the passwords. It is off by default, and needs a certificate, for example of Let's Encrypt: see [INSTALL.md](INSTALL.md#telnet-with-tls). New parameters `tls_port`, `tls_certificate` and `tls_key`. The new program `netmush-tls` carries these connections.
- The game sees when the certificate is renewed, without a restart.
- The build needs OpenSSL 3.0 or newer for it: `libssl-dev` on Debian and Ubuntu, `openssl` with Homebrew. Without it, the server is built without TLS.
- The `WHO` of the wizards shows `TLS` for these players, `terminfo()` has the word `ssl`, and MSSP gives the port.

### v4.0.0.1314
- **Compression for Telnet (MCCP2).** The clients that know it receive the text of the game compressed: nothing to configure. The build needs `zlib` for it: `zlib1g-dev` on Debian and Ubuntu, already there on macOS. Without it, the server is built without compression.
- **The lists of games can read a description of the game (MSSP)**, without a login: name, number of players, start time, and the lines `info_text` of the configuration, as the command `INFO` of the login screen. The hidden players are not counted.
- The Docker image was built without SQLite, so the module `sql` could not use it.

### v4.0.0.1311
- **A module can have its own flags and powers**, apart from those of the server: see the [guide of the modules](docs/Code/MODULES.md#flags-and-powers). If the module is not loaded, they do nothing and are not shown, but they are not lost.
- `comm_all` now belongs to the module `comsys`, `use_sql` to `sql`, and `PLAYER_MAILS` to `mail`. **The players and objects that have them keep them**, from a database or a flatfile of any version. `examine` and `@list powers` show them after the powers of the server.
- **Make a backup before the upgrade: to go back to an older version, restore it.** An older version does not see these three in the new database.
- A module that was built for an older version must be built again.

### v4.0.0.1309
- **The module `sql` can use a PostgreSQL, MySQL or MariaDB server** instead of SQLite, for example the one of a web site: `sql_engine` is `sqlite`, `pgsql`, `mysql` or `mariadb`. Each one needs its library before the build: see [INSTALL.md](INSTALL.md#sql-with-a-server). `@backup` does not have the database of a server.
- If the server is stopped or slow, the game goes on. A query that takes too much time is canceled in the server too.
- `sqlescape()` also writes `\` twice with MySQL and MariaDB.
- The default of `sql_port` is 0, the usual port of the engine, instead of 3306.
- Checked with PostgreSQL 17 and MariaDB. Not checked yet: MySQL itself, TLS, and a server on another computer.

### v4.0.0.1303
- **SQL is back for the softcode**, with `@sql` and `sql()`. The database is SQLite, a file next to the one of the game. It is off by default: see [INSTALL.md](INSTALL.md#sql) to build it and to add `module sql` to the configuration. An old configuration with `module db_sql` loads it too.
- A long query does not stop the game. The result of `@sql` comes when it is ready, and `sql()` waits for 200 milliseconds at most in a command, then returns `#-1`. The new parameters `sql_wait` and `sql_timeout` change these times.
- Against the module of TinyMUSH 3: `@sql` shows all the fields, and `NULL` only where there is no value. `sqldisconnect()` has its right name, and disconnects.
- The power to use SQL is called `use_sql` again. `use_module` still works. An older TinyMUSH 4 refuses a flatfile that has the new name.
- New for the queries that take time: `sqltrigger()` and `@sql/trigger` trigger an attribute with the result, `sqlsemaphore()` and `@sql/semaphore` write it in an attribute, then notify a semaphore. `sqlescape()` protects a text in a query. **If your game has a `@function` with one of these names, the one of the server now replaces it.**
- `@backup` has the SQL database.
- A module can have its own slave, a program next to the server for what takes time: see the [guide of the modules](docs/Code/MODULES.md#slaves-what-takes-time).

### v4.0.0.1294
- **The game accepts IPv6**, on the same ports, for Telnet and SSH. The new games have it. In a game that exists, add `ipv6 yes` to the configuration, then stop the game and start it again. **Look at your site rules first: those for IPv4 addresses do not stop IPv6.** See `wizhelp ipv6`.
- `forbid_site` and the other site rules accept IPv6 networks, as `2001:db8::/32`. `0.0.0.0/0` is everybody, `::/0` only IPv6.
- In the `WHO` of the wizards, the new column `Via` says `Telnet`, `SSH` or `API`, instead of an `S` before the host. A long IPv6 address is replaced by its network, never cut. The api module gives the same as `via`.
- The default of `site_chars` is 24 instead of 25, so that a line of `WHO` has 80 columns.
- A command typed right after `@restart`, or that waited for its turn at that moment, was lost.

### v4.0.0.1289
- **The backups now have the key of the server for SSH**, `ssh_host_key`. With it, a game moved to another computer keeps its identity, and the clients of the players do not warn them. Keep the archives secret.
- In a backup, `netmush.backup` also describes the server and the game: date, name, version, system, database engine, charset, modules and number of objects.
- The new file `SHA256SUMS` of a backup has the checksums of its files. Check them with `sha256sum -c SHA256SUMS` before you restore a backup.

### v4.0.0.1285
- **To upgrade from v4.0.0.1258 or newer, stop the game, then start it again.** `@restart` refuses once the new version is installed, because the programs that carry the connections have new names.
- `mush-telnet` and `mush-ssh` are now called `netmush-telnet` and `netmush-ssh`. The installation removes the old ones.
- Two other programs replace the threads of the game: `netmush-dns` finds the names of the hosts, and `netmush-password` hashes the passwords. The game starts them, and goes on without them if they stop. There is nothing to configure.
- The game asks these programs, its slaves, if they are there, and replaces one that does not answer during 60 seconds. The new parameter `slave_timeout` changes this time.
- `@list slaves` and the function `slaves()` show to the wizards what they do. **If your game has a `@function` with this name, the one of the server now replaces it.**
- `@startslave` works again: it replaces the program that finds the names of the hosts.
- `netmush-ssh` no longer reads its key itself, the game gives it. The file `db/ssh_host_key` does not change.
- In a game where nobody types, the work of each second could stop for up to 17 minutes: idle players, dumps, cron, commands that wait.

### v4.0.0.1275
- **Logins with an SSH key, without a password.** A player adds a public key once with `@sshkey/add <password>=<line of the .pub file>`. `@sshkey` shows the keys, `@sshkey/remove <number>` removes one. Nobody else can see them.
- With SSH, a long text could come cut by the line that the player was typing, and lose a part on the screen.
- `@newpassword` also removes the SSH keys of the player: somebody who had the old password could have added one. `@password` keeps them, and says it.

### v4.0.0.1269
- **The players can connect with SSH**, which encrypts their passwords and what they do. It is off by default: set `ssh_port` to a port, then restart the game. The new program `mush-ssh` carries these connections. See [INSTALL.md](INSTALL.md#ssh).
- `ssh <name>@<game>` logs in directly with the password of the player. The names `guest` and `new` lead to the login screen. SSH only gives access to the game: no shell, no files, no tunnels.
- The build needs `libssh` 0.10 or newer for it: `libssh-dev` on Debian and Ubuntu, `libssh` with Homebrew. Without it, the server is built without SSH.
- The `WHO` of the wizards shows an `S` for these connections, and `terminfo()` has the word `ssh`.
- Keep `db/ssh_host_key` when you move a game, and keep it secret. If it changes, the SSH clients of your players warn them.

### v4.0.0.1261
- **Logins with a hidden password:** `cn <name>` on the login screen asks for the password on the next line, and the client does not show it. `cnd <name>` does the same and connects dark, for wizards. `connect`, `cd` and `create` do not change. If the login screen of your game has its own file, add a line about `cn` there.
- The server reads the size of the screen, the name and the colors of the clients that tell them. The softcode gets them with the new functions `width()`, `height()` and `terminfo()`. **If your game has a `@function` with one of these names, the one of the server now replaces it.**
- The prompts end with the Telnet command EOR for the clients that accept it.
- A byte 255 in a Telnet option was lost, and the answer could then be wrong.

### v4.0.0.1258
- **The connections have their own program, `mush-telnet`.** The game starts it, starts it again if it stops, and stops it: there is nothing to configure. It must be in the same directory as `netmush`, which the installation does.
- **An upgrade now disconnects the players**, who can connect again at once. A `@restart` without a new version still keeps them, and no longer loses the line that a player is typing.
- `@restart` lost the numeric addresses of the players. The rules on the sites were then wrong for them after a `LOGOUT`.
- `benchmark()` could give a minimum above the average when a measure was 0.
- The Docker image could not be built since v4.0.0.1245: `utf8proc` was missing.

### v4.0.0.1245
- **UTF-8.** With the new parameter `charset utf-8`, players can type accents, other alphabets and emoji, also in their names and passwords. The configuration of a new game has it. **A game that you upgrade does not change**: add the line to its `netmush.conf` when you want it. The database needs no conversion, and passwords typed with accents before still work. See `wizhelp charset`.
- **The library `utf8proc` is now required to build** (package `libutf8proc-dev`, or `utf8proc` in Homebrew). See [INSTALL.md](INSTALL.md).
- The server talks UTF-8, Latin-1 or ASCII to each client: by the Telnet option CHARSET, by the new command `CHARSET`, or from what the client types.
- The functions on texts, the patterns, the regular expressions, the sorts and the columns count the characters that a player sees, not their bytes. The answers for ASCII texts do not change.
- A flatfile with characters outside of ASCII is refused by older versions, except when `dbconvert` writes it to a pipe or at the end of a file.
- The content of a Telnet subnegotiation no longer becomes text typed by the player.
- The code 8 (`^H`) erases a character, like the code 127. It was ignored.
- With two connections of the same player, `QUIT`, `OUTPUTPREFIX` and the others act on the connection that types them. They could act on the other one.

### v4.0.0.1227
- Several games can share one server, its modules and its texts, and each game can replace the texts that it wants. See [Several Games on One Computer](INSTALL.md#several-games-on-one-computer). The personal installation stays the default.
- The new parameter `common_text_home` names a second directory of texts, used for the files that `text_home` does not have.
- A text file given by its name alone, such as `motd_file motd.txt`, is found in `text_home`, as the example configuration says.
- `@restart` works when the server was started by its name alone and found with `PATH`.
- The target `install-fresh` refuses to erase a directory that is not a game. It erased any installation directory, even `/usr/local`.
- The build no longer needs a C++ compiler. The new option `TINYMUSH_NATIVE` chooses whether a Release build is only for the processor of this computer.
- The references between the help texts are corrected.

### v4.0.0.1217
- The game no longer stops while the password of `create`, of `@password` or of a guest is calculated: this work is done beside it, as for `connect` since v4.0.0.1121. The guests share one calculation.
- A mail with very long lists of recipients is sent to all of them, and to nobody else. When the `To`, `Cc` and `Bcc` lists had more than 16,000 characters together, the last number was cut and could become the one of another player, who received the message. A list that is too long by itself is refused; its end was lost without a word.
- The first `@mail` of a robot no longer changes the current folder of its owner.
- A connection is announced on every channel. When the lock of a channel used `comlist()`, the next channels did not know that the player was there.
- `@channel/lock` without the type of the lock says that it is missing. It answered `Channel unlocked.` and did nothing.
- `@mail` with many message numbers finds them faster in a large mailbox.

### v4.0.0.1208
- **Security: any player could crash or block the server** ([GHSA-vvpw-q7x8-888q](https://github.com/TinyMUSH/TinyMUSH/security/advisories/GHSA-vvpw-q7x8-888q)), with `while()` and an anonymous function (`#lambda`), long texts or large widths in `timefmt()` and `etimefmt()`, structures, or very large positions in `elements()`, `exclude()`, `gridset()`, `grid()` and `lalign()`.
- The functions made by `@function` can be called. They answered `#-1 FUNCTION (...) NOT FOUND`.
- `modify()` checks each value with the type of its component. It compared the first value with all of them. The names of components can always be in capital letters.
- The memory used by `while()`, `tokens()`, `speak()`, `until()` and by structures is given back.
- `mid()`, `delete()`, `ljust()`, `rjust()`, `sort()`, `lunion()`, `choose()`, `die()`, `lnum()`, `trunc()`, `nonzero()`, `land()` and `lor()` work with numbers larger than an integer can hold.
- `baseconv()` refuses a digit that the base does not have, such as `baseconv(2, 2, 10)`, and numbers that are too large. It gave a wrong number.
- An infinite result is always written `Inf`. It was `inf` on some builds.
- `sees()` works with an exit that leads home, and `@function/list` with a function whose attribute was deleted.
- The functions on regular expressions stop at the limit of processor time.
- Removing variables that do not exist with `xvars()` no longer changes the count of variables.

### v4.0.0.1198
- **Security: any player who can build could block the server** ([GHSA-fcm7-8rm3-q58m](https://github.com/TinyMUSH/TinyMUSH/security/advisories/GHSA-fcm7-8rm3-q58m)), with an exit that is teleported to the room where it is. The other exits of this room were lost.
- `--load-flatfile` replaces the whole database. The attributes that were written after the backup stayed on the restored objects, and a new object could get the description or the lock of an old one. `--mindb` had the same problem.
- `@dump` commits what it wrote with LMDB. A server that was killed just after its answer lost the last objects.
- `@attribute/rename` and `@attribute/delete` are saved: the old name was back after a restart. If an attribute was created again with the name of a deleted one, its new texts were lost.
- `@dump/flatfile` keeps the last flatfile if the new one cannot be written, for example on a full disk, and the log says it. `dbconvert` ends with an error.
- `@dbck` repairs contents lists that never end, or that name the objects of each other. It never ended, or crashed.
- The forward list and the property directory of a clone work at once, and `@clone` checks the rights on their objects.
- `zone_recursion_limit` counts all the zones that are checked for control. With 0, the server crashed.
- A database or a flatfile whose last attributes were deleted, or whose `next-attribute` is high, no longer crashes the server and `dbconvert`.
- The damaged record of an object is ignored, without reading outside of it.
- With GDBM, the changes of attributes are written together every `db_commit_interval` seconds, as with LMDB. On a test server, 2000 attributes take 0.1 second instead of 9, and 300 `@create` take at most 1 second, instead of 5.
- On Arm processors, numbers are shown with the same precision as on Intel: `pi()` had 32 digits.

### v4.0.0.1182
- **Security: any player who can build could crash or block the server** ([GHSA-6pf3-rfpc-2fhr](https://github.com/TinyMUSH/TinyMUSH/security/advisories/GHSA-6pf3-rfpc-2fhr)), with `@pemit/list` or `pemit()` and objects that are created while it runs, or with `examine/pretty` and `@decompile/pretty` on a text with many braces.
- `examine/pairs` shows the parenthesis that is never closed in red, as in TinyMUSH 3. It showed pieces of color codes.
- `@toad` frees all the aliases of the player. They stayed taken until the next restart, and the money of the player could come back.
- `@oemit` on an exit that leads home does nothing, and a room that runs `@dig/teleport` stays where it is.
- `@restart` answers that it is not possible when the program of the server cannot be run. It closed the database first, and crashed.
- `@reference/list <player>` lists the references of this player. It listed yours.
- `@unlock <object>/<attribute>` says that it worked.
- `@mvattr` checks a list that it moves to `Forwardlist` or `Propdir`, as `@forwardlist` does.
- The copy made by `@clone` is no longer marked as redirected, or as being destroyed.

### v4.0.0.1175
- **Security: any player could block the server** ([GHSA-rjfj-fg43-c4w9](https://github.com/TinyMUSH/TinyMUSH/security/advisories/GHSA-rjfj-fg43-c4w9)), with locks that name each other or with the name of an object.
- A lock can have as many terms as its text can hold, as in TinyMUSH 3. It was refused after about a hundred, and such a lock from an old database was open to everyone.
- A lock follows at most 1000 indirections (`@<object>`), with those of the locks that it names. After that, it fails.
- A name such as `Joe's bag's box` is searched in at most 200 containers.
- In a place with more than 10,000 objects or exits, the oldest ones can be found by their name again.
- `hasflag()` accepts the types in lowercase again, as in TinyMUSH 3: `hasflag(me, player)`.
- An object with many flags shows them all, in `examine`, `flags()` and after its number. They were cut at 63 letters, and at 512 characters.
- `flag_name` refuses a name that another marker has.
- An object that took the number of a destroyed player could get the money of that player.
- The usual commands use about 10% less processor time.

### v4.0.0.1169
- **Security: any player could block the server** ([GHSA-wfjx-35jc-3hxj](https://github.com/TinyMUSH/TinyMUSH/security/advisories/GHSA-wfjx-35jc-3hxj)). `@cron` accepts any number in its times without a delay, and refuses a wrong day of the week.
- `@crondel <object>` works with a name, as its help says. `@crondel <object>/<attribute>` with an unknown attribute no longer removes all the entries of the object.
- After a crash with GDBM, the server takes the `.CRASH` file, as with LMDB. It took it for older than the database, and what was made since the last dump was lost.
- `@logrotate` works when `divert_log` sends two types of events to the same file: the server crashed. Two copies of a log made in the same second are both kept.
- The configuration can have more than 16 files. The server could stop at startup.
- The help describes the flag `COLOR24BIT`.

### v4.0.0.1164
- **Security: a visitor without an account could crash the server** ([GHSA-qqm3-6gx4-gcqc](https://github.com/TinyMUSH/TinyMUSH/security/advisories/GHSA-qqm3-6gx4-gcqc)). It crashed when it refused a login and `down_motd_message` or `full_motd_message` was not set.
- `create` follows `max_players` exactly, like `connect`. It accepted one player too many.
- A player who has the name of a guest, such as `Guest1`, no longer prevents all the guests from connecting. The next number is used.
- `function_access` can remove the same function of a module twice, `site_chars` can be negative, and `output_block_size` is at least 1024. These values crashed or stopped the server.

### v4.0.0.1159
- **Security: any player could block the server** ([GHSA-3jv2-453c-j3wf](https://github.com/TinyMUSH/TinyMUSH/security/advisories/GHSA-3jv2-453c-j3wf)). `@halt/pid` and `@wait/pid` work with a queue entry that is already ready to run: the first one stops it, the second one answers that it is not waiting. A semaphore keeps its count when an entry that it released is halted.
- In a lock that uses the lock of another object, such as `@lock door=@guard`, `%@` is again the object with the first lock, as in TinyMUSH 3. It was the player.
- `@timecheck` counted far too much processor time.
- `attr_cmd_access` with several permissions only applied all of them to one attribute. The others only got the first one.
- `@wait 1.5=<command>` works again, and waits for 1 second. A command that finds the queue full is no longer paid, and no longer counts in the limit of the player. `@kick` used by a queued command no longer makes the next one disappear.
- `modulo()` and `remainder()` were wrong with the smallest integer, -9223372036854775808.
- The functions called in softcode are 10 to 25% faster.

### v4.0.0.1146
- `@list raw_memory` shows the whole names of the source files. They were cut at 15 characters.
- The source files have new names, which start with their group, and the files that mixed several subjects are split. Nothing else changes in the game. A module from another author may no longer load if it calls an internal function of the server: 213 of them are now private to their file.

### v4.0.0.1121
- The server uses about 25% less processor time for the usual functions and commands, and half as much to set attributes: the memory functions no longer fill a whole buffer of 16 KB for each short text.
- A text too long for its buffer was cut without its end, and a later addition could then write past the buffer. No command is known to do it.

### v4.0.0.1118
- On macOS, the server uses the `pcre2` of Homebrew, as its header. Before, it used the older one of the system, where the regular expressions are slower.
- On macOS, a server that crashed while it wrote a line of its log waited 30 seconds, then restarted without its connections. It now restarts at once, and keeps them.

### v4.0.0.1114
- When a database was written by another version of LMDB, the log says it, and what to do. Before, it only said that the file is not an LMDB file, as if it was damaged.

### v4.0.0.1112
- **On macOS, the passwords are as strong as on Linux.** The server now uses `libxcrypt` (`brew install libxcrypt`) instead of the `crypt()` of the system, which only looks at the first 8 characters. The game also goes on while the server checks a password. If your password has more than 8 characters, type only the first 8 once, then choose a new one with `@password`.
- The server builds again on macOS with recent compilers. The Release build could not link its modules.

### v4.0.0.1108
- **The game goes on while the server checks a password.** Each check takes about 50 milliseconds: many wrong passwords slowed down the game for everyone. The addresses take turns, so that one of them cannot delay the others. On macOS, the game still waits.

### v4.0.0.1104
- **Security: a visitor without an account could use all the memory of the server, or fill its disk** ([GHSA-ghjx-658j-qxpv](https://github.com/TinyMUSH/TinyMUSH/security/advisories/GHSA-ghjx-658j-qxpv)). The lines that wait for their turn now only take the memory that they need. The server answers the first 64 Telnet options of a connection, and no longer writes the others in its log.
- A Telnet option that comes in several parts no longer leaves a letter in the next command.

### v4.0.0.1100
- **`round()` gives the same result as in TinyMUSH 3** for the numbers that end with a 5: `round(9.8765,3)` is 9.877, not 9.876.
- `translate()` no longer adds `%xn` before the first color, as in TinyMUSH 3. `@decompile` uses it for the names of objects too.
- The help of `dbconvert` said the opposite of what `-q` does, and listed `-d`, which has no effect.

### v4.0.0.1093
- **Security: many connections could freeze the game when the DNS was slow**, about one second per connection ([GHSA-9997-grvg-3x39](https://github.com/TinyMUSH/TinyMUSH/security/advisories/GHSA-9997-grvg-3x39)). The lookups of host names no longer use a System V message queue, and the game does not wait for them.
- `kill -9` no longer leaves a message queue in the system. To remove those of older versions, stop the server: `ipcs -q -p` lists the queues with the processes that used them, and `ipcrm -q <msqid>` removes one. Other programs can have queues too: check the process number in the server log first.
- **Many players can connect at the same time**, for example after a network failure. Before, only five could wait while the server was busy: the others had to try again, one second later or more.

### v4.0.0.1089
- **A crash while the server writes its log is now recorded**, with the name of the signal and what follows. Before, the log only had `Recursive logging request`.

### v4.0.0.1085
- **`let()` ignores the case of all its names**, as `x()` and `setx()` do. Before, only the first name could have an uppercase letter.
- **Destroying a room no longer writes false `DAMAG` alerts** in the log for its exits and its contents.
- The log gives the right name of the signal that stopped the server. On Linux, `SIGBUS` was called `SIGEMT`.
- A file that reaches the size limit of the system (`ulimit -f`) no longer kills the server at once: it is handled as a full disk.
- `--load-flatfile` names in the log the flatfiles of the modules that are not loaded, and says how to load them.

### v4.0.0.1079
- **The mail and the channels are now saved every few seconds**, as the objects are: see `db_commit_interval`. Before, they were only saved by `@dump`, one hour apart by default, so `kill -9` or a power failure lost them. Their files are only written after a change.

### v4.0.0.1075
- **`dbconvert --file` also exports the mail and the channels**: it writes a flatfile, and those of the modules next to it. It never replaces a file. On the standard output, `dbconvert -g` still only writes the game, and now says so.

### v4.0.0.1072
- **New format of flatfile**, easier to read and to repair: each field, flag, power and attribute has its name, and a checksum finds a damaged file before anything changes. `@dump/flatfile`, `kill -USR2`, `@backup`, `dbconvert` and the files saved at a crash use it. See the [format](docs/Code/FLATFILE_FORMAT.md).
- **The older flatfiles still load**: TinyMUSH 3, older versions of TinyMUSH 4, TinyMUSH 2.2 and TinyMUX. But older servers do not read the new ones: `dbconvert -3 -g` writes the format of TinyMUSH 3.
- Scripts that change a flatfile must replace its last line with `+END`, or convert it with `dbconvert -3` first.

### v4.0.0.1067
- **`--load-flatfile` also restores the mail and the channels.** `@dump/flatfile`, `kill -USR2` and `@backup` now write one more file per module, such as `netmush_mod_mail.FLAT`, next to `netmush.db.FLAT`. Each one has a header with its module, version and date, and a checksum. Keep these files together: a damaged file, or one from another dump, is refused before anything changes. See [INSTALL.md](INSTALL.md#loading-from-flatfile).

### v4.0.0.1063
- **New objects, names of attributes and flags are now saved every few seconds**, together with the attributes: see `db_commit_interval`. Before, they were only saved by `@dump`, one hour apart by default, so `kill -9` or a power failure lost them, and a new attribute could then show the text of a lost one.
- **With LMDB, a server killed during a long series of changes could keep half of a command.** An object that was only half created then crashed the server when `@create`, `@dig` or `@clone` used its number again. Changes are now committed between two commands. An object without attributes no longer crashes the server.
- After a write refused by a full disk, LMDB lost the changes for good. The server now writes them again when there is room, for the objects that are still in memory: the last 64 used.

### v4.0.0.1058
- **A crash could leave a server that never answered again.** This happened when the crash came while the server was using its memory: the restart waited forever. The server now restarts by itself after 30 seconds. After `abort()`, or with `signal_action exit`, it stops instead.
- After `@restart` or a crash, the new server read its list of connections forever when this file was not complete, for example on a full disk, or refused to start when it was empty. It now starts without the old connections.

### v4.0.0.1052
- Dates write the first nine days of a month with a space again, as in TinyMUSH 3: `convsecs()`, `time()`, `starttime()` and the dates of `examine` and of the last connections gave `Jan 01`, and now give `Jan  1`. `extract(time(),3,1)` is `1` again, not `01`.
- `lrand()` with a negative bound gave numbers near 4294967295. TinyMUSH 3 has the same bug.
- The old name of an object stayed in memory each time the object was renamed or destroyed.

### v4.0.0.1047
- **Commands that change many attributes are much faster with LMDB**, the default database: the server waited for the disk after each change. Changes are now written together, at most 5 seconds after the first one, and also by `@dump`, `@restart` and `@shutdown`. A power failure or a `kill -9` can lose the changes of these 5 seconds, but does not damage the database. The new setting `db_commit_interval` changes this delay; with 0, each change is written at once, as before.
- After a restart, the server did not always wait until the last changes were on the disk.
- `@quota/fix` damaged the quota that it had to repair. It now computes the remaining quota from the total, or the total from the remaining quota with `/total`.
- `@cdestroy` answered that there was no memory left, and kept the channel, when no player had a channel alias. `@cwho/all` shows its total again.
- `@decompile` wrote `@set south;s=...` for an exit with aliases, which the server does not accept. It now writes `@set south=...`, as in TinyMUSH 3. `@sweep` also shows only the name.
- A room without description no longer shows "You see nothing special.".
- A player inside an object that they carry hears again what is said there.
- Memory was lost by `look`, by each line written in a mail message, and by `sortby()`, `baseconv()`, `lnum()`, `let()`, `modify()`, `structure()` and `construct()`, mostly when their arguments were wrong.

### v4.0.0.1040
- **Any player could block the server forever with `table()`**, when the separator of the columns left no room for a column.
- **Any player could write or read after the end of a buffer**: with a separator of exactly 128 characters, in all the functions that accept one; with a queued command of the maximum length and no space, when the comsys module is loaded; and with `convsecs()` and a date too far away, which now gives `#-1 INVALID TIME`.
- **`left()`, `mid()`, `before()`, `after()`, `delete()` and `strtrunc()` could add an invisible color code to a text without color.** The text looked right, but was different from itself: `switch(left(abc,1),a,yes,no)` gave `no`, and `strmatch()`, `comp()`, `member()`, `setunion()` or `v()` failed the same way. If your softcode has `stripansi()` only to avoid this, it still works.
- **`div()` rounded its result**: `div(17,3)` gave 6. It now gives 5, as the help says and as TinyMUSH 3 did. Check the softcode written for TinyMUSH 4 that counted on the rounded result.
- **`and()`, `or()`, `xor()`, `not()` and the functions like them took negative numbers as false.** Only 0 is false.
- `reverse()` and `scramble()` cut long texts that had a color, and made some characters bold.
- `secure()`, `escape()` and `esc()` damaged texts with colors.
- `before()` gave an empty text when the text to find was longer than the other one. `stripchars()` needs its third argument no more. `qsub()` gives nothing for an empty name, instead of an error or nothing by chance. `ansipos()` gives `n` outside of the text.
- After a function that does not exist, the rest of the call was shown after the error.
- `pi()`, `e()` and the trigonometry in degrees now use all their digits: `sind(30)` is 0.5.
- **Many functions became slower as the database grew**, because the server read the list of all its blocks of memory to find one. Texts with many colors were very slow too: `iter()` on 2000 words with colors took about one second, and now takes 0.05.

### v4.0.0.1029
- **`max_player_name_length` was ignored.** Names and aliases of players could have 99 characters, because they were compared with `max_command_arguments`. The limit is now the one of this parameter, 22 by default. Players who already have a longer name keep it. To accept longer names, raise the parameter in `netmush.conf`.
- `dbref_flag_sep` lost its value, so that setting it removed the separator.
- `structure_delimiter_string` refused every value.
- `examine` showed only the first 1024 characters of an attribute. The stored text was complete.

### v4.0.0.1022
- **A lock that named a destroyed object was open to everyone.** Now nobody can be or carry this object, and the rest of the lock still counts: `@lock box=key|me` lets you pass when the key is gone. Look for such locks with `examine`, which shows `*GARBAGE*`, and set them again.
- **Passwords were written in the log.** This happened with the default configuration when the command to log in was misspelled, such as `Connect Bob <password>`, and for `connect`, `create`, `@password`, `@newpassword`, `@pcreate` and `@robot` when the log records the commands. They are now replaced by `***`. The logs already written may still contain passwords.
- `set(<object>, <attribute>:_<object2>/<attribute2>)` emptied the attribute when the second one did not exist. It now gives `#-1 NO MATCH`, as `@set` does.

### v4.0.0.1016
- **A player could read the memory of the server with `grid()`**, and so texts of other players. When `gridset()` emptied a cell, its memory was freed but still used: `grid()` then showed what the server had stored there since.
- **`gridmake()` with huge or negative sizes** passed the check of `max_grid_size` and could use all the memory of the computer.
- The functions on grids lost memory each time they were given a list, and when a grid was replaced.

### v4.0.0.1014
- **`@list memory` crashed the server** when a structure made by `structure()` had no default values. Any player can make such a structure, but only a wizard can use `@list memory`.
- `@list memory` counted only the first element of each object stack.

### v4.0.0.1010
- **Any player could crash the server** with an attribute that had the `rmatch` flag and more than 10 wildcards in its `$` pattern.
- **A `*` in a pattern did not match an empty text**, although it did in TinyMUSH 3: `strmatch(ab,a*b)` gave 0, and `$+who*` did not answer to `+who`. This changed every use of patterns: `$` commands, `@listen`, `@switch`, `grab()`, `examine <object>/<pattern>`...
- A pattern with an escaped character after a `*` (`*\*x`) could match a wrong text, and a pattern tried at more than 100 places of a long text did not match.

### v4.0.0.1008
- **A command made by `@addcommand` whose softcode deletes this same command crashed the server.** The game then restarted with the last saved database. Only #1 can write such a softcode, but any player who typed the command triggered the crash.
- When an attribute of an `@addcommand` was removed, or its object destroyed, the other attributes of the same command were no longer run. They all are now, as `help @addcommand` says.
- A command made by `@addcommand` lost memory each time a UseLock refused a player.

### v4.0.0.1004
- A search with a u-function (`@search ueval=...`, `search(uthing=...)`) lost up to 16 KB each time it was refused, because the player had no right to search or not enough money.

### v4.0.0.1000
- **`examine_public_attrs no` now works: check your `compat.conf`.** This setting never had any effect, and `compat.conf`, which most games load, set it to `no`. With `no`, `examine` only shows the owner of an object that the player does not control; `examine/brief` and `examine/full` show the rest. The file now says `yes`, which is what games did until now. An upgrade keeps your own files: **to keep the current behavior, write `examine_public_attrs yes` in your `compat.conf`.**
- **A long lock could be accepted, then let everyone pass.** `@lock` answered `Locked.`, but the text it stored was too complex, or cut at 16 KB, and could not be read again. Such a key is now refused, and the old lock stays. If you have locks with about a hundred names, check them with `examine`: a lock that is shown as text such as `(#12)|(#12)` instead of names is open.
- Between two exits of the same name, the one whose lock refuses the player could be chosen. The lock of the first exit found was not checked.
- Each lock with several parts lost memory each time it was used, and each `get` or move by an exit lost 16 KB.
- `examine` showed twice the description of an object that you can examine but do not control, the second time with the flags of the attribute.

### v4.0.0.995
- `%:`, the object ID of the enactor, only gave `:1798304421` instead of `#2:1798304421`: the number of the object was lost in 4.0. It is again the same as `objid(%#)`. **If a softcode uses `%#%:` to work around this, replace it with `%:`.**
- `%x/<color>`, which only changes the background, showed its code as text. It works again as `help ansi4` says.
- With `ansi_colors no`, the codes such as `%x<red>` showed a part of their text. They are now skipped, as `%xr` is.

### v4.0.0.991
- **A backup that failed was announced as finished.** When the command that makes the archive failed or did not exist, there was no archive and no message, and the flatfiles were removed. `@backup` and the log now say it, and the flatfiles stay in the backup directory. Check that your backups are there.
- When the disk was full, a file could be copied in part, then its original removed: the flatfiles of a backup, and at startup the old database or the file saved after a crash. The original is now kept.
- A backup asked by a signal (SIGINT) wrote the last changes to the database from another process, at the same time as the server. They are now written before.

### v4.0.0.987
- **Security: the server could read freed memory** when a softcode run by a message, such as a `@filter`, changed the `@forwardlist` that was sending this message. Any player could write such objects. All versions of 4.0 are affected.
- Each message matched by a `@listen` with the `regexp` option lost 16 KB of memory for each empty part of the match.
- Pueblo clients received texts without HTML escapes, and HTML as text. The test of `have_pueblo` was reversed since Pueblo became a configuration parameter, in 2014.

### v4.0.0.985
- **The exits of a zone could not be used.** `help goto` says that the server looks for an exit in the room, then in the master room, then in the zone, but it looked at the zone of the player instead of the zone of the room. If the zone of a room is another room, its exits now work from there, by their name, and with `goto` when `move_match_more` is enabled. Check the exits of these rooms before you upgrade: they start to work.

### v4.0.0.980
- **Security: a player could run functions as an object that used `think` with their text**, for example `$note *:think %0`. In the queue, `think` evaluated its text twice, so that the text of the player was run with the powers of the object. It now evaluates it once, as when it is typed. All older versions are affected. TinyMUSH 3.3 has the same code, but we did not test it. If you cannot upgrade, use `@pemit me=` instead of `think` with a text that comes from players. Check the softcode that has more `\`, `%` or `escape()` than needed because of this.

### v4.0.0.978
- **Each command of a list lost 16 KB of memory**, except the last one: `think a;think b;think c` lost 32 KB each time. The server grew and became slower with time, and any player could fill its memory. The commands before a pipe, and those of a halted object, had the same problem.
- `%m`, the current command, could read freed memory after a command of the queue, or after commands inside another one. It is now empty in the first case, and the command that contains the others in the second.

### v4.0.0.976
- **A damaged lock in the channel file stopped the server at startup**, or was written after the end of a buffer when it was too long. The channel is now loaded without its locks, which gives no permission, a message in the log names it, and the file is kept as `netmush_mod_comsys.db.damaged.<time>`. Set the locks again with `@channel/lock`.
- The lock of a channel could crash the server when it named an object that does not exist, after `$` or `@`, or when `@clist/full` showed it.
- Each check of a lock with `@` lost a little memory.

### v4.0.0.972
- **A flatfile with a wrong number could crash the server or `dbconvert`**, which then left a partial database, or lose data without a message. `--load-flatfile` and `dbconvert` now refuse the file, and say which number of object or attribute is invalid.
- When the next attribute number of a flatfile (`+N`) was too low, attributes were lost, or a new one could get the number of another. It is now corrected. A wrong number of objects (`+S`) is ignored.
- A damaged lock in a flatfile, or a TinyMUX zone that does not exist, crashed the conversion. The file with the damaged lock is now refused.

### v4.0.0.970
- **`nofx()` and `sandbox()` did not stop every function.** With the limit `d`, `set()` and `tel()` still changed the database. With the limit `o`, `cemit()` still sent its text to the channel. They now answer `#-1 PERMISSION DENIED`. Check the softcode that uses these functions under these limits.

### v4.0.0.966
- **`ucall()` and `sandbox()` could change the registers of the caller**, even with `@_` or `@_!` as list of registers to restore. It happened when the called code changed as many registers as the caller did before. `localize()` and `ulocal()` were affected too when the code they run used `ucall()` or `sandbox()`.
- When the attribute to call did not exist or was not visible, the caller lost its registers, and the restrictions of `sandbox()` stayed until the end of the command.
- `sandbox()` did not run a `#lambda/`: it returned its text.
- Each call with a list of registers lost a little memory.

### v4.0.0.964
- **`align()` and `lalign()` shifted the columns** when a text ended with `%r`: the next line of its column was too short. Check the softcode that works around it, for example with extra spaces.
- A column without text, or that ended with `%r`, was not merged with the column on its right (`'`), and made the column on its left (`` ` ``) too wide by one separator.
- An empty line in a column started with a space instead of the fill character.
- Spaces at the start of a line made it too long when there were more of them than the width of the column. Those at the end of a text could add an empty line.
- A width of 16384 or more is refused with `#-1 INVALID COLUMN WIDTH`. The error for a wrong width such as `5x` starts with `#-1`, not `#1`.

### v4.0.0.959
- **The recovery tool for GDBM recovered nothing**: `recover` and `netmush --recover` answered `Recovery complete: 0 records` and created an empty database. They only knew the marks written by the modified GDBM of TinyMUSH 3. They now use the recovery of the GDBM library, on a copy, and end with an error if there is nothing to recover. The output file must not exist.
- After a write error, the server advises to try `recover` before the last backup.

### v4.0.0.957
- **The log of a running game was lost** when `netmush` was started a second time in the same directory. The second server refused to start, but moved the log of the first one, which went on in a deleted file.
- A server that refused to start because of its settings left a temporary log, `netmush.XXXXXX`, in the directory. These old files can be deleted when the server is stopped.
- **After a write error of GDBM**, such as a full disk, the server only said that it could not load its database. It now explains how to restore the last backup. The old advice named scripts that no longer exist, and was never shown. LMDB, the default, is not affected.

### v4.0.0.949
- **Colors and effects were lost in attributes**, when a text with raw ANSI codes was stored: an underlined, hilited, flashing or inverse text became normal, and the 256 and 24-bit colors became one of the 16 basic colors. They are now stored as `%xu` or `%x<#ff8700>`. The basic colors are stored as letters: `%xr` instead of `%x<red>`.
- `translate()` lost the bright, 256 and 24-bit colors.
- `ansipos()` follows its help: `frB` instead of `#800000/#000080`, and `%xr` instead of `<red>`. Check the softcode that uses the old answers.
- With 16 or 256 colors, the end of a color or effect was not sent to the client (`%xH`, `%xU`), and a color that came with a return to normal was lost.

### v4.0.0.946
- **Security: any player could crash the server, and write outside of its buffers.** Three separate problems:
  - `@doing` with more than 511 characters, since v4.0.0.530.
  - A number with too many decimals, such as `round(1,900000000)`, or a long list of numbers in `vadd()`, `vsub()`, `vmul()` or `vunit()`, in all versions of 4.0.
  - `@program` with a text that is not in the form object/attribute, in all versions of 4.0. The result depended on the content of the memory.
- A line that is too long in `WHO` was joined to the next one.

### v4.0.0.940
- **Security: anyone who can connect could crash the server**, without an account. The number of a 256-color sequence was not checked: one line sent to the login screen was enough. All versions since v4.0.0.530 are affected. There is no safe setting: upgrade.

### v4.0.0.938
- **Very long attributes lost their last characters**, a dozen at most: an attribute above about 16,370 characters was cut when it had a flag or another owner. The characters already lost do not come back.
- **The help files were not loaded** when the full path of one of them was longer than 64 characters. The limit is now 512.
- `alias` with a name that is already used answered "Set." and changed nothing. It now says that the command exists, also in the log at startup. `compat.conf` had such a line: `@unloc` was meant to be `@uunloc`. An installed `compat.conf` is not changed by an upgrade: correct that line by hand if you want the alias.
- `attr_access` with an attribute created by a player answered "Set." and changed nothing. It is now refused, as the help says: use `attr_type` or `@attribute/access`.
- `@list textfiles` read freed memory. Only wizards can use it.
- `@list` showed wrong values: the quota of a thing in `costs`, the maximum memory in `process`, and one R too many in `default_flags`.

### v4.0.0.931
- **`lnum()` lost its last number** since January 2021, up to 98: `lnum(3)` gave `0 1 ` instead of `0 1 2`, and `lnum(3,7)` stopped at 6. Check the softcode that works around it, for example with `lnum(add(<count>,1))`.
- **`@attribute/rename` could crash the server**, and the renamed attribute could not be found any more. Only God can use this command.
- `@fixdb/owner` with a name that does not exist gave the object to #-1. `@fixdb` now changes nothing when it does not find the value. For contents, exits, location and next, `#-1` still clears the pointer.
- An object number that is too large designated another object: `#4294967297` was #1.
- A player who controls an object through two nested zones or more could be refused once, after many refusals on other objects.

### v4.0.0.924
- **`@search` could cut a line** in a long answer: the end of an object's line was missing, once for each 16 KB of text. The totals were right.
- `@search type=thing,8,4` listed the objects from #4 to #8. A search that starts after its end now finds nothing, as `@find` does. The same applies to `search()` and `@mark`.
- `@search "` read past the end of its text.

### v4.0.0.913
- **`home` was refused as a destination** since December 2025: `@link exit=home`, `@link room=home` and `@open exit=home` answered "That's not a valid object." The old links to home still worked.
- A room with its dropto set to home wrote a false "BUG" line in the log for each object dropped there.
- **`@charges` and `@runout` did not follow the help** since December 2025. An object without charges left still ran its action, and `@runout` replaced the action of an object that has no `@charges`.
- Each action attribute that an object did not have still queued an empty command. A player who moved or dropped something paid the deposit of these commands, about one second before it was returned.

### v4.0.0.910
- **`log suspect_commands` recorded the commands of all the players**, and not only of those set SUSPECT. `log all_commands` recorded nothing. Each one now does what the help says.
- If you used `log suspect_commands`, the old log files contain the commands of everybody, including the passwords typed with `@password`. Delete those that you do not need.

### v4.0.0.901
- **Long attributes were cut to about 500 characters** when they had a flag, or another owner than their object: after `@set me/NOTE=no_command`, `@lock me/NOTE` or `&NOTE player=text` by a wizard, for example. The text that was cut before the upgrade cannot be recovered, except from a backup.
- **Security**: `@edit`, `@clone` and `@mvattr` used the text of an attribute after its memory was freed. `@edit` showed a wrong text, the second copy made by `@mvattr me=a,b,c` was wrong, and a player who can build could corrupt the memory of the server with `@clone`.
- The server lost a little memory each time an attribute was set.

### v4.0.0.897
- **Security**: the server stopped when it read, from a file, a lock on an attribute whose name starts with `_`, such as `@lock box=_KEY:gold`. Any player could so make the flatfile of a game impossible to load, and the owner of a channel could prevent the server from starting again. The files that were already written can now be read.
- With a channel file truncated inside its first alias, the server did not start.
- Conversion of a TinyMUSH 2.2 flatfile: an object with the STAFF flag lost the other flags of the same group.

### v4.0.0.888
- **Security**: after a player put back the last color that they had changed with `@colormap`, the server went on using freed memory. This could corrupt other data, or stop the server.

### v4.0.0.877
- **Each installation replaced `netmush.conf`, `alias.conf` and `compat.conf` with the default ones, without a backup**, although INSTALL.md says the opposite. An upgrade could so remove the `forbid_site` rules and the other settings of a game. These files are now kept, and all the `.conf` files are copied to `backups/upgrade-<timestamp>/`.
- With another installation directory, `recover` and `dbconvert` were links to a missing file. The installation failed if its path had a space.

### v4.0.0.875
- `permit_site` and `trust_site` had no effect: a `forbid_site` for everyone also refused the permitted sites. As the help says, the first line that matches now decides. `guest_site` still applies in addition to the others, unless a `permit_site` that matches comes before it.
- **Check the order of these lines in `netmush.conf` before you upgrade.** A `permit_site` or `register_site` placed before a `forbid_site` for the same addresses now lets them in. The same goes for a `trust_site` before a `suspect_site`.
- A site rule whose address goes beyond its mask, such as `forbid_site 10.1.2.3/8`, never matched any site. As the help says, the mask now also applies to the address of the rule: this one covers the whole network 10.0.0.0. A warning in the log, or to the wizard who adds the rule, says so. **Check these rules too before you upgrade**, above all `permit_site` and `trust_site`.

### v4.0.0.863
- `@program` showed its prompt, but never ran the program when the player answered.

### v4.0.0.861
- **Security**: about 1000 simultaneous connections, even without an account, froze the server. A limit of 1024 open files did not prevent it. The server now stops accepting connections before this limit.
- A connection whose host name was already known could receive the host name of another player.

### v4.0.0.859
- A new server that crashed or was killed before its first database dump could not start again, because its database was still empty. The new database is now saved during the first start.

### v4.0.0.857 (December 25, 2026)
- After a crash, the old process could go on after the new one had started. It used freed memory, and could write to the same database. It now stops at once.
- When its port is already in use, the server stops with an error status, before it opens the database. It used to report a success.
- The backup examples of INSTALL.md are corrected: the cron one did not work, and the `@daily` one stopped the server.

### v4.0.0.853 (December 25, 2026)
- **Security**: a connected player could crash the server with `floordiv()`, `modulo()` or `remainder()` of the smallest integer by -1, or with `@malias/add` and the number of an object that does not exist.
- **Security**: `@wipe` erased locked attributes, and attributes reserved for wizards, on the objects that a player controls.
- `@mail/reply` and `@mail/replyall` failed, or sent the reply to the wrong player.
- After `@mail/retract` of the only message of a mailbox, new messages to this player were lost until a restart.
- A new player who received the number of a destroyed player also received the mail of the other folders, the sent messages and the mail aliases.
- `@mail/folder` used freed memory, and could confuse the names of two folders.
- The server did not start, and used all the memory, when `netmush_mod_comsys.db` was truncated. It also crashed on mail or channel files that name missing players, or on a mail file that it did not recognize. It now loads what it can read, and keeps a copy of the damaged file as `<file>.damaged.<time>`.
- The files of the modules are now replaced only once the new file is complete, so an interrupted dump does not truncate them.
- `@cwho` still listed players who had disconnected.
- `dbconvert` ignored the flatfile to import, created an empty database and reported a success. The export of a database that does not exist did the same. Both now work or stop with an error.
- A truncated flatfile made `dbconvert` and `--load-flatfile` loop forever if its last line was present.

### v4.0.0.848 (December 25, 2026)
- **Security**: a connected player could crash the server, display memory addresses and possibly run code, with a channel message that contains `printf()` conversions such as `%n`. Affects all versions of 4.0 before v4.0.0.848, and 3.3 since v3.3.0.5. See [GHSA-r45g-c9h6-6jf8](https://github.com/TinyMUSH/TinyMUSH/security/advisories/GHSA-r45g-c9h6-6jf8).

### v4.0.0.843 (December 25, 2026)
- The server could hang when it was stopped with SIGTERM or restarted with SIGUSR1.
- The message queue of the DNS resolver remained after SIGTERM, a restart or a crash, and other users of the machine could access it.
- `url_escape()` wrote `%02X` instead of the code of the character.
- `@list raw_memory` displayed a wrong total above 1 MB.

### v4.0.0.838 (December 25, 2026)
- **Security**, [GHSA-2c5q-mhcr-f5c6](https://github.com/TinyMUSH/TinyMUSH/security/advisories/GHSA-2c5q-mhcr-f5c6): a connected player could crash the server with an unterminated color sequence. Affects v4.0.0.530 and v4.0.0.832.

### v4.0.0.832 (December 25, 2026)
- **Security**, [GHSA-m28h-mcgm-9p65](https://github.com/TinyMUSH/TinyMUSH/security/advisories/GHSA-m28h-mcgm-9p65), affects v4.0.0.530:
  - Anyone could freeze the server with an invalid escape sequence, without an account.
  - The stored password hash was accepted as the password.
  - Every password used the same salt.
- `queue_write()` measured the free space from the wrong address, which caused 100% CPU and runaway memory use ([#90](https://github.com/TinyMUSH/TinyMUSH/issues/90)).
- Connections and strings were used after they were freed, for example after `QUIT` or `@boot`.
- `--load-flatfile` was ignored without an existing database, lost later changes, and destroyed the database when the file was invalid.
- `@ps` crashed the server ([#70](https://github.com/TinyMUSH/TinyMUSH/issues/70)).
- Exit names were displayed incorrectly in transparent rooms ([#85](https://github.com/TinyMUSH/TinyMUSH/issues/85)).
- Colors were wrong for players with different color settings ([#64](https://github.com/TinyMUSH/TinyMUSH/issues/64), [#65](https://github.com/TinyMUSH/TinyMUSH/issues/65)).
- Flatfiles lost custom attributes ([#32](https://github.com/TinyMUSH/TinyMUSH/issues/32)) and escaped quotes twice ([#33](https://github.com/TinyMUSH/TinyMUSH/issues/33)).
- `%=` substitutions were still parsed incorrectly in some cases, and some opening parentheses disappeared.
- Compilation failed with GCC 15.

## Fixed Before v4.0.0.530

The source files have the names that they had then.

### Before v4.0.0.832

Fixes of December 2025.

- **`@shutdown` without a database dump**: `@shutdown` stopped the server without saving the last changes.
- **Empty config lines cause parser error**: Server now correctly skips empty lines in configuration files, preventing "Config directive not found" errors that could prevent startup.
- **KILL/CRASH flatfiles reused incorrectly**: KILL and CRASH flatfiles are now renamed with timestamps to prevent accidental reuse of old crash dumps as recovery sources.
- **Telnet line endings missing carriage return**: Fixed network output to use proper `\r\n` line endings instead of bare `\n`, improving compatibility with telnet clients.
- **ANSI color parsing loses characters**: Fixed character loss during ANSI color code parsing, ensuring all text is preserved when using color codes.
- **ANSI color sequences lack reset**: ANSI color output now always terminates with proper reset sequences (`\033[0m`), preventing color bleed to subsequent output.
- **ANSI truecolor support incomplete**: Complete truecolor (24-bit RGB) support now integrated with proper sequence generation and ansipos() compatibility.
- **RGB color mapping incorrect**: Fixed white color mapping: `(192,192,192)` now correctly maps to X11 color 7 instead of bright green, `(255,255,255)` now maps to 15 as expected.
- **Xterm 256 color rendering broken**: Xterm 256-color palette rendering now works correctly for both standard and truecolor modes.
- **Bright ANSI color codes inverted**: `%xh` (bright/high intensity) flag now correctly activates bright variants (codes 90-97) instead of producing dark codes with bold attribute.
- **Boolean expression parenthesis parsing fails**: Fixed parsing bug affecting parenthesized boolean expressions in lock evaluation.
- **Numeric attribute locks not evaluated internally**: Numeric attribute locks now correctly evaluated when check is internal, fixing permission evaluation issues.
- **Attribute %= substitution parsing broken**: Fixed parsing of `%=` substitution parameters in attributes and softcode.
- **@trigger/now always executes action**: Fixed `@trigger/now` to respect conditions instead of always executing the action attribute unconditionally.
- **Attributes lost on server dump**: Added `al_store()` before all database dumps to persist in-memory attribute lists, preventing loss of attribute changes.
- **Stack-safe writes in `fun_write()`**: Prevented stack buffer overflow when writing to untracked (stack) buffers, which previously could abort the server during `fun_write()` execution.
- **`sandbox()` SIGSEGV**: Out-of-bounds access to `fargs[5]` with too few args and null `preserve` dereference when no registers were saved.
- **List operations crash**: Crash in list ops corrected; regression suite added to prevent recurrence.

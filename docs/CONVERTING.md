# Converting an Old Database

This page is for games that run TinyMUX, PennMUSH, RhostMUSH or TinyMUSH 2.2. [The installer](../INSTALL.md#the-installer) does this conversion for you. This page says how to do it by hand, and what changes in the softcode. For a game that already runs TinyMUSH 3 or 4, export a flatfile and [load it](../INSTALL.md#loading-from-flatfile): no conversion is needed.

- [TinyMUX 2, PennMUSH and RhostMUSH](#tinymux-2-pennmush-and-rhostmush)
- [Leaving TinyMUSH 4](#leaving-tinymush-4)
- [Reference of the Two Programs](#reference-of-the-two-programs)
- [TinyMUX 1.x and TinyMUSH 2.2](#tinymux-1x-and-tinymush-22)
- [Differences with TinyMUX 1.x](#differences-with-tinymux-1x)
- [Differences with TinyMUSH 2.2](#differences-with-tinymush-22)

## TinyMUX 2, PennMUSH and RhostMUSH

`scripts/import_flatfile.py` converts the database, the channels and the mail. It needs Python 3.8 or newer, and only reads the old files.

It was tried with files of TinyMUX 2.14 and PennMUSH 1.8.8. It also knows the older formats of TinyMUX 2, tried with files made for the tests, and those of PennMUSH since 1.7.7. If you have an older PennMUSH, load your database once with a recent one, which writes it again. For RhostMUSH, it was tried with the two small games that come with the sources of its version 4.

The server does not read these files itself: it refuses them, and leaves the current database untouched.

1. Get the files of the old game, while it is stopped:

   | Server | Database | Channels | Mail |
   |---|---|---|---|
   | TinyMUX | In `game/data`: `./db_unload netmux game.flat -C comsys.db -m mail.db` writes the three files | `comsys.db` | `mail.db` |
   | PennMUSH | `game/data/outdb.gz` | `game/data/chatdb.gz` | `game/data/maildb.gz` |
   | RhostMUSH | `@dump/flat` in the game writes `game/data/netrhost.db.flat` | They are softcode, in the database | Not converted |

2. [Install](../INSTALL.md) TinyMUSH 4. In the `game` directory, convert. The channels and the mail are optional:

   ```bash
   mkdir import
   python3 scripts/import_flatfile.py game.flat import/new.flat --channels comsys.db --mail mail.db
   ```

   **Read what it says**, and keep it: it lists what has no equivalent, with the objects.

3. If you converted old mail, [change the configuration first](#old-mail-is-deleted): the server deletes the messages older than 14 days. Then load the result. The channels and the mail come with it:

   ```bash
   ./netmush --load-flatfile import/new.flat
   ```

4. Correct what the program listed, compare your old configuration with `configs/netmush.conf`, and try the softcode before you open the game. Then delete the converted files: they have the passwords.

### Old Mail Is Deleted

The server deletes the mail older than 14 days each time it starts. The mail of an old game would disappear at the first start. To keep it, put this line in `configs/netmush.conf` **before you load the game**:

```
mail_expiration -1
```

The messages that a player marked as safe always stay. The program tells how many messages are too old. You can put another number of days later, when the players have read their mail.

### What Is Converted

- Objects, with their places, owners, parents, zones, money and dates.
- Attributes, with their owners and flags, and the trees of PennMUSH (`` DATA`NAME ``). They stay private or visible as they were.
- Colors that are in the texts, also in 24 bits.
- Flags and powers that exist here. An object without `NO_COMMAND` gets `COMMANDS`, which has the opposite meaning. `TRUST` of PennMUSH becomes `INHERIT`, and `MONITOR` of a player also gives `WATCHER`.
- Locks. Those of PennMUSH that have no equivalent, such as `FLAG^WIZARD`, become a small softcode in an attribute `IMPORT_LOCK_1` of the object. Those that cannot be translated are closed.
- Zones: the enter lock (TinyMUX) or the zone lock (PennMUSH) becomes the ControlLock of the zone, and its objects get `CONTROL_OK`.
- Quotas: the same for each type of object. `@quota/fix` then counts the objects.
- **Passwords**: the players keep theirs. The server replaces the old hash by one of ours when they connect. The exceptions are listed.
- Ranks and zones of RhostMUSH:
  - Immortals and royalty become `WIZARD`. Councilors become `ROYALTY`, which sees everything but controls nothing. Architects become `STAFF`, with the power to build.
  - A power had a level: here, an object has the power or not. Those that had a low level are listed.
  - The players who could not connect (`NOCONNECT`) have no password that works: use `@newpassword` to open them.
  - An object keeps only the first of its zones. The objects that `@recover` could bring back are not imported.
- Channels, with their members, titles, rights and locks, and the mail with its lists of players. PennMUSH has no aliases for the channels: each player gets the first letters of the name.

### What You Must Check

- **The softcode is not translated**, except `%c`, the color of TinyMUX and RhostMUSH, which becomes `%x`. The colors with a number of RhostMUSH, such as `%x0xC7`, become `%x<199>`. The color of the background, `%X<navy>` there, becomes `%x/<navy>`. Many functions have the same name and the same meaning. `help PennMUSH`, and [the choices](Code/DESIGN.md#functions-and-commands-of-tinymux-and-pennmush) between the servers, tell the differences.
- Attributes with the name of one of ours, or with a name of more than 31 characters, get another one. Correct the softcode that uses them.
- Attributes that do something in the old server only, such as `SAYSTRING`, are kept as ordinary attributes.
- A player without a password: anybody can connect to it. The new #1 of PennMUSH has none.
- The mail of RhostMUSH, and its flags, locks and powers that have no equivalent: the program lists the objects that had them. Look at `NOEXAMINE`, `NOMODIFY`, `NOPOSSESS` and the "depowers" first, because they protected something.
- The configuration, the text files, the aliases of commands, the functions of `@function` made by hand, and the bulletin boards in softcode are not in these files.

## Leaving TinyMUSH 4

`scripts/export_flatfile.py` does the opposite: it converts a game of TinyMUSH 4 for TinyMUX, PennMUSH or RhostMUSH. It needs Python 3.8 or newer, and only reads your files.

A small game was converted, loaded and tried with TinyMUX 2.14, PennMUSH 1.8.8 and RhostMUSH 4. Try yours on a copy first.

1. In the game, as #1, `@dump/flatfile` writes the database and the files of the modules in `backups`.

2. In the `game` directory, convert, with `tinymux`, `pennmush` or `rhostmush`. The channels and the mail are optional, and not possible for RhostMUSH:

   ```bash
   mkdir export
   python3 scripts/export_flatfile.py pennmush backups/netmush.db.FLAT export/new.flat \
       --channels backups/netmush_mod_comsys.FLAT --mail backups/netmush_mod_mail.FLAT
   ```

   If your configuration has `c_is_command no`, add `--c-is-color`. **Read what the program says**, and keep it.

3. Load the result, with the new server stopped:

   | Server | What to do |
   |---|---|
   | TinyMUX | In `game`: `data/db_load -f netmux new.flat -C comsys.db -m mail.db`, with the paths of the three files. `-f` replaces the game that is there |
   | PennMUSH | Compress the files with `gzip`, and copy them as `game/data/indb.gz`, `chatdb.gz` and `maildb.gz` |
   | RhostMUSH | In `game`: `./db_load data/netrhost.gdbm new.flat data/netrhost.db`. It refuses to replace a game that is there |

4. Correct what the program listed, and set the configuration of the new server: the numbers of the first room and of the master room are those of your old configuration. Then delete the converted files: they have the passwords.

What to know:

- **Passwords**: TinyMUX can check ours, if its system has the same methods in `crypt()`, as Linux does. PennMUSH can only check those that came from it or from TinyMUX, and RhostMUSH those of the method `$6$`. The other players get a new password, in `export/new.flat.passwords`: give them to the players, then delete this file.
- **Zones**: these servers do not have `CONTROL_OK`. Who passes the ControlLock of a zone controls all its objects, and the program lists those that were protected. A zone without a ControlLock gets one for its owner with PennMUSH and RhostMUSH, where it would be open to all.
- **Locks and flags** without equivalent are removed, and listed. A lock that cannot be read is closed.
- **`ROYALTY`** becomes powers with RhostMUSH, because its councilors also control the objects of others.
- **The softcode is not translated**, except the colors and the last command. PennMUSH has no `%x`: a colored word becomes `ansi()`, and the program lists the attributes where this was not possible.
- **Sizes**: a text has at most 8191 bytes with PennMUSH: the longer ones are cut, and listed. RhostMUSH has 4000 bytes, or more if it was built with larger buffers (16384 with `make default`): the program tells which size you need.
- PennMUSH only has the characters of Latin-1. RhostMUSH writes the others as `%<u00e9>`, and its names are in ASCII.
- The bulletin board, the history of the channels, and what the other modules keep, such as the space engine, are not converted.

## Reference of the Two Programs

Both are in the directory `scripts` of the game. They need Python 3.8 or newer, without other modules, and `export_flatfile.py` needs `import_flatfile.py` beside it. `--help` gives the options, the files and examples.

### import_flatfile.py

```
python3 scripts/import_flatfile.py [--channels FILE] [--mail FILE] [--tinymux1] old new
```

| Argument | Meaning |
|---|---|
| `old` | Database of the old game. The program finds which server wrote it, and can read it compressed with `gzip` |
| `new` | Flatfile to write |
| `--channels FILE` | Also convert the channels: `comsys.db` of TinyMUX, or `chatdb.gz` of PennMUSH |
| `--mail FILE` | Also convert the mail: `mail.db` of TinyMUX, or `maildb.gz` of PennMUSH |
| `--tinymux1` | The game is from TinyMUX 1.x: also rename [the functions that changed](#tinymux-1x-and-tinymush-22) |

The channels are written in `netmush_mod_comsys.FLAT` and the mail in `netmush_mod_mail.FLAT`, in the directory of `new`. Keep these names: `--load-flatfile` looks for them there. Use an empty directory for each conversion.

| Old game | Formats |
|---|---|
| TinyMUX 2 | Versions 1 to 5 of its database, 1 to 5 of its channels, 5 and 6 of its mail |
| TinyMUX 1.x | Its database, with `--tinymux1`, the versions 1 to 3 of its channels, and all those of its mail |
| PennMUSH | Since 1.7.7 |
| RhostMUSH | Versions 3 and 4 |
| TinyMUSH 2 | The files that start with `+V` |

### export_flatfile.py

```
python3 scripts/export_flatfile.py [--channels FILE] [--mail FILE] [--c-is-color] {tinymux,pennmush,rhostmush} old new
```

| Argument | Meaning |
|---|---|
| `tinymux`, `pennmush`, `rhostmush` | Server that will load the result |
| `old` | Flatfile of the game, such as `backups/netmush.db.FLAT` |
| `new` | Database to write |
| `--channels FILE` | Also convert the channels: `netmush_mod_comsys.FLAT`. Not for RhostMUSH |
| `--mail FILE` | Also convert the mail: `netmush_mod_mail.FLAT`. Not for RhostMUSH |
| `--c-is-color` | In this game, `%c` is a color, and not the last command: its configuration has `c_is_command no` |

| Server | Channels | Mail |
|---|---|---|
| TinyMUX | `comsys.db` | `mail.db` |
| PennMUSH | `chatdb` | `maildb` |

These files are also in the directory of `new`. `new.passwords`, after the name of `new`, has the new passwords of the players whose old one cannot be checked by the other server.

### What They Print

- `Converted:` the number of rooms, things, exits and players. Compare them with those of the old game.
- `Written:` the files.
- `To check:` what has no equivalent, or was changed, with the first eight objects of each case, then their number. **Keep this list**: it is not written in a file. To do it yourself, add `| tee report.txt` to the command.
- `Cannot import:` or `Cannot export:` why nothing was written: an old file that is damaged or not known, or a new one that already exists.

The exit status is 0 if the game was converted, 1 if it cannot be, and 2 if the command is wrong. Only the account that runs the program can read the new files, because they have the passwords: use the account of the game.

## TinyMUX 1.x and TinyMUSH 2.2

`scripts/import_flatfile.py` also converts these games. It was tried with files made for the tests, not with a real game of that time: look at the result with care. Since v4.0.0.1613, the server does not read these files itself.

1. With the old server, export the database to a flatfile, for example with its `db_unload` script. Keep a copy of the whole old game.

2. [Install](../INSTALL.md) TinyMUSH 4. Compare your old configuration file with `game/configs/netmush.conf`, and copy the values that you want to keep. The names of the files and directories changed: leave the new ones as they are.

3. In the `game` directory, convert. For TinyMUX 1.x, `--tinymux1` is necessary, because its files can look like those of TinyMUX 2:

   ```bash
   mkdir import
   python3 scripts/import_flatfile.py old.flat import/new.flat --tinymux1 --channels comsys.db --mail mail.db
   ```

   For TinyMUSH 2.2:

   ```bash
   python3 scripts/import_flatfile.py old.flat import/new.flat
   ```

   **Read what it says**, and keep it. If you have old mail, [change the configuration first](#old-mail-is-deleted).

4. Load the result. The channels and the mail come with it:

   ```bash
   ./netmush --load-flatfile import/new.flat
   ```

5. Check a few objects, passwords, locks and channels before you open the game. Old passwords longer than 8 characters need [a special step](../KNOWN_BUGS.md). Then delete the converted files: they have the passwords.

These functions do something else now. The program gives their new name in the softcode:

| Old name | New name | Where |
|---|---|---|
| `iter()` | `parse()` | Both |
| `list()` | `loop()` | Both |
| `hasattr()` | `hasattrp()` | TinyMUSH 2.2 |
| `ifelse()` | `nonzero()` | TinyMUX 1.x |
| `pmatch()` | `pfind()` | TinyMUX 1.x |

It also changes `%c`, the color of TinyMUX, to `%x`. It leaves the escaped ones, such as `%%c`, and the names that only end like a function, such as `setlist()`. A name with a `(` in an ordinary text can be changed too: search for the new names in your descriptions.

## Differences with TinyMUX 1.x

### Parameters for Compatibility

You will want the following parameters in your conf file, for maximum
TinyMUX compatibility:

    global_aconn_uselocks no
    lattr_default_oldstyle no
    addcommands_match_blindly yes
    addcommands_obey_stop no
    helpfile +help plushelp
    helpfile wiznews wiznews
    access wiznews wizard

Also, the default netmush.conf file has 'raw_helpfile news news' in
it. If you want the old MUX behavior of 'news', where percent-substitutions
and ANSI are evaluated in the news file, you will need to change that
line to 'helpfile news news' instead.

Note that unless you explicitly need the legacy behavior of @addcommand'd
commands (you want no Huh? message generated if an @addcommand is missed,
and you match multiple @addcommands at once), you should probably set
the last parameters to the opposite of their MUX-compatibility defaults.

### Changed Behavior

The following are important changes in behavior between MUX and 3.0:

- MUX used '%c' for ANSI color. 3.0 uses '%x' for ANSI color ('%c' is
  the last-command substitution, as it is in PennMUSH and TinyMUSH 2.2.)

- MUX ifelse() conditioned on a non-zero result. 3.0 ifelse() conditions
  on a boolean-true result. To get the old behavior, use nonzero().

- pmatch() now works as documented (i.e., identical to its PennMUSH
  predecessor). To get the old behavior, use pfind().

- Objects are now checked for commands if they are set COMMANDS (instead
  of not being checked for commands if they are set NO_COMMAND).

- ZMOs are now controlled by their ControlLock, not their EnterLock.
  Only objects that are set CONTROL_OK may be controlled according to
  their zone's ControlLock.

- The COMPRESS flag has been eliminated. It was unused in MUX, though
  you could manually set it on objects.

- The WATCHER flag is now used to watch logins, rather than MONITOR.
  The power to do this is now called Watch_Logins, and it allows
  you to set WATCHER on objects that you own (rather than on objects
  that you control).

- There is no longer a /dbref switch for @decompile; just use
  '@decompile <object>=<dbref of object>' to get the same effect.

The conversion takes the above differences into account.

The comsystem has been re-implemented. Some significant differences
include:

- If you are starting a game from scratch, and thus have no comsys.db,
  on startup, the Public and Guests channels are created by default.

- The channel administration commands have been consolidated to a
  single command, @channel, which takes a variety of switches. Channel
  objects are no longer necessary: `import_flatfile.py` takes their locks
  and their descriptions.

- Multiple aliases for a single channel work in a much saner manner.
  Each alias can be associated with a different comtitle.

Other changes to be aware of:

- Two additional categories have been added to the stats() function. If
  you have softcode that extracts the number of garbage objects in the
  database from stats(), it will be fine if you used last(stats()) to
  get the data; if you used extract() or another function that depended
  upon list position, you will need to modify your code.

- Though MUX's help files documented the behavior of teleport locks, the
  implementation didn't reflect the help. The implementation now works
  the way help says it does.

### New Compared to TinyMUX 1.6

This list dates from TinyMUSH 3.0.

- Quotas by object type supported.

- Added building_limit conf parameter.

- Added player_parent, room_parent, exit_parent, thing_parent conf
  parameters for default parent objects.

- Added log options keyboard_commands and suspect_commands.

- Decent password choices are enforced via safer_passwords.

- Guest can be locked out from sites via the guest_site parameter.

- SIGUSR1 is logged, and the game restarts as GOD, not #1.

- Note is written to log after @startup queue is run.

- Disconnect log includes command count, bytes input, and bytes output.

- New COMMANDS flag, the reverse of the NO_COMMAND flag, which has been
  eliminated.

- New STOP flag, halts matching if a command is matched on a STOP object.
  (Wizard-only.)

- NOSPOOF is only wiz-visible.

- The color substitution is now '%x' rather than '%c'.

- The '%c' substitution returns the last command.

- Added "lag checking".

- Added timechecking.

- @daily is now implemented using the @cron facility.

- @dump/optimize no longer exists, since the database is optimized after
  every dump.

- @doing truncates the minimum possible (i.e., don't truncate for the ANSI
  character unless necessary).

- Added @dolist/notify.

- @enable/@disable now appear in the logfile, like config updates do.

- Added @eval command.

- examine/brief now shows everything but the attributes on the object.

- INFO command implemented.

- Added '@list cache'.

- Hash statistics listing shows stats for @function hash table.

- @mvattr no longer clears the original attribute unless it was able
  to copy it at least once.

- @pemit/noeval permits unparsed output.

- @pemit/list now obeys the /contents switch.

- There is a space after the @program prompt (2.2 behavior).

- Added object count to @search.

- @stats shows the next dbref to be created.

- The #$ @switch/switch() token has been added.

- Added @conformat and @exitformat contents and exits formatting.

- Command matches can be done unparsed through no_eval attribute flag.

- New BOUNCE flag acts like equivalent of @listen of '*' without @ahear.

- Added bor(), band(), bnand() functions.

- die() checks its arguments 2.2-style (so 0-100 is valid).

- Added filterbool() function.

- ifelse() now conditions on a boolean, rather than on a non-zero number.

- Added nonzero() function, which behaves like ifelse() used to.

- lastcreate() and the NewObjs attribute keep track of last-created
  objects for a given thing.

- Added lpos() function.

- matchall() returns a null string, not 0, on no match.

- mix() can take up to ten arguments total.

- objeval() now preserves the cause (enactor) in the evaluation, and
  allows the calling object to succeed if its owner is the same as
  the evaluator's owner, instead of needing to _be_ the evaluator's
  owner (2.2 behavior).

- Added programmer() function.

- Added remit() function, like pemit() but does contents.

- restarts() and restarttime() added.

- Added sees() function.

- shl(), shr(), inc(), dec() no longer require inputs to be numbers
  (2.2 behavior).

- Added t() function.

- Added toss() function.

- Vector functions replaced by 2.2 ones, including addition of vdot().
  This means that vector multiplication now works, but it breaks the
  old MUX behavior of vmul().

- Added wipe() function.

- Added xcon() function.

- elements(), filter(), map(), munge(), setunion(), setinter(), setdiff(),
  shuffle(), sort(), sortby(), splice() take output delimiters.

## Differences with TinyMUSH 2.2

### Parameters for Compatibility

You will want the following parameters in your conf file, for maximum
2.2 compatibility:

    global_aconn_uselocks yes
    lattr_default_oldstyle yes
    addcommands_match_blindly no
    addcommands_obey_stop yes


Virtually everything can be tweaked, disabled, or otherwise altered to
fit whatever behavior you happen to want the server to have. All it takes
is some modifications to your conf file (netmush.conf, or whatever you
called it).

- I don't want to use the built-in mailer.
  Just leave out the 'module mail' parameter from your conf file.

- I don't want to use the built-in comsys (channel/chat system).
  Just leave out the 'module comsys' parameter from your conf file.

- I don't want to allow zone control with ZMOs.
  Put 'have_zones no' in your conf file.

- I don't want to allow powers to be set on objects.
  Put 'access @power disabled' in your conf file.

- I don't like the last-paged feature.
  Put 'page_requires_equals yes' in your conf file. This will enforce the
  use of an equals sign to page someone again, i.e., 'page =<message>'
  is needed, not just 'page <message>'. This should prevent virtually
  all last-paged-related mishaps.

- I don't want to allow @conformat and/or @exitformat to be used.
  Put 'attr_access ConFormat disabled' and/or 'attr_access ExitFormat disabled'
  in your conf file.

- I don't want side-effect functions.
  Put the following in your conf file:
    function_access command disabled
    function_access create disabled
    function_access force disabled
    function_access link disabled
    function_access set disabled
    function_access tel disabled
    function_access trigger disabled
    function_access wait disabled
    function_access wipe disabled
  If you want to be really draconian, also add to the conf file:
    function_access pemit disabled
    function_access remit disabled

### Changed Behavior

The following are important changes in behavior between 2.2 and 3.0:

- objmem() behaves differently, taking into account the object structure
  as well as attribute text. To get the equivalent behavior to 2.2's
  objmem(<obj>), use objmem(<obj>/*)

- hasattr() no longer checks for the presence of the attribute on the
  object's parent chain. To get the equivalent of the 2.2 behavior,
  use hasattrp() instead. Your existing database was automatically
  converted to take this difference into account.

- Two additional categories have been added to the stats() function. If
  you have softcode that extracts the number of garbage objects in the
  database from stats(), it will be fine if you used last(stats()) to
  get the data; if you used extract() or another function that depended
  upon list position, you will need to modify your code.

### New Compared to TinyMUSH 2.2.5

This list dates from TinyMUSH 3.0.

- The TinyMUX powers system has been added.

- Added the MUX mailer. (Config option, on by default.)

- Added the MUX com system. (Config option, on by default.)

- The Guest system has been replaced by the MUX Guest system.

- DNS lookups are now done by a slave process (automatically started at
  startup, or through @startslave); the server will no longer block for
  them.

- Support for identd.

- Max login record kept and displayed in WHO.

- Added indent_desc config parameter.

- Buffer size is now 8000 characters (doubled).

- Output block size is now a compile-time parameter.

- Auto-restart on crash controlled by signal_action conf parameter.

- Attribute caching has been eliminated.

- Memory-based databases supported.

- Wizards can connect dark via the 'cd' command.

- Added '@cpattr' command.

- @daily implemented; enabled by 'eventchecking' global parameter, time
  set by events_daily_hour.

- Added @dbclean command, which removes stale attribute names from the
  database.

- Destruction of all objects is delayed until a dbck is done, as was
  previously true just for rooms. (Exception: DESTROY_OK objects.)

- @edit hilites the changed text.

- examine/brief now shows everything but the attributes on the object.
  To get the old behavior (just showing the owner), use examine/owner.

- '@function/preserve' preserves registers across user-defined functions.

- '@list process' shows the number of descriptors available.

- Multi-page and last-paged are now supported.

- @search supports a GARBAGE class.

- Added 'think' command.

- Semaphore @wait can now block on a user-specified attribute.

- Added @tofail/@otofail/@atofail (messages for failing to teleport out).

- Added the ROYALTY flag.

- Added SpeechLock/AUDITORIUM support.

- Added FIXED flag (prevents teleporting or going home), with conf 
  parameters fixed_home_message and fixed_tel_message.

- The GAGGED flag is back.

- Added marker flags: HEAD, STAFF, UNINSPECTED.

- TRANSPARENT flag on room shows exits in "long" style.

- Added VACATION flag, which auto-resets when a player connects.

- Added WATCHER flag, and Watch_Logins power, which is equivalent to the
  connection monitoring functionality of MUX's MONITOR flag. 

- hasattr() no longer finds attributes on parents; use the new hasattrp()
  function for the old hasattr() behavior.

- Added alphamax(), alphamin() functions.

- Added art() function.

- Added beep() function.

- Added case() function.

- Added children(), lparent() functions.

- Added columns() function.

- Added encrypt(), decrypt() functions.

- Added grep(), grepi() functions.

- Added hastype() function.

- Added playmem() function.

- Added pmatch() function.

- Added strcat() function.

- Added strtrunc() function.

- Note that side-effect functions that fail now generally return #-1
  NOT a null string (MUX behavior). If you want to guarantee a null
  return, wrap the call in a null().

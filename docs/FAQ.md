# Frequently Asked Questions

These answers are for people who run a game. In the game, `wizhelp <parameter>` describes each parameter of `netmush.conf`, and `help` the commands and functions.

- [How do I back up my game, and restore a backup?](#how-do-i-back-up-my-game-and-restore-a-backup)
- [How do I recover a lost password for God (#1)?](#how-do-i-recover-a-lost-password-for-god-1)
- [How do the log files work?](#how-do-the-log-files-work)
- [How do I use multiple guests?](#how-do-i-use-multiple-guests)
- [How do I create my own flags?](#how-do-i-create-my-own-flags)
- [How do I create "altered reality" states like invisibility?](#how-do-i-create-altered-reality-states-like-invisibility)

To report a bug, see [CONTRIBUTING.md](../CONTRIBUTING.md#reporting-bugs).

## How do I back up my game, and restore a backup?

See [Backup and Recovery](../INSTALL.md#backup-and-recovery) in the installation guide.

## How do I recover a lost password for God (#1)?

Stop the game, then type this in its directory, with the account that runs it:

```bash
./netmush --reset-password
```

The server asks for the new password twice, without showing it, writes it in the database and exits. Then start the game as usual. The rest of the database does not change, except the SSH keys of #1, which are removed: add yours again with `@sshkey/add`.

- If your configuration file is not the default one, give its path at the end of the command.
- A program can give the password on the standard input: `./netmush --reset-password < file`.
- With `--load-flatfile` or `--mindb`, the new password goes in the database that they create, before the first start of the game.

For a game made by [the installer](../INSTALL.md#the-installer), `./tinymush password` does all of this.

For another player, a wizard types `@newpassword <player> = <new password>` in the game.

## How do the log files work?

The server writes to `game/logs/netmush.log`. The `log` and `log_options` parameters choose what it writes, and `divert_log` sends one type of information to its own file.

`@logrotate`, `@restart` and each start of the server close the files, rename them with their date at the end, and start new ones. The server never deletes the old files: remove them when you no longer need them.

## How do I use multiple guests?

The parameters below go in `netmush.conf`. Restart the server after you change it.

1. @pcreate a prototype guest character. Name it whatever you want (although
   you should use a descriptive name like 'Guest'), and use any password you
   want (it doesn't really matter, as the prototype guest can never connect).
   Set guest_char_num to the database number of the prototype guest character,
   such as 'guest_char_num 5'. This character must exist before the server
   starts with this parameter.

2. You may want to set the following things on the prototype guest
   character, which are inherited by every guest character: the amount of
   money, the zone, the parent, the basic lock, the enter lock, and all
   attributes. (NOTE: Guests always start off in the room specified by the
   guest_starting_room, or player_starting_room if that is not specified.)

3. Set 'number_guests' to the maximum number of guests you wish to support.
   This number can be as small or as large as you wish.

4. Optionally, set 'guest_nuker' to a wizard's database number, if you wish
   to have a wizard other than #1 to nuke the guests.

5. Set 'guest_basename' to the name you want guests to use when they
   connect. This defaults to 'Guest'. For instance, if you want guests
   to type 'connect Visitor' instead of 'connect Guest' to connect,
   you should do 'guest_basename Visitor'.

6. Optionally, set 'guest_password' to the password you want guests to
   have. This defaults to 'guest'. This can be used to reconnect to the
   same Guest character. Otherwise, players will never see it (any
   password is acceptable for connecting to a new guest).

7. Now, you should decide how you want guests to be named. You can name
   guests using a numbering scheme, i.e., 'Guest1', 'Guest2', 'Guest3'
   or if you want to specify the list of possible guest names, i.e.,
   'Werewolf', 'Vampire', 'Skeleton', or if you want guest names to be
   generated as combinations of words, i.e., 'RedAlien', 'RedVisitor'
   'BlueAlien', 'BlueVisitor', 'GreenAlien', 'GreenVisitor' (combinations
   of 'Red', 'Blue', and 'Green', with 'Alien' and 'Visitor').

   The guest_basename conf parameter is used for the guest numbering
   scheme, so if you decide to just number your guests, they'll get
   names of '<guest_basename><number>'. If you don't use the numbering
   scheme, guests will receive @aliases of '<guest_basename><number>',
   so they're still easy to find.

   If you want to specify a list of guest names, set 'guest_prefixes'
   to the list of names you want to use. Since the guest names are
   separated by spaces, they can only be single-word names, i.e.,
   'guest_prefixes Werewolf Vampire Skeleton'.

   If you want guest names to be generated as combinations of words,
   set 'guest_prefixes' to the list of the first parts of the name,
   and 'guest_suffixes' to the list of the second parts of the name,
   i.e. 'guest_prefixes Red Blue Green', 'guest_suffixes Alien Visitor'.

   If there are more guests that try to connect (up to the number of
   'number_guests') than there are available name combinations, extra
   guests will be named '<guest_basename><number>'.

   The 'guest_basename' parameter cannot be changed except in the conf
   file. The 'guest_prefixes' and 'guest_suffixes' parameters can be
   changed via @admin while the game is running, though. If you would
   like to randomize the order in which guest names are picked, you
   can do the following, using your God character:

      &GUEST_CRON me = @admin guest_prefixes=shuffle(config(guest_prefixes));
                       @admin guest_suffixes=shuffle(config(guest_suffixes))

      @cron me/GUEST_CRON = 0 * * * *

   This will randomize the lists once an hour; if you'd like to do it 
   more frequently, change the @cron to something more frequent.


The file specified by the config parameter 'guest_file' is shown to every
guest when they connect. You may wish to use the 'access' config parameter
to bar guests from using certain commands, using the 'no_guest' permission.
All guests have the 'Guest' power, which is a marker you may use to test
whether a player is a guest or not. Guests copy the flags, attributes,
parent, and zone of the guest prototype (the guest_char_num object).

## How do I create my own flags?

You can define your own flags through the use of "marker flags".
Flag names and permissions are defined in your conf file.

There are ten marker flags, numbered 0 through 9; 0 through 9 are the
single characters representing the flag when the flags of an object
are displayed with the dbref when you control/can link to an object,
by the flags() function, etc. In order to distinguish these flags from
dbref numbers, if they are the only flags set on an object, there will
be an underscore ('_') between the dbref and the flags.

An underscore is automatically prepended to the names of marker flags
in order to prevent a name conflict with any added flags in future
versions of TinyMUSH. You can get around this by defining an alias
for the flag without the underscore, but be forewarned that the
flag name might end up conflicting with a built-in flag in the future.

For example, the following conf directive:

    flag_name 0 CHIEF

creates a flag named "_CHIEF", with the symbol 0. This means that, for
instance, that an object with this flag and the PUPPET flag (symbol 'p')
might appear on an examine to be:  Balloon(#25p0)  To set the flag,
you would use '@set <object> = _CHIEF'; to unset the flag, you would
use '@set <object> = !_CHIEF'.

By default, these flags can only be set by God. In order to change the
access restriction, use the flag_access directive. For instance:

    flag_access _CHIEF any
    flag_access _CHIEF wizard

make the _CHIEF flag settable by anyone, and only settable by wizards,
respectively.

To alias the flag, use the flag_alias directive:

    flag_alias CHIEF _CHIEF

which makes it possible to do '@set <object> = CHIEF'; the caveats listed
above about future conflicts with built-ins should be kept in mind, though.

## How do I create "altered reality" states like invisibility?

There are three special locks -- the HeardLock, KnownLock, and MovedLock --
that are only activated by the PRESENCE flag.

When an object which is set PRESENCE tries to speak via a speech command
such as "say", "pose", or "@emit", only those objects which pass the
speaker's HeardLock are able to hear the message.

When an object does a "look" at a room or otherwise tries to see a target,
if the target is set PRESENCE, the object must pass the target's KnownLock.
This is also true for messages generated via attributes like @odesc.

When an object which is set PRESENCE moves or tries to move, its movement 
is only seen by those objects which pass the object's MovedLock.

When an object set PRESENCE wants to hear another thing speak, that thing
must pass the object's HearsLock.

When an object set PRESENCE wants to see another thing, that thing must
pass the object's KnowsLock.

When an object set PRESENCE wants to notice another thing's movement,
that thing must pass the object's MovesLock.

Motion and the ability to see an object already in the room are treated
differently, since it's possible that you might want to have something
noticed when it's moving, but not when it's still. (For instance, your
game might have Ninjas that are invisible when they're just in a room,
but are noticed when they move.)

Basic invisibility is a very easy state to implement. Invisible
objects are not seen by anyone, whether or not they're static or
moving, but they can be heard. They can see and hear other things just
fine, though. Thus, to make an object invisible, set it PRESENCE, and
@lock/known <object> = #0, and @lock/moved <object> = #0.

A more difficult state is something like the World of Darkness's 
vampiric Obfuscation. Let's say that vampires have three levels of
obfuscation ability, stored on their OBF_ABIL attribute; vampires
who have an obfuscation ability higher than a target's can see that
target even if they are obfuscated.

That can be done as follows:

  > @create Obfuscator
  Obfuscator created as object #11.

  > &OCHECK Obfuscator = [gt(get(%#/OBF_ABIL),get(%@/OBF_ABIL))]
  > @lock Obfuscator = OCHECK/1

Now, to allow Vlad to Obfuscate, merely do:

  > @set *Vlad = PRESENCE
  > @lock/known *Vlad = @#11
  > @lock/moved *Vlad = @#11
  > &OBF_ABIL *Vlad = 1

(Clearly more complex implementations are possible and are likely to be
desirable; this is just an example.)

Alternatively, take something like the state of a ghost. Let's say that
ghosts can see each other and hear each other, but no one else can.
They can see the normal world just fine -- but they don't hear everything
that's said, they have a random chance of not hearing normal speech. 
A way to do this might be putting the following in your conf file:

  flag_name    0    GHOST

and then @set all your ghostly players _GHOST.

Then, handle the locks:

  > @create Ghost Ears
  Ghost Ears created as object #22.

  > &GCHECK Ghost Ears = or(hasflag(%#,_Ghost),rand(2))
  > @lock Ghost Ears = GCHECK/1

  > @create Ghost Haze
  Ghost Haze created as object #33.

  > &HCHECK Ghost Haze = hasflag(%#,_Ghost)
  > @lock Ghost Haze = HCHECK/1

  > @set *Caspar = PRESENCE
  > @set *Caspar = _GHOST
  > @lock/hears *Caspar = @#22
  > @lock/heard *Caspar = @#33
  > @lock/known *Caspar = @#33
  > @lock/moved *Caspar = @#33

Fundamentally, you can combine these six locks to end up with any combination
of what can hear, be heard, see, be seen, notice, and be noticed.

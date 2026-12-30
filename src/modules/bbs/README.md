# Bulletin Board

This module gives the players a bulletin board: groups of messages that everybody can read when they want. Its commands look like those of Myrddin's BBS, a well-known bulletin board in softcode, with a `@` in place of the `+`: `@bbread`, `@bbpost`... The commands with a `+` stay free for the softcode. The program is another one: nothing was copied from it.

## Use It

Add this line to `configs/netmush.conf`, then restart the game:

```
module		bbs
```

A wizard then makes the groups:

```
@bbnewgroup Announcements
@bbwritelock Announcements=flag/wizard
```

`help bbs` and `wizhelp bbs` have all the commands.

## Differences with the Softcode

- The messages are in `db/netmush_mod_bbs.db`, not in objects. `@backup` and the flatfiles have them.
- The old messages go away by themselves. There is no attribute to trigger every day.
- `@bblock` and `@bbwritelock` also accept all the keys of `@lock`. This replaces the attributes `CANREAD` and `CANWRITE`.
- A group that a player cannot read does not exist for them: they cannot write there either.
- The game tells the unread messages at the connection. `@bbscan` is no longer needed in `@aconnect`.
- The signature is in the board too, set with `@bbsig <text>` in place of the attribute `BB_SIG`. Its softcode can only make a text: the functions that have an effect are refused.
- Only players use the commands, not objects.
- The softcode reads and writes messages with functions: `bbgroups()`, `bbgroup()`, `bbmessages()`, `bbmessage()` and `bbpost()`. See `help bbs functions`.
- The messages of a board in softcode are not converted.

A game can keep its board in softcode next to this module: they have different commands and different messages.

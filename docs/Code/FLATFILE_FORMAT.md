# Flatfile Format

A flatfile is the whole database of a game in one text file. This page describes the format that TinyMUSH writes since v4.0.0.1072. The server still reads the flatfiles of TinyMUSH 3, of TinyMUSH 2.2, of TinyMUX, and of the older versions of TinyMUSH 4.

- [Example](#example)
- [Lines](#lines)
- [Objects](#objects)
- [Attributes](#attributes)
- [Checksum](#checksum)
- [Changes to the Format](#changes-to-the-format)

## Example

```
+TINYMUSH-DATABASE 1
server 4.0 alpha (...)
date 2026-12-27T12:14:52Z
charset legacy
objects 3
next-attribute 258
record-players 2
+ATTRIBUTES
attribute 256 "NOTE"
attribute 257 "RULE" visual
+OBJECTS
object 0
type room
name "Limbo"
...
end
object 2
type thing
name "Box"
location 1
zone -1
contents -1
exits -1
link 0
next -1
owner 1
parent -1
money 1
flags ANSI
powers
accessed 2026-12-27T12:14:27Z
modified 2026-12-27T12:14:27Z
created 2026-12-27T12:14:27Z
&Desc "A box"
&NOTE owner=3 "first line\r\nsecond line"
&RULE owner=1 flags=no_inherit,regexp "$rule:say Hi"
end
+END 1540 731bee1c
```

## Lines

- Each item is one line: a name, a space, then its value. Empty lines are ignored.
- A text is between quotes. It uses `\"`, `\\`, `\n`, `\r`, `\t`, `\e` (escape), and `\xHH` for the other control characters.
- `charset` is always `legacy`: the other bytes are written as they are. A reader must refuse a character set that it does not know.
- `objects` and `next-attribute` are only hints. `server` and `date` are only for people. A reader ignores the names that it does not know in this first part.

## Objects

- They are in the order of their numbers. A destroyed object is not in the file.
- `type` and `name` are required, and come before the attributes. The other fields can be in any order. Without them, a number is -1, the money is 0, the owner is #1, and a date is the present time. An unknown field is refused.
- `type` is `room`, `thing`, `exit`, `player`, `zone` or `garbage`.
- `flags` and `powers` have the names of `@list flags` and `@list powers`. A marker is always `MARKER0` to `MARKER9`, even if the game gave it another name. A flag or a power of a module has the name of the module before it, as `mymodule:FLY`, except those that existed before v4.0.0.1311: `PLAYER_MAILS`, `comm_all` and `use_sql`. The module does not need to be loaded. A bit without a name is written `word2:0x40`.
- A date is in UTC, or a number of seconds since 1970.

## Attributes

- `attribute <number> "<name>" <flags>` defines an attribute created by the players of the game.
- In an object, `&<name>` is the name of an attribute of the server or of the file. `&#<number>` replaces it when the attribute has no name, or the same name as another.
- `owner=` and `flags=` are only there when they are not those of the object. The flags are separated by commas. A bit without a name is written `0x40`.

## Checksum

The last line has the size and the CRC-32, as in zip and PNG, of all the bytes before it. A file that is cut or damaged is refused before anything changes in the database.

To load a file that you changed by hand, replace this line with `+END` alone. The server then checks each line, but not the whole. If it refuses the file, the log gives the number of the line and the reason. The flatfiles of the modules name the original file: also use [`--modules force`](../../INSTALL.md#loading-from-flatfile).

## Changes to the Format

The number of the first line only changes when an older server could misread the file. To add a field, increase it: older servers refuse a field that they do not know.

The code of this format is in `src/netmush/db_flatfile_v4.c`, that of the older ones in `db_flatfile_v3.c`. `db_flatfile.c` chooses between them, and the test is `flatformat`. The [flatfiles of the modules](MODULES_DEVELOPMENT.md#data) use the same kind of header and last line.

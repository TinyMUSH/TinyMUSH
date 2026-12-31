# Known Bugs in TinyMUSH

Last review: December 31, 2026, for v4.0.0.1611.

TinyMUSH 4.0 is alpha software. This page lists the problems that are known and still open. [CHANGELOG.md](CHANGELOG.md) tells what each version changed. To report another one, open an [issue](https://github.com/TinyMUSH/TinyMUSH/issues). Report security problems in private, as explained in [SECURITY.md](SECURITY.md).

**If you run a version older than v4.0.0.1511, upgrade.** [CHANGELOG.md](CHANGELOG.md) has the security fixes.

## Open Problems

### The flatfiles of old versions have no mail nor channels
- **Impact:** The flatfiles written by versions before v4.0.0.1067 only have the objects and players.
- **Workaround:** Stop the old server, install the new version, then export with `./dbconvert --file <new directory>/netmush.db.FLAT db/netmush.db`. Or copy `netmush_mod_mail.db` and `netmush_mod_comsys.db` from the old `db/` directory to the new one before you load the flatfile.

### SIGTERM does not stop a server stuck in an endless loop
- **Impact:** Since v4.0.0.843, the server saves its database and stops at the end of the current operation. If a bug makes that operation endless, SIGTERM has no effect.
- **Workaround:** Use `kill -9`. The changes of the last seconds may be lost.

### Recovery after a crash is not guaranteed
- **Impact:** After a fatal signal, the server saves a `.CRASH` file and restarts itself. If its memory is damaged, this work can hang: after 30 seconds, the server then restarts without it. The connections and the `.CRASH` file can be lost. If the server crashes again during this work, it stops.
- **Workaround:** If the server stopped, start it again.

### The last seconds are lost when the server is killed
- **Impact:** `kill -9`, a power failure, or the restart of a server that hangs during its crash loses the changes of the last seconds: 5 by default. It can be more for the mail and the channels of a big game: they are saved less often when this takes long, for example about every 80 seconds with 100,000 messages.
- **Workaround:** Lower `db_commit_interval`.

### Long passwords from old databases are refused
- **Impact:** Old versions only kept the first 8 characters of a password, as old versions of TinyMUX, and so did those before v4.0.0.1112 on macOS. A player who comes from such a database and types more than 8 characters is refused ([#86](https://github.com/TinyMUSH/TinyMUSH/issues/86)).
- **Workaround:** Type only the first 8 characters once, then choose a new password with `@password`. A wizard can also use `@newpassword`.

### LMDB 1.0 does not read the databases of LMDB 0.9
- **Impact:** The server does not start, and its log says `MDB_INVALID: File is not an LMDB file`. Since v4.0.0.1114, it also names the two versions. This happens when you copy a database from a Linux with LMDB 0.9 to macOS, where Homebrew installs LMDB 1.0, or when a new version of the system brings LMDB 1.0. GDBM databases do not have this problem.
- **Workaround:** Before the change, export the database with `./dbconvert --file <directory>/netmush.db.FLAT db/netmush.db`. After the change, move the directory `db/netmush.db.lmdb` to another place, then load the flatfile with `./netmush --load-flatfile <directory>/netmush.db.FLAT`. The mail, the channels and the passwords come with it.

### macOS is not tested for each version
- **Impact:** The macOS build only runs on demand, because GitHub often has no macOS runner available. Three server tests skip a part there: macOS has only one local address, and cannot change the limits of another process.

### A client that types in Latin-1 is sometimes taken for a UTF-8 one
- **Impact:** In the UTF-8 mode, the server guesses the character set of a client from its last line with an accent. Before this line, a Latin-1 client gets wrong characters. A few pairs of Latin-1 characters, such as `Ã©`, are also valid UTF-8.
- **Workaround:** Type `CHARSET Latin-1` once after you connect.

## Fixed by Version

This list is now in [CHANGELOG.md](CHANGELOG.md#versions).

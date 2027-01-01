# TinyMUSH Installation Guide

- [Quick Start](#quick-start)
- [The Installer](#the-installer)
- [Prerequisites](#prerequisites)
- [Build and Install](#build-and-install)
- [Several Games on One Computer](#several-games-on-one-computer)
- [Build Options](#build-options)
- [Module Configuration](#module-configuration)
- [Starting the Server](#starting-the-server)
- [Initial Setup](#initial-setup)
- [SSH](#ssh)
- [Telnet with TLS](#telnet-with-tls)
- [Public API](#public-api)
- [SQL](#sql)
- [IPv6](#ipv6)
- [Configuration Files](#configuration-files)
- [Common Issues](#common-issues)
- [Database Restoration](#database-restoration)
- [Directory Structure](#directory-structure)
- [Backup and Recovery](#backup-and-recovery)
- [Upgrading](#upgrading)

## Quick Start

One command asks a few questions, then installs a new game or imports yours:

```bash
curl -fsSL https://raw.githubusercontent.com/TinyMUSH/TinyMUSH/master/install.sh | sh
```

If Ubuntu or Debian says that `curl` is not found, type `sudo apt install curl` first.

[The Installer](#the-installer) explains it. To do the same by hand on Ubuntu or Debian:

```bash
sudo apt install git build-essential cmake libcrypt-dev liblmdb-dev libgdbm-dev libpcre2-dev libutf8proc-dev libssh-dev libsqlite3-dev zlib1g-dev libssl-dev

git clone https://github.com/TinyMUSH/TinyMUSH.git
cd TinyMUSH
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target install-upgrade -j$(nproc)

cd game
./netmush
```

The game listens on port **6250**. The password of God (#1) is **potrzebie**: [change it](#initial-setup) at once.

## The Installer

`install.sh` works on Ubuntu, Debian, macOS with [Homebrew](https://brew.sh), and [WSL2](#windows). To read it before you run it:

```bash
curl -fsSLO https://raw.githubusercontent.com/TinyMUSH/TinyMUSH/master/install.sh
less install.sh
sh install.sh
```

It asks before it installs the missing tools with `sudo apt` or `brew`. Use your own account: as root, it makes an account for the game first. This account is not an administrator: to use the command of the game, type `runuser -u tinymush -- /home/tinymush/tinymush/tinymush help`.

- **A new game**: it asks for the modules, the name, the ports, the password of God (#1), and if you want [MudCore](https://github.com/TinyMUSH/MudCore), a set of rooms and commands to start with.
- **A game that exists**: it looks for the games of your account, or you give the path of a directory, a flatfile or a backup. It reads TinyMUSH 2, 3 and 4, TinyMUX, PennMUSH and RhostMUSH. Stop the old game first. The installer works on a copy, and does not change the old game. If something must be checked, the list is in `import-report.txt`: see [CONVERTING.md](docs/CONVERTING.md).
- **A TinyMUSH 4 game that you installed by hand**: it gets the command below, and stays where it is. See [A Game Installed by Hand](#a-game-installed-by-hand).

The players come from outside only if your [firewall](#open-the-firewall) accepts the ports.

### The Command of the Game

The installer stays in the directory of the game, under the name `tinymush`, and keeps your choices in `install.conf`:

| Command | What it does |
|---|---|
| `./tinymush` | Shows the version, the modules, the ports, and if the game runs |
| `./tinymush start`, `stop`, `restart` | |
| `./tinymush configure` | Asks again for the modules and the settings |
| `./tinymush password` | Gives a new password to God (#1), when it is lost |
| `./tinymush update` | Installs the last version |
| `./tinymush boot on`, `boot off` | Starts the game with the computer, or not |

To update a game, you can also use again the command that installed it: the update is its first choice.

`update` first updates this command itself, if there is a newer one. It builds the new version while the game runs, saves the database and the configuration in `game/backups`, then restarts the game. If the new version does not start, the old one comes back with its data. The texts that you changed in `game/docs` are kept.

The directory has the game in `game/`, and the sources in `source/`. You can move it: stop the game, move the directory, then type `./tinymush start` there.

### A Game Installed by Hand

The third choice of the installer gives the command `tinymush` to a game that you built yourself. The installer does not change this game, and does not stop it. The command, its own sources and its builds go in another directory, such as `~/tinymush`: your sources are not used any more. The game changes only when you type `./tinymush update`.

- The game must belong to your account, and have its own server: for several games with one server, see [Upgrade All the Games](#upgrade-all-the-games).
- An update uses the published sources. The installer refuses a game with a module of your own, and asks before it accepts a server with changed sources.
- If a systemd service of yours starts the game, the command uses this service to start and stop it.
- A game with a GDBM database keeps it.

To stop using the command, delete its directory: the game is not in it.

### Without Questions

`--yes` takes the usual answers, and `--set NAME=VALUE` gives one in advance. For a program, the password of God comes from the variable `TINYMUSH_PASSWORD`. Without it, the installer makes one and shows it at the end.

```bash
sh install.sh --yes --set DIRECTORY=$HOME/mygame --set NAME="My Game" --set PORT=6250 --set MUDCORE=n
```

| Name | Value |
|---|---|
| `ACTION` | `1` for a new game, `2` to import one, `3` to manage one that was installed by hand |
| `OLD` | Path of the game to import or to manage |
| `TINYMUX1` | `y` if the flatfile comes from TinyMUX 1 |
| `DIRECTORY` | Where to install |
| `PACKAGES` | `y` to install the missing tools |
| `MODULE_mail`, `MODULE_comsys`, `MODULE_bbs`, `MODULE_space`, `MODULE_sql`, `MODULE_agent` | `y` or `n` |
| `NAME`, `OWNER` | Name of the game, address of its administrator |
| `PORT`, `SSH_PORT` | Port, or `no` for SSH |
| `IPV6`, `VISITORS_CREATE`, `MUDCORE`, `DAILY_BACKUP`, `BOOT`, `START` | `y` or `n` |
| `CUSTOM` | `y` to manage a game whose sources were changed |
| `ACCOUNT` | As root, the account of the game |

`--branch NAME` follows a branch of the sources instead of the published versions. `sh install.sh help` has the other options.

## Prerequisites

### Ubuntu and Debian

The line `sudo apt install` of the [Quick Start](#quick-start) has everything.

### macOS (Homebrew)

```bash
brew install cmake lmdb gdbm pcre2 utf8proc libxcrypt libssh
```

### Windows

There is no native version for Windows. Install [WSL2](https://learn.microsoft.com/windows/wsl/install) with Ubuntu or Debian, then follow the instructions for Ubuntu in its terminal. Keep the game in the files of Linux, such as `~/TinyMUSH`, and not under `/mnt/c`. The tests of TinyMUSH do not cover WSL2.

### Optional Tools

- `libssh`, 0.10 or newer, is only needed for [SSH](#ssh). Without it, the players use Telnet.
- `libsqlite3`, 3.37 or newer, is only needed for [SQL](#sql). macOS already has it.
- OpenSSL, 3.0 or newer, is only needed for [Telnet with TLS](#telnet-with-tls) and the [public API](#public-api). On macOS: `brew install openssl`.
- `zlib` is only needed to compress the text sent to the Telnet clients (MCCP2). macOS already has it.
- The library of PostgreSQL or of MariaDB is only needed for [SQL with a server](#sql-with-a-server).
- `ccache` makes the next builds faster. It is used if it is installed.
- `ninja-build` builds faster than Make: add `-G Ninja` to the first `cmake` command.

## Build and Install

There are two kinds of installation:

- **Personal** (the default): one game with its own server, in one directory. This section describes it.
- **System**: one server for [several games](#several-games-on-one-computer), each with its own data and configuration.

Run these commands in the root directory of the sources:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target install-upgrade -j$(nproc)
```

The game is installed in `game/`. `install-upgrade` is for a new game as well as for an upgrade:

- It keeps your configuration files, and copies them to `game/backups/upgrade-<timestamp>/`.
- It does not touch the database.
- It replaces everything else that comes with the sources, such as the texts in `game/docs/`. If you changed `connect.txt` or `motd.txt`, copy them first. It leaves the files that you added, such as `connect_ssh.txt`.

The configuration has the full path of `game/`: if you move this directory, change the paths in `configs/netmush.conf`, and start the server with `./netmush configs/netmush.conf`.

**`install-fresh` erases the whole `game/` directory first, with the database and its backups.** Only use it if there is nothing to keep.

## Several Games on One Computer

A system installation puts the server, its modules and its texts in `/usr/local`, or in the directory of `CMAKE_INSTALL_PREFIX`. All the games use them.

```bash
cmake -S . -B build-system -DCMAKE_BUILD_TYPE=Release -DTINYMUSH_INSTALL=system
cmake --build build-system -j$(nproc)
sudo cmake --install build-system
```

| Directory | Content |
|---|---|
| `/usr/local/bin` | `netmush`, the [programs that it starts](#check-that-it-runs) (`netmush-telnet`, `netmush-ssh`, `netmush-tls`, `netmush-api`, `netmush-dns`, `netmush-password`) and `tinymush-create` |
| `/usr/local/lib/tinymush/modules` | Modules. Some systems have another name for `lib`, such as `lib64` |
| `/usr/local/share/tinymush` | Texts, templates of the configuration, converters, ports for the firewall UFW |
| `/usr/local/lib/systemd/system` | The service `tinymush@.service` |

### Create a Game

`tinymush-create` makes the directory of a game: configuration, database, logs, backups. The game belongs to the account that runs the command. Give each game its own port:

```bash
tinymush-create ~/mygame 6250
cd ~/mygame
netmush
```

Always start the server in the directory of the game: it reads `configs/netmush.conf` there. For the tools, use `netmush --dbconvert` and `netmush --recover`.

### Texts of a Game

A game uses the common texts: help, connection screen, message of the day and so on. To replace one, put a file with the same name in the `docs` directory of the game, then type `@readcache`. For a help file, type `@restart`. Without your file, the game uses the common text again. `common_text_home` in `netmush.conf` can name another directory of common texts.

### Games as Services

The service `tinymush@NAME` runs the game of `/var/lib/tinymush/NAME`, with the account `tinymush`:

```bash
sudo useradd -r -s /usr/sbin/nologin tinymush
sudo install -d -o tinymush -g tinymush /var/lib/tinymush
sudo -u tinymush tinymush-create /var/lib/tinymush/mygame 6250
sudo systemctl daemon-reload
sudo systemctl enable --now tinymush@mygame
```

The games of the same account can read the files of each other. If their owners do not trust each other, give each game its own account.

### Upgrade All the Games

Make a backup of each game, install the new version with the three commands above, then type `@restart` in each game: until then, it runs the old version. A new version disconnects the players, who can connect again at once. The configurations of the games do not change. Compare them with `/usr/local/share/tinymush/configs/netmush.conf.in`.

### Move a Personal Game

Stop it, create a game with `tinymush-create`, and load the flatfiles of the old one in it: see [Loading from Flatfile](#loading-from-flatfile). Then copy your changes of the configuration and of the texts.

## Build Options

Add options to the first `cmake` command, for example `-DTINYMUSH_USE_LTO=OFF`.

### Available Options

| Option | Default | Description |
|--------|---------|-------------|
| `CMAKE_BUILD_TYPE` | `Debug` | `Release` is faster, for a game. `Debug` is for work on the server |
| `TINYMUSH_INSTALL` | `personal` | `personal` or `system`: see [Several Games on One Computer](#several-games-on-one-computer) |
| `CMAKE_INSTALL_PREFIX` | `game/` or `/usr/local` | Where to install. The default depends on the kind of installation |
| `TINYMUSH_NATIVE` | `ON`, `OFF` for `system` | A `Release` build uses all the instructions of this processor |
| `TINYMUSH_USE_CCACHE` | `ON` | Use ccache for faster rebuilds |
| `TINYMUSH_USE_LTO` | `ON` | Enable link-time optimization (Release only) |
| `TINYMUSH_PRESERVE_CONFIGS` | `ON` | Preserve existing config files during install |
| `TINYMUSH_BACKUP_CONFIGS` | `ON` | Backup configs before upgrading |
| `USE_LMDB` | `ON` | Keep the database in LMDB |
| `USE_MEMORY` | `OFF` | Keep the whole database in memory. Set `USE_LMDB` to `OFF` too |
| `USE_GDBM` | `OFF` | Keep the database in GDBM. Set `USE_LMDB` to `OFF` too |
| `USE_SSH` | `ON` | Build `netmush-ssh`, if `libssh` is there |
| `USE_TLS` | `ON` | Build `netmush-tls` and `netmush-api`, if OpenSSL is there |
| `USE_SQLITE` | `ON` | Build `netmush-sqlite`, if SQLite is there |
| `USE_PGSQL` | `ON` | Build `netmush-pgsql`, if the library of PostgreSQL is there |
| `USE_MYSQL` | `ON` | Build `netmush-mysql`, if the library of MariaDB is there |

With `TINYMUSH_NATIVE`, build on the computer that runs the game, or on the same model of processor: the server may not run on another one.

### Change the Database

Three engines can keep the database. You choose one when you build the server:

| Engine | Options | Files in `db/` | |
|---|---|---|---|
| LMDB | none | `netmush.db.lmdb/` | The default. The system keeps in memory what the game uses |
| Memory | `-DUSE_LMDB=OFF -DUSE_MEMORY=ON` | `netmush.db.mem` | The whole database is in memory, as in the first versions of TinyMUSH. It needs no library, and it is faster when the softcode reads many objects |
| GDBM | `-DUSE_LMDB=OFF -DUSE_GDBM=ON` | `netmush.db` | At the end of its life: only for an old game, until you change |

With the database in memory, the disk receives the changes every `db_commit_interval` seconds (5 by default), as with LMDB: a crash or a power failure does not lose more. The server needs enough memory for all the texts of the game: `@list memory` shows the size of `Database in memory`. Once in a while, when its file has too many old records, the server writes a new one, and the game waits for it: this is only visible with a very large database. `dbconvert` cannot read the database while the game runs: use `@dump/flatfile`.

A server only reads the database that it was built for, and refuses to start when it finds the one of another engine. So the change goes through a flatfile:

1. Stop the server, and copy the `game` directory somewhere safe.
2. In `game`, export the database with the **old** server:

   ```bash
   mkdir ../migration
   ./dbconvert --file ../migration/netmush.db.FLAT db/netmush.db
   ```

3. In the root of the sources, build the new one. This example changes to LMDB. Give the three options, because CMake remembers the ones of the last build:

   ```bash
   cmake -S . -B build -DUSE_LMDB=ON -DUSE_MEMORY=OFF -DUSE_GDBM=OFF
   cmake --build build --target install-upgrade
   ```

4. In `game`, load the flatfile. The mail and the channels come with it:

   ```bash
   ./netmush --load-flatfile ../migration/netmush.db.FLAT
   ```

## Module Configuration

Modules are enabled/disabled in `modules.cmake`:

```cmake
# List modules here; enable by leaving uncommented, disable by prefixing with '#'
add_subdirectory(src/modules/mail)
add_subdirectory(src/modules/comsys)
add_subdirectory(src/modules/agent)
add_subdirectory(src/modules/sql)
add_subdirectory(src/modules/bbs)
add_subdirectory(src/modules/space)
#add_subdirectory(src/modules/skeleton)
```

After a change in `modules.cmake`, build and install again:

```bash
cmake -S . -B build
cmake --build build --target install-upgrade
```

`game/configs/netmush.conf` lists the modules to load when the server starts:

```
module mail
module comsys
```

The [agent module](src/modules/agent/README.md) is compiled but not loaded by default. It lets local programs use the game without Telnet. So are the modules for [SQL](#sql), the [bulletin board](src/modules/bbs/README.md) and the [space engine](src/modules/space/README.md).

See [docs/Code/MODULES.md](docs/Code/MODULES.md) for module development.

## Starting the Server

### In the Background

```bash
cd game
./netmush
```

### In the Foreground

With `-d`, the server stays in the terminal, for example to use a debugger:

```bash
cd game
./netmush -d
```

### With systemd

`game/systemd/tinymush.service` is a service for systemd. It runs the game as the user `tinymush`, who must own the `game` directory: change this line if you use another account. Then:

```bash
sudo cp game/systemd/tinymush.service /etc/systemd/system/
sudo systemctl daemon-reload
sudo systemctl enable --now tinymush
```

### Open the Firewall

The players come from the internet only if your firewall accepts the ports of the game. For UFW, the firewall of Ubuntu and Debian, `game/ufw/tinymush` describes them (`/usr/local/share/tinymush/ufw/tinymush` in a system installation). If your ports are not 6250, 6222, 6223 and 6224, change them in the copy:

```bash
sudo cp game/ufw/tinymush /etc/ufw/applications.d/
sudo ufw allow TinyMUSH           # Telnet
sudo ufw allow "TinyMUSH SSH"     # only with ssh_port
sudo ufw allow "TinyMUSH TLS"     # only with tls_port
sudo ufw allow "TinyMUSH API"     # only with api_port and a certificate
sudo ufw status
```

- If UFW was not active, accept your own access to the computer before you type `sudo ufw enable`, for example with `sudo ufw allow OpenSSH`.
- These rules are for IPv4 and IPv6. If you change a port later, change it in `/etc/ufw/applications.d/tinymush` too, then type `sudo ufw app update TinyMUSH` (or the name of the other profile) and `sudo ufw reload`: without the second command, nothing changes.
- With firewalld: `sudo firewall-cmd --permanent --add-port=6250/tcp`, then `sudo firewall-cmd --reload`.
- Many hosting companies have a firewall of their own: open the same ports on their web site.

### Check That It Runs

```bash
ps aux | grep mush
ss -tln | grep 6250
tail -f game/logs/netmush.log
```

`netmush` is the game. It starts other programs, watches them, and starts them again if they stop. They stop with it: never start or stop them yourself.

| Program | Work |
|---|---|
| `netmush-telnet` | Connections of the players |
| `netmush-ssh` | The same with [SSH](#ssh), if the game accepts it |
| `netmush-tls` | Telnet [with TLS](#telnet-with-tls), if the game accepts it |
| `netmush-api` | [Public API](#public-api) and web client, if the game accepts it |
| `netmush-dns` | Finds the names of the hosts of the players |
| `netmush-password` | Hashes the passwords, which takes time on purpose |

They read no file of the game: it gives them what they need.

## Initial Setup

After first start:

1. Connect as God: `telnet localhost 6250`
2. Login: `connect #1 potrzebie`
3. Change the password: `@password potrzebie=<new password>`
4. Set the name of the game (`mush_name`) and the other parameters in `configs/netmush.conf`. `wizhelp <parameter>` describes each of them

## SSH

With Telnet, everybody on the way can read the passwords and the rest. SSH encrypts them, and most computers have a client. To accept it:

1. Install `libssh` ([prerequisites](#prerequisites)) before you build. CMake then says `SSH: netmush-ssh`, and the installation has the program `netmush-ssh`.
2. Give it a port in `configs/netmush.conf`, for example `ssh_port 6222`, then `@restart`.
3. Open this port in [your firewall](#open-the-firewall).

The players connect with:

```bash
ssh -p 6222 Name@your.game.address
```

- The password is the one of the player in the game. Write `"Joe Smith"@your.game.address` for a name with a space.
- With a public key, no password is needed: a player adds it once in the game, with `@sshkey/add <password>=<line of the .pub file>`. See `help @sshkey`.
- The names `guest` and `new` lead to the login screen, to visit the game or to create a player.
- SSH only gives access to the game: no command, no file, no tunnel. It has nothing to do with the accounts of the computer, nor with its own SSH server on port 22.
- `WHO` shows to the wizards who uses Telnet and who uses SSH.

The game keeps the key of its SSH server, made at the first start, in `db/ssh_host_key`. The backups have it since v4.0.0.1289. **Keep this file when you move the game**: with another key, the clients of all the players warn them of a possible attack. The log gives its fingerprint, which you can publish:

```bash
grep "of the server: SHA256" logs/netmush.log
```

## Telnet with TLS

Most clients made for MUSHes do not have SSH, but many have TLS (also called SSL). It also encrypts everything. It needs a certificate, which proves that your game is the right one.

1. Install OpenSSL ([prerequisites](#prerequisites)) before you build. CMake then says `TLS: netmush-tls`, and the installation has the program `netmush-tls`.
2. Get a certificate for the name of your game, for example a free one from [Let's Encrypt](https://letsencrypt.org/).
3. Put a copy of the certificate and of its key in a directory `tls` of the game, that only the account of the game can read.
4. Add to `configs/netmush.conf`, then `@restart`:

   ```
   tls_port 6223
   tls_certificate tls/fullchain.pem
   tls_key tls/privkey.pem
   ```

5. Open this port in [your firewall](#open-the-firewall).

Only root can read the files of Let's Encrypt, so the game cannot use them directly. With `certbot`, a script in `/etc/letsencrypt/renewal-hooks/deploy/` copies them after each renewal. Give it the right to run, and change the address, the account and the directory:

```bash
#!/bin/sh
# The other certificates of this computer are not for the game
[ "${RENEWED_LINEAGE##*/}" = your.game.address ] || exit 0
install -d -o tinymush -m 700 /home/tinymush/TinyMUSH/game/tls
install -o tinymush -m 600 "$RENEWED_LINEAGE/fullchain.pem" "$RENEWED_LINEAGE/privkey.pem" /home/tinymush/TinyMUSH/game/tls/
```

- The game sees the new files by itself: no restart, and nobody is disconnected. The log gives the end date of the certificate.
- The backups of the game do not have these files.
- A certificate that you make yourself also encrypts, but the clients warn the players, or refuse it.
- To try it: `openssl s_client -connect your.game.address:6223`.
- The texts are not compressed on this port: the size of a compressed text can tell what is in it.

## Public API

Players can use the game with a web browser, and programs with WebSocket, from other computers. It is off by default. [docs/API.md](docs/API.md) explains how to start it, and describes its messages.

## SQL

The softcode can use a SQL database, with `@sql`, `sql()` and others: for example to share data with a web site. The database is SQLite, a file next to the database of the game: there is no server to install.

1. Install `libsqlite3-dev` ([prerequisites](#prerequisites)) before you build. CMake then says `SQL: netmush-sqlite`, and the installation has the program `netmush-sqlite`.
2. Add the line `module sql` to `configs/netmush.conf`, then `@restart`. An old configuration with `module db_sql` works too.
3. Only #1 can use it. To let a player or an object do it: `@power <object>=use_sql`. This gives access to **all** the SQL data.

- The database is `db/netmush.sqlite`. The parameter `sql_database` changes its name. If you already have a file, give it this name while the game is stopped.
- A long query does not stop the game: see `help @sql`, `help sql()`, `help sqltrigger()`, `wizhelp sql_wait` and `wizhelp sql_timeout`.
- Another program of the same computer can use the file at the same time. It must not keep it locked: the queries of the game fail meanwhile.
- `@backup` has this file. To restore it, stop the game, remove `db/netmush.sqlite`, `db/netmush.sqlite-wal` and `db/netmush.sqlite-shm`, then copy the one of the backup to `db/`. To copy the file by yourself while the game runs, use `sqlite3 db/netmush.sqlite ".backup copy.sqlite"`: a simple copy can miss the last changes.

### SQL with a Server

The game can use a PostgreSQL, MySQL or MariaDB server instead of SQLite, for example the one of your web site.

1. Install the library before you build. CMake then says `SQL: netmush-pgsql` or `SQL: netmush-mysql`.

   | Server | Ubuntu and Debian | macOS |
   |--------|-------------------|-------|
   | PostgreSQL | `libpq-dev` | `brew install libpq` |
   | MySQL, MariaDB | `libmariadb-dev` | `brew install mariadb-connector-c` |

2. Create a database, and an account **that only has rights on this database**. Never give the game an administrator account: who has `use_sql` can do all that this account can do, also read the files of the server.

   ```sql
   -- PostgreSQL
   CREATE ROLE mush LOGIN PASSWORD 'choose a password';
   CREATE DATABASE mush OWNER mush;

   -- MySQL, MariaDB
   CREATE DATABASE mush CHARACTER SET utf8mb4;
   CREATE USER mush@localhost IDENTIFIED BY 'choose a password';
   GRANT ALL ON mush.* TO mush@localhost;
   ```

3. In `configs/netmush.conf`, then `@restart`:

   ```
   module sql
   sql_engine pgsql
   sql_database mush
   sql_username mush
   sql_password choose a password
   ```

   `sql_engine` is `pgsql`, `mysql` or `mariadb`. This file has the password: only the account of the game should read it (`chmod 600`).

- **`@backup` does not have this database.** Use the tools of the server: `pg_dump` or `mariadb-dump`.
- The server is on the same computer, unless `sql_host` has the name of another one. The connection uses TLS if the server has it, but the certificate is not checked: use a private network or a tunnel between the two.
- If the server is stopped or slow, the game goes on: the queries fail, then work again when it is back.

## IPv6

A new game accepts IPv4 and IPv6 on the same ports. A game made before v4.0.0.1294 only accepts IPv4. To add IPv6:

1. Look at the site rules of `configs/netmush.conf` (`forbid_site`, `register_site`...). **A rule for IPv4 addresses does not stop IPv6**: a game that only forbids IPv4 networks becomes open to IPv6. `0.0.0.0/0` is everybody, and `::/0` all of IPv6. See `wizhelp site lists`.
2. Write `ipv6 yes` in `configs/netmush.conf`.
3. Stop the game, then start it again. `@restart` is not enough.
4. Open the ports for IPv6 in [your firewall](#open-the-firewall), then give the name of the game an `AAAA` record.

## Configuration Files

Located in `game/configs/`:

- `netmush.conf` - Main server configuration
- `alias.conf` - Command aliases
- `compat.conf` - Compatibility settings

Edit these after installation, then `@restart` or restart the server.

## Common Issues

### Build Errors

- A library is missing: install the [prerequisites](#prerequisites).
- CMake keeps old settings: delete the `build` directory, and start again from the first command.

### Runtime Errors

**Port already in use:**
- Change `port` in `netmush.conf`
- Or stop the other server: `kill $(cat netmush.pid)` in its `game` directory

**Database damaged by a write error (GDBM):**

After a write error, such as a full disk, the server stops and then refuses to open its database. The log explains what to do. Correct the cause, then recover the database:

```bash
cd game
mv db/netmush.db db/netmush.db.damaged
./recover -i db/netmush.db.damaged -o db/netmush.db
./netmush
```

If `recover` fails, or if something is missing, load the last backup. The changes made after it are lost:

```bash
mkdir restore
tar xf backups/netmush_<date>.txz -C restore
./netmush --load-flatfile restore/netmush.db.FLAT
```

This also restores the mail and the channels of the backup. To keep those of `db/`, which can be more recent, add `--modules skip`.

**Module fails to load:**
- Check `module <name>` is in `netmush.conf`
- Verify `.so` exists in `game/modules/`
- If the log says that it was compiled for another version, install it again with `install-upgrade`. An installation tells which files of `game/modules/` it did not write: remove those that you do not use any more
- Check logs: `tail game/logs/netmush.log`

## Database Restoration

### Loading from Flatfile

A flatfile is the whole database in a text file. `--load-flatfile` loads it when the server starts, to restore a backup or to move a game to another computer.

**Usage:**
```bash
./netmush --load-flatfile <path/to/flatfile> [CONFIG-FILE]
```

**Examples:**

Load a flatfile with default config:
```bash
./netmush --load-flatfile ./backups/netmush.db.FLAT
```

Load with specific config file:
```bash
./netmush --load-flatfile ./backups/netmush.db.FLAT ./configs/netmush.conf
```

Load in debug mode (no fork):
```bash
./netmush -d --load-flatfile ./backups/netmush.db.FLAT
```

The flatfile replaces the whole database, then the server runs normally.

**Mail and Channels:**

`@dump/flatfile`, `@backup` and `dbconvert --file` write one more flatfile for each module that has data, such as `netmush_mod_mail.FLAT` and `netmush_mod_comsys.FLAT`. The server loads those that are in the same directory as the flatfile of the game. The previous files of `db/` are kept with the extension `.old`.

These files refer to objects by number, so they go with one flatfile of the game. If one of them is damaged, or if the flatfile of the game is not the one written with it, even after a small change by hand, the server refuses to start and changes nothing. You can then add:

- `--modules skip`: load only the game, and keep the present mail and channels.
- `--modules force`: load files from another dump. A damaged file is still refused.

**Important Notes:**

- Stop the server, and copy the current database before you load a flatfile: `cp -r db db.backup`
- The server reads its own flatfiles (typically `*.FLAT` files) and those of TinyMUSH 3. For TinyMUX, PennMUSH, RhostMUSH and TinyMUSH 2.2, [convert](docs/CONVERTING.md) them first. The [same page](docs/CONVERTING.md#leaving-tinymush-4) says how to take a game to another server
- A flatfile has a checksum. If you change it by hand, replace its last line with `+END` alone. See the [format](docs/Code/FLATFILE_FORMAT.md)
- For TinyMUSH 3, or TinyMUSH 4 before v4.0.0.1072, write the older format: `./dbconvert -3 -q --file old.flat db/netmush.db`
- If the flatfile does not exist, is incomplete or is damaged, the server stops with an error, and the current database does not change

**Related Commands:**

- Database conversion: `netmush --dbconvert`, or `dbconvert`. Stop the server first
- Recovery of a damaged GDBM database: `recover`, or `netmush --recover`
- Minimal database: `netmush -m`

## Directory Structure

### Repository Layout

```
TinyMUSH/
├── CMakeLists.txt          Main build configuration
├── modules.cmake           Module enable/disable list
├── build/                  Build artifacts (generated)
├── game/                   Installed game directory
├── src/
│   ├── netmush/           Core server sources
│   │   └── slaves/        Programs that the server starts: connections, passwords, names of the hosts
│   ├── modules/           Loadable modules
│   │   ├── mail/          Mail system module
│   │   ├── comsys/        Communication channels
│   │   ├── agent/         AI agents and local programs
│   │   ├── sql/           SQL databases for the softcode
│   │   ├── bbs/           Bulletin board
│   │   ├── space/         Space engine
│   │   └── skeleton/      Template for new modules
│   ├── configs/           Configuration templates
│   ├── scripts/           Converters for other databases
│   ├── docs/              Help files and texts of the game
│   ├── systemd/           systemd service templates
│   └── ufw/               Ports of the game, for the firewall UFW
├── docker/                 The game in a container
├── docs/                   Documents: README.md lists them
│   └── Code/              For those who change the server
└── scripts/               Tests, and clients of the agent module
    └── regression/        Regression tests
```

### Game Directory Layout (after install)

```
game/
├── netmush                 Server executable
├── netmush-telnet          Connections of the players: the server starts it
├── netmush-ssh             The same for SSH, if libssh was there
├── netmush-tls             The same for Telnet with TLS, if OpenSSL was there
├── netmush-api             Public API, if OpenSSL was there
├── netmush-dns             Names of the hosts: the server starts it
├── netmush-password        Hashes of the passwords: the server starts it
├── netmush-sqlite          SQL database, if SQLite was there: the module sql starts it
├── netmush-pgsql           The same for PostgreSQL, if its library was there
├── netmush-mysql           The same for MySQL and MariaDB, if their library was there
├── netmush.pid             Process ID file
├── backups/                Database backups
├── configs/                Configuration files
│   ├── netmush.conf       Main configuration
│   ├── alias.conf         Command aliases
│   └── compat.conf        Compatibility settings
├── db/                     Database files
├── docs/                   Installed documentation
├── logs/                   Server logs
├── modules/                Compiled module .so files
├── scripts/                Converters for other databases
├── systemd/                systemd service file
└── ufw/                    Ports of the game, for the firewall UFW
```

## Backup and Recovery

### Make a Backup

`@backup` in the game, or `kill -INT $(cat netmush.pid)` in the `game` directory, makes `backups/netmush_<date>.txz` while the game runs. This archive has the flatfiles of the game and of its modules, the configuration, the texts, and the key of the server for [SSH](#ssh). Keep it secret. Its file `netmush.backup` tells which game and which version of the server made it, and `SHA256SUMS` has the checksums of its files. The game can freeze while it is made. Old archives are not deleted.

To do it each day, use `@daily` on God (#1), at the hour of `events_daily_hour` (7 by default):

```
@daily me = @backup
```

Or cron:

```bash
0 3 * * * cd /path/to/game && kill -INT $(cat netmush.pid)
```

Keep copies on another computer.

Do not copy `db/` while the server runs: the copy can be incomplete. Stop the server first.

### Restore a Backup

In the `game` directory, with the server stopped:

```bash
mkdir restore
tar xf backups/netmush_<date>.txz -C restore
(cd restore && sha256sum -c SHA256SUMS)
cp -r db db.backup
./netmush --load-flatfile restore/netmush.db.FLAT
```

The third line checks the files: each one must be `OK`. On macOS, the command is `shasum -a 256 -c SHA256SUMS`. The archives made before v4.0.0.1289 do not have this list.

On another computer, also put back the key for [SSH](#ssh) before you start the server, or the clients of the players warn them:

```bash
cp -p restore/ssh_host_key db/
```

[Loading from Flatfile](#loading-from-flatfile) explains what happens to the mail and the channels.

### Flatfiles Only

To write only the flatfiles, `backups/netmush.db.FLAT` and those of the modules, use `@dump/flatfile` or `kill -USR2` instead.

## Upgrading

For a game made by [the installer](#the-installer), type `./tinymush update`. For the others:

1. Read [CHANGELOG.md](CHANGELOG.md#versions) for what changed.
2. Make a backup with `@backup`, then stop the server with `@shutdown`.
3. In the root of the sources:

   ```bash
   git pull
   cmake -S . -B build
   cmake --build build --target install-upgrade
   ```

4. Compare your `game/configs/netmush.conf` with the new `netmush.conf.example`.
5. Start the server.

## More Help

[All the documents](docs/README.md), [questions](docs/FAQ.md), [known bugs](KNOWN_BUGS.md), [security](SECURITY.md), [issues](https://github.com/TinyMUSH/TinyMUSH/issues), or tinymush@googlegroups.com. To work on the server itself, see [CONTRIBUTING.md](CONTRIBUTING.md#development-setup).

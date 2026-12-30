# TinyMUSH 4

[![Server Tests](https://github.com/TinyMUSH/TinyMUSH/actions/workflows/server-tests.yml/badge.svg?branch=master)](https://github.com/TinyMUSH/TinyMUSH/actions/workflows/server-tests.yml)
[![CodeQL](https://github.com/TinyMUSH/TinyMUSH/actions/workflows/update-codeql.yml/badge.svg)](https://github.com/TinyMUSH/TinyMUSH/actions/workflows/update-codeql.yml)
[![Doxygen](https://github.com/TinyMUSH/TinyMUSH/actions/workflows/update-doxygen.yml/badge.svg)](https://github.com/TinyMUSH/TinyMUSH/actions/workflows/update-doxygen.yml)

TinyMUSH is a server for text worlds that several people share: they explore, talk, build, and program objects in the game with its own language, the softcode. TinyMUSH 4 continues TinyMUSH 3, with the same softcode, on a code base brought up to date.

**Status:** alpha, in active development. Make backups, and read the [known bugs](KNOWN_BUGS.md) before you open a game.

- [Quick Start](#quick-start)
- [Features](#features)
- [What Changed Since TinyMUSH 3](#what-changed-since-tinymush-3)
- [Documentation](#documentation)
- [Project History](#project-history)
- [Help and Contributions](#help-and-contributions)

## Quick Start

TinyMUSH runs on Linux and macOS. On Windows, use [WSL2](INSTALL.md#windows).

```bash
# Tools and libraries (Ubuntu, Debian)
sudo apt install git build-essential cmake libcrypt-dev liblmdb-dev libgdbm-dev libpcre2-dev libutf8proc-dev libssh-dev libsqlite3-dev zlib1g-dev libssl-dev

# Build, and install to the directory game/
git clone https://github.com/TinyMUSH/TinyMUSH.git
cd TinyMUSH
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target install-upgrade

# Start the server, in the background
cd game
./netmush
```

Connect with `telnet localhost 6250`, then log in as God and change the password at once, because everybody knows this one:

```
connect #1 potrzebie
@password potrzebie=<new password>
```

[INSTALL.md](INSTALL.md) explains the rest: macOS, options, modules, backups and upgrades.

## Features

- **Softcode** with more than 400 functions, `$` commands, locks, zones and parents
- **Permissions** with flags, powers, locks and quotas
- **Mail and channels**, in modules loaded by default
- **Database** in [LMDB](https://www.symas.com/mdb), saved every few seconds, with text exports (flatfiles) and backups while the game runs
- **Configuration** in a text file. Many parameters can also change during the game with `@admin`
- **Several games** can share one installation of the server, with their own data, configuration and texts
- **Modules** in C, to add commands, functions or network protocols without a change to the server
- **Restart** without losing the connections, with `@restart`, and after a crash when it is possible
- **API** for local programs: bots, web gateways, administration scripts, and AI assistants that play a character

## What Changed Since TinyMUSH 3

- The build uses CMake, and the code is C17.
- LMDB replaces GDBM. GDBM still works, but it is at the end of its life: do not choose it for a new game. See [how to change](INSTALL.md#change-the-database).
- Flatfiles have a new format, with a checksum: a damaged file is refused. The flatfiles of TinyMUSH 3 can still be loaded.
- Colors can have 24 bits.
- Memory is checked, and each change is tested with AddressSanitizer, hostile input and damaged files.

The softcode must work as in TinyMUSH 3.2. If it does not, [tell us](https://github.com/TinyMUSH/TinyMUSH/issues).

## Documentation

In the game, `help` describes the commands and functions, and `wizhelp` those of the wizards and the configuration.

**To run a game:**

| Document | Content |
|----------|---------|
| [INSTALL.md](INSTALL.md) | Installation, configuration, backups, upgrades |
| [docs/FAQ.md](docs/FAQ.md) | Lost password, log files, guests, marker flags and other questions |
| [docs/API.md](docs/API.md) | The web client, and the API for programs and web pages |
| [docs/PANELS.md](docs/PANELS.md) | The panels of the web client: gauges, buttons, map |
| [docs/SOUNDS.md](docs/SOUNDS.md) | The sounds and the music of the web client |
| [docs/CONVERTING.md](docs/CONVERTING.md) | Conversion of a TinyMUX or TinyMUSH 2.2 database |
| [docker/README.md](docker/README.md) | The game in a container |
| [SECURITY.md](SECURITY.md) | How to protect a game, and to report a vulnerability |
| [KNOWN_BUGS.md](KNOWN_BUGS.md) | Open problems, and what each version fixed |
| [NEWS.md](NEWS.md) | The main new features |

**To change the server:**

| Document | Content |
|----------|---------|
| [CONTRIBUTING.md](CONTRIBUTING.md) | Code guidelines, tests, pull requests |
| [Module Development Guide](docs/Code/MODULES_DEVELOPMENT.md) | How to write a module |
| [Commands and Registries](docs/Code/COMMANDS_AND_REGISTRIES_REFERENCE.md) | How to add a command, function, flag, power or attribute |
| [Memory and Strings](docs/Code/ALLOC_DOCUMENTATION.md) | Allocation and strings |
| [Flatfile Format](docs/Code/FLATFILE_FORMAT.md) | What a flatfile contains |
| [Source code documentation](https://tinymush.github.io/TinyMUSH/) | Made by Doxygen from the source code |

**Modules:** [mail](src/modules/mail/) and [comsys](src/modules/comsys/) (channels) are loaded by default. [agent](src/modules/agent/README.md), for AI agents and local programs, is compiled, but not loaded. [bbs](src/modules/bbs/README.md), a bulletin board, is compiled, but not loaded either. [skeleton](src/modules/skeleton/README.md) is an example to copy.

## Project History

TinyMUSH 3 came from the merger of TinyMUSH 2.2 and TinyMUX, by:

- David Passmore
- Lydia Leong (lead developer of 3.1 and 3.2)
- Robby Griffin (since 3.0 beta 18)
- Scott Dorr (since 3.0 beta 23)
- Eddy Beaupré (since 3.1 p1, and TinyMUSH 4)

Its versions are 3.0 (the merger), 3.1 and 3.2. Version 3.3 was never released. The [changes of the old versions](docs/Historical/ChangeLog.History.md) and [everybody who took part](AUTHORS.md) have their own pages.

## Help and Contributions

- Questions and bugs: read [INSTALL.md](INSTALL.md) and [KNOWN_BUGS.md](KNOWN_BUGS.md), then look at the [issues](https://github.com/TinyMUSH/TinyMUSH/issues) or write to tinymush@googlegroups.com.
- Security problems: report them [in private](SECURITY.md#reporting-a-vulnerability).
- Contributions are welcome: see [CONTRIBUTING.md](CONTRIBUTING.md) and the [code of conduct](CODE_OF_CONDUCT.md).

TinyMUSH is distributed under the Artistic License: see [COPYING.md](COPYING.md).

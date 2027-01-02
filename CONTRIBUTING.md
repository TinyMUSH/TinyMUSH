# Contributing to TinyMUSH

Thank you for your interest in contributing to TinyMUSH! This document provides guidelines and instructions for contributing to the project.

## Table of Contents

- [Code of Conduct](#code-of-conduct)
- [How to Contribute](#how-to-contribute)
  - [Reporting Bugs](#reporting-bugs)
  - [Suggesting Features](#suggesting-features)
  - [Security Vulnerabilities](#security-vulnerabilities)
- [Development Setup](#development-setup)
- [Code Guidelines](#code-guidelines)
- [Testing](#testing)
- [Pull Request Process](#pull-request-process)
- [Module Development](#module-development)

## Code of Conduct

Be respectful and constructive, help newcomers, and stay on the subject of TinyMUSH. The [Code of Conduct](CODE_OF_CONDUCT.md) gives the details.

## How to Contribute

### Reporting Bugs

Before creating a bug report:
1. Check [KNOWN_BUGS.md](KNOWN_BUGS.md) for known issues
2. Search [existing issues](https://github.com/TinyMUSH/TinyMUSH/issues) to avoid duplicates
3. Test with the latest version if possible

When filing a bug report, include:
- **TinyMUSH version**: Output of the `version` command
- **Operating system**: Distribution and version (such as Ubuntu 24.04 or macOS 15)
- **Build configuration**: Debug or Release, any custom CMake flags
- **Steps to reproduce**: Clear, numbered steps to reproduce the issue
- **Expected behavior**: What should happen
- **Actual behavior**: What actually happens
- **Error messages**: Complete error output, logs, or stack traces
- **Configuration**: Relevant sections of netmush.conf if applicable

**Example:**

```
**TinyMUSH Version:** 4.0.0.1704
**OS:** Ubuntu 24.04 LTS
**Build:** Debug build with default CMake options

**Steps to Reproduce:**
1. Start server with default config
2. Connect as #1
3. Execute: think structure(test,x y,i i,0 0)
4. Execute: think construct(named,test,x y,1 2,~)

**Expected:** Should create structure successfully
**Actual:** Server crashes with SIGSEGV

**Error Log:**
[see attached netmush.log]
```

### Suggesting Features

Feature requests are welcome! Please:
- Check if the feature already exists or is planned
- Explain the use case and benefits
- Consider backward compatibility implications
- Be open to discussion about implementation approaches

### Security Vulnerabilities

**Do NOT report security vulnerabilities through public GitHub issues.**

[SECURITY.md](SECURITY.md#reporting-a-vulnerability) explains how to report them.

## Development Setup

### Prerequisites

Install the [libraries and tools of the installation guide](INSTALL.md#prerequisites), all of them: the tests skip what was not built.

**Optional but recommended:**
```bash
# For faster builds
apt install ccache ninja-build

# For debugging
apt install gdb
```

### Fork and Clone

1. Fork the repository on GitHub
2. Clone your fork:
```bash
git clone https://github.com/YOUR_USERNAME/TinyMUSH.git
cd TinyMUSH
```

3. Add upstream remote:
```bash
git remote add upstream https://github.com/TinyMUSH/TinyMUSH.git
```

### Build for Development

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --target install-upgrade
```

The game is installed in `game/`. Use a separate copy of the sources if this directory holds a game that matters.

To run the server in a debugger:

```bash
cd game
gdb --args ./netmush -d
```

### Running Tests

```bash
# Build and install
cmake -S . -B build
cmake --build build --target install-upgrade

# Server tests, then all the regression tests (only needs Python 3)
python3 scripts/server_tests.py game
python3 scripts/server_tests.py game --only regression
```

These tests run on copies of the `game` directory, which is not modified.

The regression tests use the [agent module](src/modules/agent/README.md), and take a few seconds. Add `--telnet` to run them through Telnet, like a player: this takes several minutes, and needs `telnetlib3`: `python3 -m venv venv`, then `source venv/bin/activate` and `pip install -r scripts/requirements.txt`.

`scripts/characters_test.py build` checks the functions on UTF-8 characters. `scripts/install_test.sh` checks the personal installation, and `scripts/system_install_test.py` the system one. Both build in a temporary directory.

`scripts/quality.py` looks for defects without running the server, and shows only those that your commits add to `origin/master`. Run it before a pull request that changes C, Python or shell code. It uses CodeQL, clang-tidy, cppcheck, the analyzer of GCC, ruff and shellcheck, all on your computer. `--install` puts most of them in `~/.cache/tinymush-quality`; cppcheck and GCC come from your system. It takes a few minutes when the C code changes, and some of what it says is wrong: read the code before you correct it.

### Checks on GitHub

| Workflow | Runs on | What it does |
|---|---|---|
| `server-tests.yml` | pull requests, `master` | builds four variants (AddressSanitizer, Release, GDBM, database in memory), then runs the installation, server and regression tests on each |
| `update-codeql.yml` | pull requests, `master`, each week | security analysis |
| `update-doxygen.yml` | pull requests, `master` | builds the documentation, and publishes it from `master` |
| `regression-telnet.yml` | each week, by hand | runs the regression tests through Telnet |
| `build-test-macos-latest.yml` | by hand | builds on macOS |

## Code Guidelines

The code is C17, and also compiles as C23, without a new warning. So use nothing that only C23 has, and write `(void)` for a function without arguments. To try it: `-DCMAKE_C_STANDARD=23`. The build asks for `-Wall -Wextra` and a few more: a warning is corrected, not silenced.

### Files and Functions

- Give each file one role. Around 1000 lines, look for a way to split it, unless it is a table.
- Name the files `<prefix>_<component>.c`, such as `eval_parse.c`, and add them to `src/netmush/CMakeLists.txt`. The prefixes are:

  | Prefix | Content |
  |---|---|
  | `core_` | start and stop, timer, log, signals, memory, hash tables, strings, backups |
  | `conf_` | configuration, loading of the modules, tables of names |
  | `net_` | connections, input and output, login, `WHO` |
  | `ansi_` | colors |
  | `db_` | database, attributes, flatfiles, checks |
  | `object_`, `player_` | flags, powers, locks, names, messages to objects; players |
  | `eval_` | evaluation of expressions |
  | `functions_` | softcode functions, by family: `functions_list_sort.c` |
  | `queue_` | queue of commands |
  | `command_` | how commands work: parsing, permissions, hooks, `@list` |
  | `cmd_` | the commands themselves: `cmd_look.c` |

  `src/netmush/slaves/` has the slaves: the programs that the game starts, and that stop with it. `control.c` is common to all: start, and messages with the game. `dns.c` makes `netmush-dns` and `password.c` makes `netmush-password`. `telnet.c` makes `netmush-telnet`, and `netmush-tls` with `tls.c`. `ssh.c` makes `netmush-ssh`. `api.c` makes `netmush-api`, with `tls.c` too, and with the web client: `client.cmake` puts the files of `client/` in the program. In these files, write the texts of the game with `textContent`, never as HTML. They share `connection.c`, and the functions of the characters with the server.

  These programs read no file of the game: they ask it for their settings. `messages.h` describes what they say to each other. To give them a new setting, add its name there and a line to the table `settings` of `net_slaves.c`. Both sides ignore the names that they do not know, so only change `MESSAGES_VERSION` when an old program would misunderstand a message.

- Use `snake_case` for functions and variables, `UPPER_CASE` for macros. The functions of commands start with `do_`, those of softcode functions with `fun_`.
- Declare the public functions in the header of their group, such as `cmd_prototypes.h` for `cmd_look.c`, under the name of the file. `prototypes.h` includes all these headers: the `.c` files only need this one. A module includes `module.h`, which has everything. Declare the global variables in `externs.h`, the types in `typedefs.h`, the constants in `constants.h` and the macros in `macros.h`. What an object can do to another one, such as `Controls()` or `See_attr()`, is in `permissions.h`. Change the fields of an object with the functions of `object_fields.h`, such as `s_Location()`: the next save only writes the objects that they marked. Write a new test as a `static inline` function, not as a macro: a macro can evaluate an argument twice, and a debugger cannot enter it. Make everything else `static`.
- Headers use `#pragma once`.
- Remove code that is no longer used: Git keeps it.

### Style

- Keep the indentation of the file that you change. Most files use tabs, some use 4 spaces.
- Put braces on their own line, also around a single statement.
- Write comments with `/* */`. Explain why the code does something, when it is not obvious.
- Document every function with Doxygen, also the static ones, and put each file in a topic of `src/doxygen.dox` with `@ingroup`: the test `sourcecomments` checks it. Describe the parameters, except those that all the commands or all the functions of the softcode have.

```c
/**
 * @brief Tell a player who owns an object
 *
 * @param player Player to notify
 * @param thing  Object, can be invalid
 */
void show_owner(dbref player, dbref thing)
{
	if (!Good_obj(thing))
	{
		notify(player, "There is no such object.");
		return;
	}

	notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "Owner: %s", Name(Owner(thing)));
}
```

### Safety

Everything that comes from the network, from a player or from a file can be wrong or hostile.

- Allocate and write strings with the macros described in [Memory and Strings](docs/Code/MEMORY.md), not with `malloc()`, `free()`, `strcpy()`, `strcat()` or `sprintf()`.
- Never use a text that comes from a player as a format: write `"%s", text`.
- Check an object with `Good_obj()` before you use it, and the permissions of the player before you act.
- Any softcode that you run can destroy an object or close a connection. Check them again after it.
- Check the result of the system calls. `log_perror()` logs their errors, `log_write()` the other messages.

### Documents for Developers

[docs/README.md](docs/README.md#change-the-server) lists them: modules, commands, memory, flatfiles, and the choices behind the server. Read the part of [DESIGN.md](docs/Code/DESIGN.md) about what you change.

## Testing

Each fix and each feature needs a test. There are three kinds:

- **Regression tests**, for softcode functions and simple commands: one command per line, with a text that its output must contain. They are in `scripts/regression/`, by subject.
- **Server tests**, for everything else: several players, restarts, damaged files, hostile input. They are functions of `scripts/server_tests.py`.
- **Installer tests**, for `install.sh`: `scripts/installer_test.py` installs, updates and imports games in a temporary directory, in about two minutes. It needs an ordinary account, not root.

```
# scripts/regression/functions_math.conf
think add(1,2) | 3
```

[Running Tests](#running-tests) explains how to run them all. To run one file on a test game that is running, with the agent module or through Telnet:

```bash
python3 scripts/regression_test.py --socket game/netmush.sock -c scripts/regression/functions_math.conf
python3 scripts/regression_test.py -c scripts/regression/functions_math.conf
```

The commands run as #1 and change the game: do not use a game that matters.

For a change in memory management or in the network code, also run the server tests on a build with [AddressSanitizer](docs/Code/MEMORY.md#find-a-problem). GitHub does it for each pull request.

`scripts/telnet_decoder.py` shows the Telnet negotiation of a server.

## Pull Request Process

1. Start from an up-to-date `master`, in a branch of your own:

   ```bash
   git fetch upstream
   git checkout -b fix/my-subject upstream/master
   ```

2. Make your changes, with their tests.
3. [Run all the tests](#running-tests).
4. Update the documentation: the help in `src/docs/`, or in the directory of the module, and [CHANGELOG.md](CHANGELOG.md) for what changes in the game. A new document needs a line in [docs/README.md](docs/README.md).
5. Commit. Say what changed and why, and name the issue if there is one: `Fixes #123`.
6. Push the branch to your fork with `git push origin fix/my-subject`, then open the pull request on GitHub. Describe the change, what you tested, and what the owners of a game must do, if anything.

### Review Process

- Maintainers will review your PR
- Address any feedback or requested changes
- Once approved, your PR will be merged
- You may be asked to rebase if conflicts arise

## Module Development

The [skeleton module](src/modules/skeleton/README.md) is there to be copied. The [Module Development Guide](docs/Code/MODULES.md) explains the rest.

## Getting Help

- **Documentation**: [docs/README.md](docs/README.md)
- **Issues**: Search [GitHub issues](https://github.com/TinyMUSH/TinyMUSH/issues)
- **Email**: tinymush@googlegroups.com

## License

By contributing to TinyMUSH, you agree that your contributions will be licensed under the Artistic License. See [COPYING.md](COPYING.md) for details.

---

Thank you for contributing to TinyMUSH!

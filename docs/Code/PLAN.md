# Plan of the Work

Updated on January 1, 2027, after v4.0.0.1704.

What remains to do, and how we work. [DESIGN.md](DESIGN.md) tells how each part was made and why, and [CHANGELOG.md](../../CHANGELOG.md) what each version changed.

**No step is in progress.** All the steps of the plan are finished: see [below](#finished-steps).

## Not decided

Ideas noted on the way. Nothing starts without a decision.

- The look of the site of the web client: logo, colors, welcome text.
- A tool that imports the old messages of a board in softcode, such as the one of Myrddin, into the module `bbs`. For a game that comes to TinyMUSH 4 with its board.
- The web client tried in more browsers.
- `@if`, `isint()` and `@hook/ignore` of PennMUSH, and the messages of its `follow` (`@ofollow`, `@afollow`...).

## Only when there is a need

- 49 functions of more than 200 lines, the longest of 428 lines (`check_dead_refs()`).
- `atr_str()` and `atr_num()` answer with a static buffer, that the next call can change.
- `conf_nametabs.c` is mostly tables. Splitting the other files of more than 1000 lines is only useful if you already work on them.

## Dropped

- Native Windows version: a trial passed the tests, but the softcode was about three times slower than on Linux. On Windows, use WSL2.
- What was [not taken](DESIGN.md#not-taken) from TinyMUX and PennMUSH.

## Rules

The first rules are for the work on the files of `src/netmush`: each file has one clear role. Size is a hint, not a goal: about 1000 lines, unless the content is a table or belongs together.

1. **Move without changing.** A commit that moves code does nothing else. A cleanup, a new name or a fix goes in another commit.
2. **One branch and one pull request for each file that is split.**
3. **Keep the public functions**: same name, same parameters, declared in the `<prefix>_prototypes.h` of their group, under the name of the new file.
4. **Keep `static` what is static.** An internal function goes with those that use it. If two new files need it, think again about the split first.
5. **Remove the old copy in the same commit.** `command.c` stayed for 11 months next to the four files that replaced it. It was not compiled, and some vulnerabilities were only fixed in the new files.
6. **A bug found on the way** is noted, then fixed separately, with a test.
7. Add each new file to `NETMUSH_SOURCES` in `src/netmush/CMakeLists.txt`. Name: `<prefix>_<component>.c`, with a prefix of the table in [CONTRIBUTING.md](../../CONTRIBUTING.md#files-and-functions).

## Checks for each step

1. No compiler warning.
2. All the tests pass on the four builds of `.github/workflows/server-tests.yml` (AddressSanitizer, GDBM, memory, Release):

   ```bash
   python3 scripts/server_tests.py game
   python3 scripts/server_tests.py game --only regression
   ```

3. The code that moved is identical: `git diff --color-moved=dimmed-zebra` only shows the headers and the `#include` lines.
4. All the `.c` files of the directory are compiled. This command must show nothing:

   ```bash
   cd src/netmush && for f in *.c; do grep -qwF "$f" CMakeLists.txt || echo "$f"; done
   ```

5. If the tests do not cover a part that moves, add the test **before** the move.

## Finished Steps

| Step | Subject | What was chosen |
|---|---|---|
| 1 to 6 | The files, the functions, and the reading of the whole source | [The Code of the Server](DESIGN.md#the-code-of-the-server) |
| 7 | UTF-8 | [Characters](DESIGN.md#characters) |
| 8 | Programs for the connections, SSH, IPv6 | [Programs Beside the Game](DESIGN.md#programs-beside-the-game) |
| 9 | SQL | [SQL](DESIGN.md#sql) |
| 10, 19, 21 | Flags, help and bulletin board of the modules | [Modules](DESIGN.md#modules) |
| 11 | Additions to Telnet, TLS | [Telnet](DESIGN.md#telnet) |
| 12 | Public API | [Public API](DESIGN.md#public-api) |
| 13 | Characters of the AI | [Characters of the AI](DESIGN.md#characters-of-the-ai) |
| 14, 25, 26 | Web client: panels, mail, board, sounds | [Web Client](DESIGN.md#web-client) |
| 15 | Commands in the text | [Commands in the Text (Links)](DESIGN.md#commands-in-the-text-links) |
| 16, 17, 23, 24, 27 | Functions and commands of TinyMUX and PennMUSH | [Functions and Commands of TinyMUX and PennMUSH](DESIGN.md#functions-and-commands-of-tinymux-and-pennmush) |
| 16, 20 | Limits of the logins, login screens | [Logins](DESIGN.md#logins) |
| 16, 17 | History of the channels, events, warnings, suggestions | [Channels, Events and Checks](DESIGN.md#channels-events-and-checks) |
| 18 | Locks for the children | [Locks for the Children](DESIGN.md#locks-for-the-children) |
| 22 | Review with random commands | [Commands inside commands](DESIGN.md#commands-inside-commands) |
| 28 | The space engine | [The Space Engine](SPACE.md) |
| 29 | Games of TinyMUX and PennMUSH | [The Code of the Server](DESIGN.md#the-code-of-the-server) |
| 30 | Copies of the objects: `@recover`, `@snapshot` | [Copies of Objects](DESIGN.md#copies-of-objects) |
| 31 | Files of addresses, limit of new characters | [Logins](DESIGN.md#logins) |
| 32 | Time zones, pronouns chosen by the game | [Small functions](DESIGN.md#small-functions) |
| 33 | Flag `COST`: what a command costs | [Small functions](DESIGN.md#small-functions) |
| 34 | Five small functions of RhostMUSH | [Small functions](DESIGN.md#small-functions) |
| 35 | Games of RhostMUSH | [The Code of the Server](DESIGN.md#the-code-of-the-server) |
| 36 | Games that leave for TinyMUX, PennMUSH or RhostMUSH | [Leaving TinyMUSH 4](../CONVERTING.md#leaving-tinymush-4) |
| 37 | Database entirely in memory | [The Code of the Server](DESIGN.md#the-code-of-the-server) |

The complete text of each step, with the order of the work, is in the history of this page: `git show v4.0.0.1511:.github/prompts/plan-netmushRefactor.prompt.md`. The table of the old and new names of the files is in the one of v4.0.0.1460.

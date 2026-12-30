## Plan: incremental refactoring of src/netmush

Updated on December 30, 2026, after v4.0.0.1466.

**Goal:** files that each have one clear role, with no visible change of behavior. Size is a hint, not a goal: about 1000 lines per file, unless the content is a table or belongs together.

## Rules

1. **Move without changing.** A commit that moves code does nothing else. A cleanup, a new name or a fix goes in another commit.
2. **One branch and one pull request for each file that is split.**
3. **Keep the public functions**: same name, same parameters, declared in the `<prefix>_prototypes.h` of their group, under the name of the new file.
4. **Keep `static` what is static.** An internal function goes with those that use it. If two new files need it, think again about the split first.
5. **Remove the old copy in the same commit.** `command.c` stayed for 11 months next to the four files that replaced it. It was not compiled, and some vulnerabilities were only fixed in the new files.
6. **A bug found on the way** is noted, then fixed separately, with a test.
7. Add each new file to `NETMUSH_SOURCES` in `src/netmush/CMakeLists.txt`. Name: `<prefix>_<component>.c`, with a prefix of the table in [CONTRIBUTING.md](../../CONTRIBUTING.md#files-and-functions).

## Checks for each step

1. No compiler warning.
2. All the tests pass on the three builds of `.github/workflows/server-tests.yml` (AddressSanitizer, GDBM, Release):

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

## Status

`src/netmush` has 174 `.c` files and about 101,000 lines. 14 files have more than 1000 lines.

**Done:**
- Functions: `funstring`, `funstring_format`, `funmath`, `funmisc`, `funiter`, `funlist`, `funlist_advanced`
- Objects: `object`, `predicates`, `look`, `look_content`
- Evaluator: `eval`, with `eval_parse`, `eval_regs`, `eval_tcache`, `eval_gender` and `eval_subst`
- Commands: `command.c` replaced by `command_core`, `command_access`, `command_hooks` and `command_admin`, then removed
- All of step 1: `game`, `netcommon`, `db_flatfile`
- All of step 2: `set`, `create`, `db_attributes`, `walkdb`, `db_objects`, `command_admin`, `ansi`
- All of step 3: the twelve functions that were too long
- All of step 4: the check of the functions of the game
- All of step 5: the names of the files, the split headers, the private functions
- All of step 6: the reading of the whole source
- After the steps: the passwords of `create`, `@password` and the guests are calculated in the thread of the logins, and the modules `mail`, `comsys` and `api` are read, as in step 6

- All of step 7: the UTF-8 mode
- Step 8: the connections, with SSH, IPv6 and the slaves
- Step 9: SQL, with SQLite, PostgreSQL and MySQL/MariaDB
- Step 10: the flags and powers of the modules
- Step 11: the additions to Telnet, with TLS

**Next:** step 12, the public API

**Remaining:**

| Subject | State |
|---|---|
| 55 functions of more than 200 lines, the longest of 427 lines (`check_dead_refs()`) | only when there is a need |
| `atr_str()` and `atr_num()` answer with a static buffer, that the next call can change | only when there is a need |
| Access to the API from the network | see [step 12](#step-12-the-public-api) |
| Native Windows version | dropped after a trial that passed the tests: the softcode was about three times slower than on Linux. On Windows, use WSL2 |

## Step 1: the files that mix several roles

### 1. game.c: done

`game.c` (4060 lines) is split into `notify.c`, `attr_match.c`, `backup.c`, `dump.c`, `dbconvert.c` and `game.c`. Its `main` function was split in step 3.

### 2. netcommon.c: done

`netcommon.c` (3399 lines) is split into `net_output.c`, `net_login.c`, `net_who.c`, `net_site.c` and `netcommon.c`.

### 3. db_flatfile.c: done

`db_flatfile.c` (2422 lines) is split into `db_boolexp.c` (locks), `db_upgrade.c` (old formats), `db_records.c` (records of the database), `db_module.c` (files of the modules) and `db_flatfile.c`.

## Step 2: the other big files

Decide how to split a file after reading it.

| File | Lines before | Status | Split into |
|------|--------------|--------|------------|
| `set.c` | 2022 | done | `set_attr` (attributes), `set_name` (names, aliases), `set_owner` (owner, zone), `set_lock` (locks), `set` |
| `create.c` | 1782 | done | `create_object` (`@create`, `@pcreate`, `@robot`, `@parent`), `create_destroy` (`@destroy`), `create` (`@dig`, `@open`, `@link`, `@clone`) |
| `db_attributes.c` | 1713 | done | `db_attr_names` (names and numbers), `db_attr_list` (lists of the attributes of an object), `db_attributes` (read, write, inheritance) |
| `walkdb.c` | 1703 | done | `walkdb_search` (`@search`, `@mark`, `search()`), `walkdb_mark` (marks, `@floaters`), `olist` (lists of objects), `walkdb` (`@dolist`, `@find`, `@stats`, `@chownall`) |
| `db_objects.c` | 1681 | done | `db_admin` (`@fixdb`, `@attribute`), `db_values` (object numbers, values in the files), `db_restart` (state kept by `@restart`), `db_zone` (control through the zone), `db_objects` (names, size of the database) |
| `command_admin.c` | 1996 | done | `command_list` (`@list`: commands and attributes), `command_stats` (`@list`: tables, process, memory), `command_conf` (permissions and aliases in the configuration), `command_admin` (`@list`, costs, parameters) |
| `ansi.c` | 3826 | done | `ansi_color` (table of colors, search for the nearest one), `ansi_parse` (colors written by the players, `%x`), `ansi_sequence` (reads the ANSI sequences), `ansi_mushcode` (conversion to MUSHcode), `ansi` (sequences sent to the terminal) |

## Step 3: the functions that are too long

Moving a function of 600 lines does not make it clearer. This work changes the code: one function for each pull request, after its file was split.

| Function | File | Lines, about | Status |
|----------|------|--------------|--------|
| `main` | `game.c` | 710 | done: 100 lines and 21 small functions, test `startup` |
| `perform_align` | `funstring_align.c` | 610 | done: 50 lines and 10 small functions, test `align` |
| `handle_ucall` | `funvars_registers.c` | 590 | done: 60 lines and 6 small functions, test `ucall` |
| `db_read_flatfile` | `db_flatfile.c` | 580 | done: 90 lines and 10 small functions, tests `oldformats` and `flatnumbers` |
| `process_command` | `command_core.c` | 560 | done: `execute_command()`, 50 lines, and 20 small functions, test `matching` |
| `_notify_check_va` | `notify.c` | 540 | done: 30 lines and 18 small functions, tests `delivery` and `listening` |
| `backup_mush` | `backup.c` | 480 | done: 30 lines and 19 small functions, tests `backup` and `backupfailures` |
| `_eval_expand_percent` | `eval_subst.c` | 480 | done: 159 lines (a simple `switch`) and 8 small functions, tests `substitutions` and `percentcolors` |
| `do_examine` | `look_scan.c` | 470 | done: 80 lines and 13 small functions, tests `examining` and `examineothers` |
| `search_setup` | `walkdb_search.c` | 450 | done: 37 lines, 6 small functions and a table of the classes, test `searchclasses` |
| `process_cmdent` | `command_core.c` | 440 | done: 43 lines, 13 small functions and a `CMDRUN` structure, tests `commandforms` and `wildcards` |
| `list_memory` | `command_stats.c` | 440 | done: 22 lines, a table of the lines to show and 30 very small functions, test `memorylist` |

## Step 4: check each function of the game

The split is finished. What remains is to make sure that the 431 functions that the players can call answer as before, and that none of them puts the server in danger.

### Method

1. **Compare with TinyMUSH 3.2**: the same random calls on both servers. A difference is a bug, unless the help or a decision explains it. TinyMUSH 3.2 only runs on an isolated network.
2. **Run the examples of the help** and compare the answers.
3. **Call all the functions at random**, nested, with AddressSanitizer: long texts, colors, empty arguments, extreme numbers. Look for memory errors, for a server that stops answering, and for memory that grows.
4. Each defect is fixed with a test that fails on the old server.

### Progress

| Part | Status |
|------|--------|
| Functions that 3.2 also has, random calls | done: about 780,000 calls, then 1.2 million with the colors shown |
| Examples of the help | done: 534 examples |
| Nested calls with AddressSanitizer | done: about 4.4 million calls by an ordinary player, the last 820,000 without error |
| Functions without any test, functions of the `mail` and `comsys` modules | done: test `otherfunctions` |
| Functions that change the game, used by a wizard (`create()`, `set()`, `tel()`, `force()`...) | done: about 15,000 calls compared with 3.2, by #1 and by a player, with the state of the game after each call |
| Functions that depend on the time, on chance or on the connections | done: about 1.8 million calls for the dates, distribution of the random numbers, two connections of the same player |
| Commands, at random with AddressSanitizer | done: about 300,000 commands by a player and a wizard, no error |
| Commands, compared with 3.2 | done: about 57,000 commands by #1 and by a player, with the channels and the mail |
| Pueblo mode (`HTML` flag, `PUEBLOCLIENT`), compared with 3.2 | done: about 19,000 commands, no defect |
| Memory lost by the commands and the functions (`@list raw_memory`) | done: about 3,100 calls |
| Before the login: waiting lines, Telnet options, refused addresses, many or slow visitors | done: tests `visitors`, `manyarrivals`, `slowdns` |

### Defects found

Fixed in v4.0.0.1052 (branch `fix/names-and-dates`), tests `renamememory` and `otherfunctions`: the day of the month in the dates (`Jan 01` instead of `Jan  1`), `lrand()` with a negative limit (already in 3.2), and the old name of an object, which was never released.

Fixed in v4.0.0.1047, tests `commandanswers`, `quotafix`, `channeladmin` and `functionmemory`: `@quota/fix`, `@cdestroy` without any alias, the total of `@cwho/all`, the name of the exits in `@decompile` and `@sweep`, rooms without description, messages in an object that you carry, and the memory lost by `look`, the mail and seven functions.

Differences with 3.2 that we keep: `think` evaluates its text only once in the queue (security fix); `set()` copies an attribute that the player can read, as `@set` does; `@create`, `give`, `@notify`, `@kick`, `@quota` and `@channel/charge` refuse a number that is not written correctly; `examine` shows the description only once; `@mail/replyall` also answers when the sender is the only recipient; `@list` shows tables.

Fixed in v4.0.0.1040 (branch `fix/functions`), tests `functionlimits`, `asbefore`, `plainfunctions`, `coloredfunctions` and `otherfunctions`:

- `table()`: a number of columns that is zero or huge.
- Separator of 128 characters, one too many, in the functions that accept one.
- `div()` rounded instead of truncating.
- `and()`, `or()`, `xor()`, `not()`, `cand()`, `cor()`, `land()` and `lor()` took a negative number as false.
- `before()` gave an empty text if the text to find was longer than the other one.
- `stripchars()` required its third argument, which is optional.
- `secure()`, `escape()` and `esc()` damaged the texts with colors.
- After an unknown function, the end of the call was shown.
- `pi()`, `e()` and the trigonometry in degrees only had the precision of a `double`: `asind(1)` gave 90.0000000000000035.
- `left()`, `mid()`, `before()`, `delete()` and `strtrunc()` added an invisible code to a text without color: `switch(left(abc,1),a,yes,no)` answered `no`. The comparison with 3.2 did not see it, because the test player did not show the colors.
- `reverse()` and `scramble()` cut the long texts with colors, and left some bold text.
- `comsys`: a command of the maximum length was copied without its final zero.
- `convsecs()` and `timefmt()`: dates out of the calendar.
- Separator of one character without a final zero, which `extract()` compares as a text.
- `qsub()` with an empty name, `ansipos()` outside of the text.
- Slowness: `__xfind()` read the list of all the memory blocks of the server. They are now also in a tree sorted by address. The search for the nearest color keeps its last answers.

The option `-ftrivial-auto-var-init=pattern` fills the local variables that are not initialized: it shows errors that depended on chance. The CI now uses it with AddressSanitizer.

### Writes of LMDB

Decided and done (v4.0.0.1047, test `groupedcommits`): the writes share a transaction. It is committed after `db_commit_interval` seconds (5 by default), at each dump and before each close. `MDB_NOSYNC` was rejected: a power failure could damage the whole database. If the server crashes in the middle of a write, the transaction is abandoned.

Extended in v4.0.0.1063 (branch `fix/save-objects`), tests `savedobjects`, `wholecommands` and `fulldisk`: the objects, the flags and the names of attributes are written with the attributes. The commit takes place in the main loop, between two commands. Before, it came after 1,000 writes, sometimes in the middle of a command: an object that was only half created crashed the server when its number was used again. To measure this damage, do not count the messages of `@dbck` after `@destroy/instant`: it also gives some when nothing was killed.

Extended to the modules in v4.0.0.1079 (branch `feature/save-modules`, test `savedmodules`): `db_module_save_changes()` asks the modules for their data, compares the checksum, and only writes what changed. The interval is at least 100 times the duration of the operation. 85 kills at random: no damaged file. For 100,000 messages (54 MB), the operation stops the server for 0.8 second, at most every 80 seconds.

### Format of the flatfiles

First step done (v4.0.0.1067, branch `feature/module-flatfiles`, test `moduleflatfiles`): one file for each module, with a header made of `name value` lines, a size and a checksum. The header names the flatfile of the game written at the same time. `docs/Code/MODULES_DEVELOPMENT.md` describes the format.

Second step done (v4.0.0.1072, branch `feature/flatfile-format`, test `flatformat`): the main format has the same envelope, fields with names, and the flags, powers and attributes by name. `docs/Code/FLATFILE_FORMAT.md` describes it, and its code is in `db_flatfile4.c`. The old formats can still be read, and `dbconvert -3` still writes the one of TinyMUSH 3. About 24,000 files damaged at random: no crash. A conversion to the other format and back loses nothing.

Third step done (v4.0.0.1075, branch `feature/dbconvert-modules`, test `dbconvertmodules`): `dbconvert --file` also writes the flatfiles of the modules, copied from their file in `db/`, next to the database.

To do: TinyMUSH 4 will have a Legacy mode and a UTF-8 mode one day. The header already names the character set, but the LMDB or GDBM database does not yet. See [step 7](#step-7-utf-8).

## Found on the way, to fix separately

Done: the code that was not used is removed, `wizhelp.txt` describes the parameters that exist, and the parameters that did not work are fixed (v4.0.0.1029).

Small defects fixed (v4.0.0.1085, branch `fix/small-defects-2`, test `smalldefects`): the names of `let()`, the false `DAMAG` alerts when a room is destroyed, the names of the signals in the log, `SIGXFSZ`, the flatfiles of the modules that are not loaded.

Fixed next (v4.0.0.1089, branch `fix/signal-in-log`, test `signalinlog`): after a crash in the middle of a line of the log, the log now has the name of the signal, instead of `Recursive logging request`.

Then (v4.0.0.1093, branch `fix/dns-queue`, tests `slowdns` and `manyarrivals`): the DNS thread uses a list with a lock instead of a System V queue, and the queue of the waiting connections goes from 5 to `SOMAXCONN`.

Then (v4.0.0.1100, branch `fix/small-defects-3`, test `smalldefects`): `round()` and `translate()` answer as 3.2, the help of `dbconvert` is correct, and there is no compiler warning any more.

Check of what happens before the login (v4.0.0.1104, branch `fix/before-login`, test `visitors`): waiting lines, Telnet options, refused addresses, many or slow visitors.

Then (v4.0.0.1108, branch `feature/password-thread`, test `logins`): a thread hashes the passwords of the players who log in (`login_thread.c`). To do: `create`, `@password` and the guests still hash in the main loop.

Review of `alloc.c` (branch `perf/alloc`, test `rawmemory`): the last block found is remembered, the string functions only write the text and its end, and a text that is too long always ends inside its block. 1.5 million random calls gave the same results as the old code, apart from these texts that did not end. Measured on ten kinds of commands: 25% less processor time.

## Step 5: the organization of the files

The files stay in one directory. The start of a name says to which group a file belongs, and no name has an obscure abbreviation.

1. **Rename the files: done** (branch `refactor/file-names`). 122 files have a new name. The code did not change: the machine code of the 166 files is the same as before, in the Release and Debug builds. The rest of this plan, KNOWN_BUGS.md and the old change logs keep the names of their time. The table is below.
2. **Split the files that mix several roles: done** (branch `refactor/split-mixed-files`). The functions did not change: each has the same machine code as before, apart from the line numbers recorded with the memory blocks and the padding.
   - `predicates.c`: `object_costs.c`, `object_names.c`, and functions added to `object_utils.c`, `object_locks.c`, `object_notify.c` and `core_strings.c`
   - `predicates_commands.c`: `cmd_flow.c` (`@switch`, `@end`), `cmd_hook.c`, `cmd_addcommand.c`
   - `predicates_eval.c`: `object_messages.c` (`did_it()`), `cmd_verb.c`, `cmd_redirect.c`, and functions added to `cmd_flow.c`, `cmd_set_name.c` and `cmd_wizard.c`
   - `predicates_locate.c` is now `object_locate.c`, and `predicates_prog.c` is `cmd_program.c`
   - `walkdb.c`: `cmd_stats.c`, and functions added to `cmd_flow.c` (`@dolist`), `cmd_search.c` (`@find`) and `cmd_set_owner.c` (`@chownall`)
   - `functions_object_locks.c` and `functions_object_search.c`: `functions_object_contents.c` (`lcon()`, `lexits()`, `entrances()`), and functions added to `functions_object.c` (`home()`, `money()`, `type()`, `hastype()`)
3. **One header for each group: done** (branch `refactor/split-prototypes`). `prototypes.h` only includes the twelve `<prefix>_prototypes.h`, each of which can also be used alone. A short name such as `db.h` was avoided: Berkeley DB has the same. Each declaration is in the section of the file that has the function, checked with the compiled objects. 10 double declarations and 2 without a function are removed. The machine code does not change.
   Also done (branch `refactor/flatfile-common`): `db_flatfile.c` has what is common to all the flatfile formats, `db_flatfile_v3.c` the old formats and `db_flatfile_v4.c` the present one. In the table below, the old `db_flatfile.c` is the whole code of that time.
4. **`static`: done** (branch `refactor/static-functions`). 213 functions and about 100 variables and tables that only one file uses are now `static`: the server shows 1,137 names to the modules instead of 1,458. The functions that the modules use stay public, and so does the API of the modules, even if no module of this repository uses it. Six functions that nothing used are removed.

`typedefs.h`, `constants.h` and `macros.h` stay as they are.

| Old name | New name |
|---|---|
| `alloc.c` | `core_alloc.c` |
| `ansi.c` | `ansi_terminal.c` |
| `api.c` | `core_module_api.c` |
| `attr_match.c` | `object_attr_match.c` |
| `backup.c` | `core_backup.c` |
| `boolexp.c` | `object_locks.c` |
| `boolexp_parse.c` | `object_locks_parse.c` |
| `bsd.c` | `net_loop.c` |
| `bsd_connection.c` | `net_connection.c` |
| `bsd_dns.c` | `net_dns.c` |
| `bsd_io.c` | `net_io.c` |
| `bsd_signals.c` | `core_signals.c` |
| `bsd_socket.c` | `net_socket.c` |
| `command_admin.c` | `command_list_settings.c` |
| `command_list.c` | `command_list_names.c` |
| `command_stats.c` | `command_list_server.c` |
| `conf.c` | `conf_file.c` |
| `conf_data.c` | `conf_directives.c` |
| `cque.c` | `queue_main.c` |
| `cque_entry.c` | `queue_entry.c` |
| `cque_exec.c` | `queue_exec.c` |
| `cque_halt.c` | `queue_halt.c` |
| `cque_notify.c` | `queue_notify.c` |
| `cque_queue.c` | `queue_list.c` |
| `cque_wait.c` | `queue_wait.c` |
| `create.c` | `cmd_create.c` |
| `create_destroy.c` | `cmd_destroy.c` |
| `create_object.c` | `cmd_create_object.c` |
| `db_filehelpers.c` | `db_files.c` |
| `db_flatfile.c` | `db_flatfile_v3.c`, and `db_flatfile.c` for the common part |
| `db_flatfile4.c` | `db_flatfile_v4.c` |
| `dbconvert.c` | `db_convert.c` |
| `dump.c` | `core_dump.c` |
| `eval.c` | `eval_main.c` |
| `file_c.c` | `core_text_cache.c` |
| `flags.c` | `object_flags.c` |
| `fnhelper.c` | `functions_helpers.c` |
| `functions.c` | `functions_table.c` |
| `funext.c` | `functions_external.c` |
| `funiter.c` | `functions_iter.c` |
| `funiter_apply.c` | `functions_iter_apply.c` |
| `funiter_compose.c` | `functions_iter_compose.c` |
| `funlist.c` | `functions_list.c` |
| `funlist_advanced.c` | `functions_list_advanced.c` |
| `funlist_edit.c` | `functions_list_edit.c` |
| `funlist_filter.c` | `functions_list_filter.c` |
| `funlist_sets.c` | `functions_list_sets.c` |
| `funlist_sort.c` | `functions_list_sort.c` |
| `funlist_tables.c` | `functions_list_tables.c` |
| `funlist_utils.c` | `functions_list_utils.c` |
| `funmath.c` | `functions_math.c` |
| `funmath_arith.c` | `functions_math_arith.c` |
| `funmath_bitwise.c` | `functions_math_bitwise.c` |
| `funmath_compare.c` | `functions_math_compare.c` |
| `funmath_logic.c` | `functions_math_logic.c` |
| `funmath_trig.c` | `functions_math_trig.c` |
| `funmath_vector.c` | `functions_math_vector.c` |
| `funmisc.c` | `functions_misc.c` |
| `funmisc_action.c` | `functions_misc_action.c` |
| `funmisc_time.c` | `functions_misc_time.c` |
| `funobj.c` | `functions_object.c` |
| `funobj_attrs.c` | `functions_object_attrs.c` |
| `funobj_flags.c` | `functions_object_flags.c` |
| `funobj_locks.c` | `functions_object_locks.c` |
| `funobj_search.c` | `functions_object_search.c` |
| `funobj_speak.c` | `functions_object_speak.c` |
| `funstring.c` | `functions_string.c` |
| `funstring_align.c` | `functions_string_align.c` |
| `funstring_ansi.c` | `functions_string_ansi.c` |
| `funstring_border.c` | `functions_string_border.c` |
| `funstring_check.c` | `functions_string_check.c` |
| `funstring_crypto.c` | `functions_string_crypto.c` |
| `funstring_format.c` | `functions_string_format.c` |
| `funstring_search.c` | `functions_string_search.c` |
| `funvars.c` | `functions_vars.c` |
| `funvars_grids.c` | `functions_vars_grids.c` |
| `funvars_regex.c` | `functions_vars_regex.c` |
| `funvars_registers.c` | `functions_vars_registers.c` |
| `funvars_stacks.c` | `functions_vars_stacks.c` |
| `funvars_struct_core.c` | `functions_vars_struct_core.c` |
| `funvars_struct_ops.c` | `functions_vars_struct_ops.c` |
| `funvars_xvars.c` | `functions_vars_xvars.c` |
| `game.c` | `core_main.c` |
| `help.c` | `cmd_help.c` |
| `htab.c` | `core_hashtable.c` |
| `log.c` | `core_log.c` |
| `login_thread.c` | `net_login_thread.c` |
| `look.c` | `cmd_look.c` |
| `look_content.c` | `cmd_look_content.c` |
| `look_decomp.c` | `cmd_decompile.c` |
| `look_pretty.c` | `cmd_look_pretty.c` |
| `look_scan.c` | `cmd_examine.c` |
| `look_sweep.c` | `cmd_sweep.c` |
| `match.c` | `object_match.c` |
| `mguests.c` | `net_guests.c` |
| `move.c` | `cmd_move.c` |
| `nametabs.c` | `conf_nametabs.c` |
| `netcommon.c` | `net_descriptors.c` |
| `notify.c` | `object_notify.c` |
| `object.c` | `object_lifecycle.c` |
| `object_check.c` | `db_check.c` |
| `olist.c` | `core_object_lists.c` |
| `player.c` | `player_main.c` |
| `player_c.c` | `player_cache.c` |
| `powers.c` | `object_powers.c` |
| `quota.c` | `cmd_quota.c` |
| `rob.c` | `cmd_money.c` |
| `session.c` | `net_session.c` |
| `set.c` | `cmd_set.c` |
| `set_attr.c` | `cmd_set_attr.c` |
| `set_lock.c` | `cmd_set_lock.c` |
| `set_name.c` | `cmd_set_name.c` |
| `set_owner.c` | `cmd_set_owner.c` |
| `speech.c` | `cmd_speech.c` |
| `string_util.c` | `core_strings.c` |
| `timer.c` | `core_timer.c` |
| `unparse.c` | `object_locks_unparse.c` |
| `vattr.c` | `db_user_attributes.c` |
| `version.c` | `core_version.c` |
| `walkdb_mark.c` | `cmd_mark.c` |
| `walkdb_search.c` | `cmd_search.c` |
| `wild.c` | `core_wildcard.c` |
| `wiz.c` | `cmd_wizard.c` |

## Step 6: read the whole source

Read each function of `src/netmush` for bugs, errors and slow code. A function counts as read only when all its code was read. Each defect gets its own fix and its own test, which must fail on the old server. When the behavior is not clear, compare with TinyMUSH 3.2.

| Phase | Files | Functions | Status |
|---|---|---|---|
| 0 | All: warnings of GCC, `-fanalyzer` and Cppcheck | | done |
| 1 | `eval_`, `queue_`, `command_` | 156 | done |
| 2 | `net_`, `conf_` | 161 | done |
| 3 | `core_`, `player_` | 270 | done |
| 4 | `object_`, `ansi_` | 211 | done |
| 5 | `cmd_` | 177 | done |
| 6 | `db_` | 283 | done |
| 7 | `functions_` | 442 | done |

What the phases taught:

- A list that a function cuts into words with `strtok_r()` can only be used once.
- An entry of the queue can be in four lists: ready (players and objects), waiting, and semaphores. Check that it was found before you free it.
- The same code to free the registers was in ten places: use `free_gdata()` and `copy_gdata()`.
- `XTEXT()` allocates a text buffer without clearing all of it. Some functions read the byte that follows an empty text, so its first two bytes are always zero.
- A text setting without a default value is `NULL`: test it before you read it. A numeric setting can be negative, or too small to work.
- A number can come after the start of a name by chance: a player called `Guest1` may not be a guest.
- A loop between two numbers typed by a player must stop at the limits of what it counts.
- When a command does not find what the player asks for, it must stop there: `@crondel` went on with the whole object.
- A limit of depth does not limit the work: a search that branches at each level needs a count of its steps too.
- A list of terms is not a depth. Read it with a loop, or a limit of depth refuses long lists.
- What a cache keeps for an object must be forgotten when the object is destroyed, because its number is used again.
- An array with one place per object is too small as soon as softcode runs: it can create objects. Keep its size, not `db_top`.
- `Location()` of an exit or of a room is a destination. It can be `HOME` or `AMBIGUOUS`, which are not objects: use `where_is()`, or test it with `Good_obj()`.
- Before a command closes everything, check that what follows can work.
- Commands chosen at random, run by objects of each type, find what a player never types.
- `core_alloc.c` was read before this step (test `rawmemory`).
- A test that loads a file or a database must also do it over an existing one: a restored backup kept the attributes of the database that it replaced.
- Count what a change writes on a real disk. A virtual machine whose disk answers at once hides the cost of GDBM.
- After random commands, check that the lists of objects still end: that found an error which `@dbck` repaired without a word.
- An Arm computer finds what Intel hides, such as another precision of `long double`.
- An anonymous function (`#lambda`) has no `ATTR`: the pointer is `NULL`, as the answer of `atr_num()` for an attribute that was deleted.
- Check that a feature works at all: no function made by `@function` could be called, and no test showed it.
- Add huge numbers to the random calls: `start + length` and `position + step` overflow.
- A function that returns early must free what it read, such as the text of an attribute. The total of `@list raw_memory` before and after twenty calls shows what is lost.
- `hashdelete()` frees the name of the entry: do not read this name after it.

## Step 7: UTF-8

The four parts are done. Unlike the other steps, this one changes what players see. The analysis of December 28, 2026 read the code and tried UTF-8 texts on a copy of the game.

### Choices

1. **One code for both modes.** The functions give the same answers as today for ASCII texts. The Legacy mode only keeps the input limited to ASCII.
2. **The library `utf8proc`** gives the case, the normalization, the widths and the limits of the characters. The functions of the system differ between Linux and macOS. The usual Linux distributions, Homebrew, MacPorts and FreeBSD have it. The oldest version to support is 2.9.0. The reference systems are the latest stable Debian and Ubuntu, and the latest macOS: in December 2026, Debian 13 has 2.9.0, Ubuntu 26.04 has 2.10.0 and Homebrew has 2.12.0.
3. **A character is what the player sees**, not the number of codes or bytes that make it (a *grapheme cluster* in Unicode). `strlen()`, `mid()`, `left()`, `reverse()`, `pos()`, the `?` of the patterns and the others count this way, and none of them can cut a character. An `e` with a separate accent, a flag or an emoji made of several codes count for 1.
4. **The names of players can have accents**, but not letters of several alphabets in one name: a Cyrillic letter can look like a Latin one.

The width on the screen is another number: `日` is one character on two columns.

### Today

- The input only keeps ASCII, as in TinyMUSH 3, in `net_io.c` and in the `api` module. So the databases should be nearly all in ASCII, which is already valid UTF-8. Check it when a database is opened: a flatfile changed by hand can hold other bytes.
- `strlen()` counts bytes, and `left()`, `mid()`, `reverse()` and a long `repeat()` cut characters. `ucstr()` leaves the accents in lower case, `sort()` puts them after `z`, and names cannot have them. `words()` and `edit()` already work.
- The parser of the softcode has almost nothing to change. The names of commands, functions, flags and attributes stay in ASCII.

### Work, in this order

The input opens last, so that no broken text enters a database.

1. **Prepare, with no visible change: done** (branches `fix/telnet-subnegotiation` and `feature/utf8-characters`, tests `visitors` and `charactercuts`, and `scripts/characters_test.py`)
   - Functions on characters: next character, case, comparison, width, with a fast path for ASCII: `core_characters.c`. They follow the test file of Unicode 15.1, but `\r\n` stays two characters. A character has at most 32 codes.
   - Buffers that end between two characters: `__xsafestrncpy()` and `__xsafestrcatchr()` in `core_alloc.c`, and the places that cut a text themselves. The sizes stay in bytes. The functions that write byte by byte (`XSAFELBCHR`) keep the codes whole, but can lose the accent or the end of an emoji: use `XSAFESTRNCAT` with `utf8_size()` for a text.
   - Read the Telnet subnegotiations, needed by the option CHARSET (RFC 2066). Their content was taken for text typed by the player. Part 4 reads the answer to CHARSET.
2. **The texts: done** (branch `feature/utf8-texts`, test `utf8texts`)
   - All the functions on texts and lists, `edit()`, the patterns, the comparisons without case and the separators work on characters.
   - Sorts: the letters without their accents first, then the accents (`utf8_order()`). `œ` is sorted as `oe`. The order of ASCII texts does not change.
   - Regular expressions: `regex_options()` gives the UTF options, only when the pattern or the text is not in ASCII. `.` is one code, as in Perl, and `\X` is what the player sees. `\C` is refused: it would cut a character.
   - Left as they are: the names of registers, variables and structures keep the case of their letters outside of ASCII, and the separator of a stored structure is one ASCII character.
3. **The widths: done** (branch `feature/utf8-widths`, test `utf8widths`)
   - `ljust()`, `rjust()`, `center()`, `align()`, `border()`, `columns()` and `table()` with their variants count the columns of the screen. Their filling character can have several bytes. A wide character that does not fit leaves a space; in a column too narrow for any wide character, it goes over by one column.
   - Listings with names and texts of the players: `WHO`, the quotas, the mail and the channels. `printf()` counts bytes: use the macros `FIELD()` and `CUT_FIELD()` with `%-*s` and `%-*.*s`.
   - `@doing` keeps the characters outside of ASCII.
   - `left()`, `mid()` and the others still count characters: no function gives the width of a text.
4. **Open the game: done** (branch `feature/utf8-input`, tests `utf8input` and `utf8api`)
   - The parameter `charset`: `legacy` by default, or `utf-8`, which the configuration of a new game has. The database has no conversion and no mark: a byte that is not UTF-8 is read as Windows-1252, which has all of Latin-1.
   - Flatfiles: their header says `utf-8` only when they have characters outside of ASCII. The older servers refuse these files, and read the others.
   - Input: `utf8_clean()` checks a line once it is complete, removes the codes that hide text or command a terminal, and normalizes the rest (NFC). Backspace removes a whole character.
   - Output: each connection has its character set, chosen by the Telnet option CHARSET, by the command `CHARSET`, or guessed from what the client sends. `utf8_to_client()` replaces what a client cannot show. The modules always get UTF-8.
   - The names of players: `utf8_one_alphabet()` has its own table, because `utf8proc` does not know the alphabets. At most 63 bytes.
   - Passwords: the accents typed before were removed before the password was stored. When the first try fails, the thread tries again without them.

### Checks

- Random commands in ASCII give the same answers on the old and the new server.
- Random functions on UTF-8 texts, on the AddressSanitizer build: each answer is valid UTF-8, whatever the texts and the numbers.
- The time of the softcode in ASCII does not change.

## Step 8: the connections

All is done, except the access to the API from the network. The goal was to accept SSH, and to take the protocols of the players out of the server. Each protocol has its own program, which the game starts:

```
players ── Telnet ──> netmush-telnet ──┐
players ── SSH ─────> netmush-ssh ─────┴── local connections ──> netmush ──┬── netmush-dns
                                                                           └── netmush-password
```

### Choices

1. **One program for each protocol**, Telnet included, on the same principle. A flaw in a protocol or in its library then has no access to the memory of the game nor to its database, and the encryption does not slow the game.
2. **The game starts its programs**, watches them, and starts them again if they stop.
3. **An upgrade closes the connections.** Everybody connects again. So the game and its programs always have the same version. A `@restart` without a new version keeps the players.
4. **`ssh Name@game` logs in as this player.** The names `guest` and `new` lead to the login screen, so a player called `new` has to use this screen.
5. **Keep our Telnet decoder**, instead of `libtelnet`: that library seems archived since 2024, is not in Homebrew, and mostly does what our tested decoder already does.
6. **The `api` module stays in the server.** Its operations run in the game, and it already has a local connection. A third program is only useful for an access from the network: this is now [step 12](#step-12-the-public-api), which changes this choice.
7. **The game is one process, without threads.** What takes time is in a program apart: `netmush-dns` for the names of the hosts, `netmush-password` for the hashes.
8. **No program reads the configuration nor the files of the game.** It asks the game, which decides what each one can have: only `netmush-ssh` gets the key of the server.
9. **The messages can grow without being written again.** A value has a name and any length. Both sides ignore what they do not know, and a new setting is one line in a table.

### Today

- These programs are the slaves of the game: they are in `src/netmush/slaves/`. `control.c`, `messages.c` and `messages.h` are common to all. `connection.c` and `connection_terminal.c` are common to the programs of the players, and `telnet.c` and `ssh.c` are their protocols. `dns.c` and `password.c` are the two others.
- In the server, `net_slaves.c` starts the programs, answers their questions, and is the `SESSION_HANDLER` of their clients. `net_dns.c` and `net_passwords.c` keep the requests in order, and send them one at a time.
- `@restart` keeps the connections whose protocol is a `terminal`, so those of the programs, and closes those of the modules.

### Who does what

| Connection program | Game |
|---|---|
| New clients, protocol, encryption | Players, passwords, login screen |
| Lines, erasing, echo | Port, rules on the sites, DNS, limits, `WHO` |
| Character set of the client | Texts, always in UTF-8 outside of the legacy mode |
| Width and colors of the client, when it tells them | Commands, softcode |

### Between the two

- **A control connection**, made by the game when it starts the program, and inherited. There is no file to protect, and no other program can connect. When it closes, the program stops: nothing stays behind, even after a `kill -9` of the game.
- **One local connection for each player.** The program creates it, and gives its other end to the game through the control connection. It keeps a copy of this end until the game says that it has it: without it, macOS cuts some of them. The game then uses it as it uses a socket today, with the same limits.
- **The game opens the port**, and the program inherits it. So a port already in use still prevents the start of the game, and new clients wait there while a program starts again.
- **Messages** are lines of text with a type. To the game: opening with the address, name and password or public key of an SSH login, line typed, character set, width of the screen, name and colors of the client, log. To the program: the text as it is, and messages that start with the byte 0, which no text has: character set, end of a prompt, hide or show what is typed, answer to a login. A text cut by a restart then never hides what follows.
- **Slow clients:** the program stops reading from the game when its client does not read. So `output_limit` keeps its meaning.
- **`@restart`:** the new server inherits these connections, as it inherits the sockets today, and finds their numbers in the restart file. This file also describes the file of the program: if another one is installed, the server closes everything and starts it.
- **After a crash**, the new server is a child of the old one, and the programs are no longer its children. It must find them by the connections that it inherited, never by their process numbers. When the handling of the crash hangs, all is closed, as today.

### Work, in this order

1. **Separate, with no visible change: done** (merged)
   - All that is Telnet is in `net_telnet.c`: state, commands, prompts, character set, new clients.
   - `session_open_from()` opens a session with a real address: the rules on the sites and the turns of the password checks apply to it.
   - Found on the way: a `@restart` lost the addresses of the connections (test `addressrestart`), and `benchmark()` could give a minimum above the average.
2. **`netmush-telnet`: done** (v4.0.0.1258)
   - Write the messages, then a common part for all the programs: start, control connection, loop, log.
   - Move the Telnet code there. `port` keeps its meaning.
   - Start it, watch it, and wait longer each time that it stops too fast.
   - Once it gives the same answers, remove Telnet from the server: the echo and the answers to the options now leave at once, before the text that waits in the game. The rest is the same.
   - Adapt the two kinds of installation, Docker and the tests.
3. **Modernize Telnet: done** (v4.0.0.1261)
   - Size of the screen (NAWS), colors and name of the client (TTYPE, with the values of MTTS), end of a prompt (EOR).
   - The softcode reads them with `width()`, `height()` and `terminfo()`, named as in other servers. The colors sent still follow the flags of the player.
   - `connect` does not change: old clients and their scripts send it, and `connect guest` has no password.
   - New command `cn <name>` on the login screen: the server asks for the password, and hides it (ECHO). `cnd <name>` does the same and connects dark, for wizards, as `cd` does today. After a `@restart`, the line that comes is still a password.
   - Compression, description of the game, data for the game clients and TLS: see step 11.
4. **`netmush-ssh`: done** (v4.0.0.1269). With `libssh` 0.10 or newer, optional in the build
   - Key of the server made at the first start, only for its owner.
   - Login screen, echo, erasing by character, hidden passwords, width of the screen.
   - `ssh Name@game` with a password, checked as the ones of the login screen, with the limits of today.
   - Only a session for the game: no shell, no files, no tunnels.
   - Kind of connection: in the `WHO` of the wizards, and `ssh` in `terminfo()`.
   - New parameter `ssh_port`. Without it, the program does not start.
   - A text of the game does not cut the line that is typed: it is erased, then written again after.
   - `libssh` wants an answer to a password at once if we use its callbacks: until the login, we read its messages ourselves, to give time to the game.
5. **Public keys for SSH: done** (v4.0.0.1275)
   - `netmush-ssh` checks that the client has the private key, the game tells if the public key is one of the player.
   - The keys are in a hidden attribute, as the password. `@sshkey` shows them, `@sshkey/add <password>=<key>` and `@sshkey/remove <number>` change them.
   - Adding a key needs the password, as `@password` does: neither an object nor somebody who finds a connected computer can add one.
   - `@newpassword` removes the keys, `@password` only tells that they still work.
   - `libssh` does not answer a client that offers a type of key that it does not know: this client waits until the time limit of the login.
6. **Programs instead of threads: done** (v4.0.0.1285)
   - The programs are now called `netmush-telnet` and `netmush-ssh`, and `netmush-dns` and `netmush-password` replace the two threads of the game.
   - They keep nothing: a `@restart` or a crash starts new ones. If `netmush-password` stops, the game hashes the passwords that wait itself. If `netmush-dns` stops, the address that it had keeps its number.
   - They have only one request at a time, so the turns of the addresses stay in the game.
   - The game reads and writes the key of SSH. `netmush-ssh` only makes it, because the game does not have `libssh`.
   - `@startslave` works again, as in TinyMUSH 3.
   - The game asks each one every 10 seconds if it is there, and replaces one that does not answer during `slave_timeout`. It counts the turns of its main loop, so a game that was suspended accuses nobody.
   - `@list slaves` and `slaves()` show to the wizards what these programs do.
   - Tests: `otherslaves`, `slavemessages`. The random messages of this one had stopped being sent, without an error: its false program had a mistake.
7. **IPv6: done** (v4.0.0.1294)
   - One port accepts both. The game keeps all the addresses as IPv6 (`net_address.c`), and shows IPv4 as before.
   - The parameter `ipv6` is off for the games that exist, because their site rules for IPv4 do not stop IPv6. New games have it.
   - `0.0.0.0/0` is everybody, `::/0` only IPv6. The limits on the passwords count a network of 64 bits as one visitor.
   - Test: `ipv6`. It gives false addresses to the clients, so that it does not need a network.
8. Access to the API from the network: see [step 12](#step-12-the-public-api).

Each part has its branch and its pull request. No version between the start of part 2 and the end of its tests.

### Checks

- The same random bytes on the network give the same answers from the old and the new server, as for step 7.
- Random messages from a program, and random bytes from a client, on the AddressSanitizer build of each program.
- `@restart`, crash, `kill -9` of the game, then of a program: the players expected to stay are still there, and no program is left behind.
- Many connections at the same time, slow clients, clients that send nothing.
- The time of an answer does not visibly change.

### Risks

- If `netmush-telnet` crashes, all its players are disconnected. The game goes on, and starts it again.
- `libssh` has regular security fixes. It must come from the system, not from a copy in the project.
- The children of the game, such as the one that makes a backup, must not keep the control connection open.

## Step 9: SQL

The goal is to give SQL back to the softcode, without ever stopping the game for a long query. The database is SQLite, PostgreSQL or MySQL/MariaDB. A module gives the commands and the functions, and a slave talks to the database:

```
netmush + module sql ── control connection ──> netmush-sqlite, netmush-pgsql or netmush-mysql ──> database
```

### Choices

1. **A module, `sql`, with its slave.** A game without SQL loads nothing. The module never talks to a database itself: it is in the process of the game, which a long query would stop, and a crash of a library too. The old module `db_sql` is not compiled, and its own comment says that it does not work: it goes away, with its support of mSQL. `module db_sql` still works in an old configuration, and loads the new one.
2. **One slave for each engine**, optional in the build as `netmush-ssh`: a game only needs the library that it uses. The parameter `sql_engine` chooses one: `sqlite` by default, `pgsql` or `mysql`.
3. **SQLite first**, with all the common part. Then PostgreSQL, then MySQL/MariaDB. Each part is complete: we can stop after any of them.
4. **`@sql` never waits.** Its result comes when it is ready.
5. **`sql()` waits, but not for long.** The evaluator needs the answer at once. After the time of `sql_wait`, 200 milliseconds by default, the query is canceled and the function returns `#-1`. With `sql_wait 0`, `sql()` always returns `#-1`: the game then never waits for SQL.
6. **Only God and the power `use_sql`** can send queries, as in TinyMUSH 3: the flag `WIZARD` is not enough.
7. **Only SQLite is tested on GitHub.** The tests of PostgreSQL and MariaDB run on our computers, before each version that touches SQL. SQLite covers the common part, so most of the code.

### Today

- `src/modules/db_sql` has the old module and its drivers. The help still describes its commands and its parameters.
- Defects that the new code must not have: `@sql` says `NULL` for a field that has a value, and never shows the first field. `sqldisconect()` has a wrong name and connects. A lost connection stops the game for up to 3 seconds.
- The help says `use_sql`, but the power is now called `use_module`. It has the same bit as in TinyMUSH 3, so the players of an old database still have it.

### What the softcode sees

| | Behavior |
|---|---|
| `@sql <query>` | As before: `Row 1, Field 1: ...`, or `SQL query touched 1 row.` It can come after the output of the next commands |
| `sql(<query>[, <delim>][, <field delim>])` | As before, with the limit of `sql_wait` |
| `@sql/trigger <object>/<attribute>=<query>` | New, for the long queries: triggers the attribute with the result in `%0`. The player must control the object |
| `@sql/semaphore <object>/<attribute>,<semaphore>=<query>` | New: the command of `sqlsemaphore()` |
| `sqltrigger(<object>/<attribute>, <query>[, <delim>][, <field delim>])` | New: the same in a function, which returns at once |
| `sqlsemaphore(<object>/<attribute>, <query>, <semaphore>[, <delim>][, <field delim>])` | New: starts a query that can be long, and returns at once. The result is written in the attribute, then the semaphore is notified: see below |
| `sqlescape(<text>)` | New: makes a text safe between two `'`. The rule depends on the engine: MySQL also needs it for `\` |
| `@sqlinit`, `@sqlconnect`, `@sqldisconnect` | As before, for the wizards: start the connection again, or stop it |
| `sqlinit()`, `sqlconnect()`, `sqldisconnect()` | The same in functions, with the right name for the last one |

- An error gives `#-1`, and its text goes to the player, as before.
- **`sqlsemaphore()` and `@wait` let a command go on when the result is there**, with its `%0` and its registers:

  ```
  think sqlsemaphore(me/RESULT, SELECT name FROM players, me/SQLDONE) ; @wait me/SQLDONE=@pemit %#=[get(me/RESULT)]
  ```

  The order does not matter: a semaphore that is notified before its `@wait` does not block it. Checked with the server of today.
- For `sqlsemaphore()`, the player must be able to set the attribute, and to notify the semaphore, as for `@set` and `@notify`. An error writes `#-1` and its text in the attribute, and notifies too: nobody waits forever.
- The power is called `use_sql` again. `use_module` stays as another name.

### Parameters

| Parameter | Use |
|---|---|
| `sql_engine` | New: see above |
| `sql_database` | Name of the database. For SQLite, a file in `db/`: a name, never a path |
| `sql_host`, `sql_port`, `sql_username`, `sql_password` | For PostgreSQL and MySQL. With SQLite, the log says that they are ignored |
| `sql_reconnect` | Connect again by itself, in the slave: the game does not wait for it |
| `sql_wait` | New: milliseconds that all the `sql()` of one command can wait, together |
| `sql_timeout` | New: seconds for a query of `@sql` |
| `sql_socket` | Ignored: it had no use for the administrators |

### In the slave

- `sql.c` has the common part: requests, results, limits, connection lost. Each engine is a small file with the same functions: connect, query, cancel, disconnect.
- **Two connections to the database**, each in its thread: one for `sql()`, one for `@sql`. A long `@sql` does not delay `sql()`. The main thread keeps reading the game, so the watchdog sees a slave that answers during a long query.
- The slave does not read the configuration: it asks the game. Only the slave of SQL can have `sql_password`.
- A result goes to the game field by field, so that a text can have any character, and that `NULL` is not an empty text. It has a limit of size, in the slave and in the game.
- The texts are in UTF-8. The slave refuses what is not valid, and in the legacy mode only ASCII goes to the game, as elsewhere.

### In the game

- The module keeps the requests, as `net_dns.c` and `net_passwords.c` do.
- The list of the slaves is fixed today. A module must be able to add its own: name, settings that it can ask, function for its answers. It then has the watchdog, the new starts and `@list slaves` for free.
- While `sql()` waits, the game only reads this slave. The results of the other queries that come at this moment stay in a list: an attribute must never be triggered in the middle of an evaluation.
- The player, the object or the attribute can be gone when a result comes: check them again then.
- A `@restart` or a crash cancels the queries that wait. Their attributes are not triggered nor written. The commands that wait for a semaphore are lost at a restart too, so none stays behind.

### Work, in this order

1. **Slaves for the modules** (done), with no visible change
   - `net_slaves.c` accepts the slaves of the modules, and lets a module start, stop and wait for its own.
   - Test with a small module and a false slave. Describe it in the guide of the modules.
2. **SQLite and the common part** (done, v4.0.0.1303)
   - The module, the slave, its messages, `@sql`, `sql()`, the commands of the connection, the parameters, the power.
   - Limits of SQLite: no other file (`ATTACH`, `VACUUM INTO`, extensions, most `PRAGMA`), memory, size of the file, time.
   - Mode WAL, so that a long read does not stop a write.
   - Remove `src/modules/db_sql`. Write the help again, without mSQL.
3. **For the softcode: `@sql/trigger`, `sqltrigger()`, `sqlsemaphore()` and `sqlescape()`** (done, v4.0.0.1303)
   - The attribute gets the result, the number of rows and the error. The functions can choose the separators, the commands use spaces.
   - `@backup` has the SQLite database, from a coherent copy made by `netmush-sqlite copy`: the backup can run in another process, without the slaves. INSTALL.md says how to restore it.
4. **PostgreSQL** (done, v4.0.0.1309), with `libpq`. TLS if the server has it. INSTALL.md advises an account with few rights, and says that `@backup` does not have this database.
5. **MySQL/MariaDB** (done, v4.0.0.1309), with the library of MariaDB. To cancel a query, a second connection has to ask for it.

Each part has its branch and its pull request. Each one but the first has its version.

### Checks

- The examples of the help give what it says, with the three engines.
- A query that never ends: with `@sql`, the game answers the others as usual. With `sql()`, it waits for the time of `sql_wait`, not more, even with many `sql()` in the same command.
- A write that was canceled: with SQLite, nothing of it stays.
- The slave killed, frozen, or that sends random messages. The database locked by another program, damaged, or on a full disk.
- Large results, `NULL`, separators, quotes, colors and invalid characters in the texts, random SQL on the AddressSanitizer build.
- No password of SQL in the logs, in `@list` or in the answers.
- For PostgreSQL and MariaDB: the server stopped, slow, or restarted during a query. These tests start their own server in the directory of the tests, and never use one that is already there. Without the server on the computer, the test says that it did not run.

### Risks

- **The game does wait for `sql()`**, up to the limit. The help must advise `sqltrigger()`, `sqlsemaphore()` or `@sql/trigger` for what is not a fast search.
- **With a server, a canceled write can still be done**, if the connection is lost at the wrong moment. The help must say it.
- **SQL written with the texts of the players.** `sqlescape()` helps, but the softcode has to use it.
- **The syntax of SQL depends on the engine.** The game sends the query as it is: softcode written for MySQL can need changes for SQLite.
- GitHub does not see an error in the slaves of PostgreSQL and MySQL: never publish a change of SQL without the local tests.

## Step 10: flags and powers of the modules

A module has its own flags and powers. Before, they were all in the tables of the server, also when the module was not there: `comm_all` for `comsys`, `use_sql` for `sql`, and `PLAYER_MAILS` for `mail`. There was little room left: 10 bits and 9 letters for the flags, 26 bits for the powers.

### How it works

- [object_module_flags.c](../../src/netmush/object_module_flags.c) has all of it. A module gives its tables to `register_flags()` and `register_powers()`: see the [guide of the modules](../../docs/Code/MODULES_DEVELOPMENT.md#flags-and-powers).
- **Two words of each object are only for the modules**: 32 flags and 32 powers. Those of the server stay as they were.
- The server chooses the bits. The database only knows the names, in one record of its own, so the records of the objects do not change. To have more room later, only the size of the words changes.
- What belongs to a module that is not loaded is kept, and not shown.
- The three old bits are moved when they come from a database or a flatfile, of any version. They must never have another use: an old file can still have them.
- The flatfile writes `module:name`. The three old names stay without a module, so an older version can read the flatfile of a game that has no other one.

### Choices that changed on the way

- `CA_MODULE_OK`, the permission `sql_ok`, stays: softcode and configurations can use it. The server asks the power of the module `sql`.
- `@list powers` and `examine` show the powers of the modules after those of the server.

### To go back to an older version

The old version does not know the new record: these flags and powers are lost there. Restore the backup made before the upgrade.

## Step 11: additions to Telnet

All of it is in `netmush-telnet`. The clients that do not know these options see no difference.

### Work, in this order

1. **Compression (MCCP2): done.** With `zlib`, optional in the build
   - A protocol can now change its bytes just before they leave: `pack()` in `connection.h`. The bytes of a turn of the loop leave together, so the compression costs no delay.
   - About 64 KB of memory for each client that uses it, and nothing for the others.
2. **Description of the game (MSSP): done**
   - It says the same as `INFO`, which everybody can already read: the lines `info_text`, and the players that are not hidden. No new parameter.
3. **TLS: done.** On its own port, `tls_port`, off by default. With OpenSSL 3 or newer, optional in the build
   - It is another program, `netmush-tls`, made of `telnet.c` and `tls.c`, and not a second port of `netmush-telnet` as planned first: only this one has the key of the certificate, and a problem in OpenSSL cannot touch the other players.
   - The game reads the certificate and its key, and gives them to the program, as it does with the key of SSH.
   - It looks at the two files every 5 seconds, and sends them again once they stop changing: they are not written together. A bad certificate does not replace a good one.
   - No compression on these connections: the size of a compressed text can tell what is in it.
   - `WHO` shows `TLS`, `terminfo()` has `ssl`, the word of PennMUSH, and MSSP gives the port.
4. **Data for the game clients (GMCP): done.** Messages with a name and a text in JSON, both ways
   - From the game: `oob()`, named as in PennMUSH, sends a message to players that the object controls.
   - From the client: a message runs `@aclientdata` on the player, the master room and the zone, as `@aconnect` does. What comes before the login waits for it.
   - Only valid JSON goes through. Each message uses the quota of the commands: over it, they are lost.
   - A long message leaves the game in several parts. If one is lost, because the client is too slow, nothing of it is sent.
   - The server only carries the messages. `json()` and `json_query()` write and read them.

### Checks

- Tests: `telnetcompression`, `telnetstatus`, `telnettls`, `clientdata`, `json`.
- JSON: the same answer as the module `json` of Python on random texts.
- Random options, texts and disconnections on the AddressSanitizer build.

## Step 12: the public API

Two accesses, for two uses, with the same operations:

- **`netmush-api`**, a slave: the public API, for the outside. It speaks WebSocket: a browser cannot open a connection of Telnet or SSH, but it can open this one. The goal after that is a client in HTML5.
- **The module `agent`**, which was the module `api`: the access of the AI agents, and of the other programs of the same computer, through the Unix socket `netmush.sock`. The MCP server and the tests use it.

### What stays in the game

`eval`, `get`, `set`, `examine`, `who`, the commands and the logins read the database and check permissions: they run in the server, in `net_api*.c`, for both accesses. Permissions are written once. Everything that comes from the network stays in the slave: WebSocket, TLS, sizes, texts that are not valid.

### Choices

| Subject | Choice |
|---|---|
| Existing configurations | `module api`, `api_socket` and `api_max_sessions` still work. The log tells the new name of the module |
| WebSocket | One JSON object by message, the same as on the local socket |
| Port | `api_port`, 0 by default: nothing is public without it |
| Encryption | `wss` with `tls_certificate`. Without a certificate, only `127.0.0.1`, for a web server that adds TLS |
| Operations | Allowed from the network with the permissions of the player. A parameter refuses `eval`, `get`, `set` and `examine` |
| Page of the client | Built in `netmush-api`, which gives it on the same port. No file is read, so no other one can be asked |

### Work, in this order

Each part leaves a game that works.

1. **The separation** (done): the operations in the server, the module `agent` for the local socket. The tests of before pass with `module api`
2. **WebSocket** (done): `netmush-api`, `api_port`, TLS, limits, and the same tests through it. [docs/API.md](../../docs/API.md) describes it
   - The slave tells the game that a client is there only once WebSocket is accepted. A page or a robot takes no place in the game
   - The header `Origin` is not checked: there is no cookie to protect. The page of part 4 changes nothing to that: it keeps no session
3. **What a client for players needs** (done): login screen, creation of a character, guests, prompts, size of the screen and colors, data of GMCP in both directions
   - A password needs no message to hide it: the client sends it in its own field, never as a typed line
   - No commands without an answer: a client shows `output` and the events the same way
4. **The client in HTML5** (done): text with its colors, input with a history, telephones, screen readers
   - Three files without any library, in `src/netmush/slaves/client/`. `client.cmake` puts them in `netmush-api`
   - The colors follow the flags of the character, as with Telnet
   - Not done: a use of the data of GMCP, such as a map

### Security

- An open port brings anybody: the limits of the logins, the site rules, the quotas and `max_players` apply as with Telnet, with the real address of the client.
- Behind a web server, all the clients have its address. `X-Forwarded-For` is only believed from the address in `api_proxy`.
- No cookie: a login needs the name and the password, so another site cannot use the session of a player. The header `Origin` can also be limited.
- Limits before the login: sessions of one address, size of a message, time to log in. A client that does not read is disconnected.
- The page never writes the text of the game as HTML: a player must not be able to send a script to another one.

### Checks

- The tests of the API on both kinds of connection, and the fragments, sizes and wrong messages of WebSocket.
- Random messages on the AddressSanitizer build.
- The client in real browsers.

## Step 13: the characters of the AI

Done. An AI plays a character made for it, and the others can know it.

| Subject | Choice |
|---|---|
| Kind of object | A player with the flag `AGENT`, not a new type of object: the server tests the type of the players in about 200 places, and the softcode compares `type()` with `PLAYER` |
| Creation | `@pcreate/agent`, or `@set *<player>=agent` by `#1` |
| Access | Only the module `agent`. The rule is in the server, so it stays without the module |
| Identity | The program must give the model of the AI. The module writes it in the public attribute `AI_MODEL` |
| Powers | Never a wizard or a royalty. The powers of `@power` stay possible |

The server cannot recognize an AI that uses an ordinary character without saying it.

## Step 14: panels in the web client

**Done**, with [docs/PANELS.md](../../docs/PANELS.md) for the authors of games. The web client shows panels beside the text: gauges, values, a map, buttons. This client is the first site of every new game, so it knows nothing of any game: the softcode says what to show, and the client only draws it.

### Choices

| Subject | Choice | Reason |
|---|---|---|
| Messages | Our own package, `Panel` | There is no common format: `Char.Vitals` or `Room.Info` have other fields in each game, and do not say how to show them |
| `Char.Vitals` and the others | The web client ignores them | A game can send both, for Mudlet for example |
| Server | No change: `oob()`, `@aclientdata` and `json()` are enough | |
| Colors | Names, never values such as `#ff0000` | The client has the right one for the dark and the light page |
| Without panels | The page stays as it is now | A new game has nothing to do |
| Protocol | The same messages with GMCP on Telnet | Other clients can draw them too |

### From the client

After it is connected, the client says what it knows, with the usual message:

```json
Core.Supports.Set ["Panel 1"]
```

It arrives after the login, right after `@aconnect`: this is when the game sends its panels, also after a restart. `1` is the version of this format. It changes only if older clients would fail.

### From the game

| Message | Effect |
|---|---|
| `Panel.Set` | Creates a panel, or replaces the one with the same `id` |
| `Panel.Update` | Changes some values of a panel, and nothing else |
| `Panel.Remove` | Removes a panel: `{"id":"ship"}`. Without `id`, removes them all |

```json
Panel.Set {"id":"status","title":"Status","order":1,"items":[
  {"type":"gauge","key":"health","label":"Health","value":42,"max":60,"color":"green","low":25},
  {"type":"timer","key":"air","label":"Air","seconds":580,"max":600,"color":"cyan"},
  {"type":"value","key":"money","label":"Money","value":"150 credits"}]}

Panel.Update {"id":"status","values":{"health":37,"money":"140 credits"}}
```

- `id` and `key` have letters, digits and `-_.`, at most 40 characters. `title` and `order` are optional. The panels are sorted by `order`, then by arrival.
- `Panel.Update` gives the new main field of each item: `value`, or the one in bold in the table below. An unknown `id` or `key` is ignored.

### Items

| `type` | Shows | Fields |
|---|---|---|
| `gauge` | A bar, with its numbers | **`value`**, `max` (100), `min` (0), `color`, `low`: under this percentage, the bar takes the color of an alert |
| `timer` | Time that goes down, with a bar if there is a `max` | **`seconds`** that remain, `max`, `color`. The client counts: the game sends nothing each second. An empty text stops it |
| `value` | A label and its value | **`value`**: a text or a number, `color` |
| `text` | A paragraph | **`value`**, `color` |
| `list` | Lines, such as who is there | **`items`**: texts, or objects with `label`, `value`, `color` and `command` |
| `buttons` | Buttons | **`items`**: objects with `label` and `command` |
| `map` | Places and the ways between them | **`here`**: the `id` of the place of the player, `places`: objects with `id` (any text or number, such as a dbref), `x`, `y` (from -100 to 100), `label`, `color` and `command`, `links`: pairs of `id` |

All the types accept `key` and `label`. The client ignores the types and the fields that it does not know.

```json
Panel.Set {"id":"map","title":"Map","items":[
  {"type":"map","key":"map","here":"hall",
   "places":[{"id":"hall","x":0,"y":0,"label":"Hall"},{"id":"yard","x":1,"y":0,"label":"Yard","command":"east"}],
   "links":[["hall","yard"]]}]}
```

`x` goes to the right and `y` down, in steps of the size of a place. The map moves alone when `here` changes.

**Colors:** `red`, `green`, `yellow`, `blue`, `magenta`, `cyan`, `quiet`, and `accent`, the one of the page. An unknown name gives the color of the text.

### Commands

`command` is the line that a click sends, as if the player typed it: same permissions, same limits, and it shows in the text. It has one line of 200 characters at most, and the page shows it before the click. The client never sends one without a click.

### Example

On an object of the Master Room that belongs to a wizard and has the flag `INHERIT`: without it, the object does not control the players, and `oob()` sends nothing. Tried on a server, with quotes in the name of an exit:

```
@aclientdata Panels=@switch %0=Core.Supports.Set,@trigger me/SHOW=%#
@set Panels=inherit
&SHOW Panels=think oob(%0,Panel.Set,json(object,id,json(string,here),title,json(string,name(loc(%0))),items,json(array,json(object,type,json(string,buttons),label,json(string,Exits),items,u(EXITS,%0)))))
&EXITS Panels=\[[iter(lexits(loc(%0)),json(object,label,json(string,name(##)),command,json(string,goto ##)),,\,)]\]
```

`docs/` gets a complete one that works in any game: the place, its exits as buttons, and who is there.

### On the page

- Wide screen: a column at the right of the text, which the player can hide. Telephone: closed above the text, one touch opens it. The choice stays in the browser.
- The width of the text changes with the column, so `width()` stays right.
- Screen readers: the panels are regions with a title, and the gauges say their values. They never interrupt the reading of the text.
- The panels go away with the player: logout, or connection closed.

### Security

- **A name chosen by a player must never be in a `command`**: the game evaluates the text of `goto` and `look` with the rights of whoever clicks, so a name with `[...]` would run. The example writes the number, `goto #12`. The help says it.
- The texts only go in the page with `textContent`. No HTML, address, picture or style comes from the game.
- Limits: 12 panels, 50 items in each, 100 lines in a list, 200 places and 400 links in a map, 500 characters in a text. What is over is not shown. The game cannot send more than 8000 characters in a message.
- A wrong message is ignored, and written in the console of the browser to help the author of the game.

### Work, in this order

1. The panels in the client, without the map: `gauge`, `timer`, `value`, `text`, `list`, `buttons`: **done**
2. The map: **done**. The player can move it, and it stays centered on `here`
3. `help PANELS` and the complete example in `docs/`: **done**. The test `panels` runs this example as it is written

### Not in this format

The look of the site itself (logo, colors, welcome text beside the game) is another subject: it must not need a player who is connected.

## Step 15: commands in the text (links)

Approved. `net_links.c` has the links of the server. An exit, an object or a topic of the help becomes a link in the text: a click types its command. The players without a client for this see the same text as today.

### Choices

| Subject | Choice | Reason |
|---|---|---|
| Format for Telnet, SSH and TLS | OSC 8, with the addresses `send:` and `prompt:` | Mudlet has them since 4.20. A text without anything else to negotiate for each link |
| Who gets them | Only the clients that say so: `OSC_HYPERLINKS_SEND` and `OSC_HYPERLINKS_PROMPT` in the Telnet option NEW-ENVIRON (39, RFC 1572) | A client that does not know them could show the codes. A terminal opens the address with another program |
| Web client | The same links, asked with a new field `links` of the operation `client` | |
| Pueblo | Its own links, `<a xch_cmd="...">`, which `look` already writes | It has no `prompt`: a click always sends the command. Seen in the source of [Pueblo/UE](https://github.com/uecasm/pueblo) |
| MXP | No | Old, large, and OSC 8 does what is needed |

NEW-ENVIRON: the server only asks for these two variables, by name. It must not ask for all of them: they include the name of the user on some systems. The client can change its answer later (`INFO`).

### What becomes a link

1. **By the server itself**: the exits and the contents in `look`, and the topics after `See also:` and `Continued in` in the help.
2. **By the softcode**: a function, `clickable()`, which gives the text alone to those who cannot use it.

`terminfo()` has a new word, `links`.

### Rules of security

A link hides what it does behind a text. In a game, most of the texts come from other players, so a link must never do something that the player did not see.

1. **`send:` is only for what we trust.** The server uses it for its own links. `clickable()` uses it only if the object that calls it belongs to a wizard and has the flag `INHERIT`, the same objects that can already act for the players with `oob()` and `@force`.
2. **For all the others, `clickable()` writes `prompt:`.** The click puts the command in the input line, and the player reads it before pressing Enter. The web client does the same. For Pueblo, which cannot, there is only the text.
3. **A name is never a command, and never goes in one as it is.** `goto` and `look` evaluate their text with the rights of whoever clicks. A link has the name only if it is plain (letters, digits, spaces and `-_.,'"!?`), otherwise the number of the object: `goto North`, `goto #12`. The links of Pueblo follow this rule too.
4. **The client shows the command.** Mudlet writes `Send: <command>` when the mouse is on the link. The server never sends the options of Mudlet (`?config=`), which can replace this text, hide the link or add a menu. The web client shows the command in the same way, and writes it in the text after the click.
5. **No address of the web.** `clickable()` only makes commands: a text that says one site and opens another is the usual trap. The web client already makes links of the addresses that are visible in the text.
6. **The command is one line of 200 characters at most**, without control characters. In the address, everything except letters, digits and `-_.` is written `%XX`: nothing can end the link, or begin an option with `?`.
7. **Nobody can write such a code by hand.** Only the codes of colors go to the clients (`level_ansi_stream()`), and the number of a link is drawn at random.
8. **A link always ends** with its line, even when the text is cut at 8000 characters. A link that stays open would take the text of the others.
9. **The player can refuse them**, with a setting of the web client. Mudlet has its own.

What remains possible: a player can copy a text with a `send:` link of a trusted object, and give it another label. So the help of `clickable()` must say: never put in a link something that cannot be undone, ask for a confirmation.

### How the text keeps a link

The functions on texts (`strlen()`, `mid()`, `ljust()`, `edit()`...) know the colors, as `ESC[...m`. A link is one more of these codes, `ESC[=<number>m`, and `ColorState` has its number: these functions copy it, cut it and end it without knowing it. A reset of the colors ends a link too.

- The number is the place of the command in a table of `net_links.c`, with 49 random bits: nobody can write the code of a link that they did not receive. The table keeps the last 16384 different commands. When a number is no longer there, the text stays, without a link.
- Only `queue_message()` writes the command, for the clients that want links and for Pueblo. `queue_string()` removes the codes for all the others.
- `set()` writes the colors as `%x`, and `atr_add_raw()` and the mail remove the codes: a link does not outlive the server.

Measured on the Release build, with texts of 2000 characters, half of them with 270 codes of colors: the time of 18 functions is the same as before, and the output of a text with colors takes 20 % less.

### Work, in this order

1. Rule 3 for the links of Pueblo: **done**, with the test `pueblolinks`
2. NEW-ENVIRON, `terminfo()`, the field `links` of the API, and the links of the server in `look` and the help: **done**, with the test `links`. The text of the game never has the codes: only the output of a connection has them
3. The web client: `send:`, `prompt:`, the setting: **done**
4. The function `clickable()`, with its help: **done**, with the test `clickable`. It is not named `link()` because `link()` already exists, and does the same as `@link`
5. Random texts and random cuts on the AddressSanitizer build, and the same output as before for a client without links: **done**. This found a color read from a memory that nothing had filled, in `table()` and `tables()`

## Step 16: ideas from TinyMUX

Approved. [TinyMUX](https://github.com/brazilofmux/tinymux), by Brazilofmux, comes from the same family, and its license is compatible with ours. These ideas are worth taking, with the names that it uses, so that a softcode can go from one server to the other. Give credit to it for each one.

1. **Limit the wrong passwords of each address**: done, in `net_login_limit.c`, with the test `loginlimit`. `retry_limit` closes a connection, but a program can connect again.
2. **History of the channels**: done, in the module `comsys`, with the test `channelhistory`. `crecall()` and `cbuffer()` read it. Functions for the panels to read the mail remain to be studied: `mail()` and `mailfrom()` already exist.
3. **Small functions**: done, in `functions_string_chars.c`, `functions_string_encode.c` and the files of the lists and numbers, with the test `smallfunctions`.

### Choices for the wrong passwords

- **Count the addresses, never the characters.** The names are public: with a limit for each character, anybody could keep a player out of the game.
- **Refuse, never make the visitor wait.** The server has one thread: a pause would stop the game for everybody.
- **The refusal comes before the password is read**, so it does not tell if it was right, and costs no hash.
- **An IPv6 network of 64 bits is one address**, as for the other limits.
- **A login that works erases nothing.** Otherwise, the owner of a character could try the passwords of the others.
- **The table has 512 places and never grows.** When it is full, the address with the fewest wrong passwords leaves.
- It does not stop an attack from thousands of addresses. Good passwords do.

### Choices for the history of the channels

- **No history by default.** The owner chooses for each channel, up to `channel_history_limit`. The players do not expect their words to be kept, so the members are told when it starts, and those who join too.
- **Only the members who can receive can read it**, wizards included: they have to join, and the others see it. They also read what was said before they joined.
- **Only what people say is kept**, not who comes and goes: this would fill the history, and tell when somebody was there.
- **It is saved with the channels**, in the version 5 of their file. A game without any history still writes the version 4, which older servers read.
- A message has its author, for the flag `NOSPOOF`. It has no author any more once this object is destroyed: another one can take its number.
- TinyMUX keeps the messages in attributes of an object. Here, a channel has no object.

### Choices for the small functions

- **The digests are written in the server**, in `core_digest.c`: a game does not need OpenSSL for them. The checksums of the backups use the same code.
- **`printf()` never cuts a value to its width**, as the help of TinyMUX says, but not its code. `.<n>` cuts.
- **`chr()` and `decode64()` give only what a player can type**, and colors for `decode64()`. Otherwise a softcode could send commands to the terminals of the others.
- **`encode64()` refuses a text whose answer is too long.** A part of the answer would be the code of another text.
- **`strdistance()` takes 1000 characters at most**: its time grows with the square of the length.
- **`sortkey()` evaluates its attribute once for each element**, and keeps the order of the equal ones.

### Not taken

The compiler of softcode (JIT), Lua in the server, SQLite as the storage of the game, and clients for each system: too much to maintain for what they give here.

## Step 17: ideas from PennMUSH

Approved. [PennMUSH](https://github.com/pennmush/pennmush) comes from the same family too. Use the same names and the same results when nothing of ours is in the way, and give credit to it for each one. Read its code and its license before taking more than an idea.

1. **An object that receives the events of the game**: done, in `core_events.c`, with the test `events`. A softcode can act without a change in the server.
2. **A check of what the players build**: done, `@warnings` and `@wcheck` in `cmd_warnings.c`, with the test `warnings`.
3. **Small functions**: done, with the test `changedtexts`. `tr()`, `strinsert()` and `spellnum()` are in `functions_string_change.c`, `wrap()` with `border()`, `letq()` with `localize()`, `isjson()` and `json_mod()` with `json()`, and `textsearch()` with `helptext()`.
4. **Suggestions for typing errors**: done, in `core_suggest.c`, with the test `suggestions`. For the topics of the help, the functions, the commands and the exits.

### Choices for the events

- **Only God names the object**, with `event_handler`: it sees the addresses of the players. It cannot be destroyed while it has this role, because its number would go to another object.
- **An event tells, it does not prevent.** The attribute runs from the queue, after what happened: the server never waits for the softcode.
- **What the object does itself is not an event.** Otherwise an object that creates another one when an object is created would never stop.
- **A wrong password never gives what was typed**: a password can be in the place of the name. There is no event any more once the address has reached its limit.
- **The moves have no event**, unlike in PennMUSH: there would be too many. A flag or a power has one each time somebody changes it, without the restriction `event` of PennMUSH.
- When another process does the dump, the event waits for its end, and it is the main loop that tells it, not the signal.

Pages written in softcode (`@respond` in PennMUSH) are not taken: `netmush-api` and its web client already give access to the game from outside.

### Choices for the check of the buildings

- **It only speaks when it is asked.** PennMUSH also sends the warnings to all the players at intervals. `@cron` can do it here, for those who want it.
- **`none` on an object replaces the flag `NO_WARN`** of PennMUSH, and needs no new flag. The list is the attribute `BuildWarnings`.
- **`@wcheck/all` answers to the wizard who asks**, not to all the owners.
- **What nobody sees needs no description**: the things in the master room. The default objects and the parents count too.

### Choices for the suggestions

- **Only what the player can use, and sees**: no command without the permission, no hidden exit. The `$`-commands are never named, because their objects can be secret. Neither are the commands with a permission in softcode: it would have to run.
- **One error for a name of 6 letters or less, two for a longer one.** Two letters exchanged are one error. There is nothing for a name under 3 letters. More errors give names that have nothing to do with it.
- **The suggestion for a command is a line apart**, only for what somebody types. `huh_message` stays as the game wrote it.
- `helptext()` still gives the plain answers: a softcode reads them.

### Where TinyMUX and PennMUSH differ

The functions of step 16 follow TinyMUX:

- `hmac()` takes the text, the key, then the algorithm. PennMUSH takes the algorithm, the key, then the text.
- `unique()` removes all the elements that are already before. PennMUSH only removes those that follow each other.
- `digest()` and `hmac()` answer in upper case. PennMUSH answers in lower case, and has `digest(list)`.

So do those of step 17, except `textsearch()`, which TinyMUX does not have:

- `wrap()` takes the justification, the margins, the hanging spaces and the separator, in this order. PennMUSH takes the width of the first line and the separator.
- `letq()` gives back all the registers. PennMUSH only gives back those that it names.
- `spellnum(1234)` is "twelve hundred thirty-four".
- `strinsert()` takes a position before the start as the start.
- `json_mod()` has no `sort`, which only PennMUSH has. An invalid path has its own error.
- A search of `textsearch()` counts as 50 functions, because it reads the whole file: about 1 ms for `help`.

## Step 18: a lock for the children

Done: `@lock/inherit`, with `object_lock()` in `object_locks.c` and the test `inheritlock`. A lock on a parent can close all the doors that depend on it.

- **It is a lock apart** (`InheritLock`, `InheritUseLock`...). The default lock also says who can take an object: if it were inherited, to protect a parent would close all its exits. In TinyMUSH 3.2 and TinyMUX, no lock is inherited. In PennMUSH, all are, unless they are private.
- **The locks that say what one can do with an object**: default, drop, give, receive, enter, leave, use, speech, tport and telout. Not those that give rights over it (control, chown, link, open, parent): the owner of a parent must not give away the children of the others.
- **The key is evaluated for the child**, and the lock of the child replaces the one of its parents.
- **One function tells the lock that counts**: `object_lock()`. Do not read the attribute of a lock directly, except to show or copy what is on the object.

## Step 19: the help of the modules

Done: each module has its own help, which the server adds to `help`, `wizhelp` and `qhelp` only while the module is loaded. The test is `modulehelp`.

- **The name decides**: `help_mail.txt` completes `help` when the module `mail` is loaded. There is nothing to configure, and it is the same for a module written by somebody else.
- **The text is with the code**: `src/modules/<name>/help.txt`. `install_module_help()` installs it.
- **The main file wins** when two pages have the same title, and an abbreviation never hides a title.
- **What stays in the main help**: what the server does without a module (the flag `AGENT`, GMCP, the panels), and the page `Modules`, which says where to look.

## Step 20: a login screen for each protocol

Done: `connect.txt` for everybody, then the text of the protocol, such as `connect_ssh.txt`. The test is `loginpages`.

- **The common text first, then the other one**, and both are optional parts of the same rule as the help of the modules: the name decides. An `include` in the texts was considered: it would need rules for loops, paths and backups, for a few lines of text.
- **The distribution has none of these files**: the server does not know which other ports the game opens. `wizhelp login screens` says what to write.
- **The texts for a full or closed game, and the message of the day, stay common**: they do not depend on the protocol. Pueblo keeps its own page, because its client only tells its name after the login screen.

## Step 21: a bulletin board

Done: the module `bbs`, which does what Myrddin's BBS does in softcode. The test is `bbs`.

- **The commands have the same names, with a `@` in place of the `+`.** The `+` is for the softcode: no command of the server or of a module may start with it. The program and its texts are new: nothing was copied.
- **The locks are the keys of `@lock`**, with the two short forms of the softcode, `flag/<flag>` and `<attribute>/<value>`. Who cannot read a group does not know that it exists.
- **What was read is kept by the identifier of the message**, never by its number, which changes when another message goes away.
- **An anonymous author stays so everywhere**: lists, searches, notifications, and after a move. Only the administrators see the name.
- **Not done**: functions for the softcode, and the conversion of the messages of a board in softcode.

## Step 22: a review with random commands

Done: the whole server called at random, on the builds with AddressSanitizer, UBSan and ThreadSanitizer. The new tests are `sortshiftgrid`, `forcedcommands`, `destroyedleaves` and `tellsother`.

- **A command can run in the middle of another one.** `force()` does not wait, and nearly every function that tells something to a player evaluates a lock. What lives longer than a command (a connection, a channel, a message, an added command) is freed with `XFREE_LATER()`: the main loop does it when no command is running.
- **After softcode, look again** at what it can change: the number of a free place, the end of a list, the name of a channel.
- **Each command has its own limits, and gives back those of the command that called it.** `stack_is_full()` is the last guard, because the limits count functions, commands and locks apart.
- **The allocator** finds a block from its start with a table. The tree sorted by address is only for a pointer to the middle of a block, and receives the new blocks when it is needed.
- **Compare what the witnesses see**, not only the author of the command. About 14,000 random commands run on TinyMUSH 3.2 and here, with three other players and all the messages set (`@osucc`, `@oleave`...), found two lines sent to the wrong player.
- **`XTEXT()` for a buffer that receives a text, `XMALLOC()` for the rest**: the second one clears all the block.

## Step 23: signatures, and the functions with side effects

Done.

- **`@bbsig` keeps the signature in the file of the bulletin board**, in records `S` after the drafts. It is evaluated at each message, with all the limits of `nofx()` and its own registers: a signature makes a text, and nothing else.
- **Functions of the board.** They see what the player sees: locks, anonymous authors, unread messages. An object works for its owner only if it controls them. The softcode of a lock can read the board while a command runs, and `bbpost()` is then refused.
- **The types of the functions with side effects** (`FN_DBFX`, `FN_QFX`, `FN_OUTFX`, `FN_VARFX`, `FN_STACKFX`) were checked with the call graph of GCC (`-fcallgraph-info`), from each function of the softcode to what writes, sends or queues. A new function that has an effect needs its type in the table, and a line in the test `nofx`.
- Not in the list, as in TinyMUSH 3: `search()`, `stats()` and `entrances()`, which can cost money, and `setq()`, which only changes registers (`private()` and `localize()` are for this).
- **No old names for what version 4 added.** The aliases of the module `agent` are gone. Before a name is removed, look for all its forms in the configurations of real games: `module api` was still there, and an old `libapi.so` crashed the server. A module now has the version that it was compiled with (`cmake/module_versions.cmake`), and the server refuses the others. Those that help the games of TinyMUSH 3, TinyMUX or PennMUSH stay.

## Step 24: more functions and commands of TinyMUX

A second comparison with TinyMUX, of all its functions and commands. In this order:

- **A. Mail and channels. Done.** `maillist()`, `mailcount()`, `mailinfo()`, `mailsubj()`, `mailsend()`, `channels()`, `chaninfo()`, `chanusers()`, `chanuser()`. The fields have the names of TinyMUX. A function never shows more than the command that already exists: a hidden channel looks like one that does not exist, and a hidden player like one who is not there. `mailsend()` sends in the name of the object that calls it: otherwise any object without `INHERIT` could write in the name of its owner.
- **C. Tools for softcode. Done.** `@scan`, `@hook/list`, `parenmatch()`, `lcmds()`, `lockencode()`, `lockdecode()`. `@function/list` already existed. `@scan` (`cmd_scan.c`) looks in the order of `try_softcode()`: change both together. A script that sets objects, parents, locks and patterns at random, then compares what `@scan` tells with what the server runs, found an old bug of the zones and one in `@scan`.
- **D. Small functions. Done** (`functions_string_letters.c`, `functions_math_numbers.c`, and the files of the similar functions), and the switches `page/blind`, `@oemit/list`, `@teleport/list`, `@dolist/break`, `@trigger/notify`.
- **E. Other names. Done**, for what already exists, for softcode that comes from TinyMUX.
- **B. Paths. Done** (`functions_object_route.c`, `cmd_walk.c`). `route()`, `lrooms()`, `@walk`, `@patrol` and the flag `NAVIGABLE`. TinyMUX keeps tables of the paths; here each search explores the map, 0.2 ms for 4900 rooms, and a travel keeps its path until an exit of it changes.
- **History of the connections. Done** (`net_history.c`). `connlog()` and `addrlog()`, and the commands `@connlog` and `@addrlog`, off by default: `connection_log`, `connection_log_days`. TinyMUX keeps it in SQLite; here it is a text file beside the database, `<name>.connlog`, out of the backups and flatfiles. A dbref that is used again must never show the addresses of the previous player: `history_forget()` when a player is destroyed or becomes a toad, and `connlog()` ignores what is older than the player.

Not to take: Lua, JIT, reality levels, `@email`, `@icmd`, `@dbclean`, and `@protect`: our aliases, 10 for each player, already reserve names.

## Leave as it is, unless there is a need

- `conf_nametabs.c`: mostly tables.
- The other files between 1000 and 1600 lines. Splitting them is only useful if you already work on them.

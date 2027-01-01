# TinyMUSH Commands and Registries Reference

This reference consolidates how TinyMUSH registers and resolves commands, functions, flags, powers, attributes, and related switch/config tables. It is intended for contributors navigating or extending the server.

## At-a-Glance Index

- Commands: builtin `command_table[]` and dynamic `@addcommand`
- Functions: builtin `FUN flist[]` and user-defined functions
- Flags: `FLAGENT gen_flags[]`
- Powers: `POWERENT gen_powers[]`
- Attributes: builtin `ATTR attr[]`
- Switch Tables: many `NAMETAB` arrays used by individual commands
- Config Keywords: `CONF conftable[]`

## Core Registries

### Commands
- Table: `CMDENT command_table[]`
- Where: [conf_nametabs.c](../../src/netmush/conf_nametabs.c)
- Loader: `init_cmdtab()` builds `mushstate.command_htab` and adds `__` aliases. See [command_core.c](../../src/netmush/command_core.c).
- Dynamic: `@addcommand` stores entries in linked lists (`ADDENT`) and attaches to `CMDENT.info.added`.

CMD entries define name, switches, permissions (`CA_*`), extra data, call sequence (`CS_*`), optional hooks, and a handler pointer.

Example (excerpt):

```c
CMDENT command_table[] = {
    { (char*)"@@", NULL, CA_PUBLIC, 0, CS_NO_ARGS, NULL, NULL, NULL, {.no_args = do_comment} },
    { (char*)"@eval", NULL, CA_NO_SLAVE, 0, CS_ONE_ARG | CS_INTERP, NULL, NULL, NULL, {.one_arg = do_eval} },
    { (char*)"look", look_sw, CA_LOCATION, LOOK_LOOK, CS_ONE_ARG | CS_INTERP, NULL, NULL, NULL, {.one_arg = do_look} },
    /* ... */
};
```

Call sequence flags (`CS_*`) determine the arguments of the function and pre/post processing (ARGV, INTERP, CMDARG, etc.). The last field names the member of `CMDFUNCTION` for these flags, such as `.two_args_argv` for `CS_TWO_ARG | CS_ARGV`: the compiler then checks the arguments of the function, and the test `commandtables` that it is the right member. Permission bits (`CA_*`) gate access.

### Functions
- Table: `FUN flist[]`
- Where: [functions_table.c](../../src/netmush/functions_table.c)
- Loader: `init_functab()` inserts into `mushstate.func_htab`. See [functions_table.c](../../src/netmush/functions_table.c).
- User-defined: Managed via `@function` (`do_function`), tracked by `UFUN` list and `mushstate.ufunc_htab`.

Example (excerpt):

```c
FUN flist[] = {
  { "@@", fun_null, 1, FN_VARARGS | FN_NO_EVAL, CA_PUBLIC, NULL },
  { "ABS", fun_abs, 1, 0, CA_PUBLIC, NULL },
  { "HASPOWER", fun_haspower, 2, 0, CA_PUBLIC, NULL },
  /* ... */
};
```

The names must be in uppercase. Function flags (e.g., `FN_VARARGS`, `FN_NO_EVAL`) and permission bits (`CA_*`) control evaluation and access.

### Flags
- Table: `FLAGENT gen_flags[]`
- Where: [object_flags.c](../../src/netmush/object_flags.c)
- Loader: `init_flagtab()` → `mushstate.flags_htab`. See [object_flags.c](../../src/netmush/object_flags.c).
- Also see `OBJENT object_types[]` for type metadata in [object_flags.c](../../src/netmush/object_flags.c).

### Powers
- Table: `POWERENT gen_powers[]`
- Where: [object_powers.c](../../src/netmush/object_powers.c)
- Loader: `init_powertab()` → `mushstate.powers_htab`. See [object_powers.c](../../src/netmush/object_powers.c).

### Attributes
- Table: `ATTR attr[]`
- Where: [conf_nametabs.c](../../src/netmush/conf_nametabs.c)
- Note: Attributes with `!(AF_NOCMD)` get auto-exposed as `@<AttrName>` commands inside `init_cmdtab()`.

## Switch Tables (NAMETAB)

Switch tables define per-command switches and decode into bitmasks or constants passed via `CMDENT.extra`. Common fields: name (lowercase), min abbrev length, permission, and value.

The tables of the commands are all in [conf_nametabs.c](../../src/netmush/conf_nametabs.c), and most are named after their command: `clone_sw`, `emit_sw`, `lock_sw` and so on. The same file has the lists of words that the configuration uses:

| Table | Words |
|-------|-------|
| `access_nametab[]` | Permissions of commands and functions |
| `attraccess_nametab[]`, `indiv_attraccess_nametab[]` | Permissions of attributes |
| `list_names[]` | Options of `@list` |
| `logdata_nametab[]`, `logoptions_nametab[]` | What the log contains |
| `enable_names[]` | Options of `@enable` and `@disable` |
| `sigactions_nametab[]` | Reaction to a crash |

## Config Keywords

- Table: `CONF conftable[]`
- Where: [conf_nametabs.c](../../src/netmush/conf_nametabs.c)
- Purpose: Maps the parameters of `netmush.conf` to handlers and backing fields. Many entries reference nametabs to parse bitmasks (e.g., `access_nametab`).

## Initialization Summary

- Commands: `init_cmdtab()` → [command_core.c](../../src/netmush/command_core.c)
- Functions: `init_functab()` → [functions_table.c](../../src/netmush/functions_table.c)
- Flags: `init_flagtab()` → [object_flags.c](../../src/netmush/object_flags.c)
- Powers: `init_powertab()` → [object_powers.c](../../src/netmush/object_powers.c)

These populate the `mushstate` hash tables used at runtime.

## Handler Signatures (by CS_* flags)

See `CS_*` in [constants.h](../../src/netmush/constants.h). All the handlers return `void`, and start with `dbref player, dbref cause, int key`. Then come:

| Call sequence | Other parameters |
|---------------|------------------|
| `CS_NO_ARGS` | none |
| `CS_ONE_ARG` | `char *arg1` |
| `CS_ONE_ARG \| CS_CMDARG` | `char *arg1, char *cargs[], int ncargs` |
| `CS_TWO_ARG` | `char *arg1, char *arg2` |
| `CS_TWO_ARG \| CS_CMDARG` | `char *arg1, char *arg2, char *cargs[], int ncargs` |
| `CS_TWO_ARG \| CS_ARGV` | `char *arg1, char *args[], int nargs` |
| `CS_TWO_ARG \| CS_ARGV \| CS_CMDARG` | `char *arg1, char *args[], int nargs, char *cargs[], int ncargs` |

`CS_ONE_ARG | CS_UNPARSE` is different: the handler only receives `dbref player, char *command`.

The compiler does not check that a handler matches its call sequence. `key` has the switches and the `extra` field of the command.

`CS_INTERP` enables evaluation of arguments prior to dispatch; `CS_NOINTERP` disables it. `CS_STRIP_AROUND` controls brace stripping.

## Execution Flow (Commands)

1. Parse input → extract command token and args
2. Hash lookup (`mushstate.command_htab`) → resolve `CMDENT`
3. Permission check (`CA_*`) and those that modules add
4. Pre-hook (if present)
5. Dispatch to handler per `CS_*` signature
6. Post-hook (if present)

## Interactions and Lookups

- Builtin commands are in `command_table[]`.
- Attribute commands (`@Attr`) are auto-created from `ATTR attr[]` in `init_cmdtab()`.
- Dynamic `@addcommand` entries chain to the base `CMDENT` for matching and dispatch.
- Functions are looked up through `mushstate.func_htab` (builtin + user-defined via `@function`).
- Flags and powers are found via `mushstate.flags_htab` and `mushstate.powers_htab`.

## How to Extend

### Add a Builtin Command
1. Implement handler (match signature to intended `CS_*`).
2. Add an entry to `command_table[]` in [conf_nametabs.c](../../src/netmush/conf_nametabs.c): name (lowercase for words, special for lead-ins), switches (or `NULL`), `CA_*` perms, `extra`, `CS_*`, hooks (or `NULL`), and the function, in the member of `CMDFUNCTION` that the `CS_*` call.
3. Optionally define a `NAMETAB` for switches in the same file and reference it from the command entry.
4. Build and verify the dispatcher resolves it (`@list commands` can help).

### Add a Dynamic Command (Game Content)
Use `@addcommand` at runtime to create content-level commands attached to objects; these live under the `CMDENT.info.added` chain and follow the base handler’s mechanics with user permissions and hooks.

### Add a Builtin Function
1. Implement the function handler (`fun_*` prototype) respecting evaluation flags and varargs usage.
2. Add it to `FUN flist[]` in [functions_table.c](../../src/netmush/functions_table.c) with argument count, function flags (e.g., `FN_VARARGS`, `FN_NO_EVAL`), and `CA_*`.
3. If you need an extension-only permission, ensure appropriate `CA_*` exists and is surfaced in `access_nametab[]`.

### Add a Flag
1. Add a constant in `constants.h` and integrate with flag word (FLAG_WORD1/2/3).
2. Add an entry to `FLAGENT gen_flags[]` in [object_flags.c](../../src/netmush/object_flags.c) with a setter policy (e.g., `fh_wiz`, `fh_god`).
3. If needed, add aliases via the `flag_alias` config.

### Add a Power
1. Add a constant in `constants.h` and specify main vs extended word (`POWER_EXT`).
2. Add an entry to `POWERENT gen_powers[]` in [object_powers.c](../../src/netmush/object_powers.c) with a policy (`ph_wiz`, `ph_god`, etc.).
3. Use `power_alias` for aliases.

### Add an Attribute
1. Add a constant `A_*` in `constants.h`, with a number that is not used.
2. Add an entry to `ATTR attr[]` in [conf_nametabs.c](../../src/netmush/conf_nametabs.c) with its `AF_*` flags. Without `AF_NOCMD`, the command `@<name>` exists at once.

In all cases, describe the addition in the help files of `src/docs/`, or [in those of the module](MODULES.md#help), and add a test: see [CONTRIBUTING.md](../../CONTRIBUTING.md#testing).

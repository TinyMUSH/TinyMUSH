# Module Development Guide

A module is a shared library that the server loads when it starts. It can add commands, functions, configuration parameters, data and even network protocols, without a change to the server.

A module has access to everything in the server. An error in a module can crash the game or damage its database: test it on a separate game first.

## Table of Contents

- [Create a Module](#create-a-module)
- [Names](#names)
- [Initialization](#initialization)
- [Configuration](#configuration)
- [Commands](#commands)
- [Functions](#functions)
- [Flags and Powers](#flags-and-powers)
- [Help](#help)
- [Hash Tables](#hash-tables)
- [Hooks](#hooks)
- [Data](#data)
- [Calls Between Modules](#calls-between-modules)
- [Network Modules](#network-modules)
- [Slaves: What Takes Time](#slaves-what-takes-time)
- [Tests](#tests)
- [Included Modules](#included-modules)

## Create a Module

Copy the [skeleton module](../../src/modules/skeleton/README.md): its page has the commands. A module is a directory of `src/modules` with this minimum:

```
src/modules/<name>/
├── CMakeLists.txt
└── <name>.c
```

```cmake
add_library(<name> MODULE <name>.c)
add_dependencies(<name> netmush)
target_link_libraries(<name> netmush)
install(TARGETS <name> DESTINATION modules)
```

Two files decide what happens to it:

- `modules.cmake`, in the root of the sources, lists the modules to compile.
- `game/configs/netmush.conf` lists the modules to load, with a line `module <name>` for each. The parameters of a module must come after this line.

A module is loaded when the server starts, and also after `@restart`. After a change, build with the `install-upgrade` target, then restart.

The server only loads a module that was compiled with the same version and the same commit: with the structures of another version, it would crash. CMake adds the version to each module of `modules.cmake` by itself. If you compile yours in another way, add this line to one of its files: `const char netmush_module_build[] = TINYMUSH_MODULE_BUILD;`. When a module is refused, the log says which version it has.

Each source file starts with `module.h`, which gives all the definitions of the server, in the right order. Do not copy them, nor declare again a function or a variable of the server.

```c
#include "module.h"

MODULE_FUNCTIONS(hello);
```

`MODULE_FUNCTIONS(<name>)`, once, in the main file, declares what the server looks for in the module: the [hooks](#hooks), the version and the configuration table. Their types are those of the server, so the compiler refuses a function that has other arguments.

Then read [Memory and Strings](MEMORY.md): modules follow the same rules as the server.

## Names

The server finds the tables and the hooks of a module by their name, `mod_<name>_<something>`. They must not be `static`. Give the same prefix to all the other public functions and variables, and `MOD_<NAME>_` to the macros, so that they do not conflict with the server or with another module. Make the rest `static`.

| Symbol | Type | Content |
|--------|------|---------|
| `mod_<name>_version` | `MODVER` | What `version` shows to the players |
| `mod_<name>_conftable` | `CONF[]` | Configuration parameters |
| `mod_<name>_cmdtable` | `CMDENT[]` | Commands |
| `mod_<name>_functable` | `FUN[]` | Softcode functions |
| `mod_<name>_hashtable` | `MODHASHES[]` | Hash tables with string keys |
| `mod_<name>_nhashtable` | `MODHASHES[]` | Hash tables with number keys |

All of them are optional. Each table ends with an empty entry.

```c
MODVER mod_hello_version = {
    .version = "1.0",
    .author = "Your name",
    .email = "you@example.com",
    .url = "https://example.com/",
    .description = "Says hello",
    .copyright = "Copyright (C) 2027 Your name",
};
```

The modules of the distribution have the version of the server: they leave this structure empty, and call `use_server_version(&mod_<name>_version, "<description>")` in their `init` function.

## Initialization

`mod_<name>_init()` runs as soon as the module is loaded. The rest of the configuration is not read yet, and the database is not open. Set the default values, and register the tables:

```c
void mod_hello_init(void)
{
    mod_hello_config.enabled = 1;

    register_hashtables(mod_hello_hashtable, NULL);
    register_commands(mod_hello_cmdtable);
    register_functions(mod_hello_functable);
}
```

`dbconvert` also loads the modules, but does not call `init()`.

## Configuration

```c
struct mod_hello_confstorage
{
    int enabled;
    int limit;
    char *greeting;
} mod_hello_config;

CONF mod_hello_conftable[] = {
    {(char *)"hello_enabled", cf_bool, CA_GOD, CA_PUBLIC, &mod_hello_config.enabled, (long)"Hello is enabled"},
    {(char *)"hello_limit", cf_int, CA_GOD, CA_PUBLIC, &mod_hello_config.limit, 1000},
    {(char *)"hello_greeting", cf_string, CA_GOD, CA_PUBLIC, (int *)&mod_hello_config.greeting, 128},
    {NULL, NULL, 0, 0, NULL, 0}};
```

The fields are the name of the parameter, its type, who can change it with `@admin`, who can read it, the variable, and a value that depends on the type:

| Type | Parameter | Last field |
|------|-----------|------------|
| `cf_bool` | yes or no, in an `int` | Description |
| `cf_int` | Number | Maximum, or 0 for none |
| `cf_string` | Text. Give the default value with `XSTRDUP()` | Maximum length |
| `cf_dbref` | Object | Value used if the object is not valid |
| `cf_option` | One word of a list | Its `NAMETAB` |
| `cf_modify_bits` | Several words of a list | Its `NAMETAB` |
| `cf_const` | Read-only value, with `CA_STATIC` | Value |

`CA_STATIC` means that only the configuration file can change the parameter.

## Commands

```c
static void hello_command(dbref player, dbref cause, int key, char *arg1)
{
    if (!*arg1)
    {
        notify(player, "Usage: hello <message>");
        return;
    }

    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "%s: %s", mod_hello_config.greeting, arg1);
}

CMDENT mod_hello_cmdtable[] = {
    {(char *)"hello", NULL, CA_NO_SLAVE | CA_NO_GUEST, 0, CS_ONE_ARG | CS_INTERP, NULL, NULL, NULL, {.one_arg = hello_command}},
    {(char *)NULL, NULL, 0, 0, 0, NULL, NULL, NULL, {NULL}}};
```

The name must be in lowercase. The [commands reference](COMMANDS.md#commands) lists the permissions, the call types, the parameters that each type gives to the function, and the switches.

For a command of one character stuck to its argument, such as `-text`, add `CS_LEADIN` to `CS_ONE_ARG`, then call `register_prefix_cmds("-")` after `register_commands()`. The mail module does this.

## Functions

```c
static void hello_function(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    XSAFESPRINTF(buff, bufc, "%s, %s", mod_hello_config.greeting, fargs[0]);
}

FUN mod_hello_functable[] = {
    {"HELLO", hello_function, 1, 0, CA_PUBLIC, NULL},
    {NULL, NULL, 0, 0, 0, NULL}};
```

The name must be in uppercase. The third field is the number of arguments. With `FN_VARARGS` in the fourth one, this number is not checked: look at `nfargs`.

## Flags and Powers

A module can have its own flags and powers. They are not in the same place as those of the server, and the server chooses their bits:

```c
static MODULE_FLAG mod_hello_flags[] = {
    {"POLITE", 0, CA_PUBLIC, CA_PUBLIC, 0},
    {NULL, 0, 0, 0, 0}};

static MODULE_POWER mod_hello_powers[] = {
    {"greet_all", CA_WIZARD, CA_PUBLIC, 0},
    {NULL, 0, 0, 0}};

/* In init() */
register_flags("hello", mod_hello_flags);
register_powers("hello", mod_hello_powers);

/* Later */
if (Has_module_flag(thing, mod_hello_flags[0])) ...
if (Has_module_power(player, mod_hello_powers[0]) || Wizard(player)) ...
set_module_flag(thing, &mod_hello_flags[0], true);
```

- A flag has a name in uppercase, a letter or 0, who can set it, and who can see it. A power has a name in lowercase, and the same without the letter. Leave the last field at 0: the server fills it.
- Who can set it is `CA_PUBLIC` (whoever controls the object), `CA_ADMIN` (wizards and royalty), `CA_WIZARD` or `CA_GOD`. Who can see it is `CA_PUBLIC`, `CA_WIZARD` or `CA_GOD`. Add `CA_NO_DECOMP` to hide it from `@decompile`.
- `@set`, `@power`, `hasflag()`, `haspower()`, `@search`, `@list` and the others know them.
- The letters that remain free are `'`, `(`, `)`, `/`, `[`, `\`, `]`, `{` and `}`. Most flags do not need one.
- These functions return `false` if a name or a letter is already used, or if there is no more room: all the modules together have 32 flags and 32 powers. The log says why. The test of a refused power is always false.
- The database and the flatfile keep the names, with the name of the module. If the module is not loaded, its flags and powers do nothing and are not shown, but they are there again when it comes back. **Do not change the name of a module or of a flag** once a game uses it.

## Operations of the API

A module can add operations to the [API](../API.md), for the web client and the programs. `mail` and `bbs` do it. The table ends with an empty name, and stays in memory:

```c
#include "net_api_requests.h"

#include <limits.h>

static bool run_hello_count(dbref player, const JSON_OBJECT *request, TEXT *reply)
{
    long group = api_read_number(request, "group", INT_MAX);

    if (group < 0)
    {
        return api_fail(reply, "invalid_field", "'group' is a number.");
    }

    api_add_number(reply, "count", count_hellos(player, group));
    return true;
}

static const API_OPERATION mod_hello_operations[] = {
    {"hello_count", "hello", run_hello_count, {NULL}, true, false},
    {NULL, NULL, NULL, {NULL}, false, false}};

/* In mod_hello_init() */
register_operations("hello", mod_hello_operations);
```

- Start each name with the one of the module. The second text is a command: only the players who have access to it can use the operation. The function must also do the checks of this command.
- Then come the strings that a request must have. The server refuses the request without them. Check the other fields yourself: `json_find()` returns NULL if there is none. `id` is not for you: it is the number of the request.
- Then, `true` if the operation does no more than the commands of the game: it works even with `api_operations no`. Then, `true` if the request has a private text: the logs only have the name of the operation.
- Check the texts with `api_is_plain()`. `api_read_lines()` gives a text of several lines as the game keeps it.
- The function runs like a command, in the queue of the player. The notices that it sends go in the `output` of the response.
- `send_client_data(player, "Hello.Changed {\"count\":3}")` tells the clients of a player that something changed.

## Help

The help of a module is in its own directory, not in `src/docs/`: a player only sees it while the module is loaded.

| File of the module | Installed as | Completes |
|--------------------|--------------|-----------|
| `help.txt` | `help_<name>.txt` | `help`: commands, functions, flags and powers |
| `wizhelp.txt` | `wizhelp_<name>.txt` | `wizhelp`: commands of the wizards, and configuration |
| `qhelp.txt` | `qhelp_<name>.txt` | `qhelp`: a short introduction |

All are optional. This line of the `CMakeLists.txt` of the module installs those that exist:

```cmake
install_module_help(<name>)
```

The format is the one of the files of `src/docs/`: a line `& <title>`, then the text of the page. Two pages cannot have the same title, even in different files: the server keeps the first one, and the log says so. It reads the main file first. List the parameters of the module in a page `PARAM <NAME>` of `wizhelp.txt`.

Write a page `Module <name>` of a few lines in `qhelp.txt`: what the module is for, and where its help is. `qhelp Modules` shows this page of each module that is loaded. Without it, it only gives the name of the module.

The server looks for these files when it starts. `@readcache` reads them again after a change, but does not find a new file: use `@restart`. `helptext()`, `textsearch()` and `@backup` know them. A module that was compiled elsewhere only needs its text in the directory of `help.txt`.

## Hash Tables

```c
HASHTAB mod_hello_names_htab;

MODHASHES mod_hello_hashtable[] = {
    {"Hello names", &mod_hello_names_htab, 100, 8},
    {NULL, NULL, 0, 0}};
```

The two numbers are the initial size and the minimum size, which must be a power of 2. After `register_hashtables()`:

```c
hashadd("key", (int *)data, &mod_hello_names_htab, 0);
data = (MYDATA *)hashfind("key", &mod_hello_names_htab);
hashdelete("key", &mod_hello_names_htab);
```

The table keeps a copy of the key, but only the pointer to the data: you allocate it and free it. `@list hashstats` shows the tables of the modules too. For keys that are numbers, use `mod_<name>_nhashtable` and the functions `nhashadd()`, `nhashfind()` and `nhashdelete()`.

## Hooks

The server calls these functions if the module has them.

### Life of the Server

| Function | When |
|----------|------|
| `void mod_<name>_init(void)` | The module is loaded, before the rest of the configuration is read |
| `void mod_<name>_make_minimal(void)` | The server creates a new database |
| `void mod_<name>_cleanup_startup(void)` | The configuration and database are loaded, also after a restart, before the `@startup` attributes run. Open sockets here |
| `void mod_<name>_do_second(void)` | Every second |
| `void mod_<name>_shutdown(void)` | The server stops or restarts, once all the connections (stop) or sessions (restart) are closed. Close sockets here. It is not called after a crash |

### Objects and Players

| Function | When |
|----------|------|
| `void mod_<name>_create_obj(dbref player, dbref obj)` | An object was created |
| `void mod_<name>_destroy_obj(dbref player, dbref obj)` | An object is about to be destroyed. `player` can be `NOTHING` |
| `void mod_<name>_create_player(dbref creator, dbref player, int isrobot, int isguest)` | A player was created, after `create_obj()` |
| `void mod_<name>_destroy_player(dbref player, dbref victim)` | A player is destroyed, before `destroy_obj()` |
| `void mod_<name>_announce_connect(dbref player, const char *reason, int num)` | A player connected. `num` is the number of their connections |
| `void mod_<name>_announce_disconnect(dbref player, const char *reason, int num)` | A player disconnected |
| `void mod_<name>_examine(dbref player, dbref cause, dbref thing, int control, int key)` | `examine` showed the object, but not its attributes yet. `control` is 1 if the player can examine it |

### Commands and Actions

These three functions return an `int`. The server asks each module in turn, until one returns something other than 0.

```c
int mod_<name>_process_command(dbref player, dbref cause, int interactive, char *command, char *args[], int nargs);
```

Called for each command, before the server looks for it. Return a positive number if your module ran it, 0 to let the search go on, and a negative number to stop asking the modules but let the server look for it. Do not modify `command`. `interactive` is 1 for a command that a player typed, `args` holds `%0` to `%9`.

```c
int mod_<name>_process_no_match(dbref player, dbref cause, int interactive, char *eval_cmd, char *raw_cmd, char *args[], int nargs);
```

Called when nothing matches a command, just before the `Huh?` message. Return something other than 0 if your module took care of it. `raw_cmd` is what was typed, `eval_cmd` is the same after evaluation.

```c
int mod_<name>_did_it(dbref player, dbref thing, dbref master, int what, const char *def, int owhat, const char *odef, int awhat, int ctrl_flags, char *args[], int nargs, int msg_key);
```

Called for each action that shows the messages of an object: look, move, get, use and so on. `player` acts on `thing`. `what`, `owhat` and `awhat` are the numbers of the attributes for the player, the others and the action, such as `A_MOVE`, `A_OMOVE` and `A_AMOVE`. A positive number replaces the messages and the action of the server, a negative one keeps them.

## Data

### A File for the Module

This is the simplest way, and that of the mail and comsys modules. The server opens the file and gives it to the module:

```c
void mod_<name>_load_database(FILE *f); /* When the server starts */
void mod_<name>_dump_database(FILE *f); /* Every few seconds, at each dump, and when the server stops */
```

The file is `db/netmush_mod_<name>.db`, where `netmush` is the `mush_shortname` of the game. Do not open or close it yourself.

You do not have to tell the server when your data changes. It calls `mod_<name>_dump_database()` every `db_commit_interval` seconds, between two commands, and only writes the file if the content is not the same as before. So this function must be fast, must not change anything, and must write the same bytes when the data is the same: no date of the day, for example. `f` can be in memory: do not use its descriptor.

`mod_<name>_dump_database()` also gives the flatfile of the module, `netmush_mod_<name>.FLAT`, written by `@dump/flatfile`, `@backup` and `dbconvert --file`. `dbconvert` copies the file of the module as it is, and writes `unknown` for its version. The server adds a header and a checksum, checks them when it loads the file, and gives your content back to `mod_<name>_load_database()`. You have nothing to do. The header is in ASCII, with one `name value` per line:

```
+TINYMUSH-MODULE 1
module mail
module-version <version of the module>
server <version of the server>
date 2026-12-26T19:05:17Z
charset legacy
objects 22
game-flatfile <size> <CRC-32>
+DATA
<content>
+END <size> <CRC-32>
```

`game-flatfile` is the flatfile of the game written at the same time. The last line covers all the bytes before it. `charset` is `utf-8` if the content has characters outside of ASCII, or else `legacy`. A reader must ignore the names that it does not know, and refuse another character set or another format number.

Start your content with the number of the version of your format. Do not trust its content when you read it: a file can be truncated, or name players who no longer exist.

### Records in the Database

A module can also keep records in the database of the game, one by one. This suits large data, and works with all the engines of the database.

```c
unsigned int type = register_dbtype("<name>");
UDB_DATA key = {.dptr = name, .dsize = strlen(name) + 1};
UDB_DATA data = {.dptr = buffer, .dsize = size};

db_put(key, data, type);   /* 0 if it worked */
data = db_get(key, type);  /* data.dptr is NULL if there is no such record */
XFREE(data.dptr);          /* This copy is yours */
db_del(key, type);
```

Call `register_dbtype()` once the database is open, for example in `cleanup_startup()`, but not in `init()`. It returns 0 if it fails. A record can hold any bytes.

These functions can read and write the records, with the flatfiles of `dbconvert`:

```c
void mod_<name>_db_read(void);                  /* After the database is loaded */
void mod_<name>_db_write(void);                 /* At each dump */
void mod_<name>_db_write_flatfile(FILE *f);     /* Export */
void mod_<name>_db_read_flatfile(FILE *f);      /* Import */
```

`dbconvert` does not call `init()` nor `cleanup_startup()`: call `register_dbtype()` in these four functions as well.

If the module has a file of another kind, `char *mod_<name>_backup(const char *directory, bool *failed)` writes a copy of it in this directory for `@backup`, and returns its path from `XASPRINTF()`, or NULL. It can run a program with `backup_run()`. The process can be another one than the game: a slave cannot help.

`mod_<name>_cache_put_notify(UDB_DATA key, unsigned int type)` and `mod_<name>_cache_del_notify(UDB_DATA key, unsigned int type)` tell a module that an attribute was written or deleted.

## Calls Between Modules

A module can offer functions to the others. It lists them with `register_api("<module>", "<api>", table)`, where `table` is an array of `API_FUNCTION` that ends with an empty entry. The function `greet` of the table is `mod_<module>_greet()`. Another module finds it with `request_api_function("<api>", "greet")`, which returns NULL if nobody offers it.

## Network Modules

A module can listen on its own socket and speak its own protocol, without threads: the main loop calls it when there is something to read. The [agent module](../../src/modules/agent/README.md) works this way.

### Watching a Descriptor

```c
bool fd_watch_add(int fd, void (*ready)(int fd, void *data), void *data);
void fd_watch_remove(int fd);
```

The server calls `ready()` each time `fd` can be read. It makes the descriptor non-blocking and closes it in child processes. Call `fd_watch_remove()` before you close it. This works for any descriptor: a listening socket, a pipe, or a connection to another service.

### Sessions

A session is a connection of the game. Those of the players come from a program apart, `netmush-telnet`, through `net_slaves.c`. A module can add another protocol. Logins, permissions, quotas, idle timeout, `WHO` and `@boot` are the same for all. The protocol only decides how to read the input and send the output:

```c
DESC *session_open(int fd, const char *addr, const SESSION_HANDLER *handler, void *data);
DESC *session_open_from(int fd, const struct in6_addr *address, unsigned int port, const SESSION_HANDLER *handler, void *data);
bool session_command(DESC *d, const char *command);
bool session_write(DESC *d, const char *data, size_t len);
void session_close(DESC *d, int reason);
```

| Function | Effect |
|----------|--------|
| `session_open()` | Turns a connected socket into a session, logged out. The server closes the socket at the end. Returns NULL if it refuses: then you close it. |
| `session_open_from()` | The same for a client that comes from the network, at this address, IPv4 or IPv6: `address_read()` makes one from a text. The rules on the sites apply to it: it also returns NULL if the address is forbidden. |
| `session_command()` | Queues a line, as if the player typed it. The first one is usually `connect <name> <password>`. |
| `session_write()` | Sends bytes to the client. If more than 4 MiB wait for the client, the session is closed. |
| `session_close()` | Closes the session at the next turn of the main loop, so it is safe anywhere. `reason` is one of the `R_` constants, such as `R_QUIT`. |

The server calls the functions of the `SESSION_HANDLER`. Only `name`, `input` and `output` are required:

| Member | Called |
|--------|--------|
| `input(d)` | There is something to read on `d->descriptor`. Return false if the client is gone. |
| `output(d, data, len)` | The game sends text to this session. Lines end with `\r\n`, but a call can have a part of a line, or several. |
| `command_begin(d)`, `command_end(d)` | Around each command of this session. What `output()` gets in between was sent while the command ran. `command_end()` is not called if the command closed the session. |
| `command(d, command)` | Before the game runs a command of this session. Return true if your module did it itself. Use it with `session_command()` for operations that are not commands, so that they follow the same order, quota and limits. The softcode that you run can close the session: check `desc_is_active(d)` before you use `d` again. |
| `flush(d)` | At each turn of the main loop, before it waits. Send here what `output()` kept, such as a prompt without end of line. |
| `closed(d, reason)` | Last call. You can still write a goodbye. Free `d->session_data` here and set it to NULL: `output()` can be called once more. |
| `encode(d, text)` | Before the text goes to `output()`, to write it in the character set of the client. Return the same text, or free it with `XFREE()` and return a new one. Without this member, the client gets UTF-8. |
| `prompt(d, text)` | The game waits for an answer on the same line. Without this member, the text goes to `output()`. |
| `charset(d, name)` | The command `CHARSET`. Change the character set, unless the name is empty, and return its name, or NULL if you do not know it. |
| `hide(d, hidden)` | The next line typed is a password: do not show it. Then the same with false. Without this member, nothing happens. |
| `login(d, accepted)` | Answer to a name and a password that a connection program gave: only for the programs of the server. |

The member `encrypted` is true if nobody can read the connection on the network: `WHO` then shows an `S` to the wizards.

The member `terminal` is true for a protocol that a person reads, such as the one of the players: `LOGOUT` shows the login screen again, and a client that is too slow loses its oldest text instead of its connection. The server also keeps these connections during a restart, and only knows how to do it for its own programs: do not use it in a module.

Your data is in `d->session_data`. A session does not survive `@restart`.

### Example

This complete module gives a plain text access on the Unix socket `line.sock`:

```c
#include "module.h"

#include <errno.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

MODULE_FUNCTIONS(line);

typedef struct line_session
{
    char line[MBUF_SIZE];
    size_t len;
} LINE_SESSION;

static int listener = -1;

static bool line_input(DESC *d)
{
    LINE_SESSION *s = (LINE_SESSION *)d->session_data;
    char c = 0;
    ssize_t got = 0;

    while ((got = read(d->descriptor, &c, 1)) == 1)
    {
        if (c == '\n')
        {
            s->line[s->len] = '\0';
            s->len = 0;
            session_command(d, s->line);
        }
        else if (c >= ' ' && c <= '~' && s->len < sizeof(s->line) - 1)
        {
            s->line[s->len++] = c;
        }
    }

    return got < 0 && (errno == EAGAIN || errno == EINTR);
}

static void line_output(DESC *d, const char *data, size_t len)
{
    session_write(d, data, len);
}

static void line_closed(DESC *d, int reason)
{
    XFREE(d->session_data);
    d->session_data = NULL;
}

static const SESSION_HANDLER line_handler = {
    .name = "Line",
    .input = line_input,
    .output = line_output,
    .closed = line_closed,
};

static void line_accept(int fd, void *data)
{
    int client = accept(fd, NULL, NULL);
    LINE_SESSION *s = NULL;

    if (client < 0)
    {
        return;
    }

    s = XMALLOC(sizeof(LINE_SESSION), "s");

    if (!session_open(client, "line", &line_handler, s))
    {
        XFREE(s);
        close(client);
    }
}

void mod_line_cleanup_startup(void)
{
    struct sockaddr_un address = {.sun_family = AF_UNIX, .sun_path = "line.sock"};
    mode_t mask = umask(0177); /* Only for the account of the server */

    unlink(address.sun_path);
    listener = socket(AF_UNIX, SOCK_STREAM, 0);

    if (listener < 0 || bind(listener, (struct sockaddr *)&address, sizeof(address)) < 0 || listen(listener, 5) < 0 || !fd_watch_add(listener, line_accept, NULL))
    {
        log_perror("LINE", "FAIL", NULL, "Cannot open line.sock");
    }

    umask(mask);
}

void mod_line_shutdown(void)
{
    fd_watch_remove(listener);
    close(listener);
    unlink("line.sock");
}
```

**Security:** a socket on the network does not go through `forbid_site` and the other site rules, which only know Telnet connections. Prefer a Unix socket.

## Slaves: What Takes Time

The game is one process, without threads. While a module waits for a disk, a database or a long calculation, **nobody can play**. Give this work to a program apart, a slave: the game starts it, watches it, starts it again if it stops, and shows it in `@list slaves`. A crash of the program, or of a library that it uses, does not touch the game.

```c
int slave_add(const MODULE_SLAVE *module);
bool slave_send(int which, const char *name, const char *value);
bool slave_runs(int which);
bool slave_wait(int which, int milliseconds);
void slave_stop(int which);
void slave_restart(int which);
```

| Function | Effect |
|----------|--------|
| `slave_add()` | Adds the slave of the module. Call it in `mod_<name>_cleanup_startup()`. Returns its number for the other functions, or -1 if its name is not valid or is taken. |
| `slave_send()` | Sends a value: a name and a text of 64 KiB at most. Returns false if the slave does not run. Send one request, then wait for its answer before the next one: a slave that does not read fast enough is stopped. |
| `slave_wait()` | Waits for a message, and uses it. **The whole game waits too**: only use it with a short time, for a function that must give its answer at once. A long value comes in many messages: call it again until you have the answer, or until the time is over. `mushstate.slave_waited` has the microseconds that the current command already waited: limit their sum. |
| `slave_stop()` | Stops it until `slave_restart()`. |
| `slave_restart()` | Stops it, and starts a new one. |

The module describes its slave with a `MODULE_SLAVE`, which must stay valid:

```c
static const MODULE_SLAVE slave = {
    .name = "netmush-example",   /* Its file, next to netmush */
    .setting = example_setting,  /* It asks a setting: its text from XSTRDUP(), or NULL */
    .answer = example_answer,    /* It sent a value */
    .ready = example_ready,      /* It started: send the first request that waits */
    .stopped = example_stopped,  /* The answers that did not come will never come */
    .work = example_work,        /* Requests that wait, for "@list slaves" */
};
```

- `answer()` can be called in the middle of an evaluation, by `slave_wait()`. Only keep the result there. Run softcode or trigger attributes later, in `mod_<name>_do_second()` or with the queue.
- A `@restart` or a crash of the game stops the slave, and starts a new one: it must not keep anything that matters.
- The slave never reads the configuration of the game. It asks for a setting, and `setting()` decides.
- Requests can come before the settings that the slave asked for: `ready()` is called as soon as the program starts. The slave keeps them until it has its settings.

The program itself uses `control.c` and `messages.c` of `src/netmush/slaves/`. The shortest example is `dns.c`: `control_start()`, then `control_read()` until the game closes the connection. It answers the questions of the watchdog by itself, so do what is long in a thread. Its `CMakeLists.txt` has the lines to copy. The test `moduleslave` has a complete module with its slave.

## Tests

Compile with `-DCMAKE_BUILD_TYPE=Debug` and [AddressSanitizer](MEMORY.md#find-a-problem), and test on a separate game. Try at least:

- the commands and functions without argument, with too many, and with very long ones;
- a player without rights, a guest, and an object that was destroyed;
- `@restart`, then a stop and a start: is all the data there?
- a data file cut in the middle.

`scripts/server_tests.py` runs servers for this kind of test: `test_mail` and `test_channels` are examples.

If the module does not load, `game/logs/netmush.log` gives the reason in a line `CNF/MOD`.

## Included Modules

| Module | A good example of |
|--------|-------------------|
| [skeleton](../../src/modules/skeleton/README.md) | The minimum, to copy |
| [mail](../../src/modules/mail/) | Commands with switches, prefix commands, number keys, a data file |
| [comsys](../../src/modules/comsys/) | `process_command()`, string keys, connection hooks, a data file |
| [agent](../../src/modules/agent/README.md) | A socket, and sessions of the API of the server |
| [sql](../../src/modules/sql/README.md) | A slave, functions with separators |
| [space](../../src/modules/space/README.md) | Work each second, calculations apart from the game, events for objects |
| [bbs](../../src/modules/bbs/README.md) | Locks, a power, a data file that checks what it reads |

# Module Development Guide

TinyMUSH 4.0 provides a module system that allows developers to extend server functionality through dynamically loadable modules. This document covers module development, architecture, and best practices.

## Table of Contents

- [Overview](\#overview)
- [Module Architecture](\#module-architecture)
- [Building a Module](\#building-a-module)
- [Module Structure](\#module-structure)
- [Module Initialization](\#module-initialization)
- [Configuration Management](\#configuration-management)
- [Network Modules](\#network-modules)
- [Example Modules](\#example-modules)
- [Best Practices](\#best-practices)

## Overview

Modules are compiled C code that extends TinyMUSH without modifying the core server. This approach allows:

- **Upgradability**: Core updates don't affect module code
- **Modularity**: Features can be toggled on/off via configuration
- **Performance**: Hardcoded functionality vs. softcode
- **Extensibility**: Add new commands, functions, and behaviors

### Module Safety Considerations

Modules have direct access to server internals and operate without the safety guarantees of softcode. Therefore:

- **Stability**: Buggy modules can crash or corrupt the database
- **Responsibility**: Module authors must thoroughly test their code
- **Documentation**: Ensure clear documentation of module behavior and dependencies

## Module Architecture

Each module consists of:

1. **Source code** - C implementation in `src/modules/<name>/`
2. **Header files** - Interface definitions
3. **Build configuration** - `configure.in` and `Makefile.inc.in`
4. **Compiled artifact** - `.so` file loaded at startup

### Module Entry Points

Every module must define:

- **Initialization function**: `void mod_<name>_init()` - called at server startup
- **Configuration table**: `CONF mod_<name>_conftable[]` - defines config parameters
- **Version info**: `MODVER mod_<name>_version` - version metadata

## Building a Module

### 1. Directory Structure (CMake-only)

```
src/modules/<name>/
├── CMakeLists.txt
├── <name>.c
└── <name>.h
```

Start from the provided skeleton template:

```bash
cp -r src/modules/skeleton src/modules/mymodule
cd src/modules/mymodule
mv skeleton.c mymodule.c
mv skeleton.h mymodule.h
sed -i 's/skeleton/mymodule/g' mymodule.c mymodule.h CMakeLists.txt
```

### 2. Build and Install

```bash
cd /home/eddy/source/TinyMUSH
mkdir -p build && cd build
cmake ..
make
```

Artifacts land in `build/modules/`; `make install` or the `install-upgrade` target copies them to `game/modules/`.

### 3. Enable/Disable Modules

- Add or remove module subdirectories in `modules.cmake` (leave uncommented to build, comment out to skip).
- In `game/configs/netmush.conf`, list modules to load at runtime:

```
module mymodule
```

Modules load on server start; restart after changing the list.

## Module Structure

### Header Template

Include the standard server headers plus your own module header:

```c
#include "config.h"
#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"
#include "mymodule.h"
```

### Namespace Conventions

Avoid symbol collisions by prefixing:

- **Functions**: `mod_<name>_<function_name>()`
- **Variables**: `mod_<name>_<variable_name>`
- **Macros**: `MOD_<NAME>_<CONSTANT_NAME>`
- **Structures**: `struct mod_<name>_<structure_name>`

Example:

```c
int mod_mail_send_message(dbref player, const char *recipient);
struct mod_mail_confstorage mod_mail_config;
#define MOD_MAIL_MAX_MSG_SIZE 4096
```

## Module Initialization

### Configuration Storage

Skeleton baseline:

```c
struct mod_<name>_confstorage {
    int enabled;
} mod_<name>_config;
```

### Configuration Table

Map config directives to fields:

```c
CONF mod_<name>_conftable[] = {
    {(char *)"<name>_enabled", cf_bool, CA_GOD, CA_PUBLIC,
     &mod_<name>_config.enabled, (long)"Enable module"},
    {NULL, NULL, 0, 0, NULL, 0}
};
```

### Initialization Function

Called at server startup; register tables and init hashes:

```c
void mod_<name>_init(void)
{
    mod_<name>_config.enabled = 1;

    hashinit(&mod_<name>_data_htab, 100, HT_KEYREF | HT_STR);

    register_commands(mod_<name>_cmdtable);
    register_functions(mod_<name>_functable);

    log_write(LOG_ALWAYS, "MOD", "XXXX", "Module <NAME> initialized");
}
```

## Configuration Management

### Boolean Parameters

```c
{(char *)"mymodule_enabled", cf_bool, CA_GOD, CA_PUBLIC,
 &mod_mymodule_config.enabled, (long)"Enable module"}
```

### Integer / String / Const Patterns

```c
{(char *)"mymodule_limit", cf_int, CA_GOD, CA_PUBLIC,
 &mod_mymodule_config.limit, 1000}

{(char *)"mymodule_label", cf_string, CA_GOD, CA_PUBLIC,
 (int *)&mod_mymodule_config.label, 128}

{(char *)"mymodule_version", cf_const, CA_STATIC, CA_PUBLIC,
 &mod_mymodule_version.version, (long)"1.0.0"}
```

### Startup and Shutdown Hooks

The server calls these functions if the module has them:

| Function | When |
|----------|------|
| `mod_<name>_init()` | The module is loaded, before the rest of the configuration is read. Set the default values here. |
| `mod_<name>_cleanup_startup()` | The configuration and database are loaded, also after a restart. Open sockets here. |
| `mod_<name>_shutdown()` | The server stops or restarts, once all the connections (stop) or sessions (restart) are closed. Close sockets here. It is not called after a crash. |

## Network Modules

A module can listen on its own socket and speak its own protocol, without threads: the main loop calls it when there is something to read. The [api module](../../src/modules/api/README.md) works this way.

### Watching a Descriptor

```c
bool fd_watch_add(int fd, void (*ready)(int fd, void *data), void *data);
void fd_watch_remove(int fd);
```

The server calls `ready()` each time `fd` can be read. It makes the descriptor non-blocking and closes it in child processes. Call `fd_watch_remove()` before you close it. This works for any descriptor: a listening socket, a pipe, or a connection to another service.

### Sessions

A session is a connection of the game that belongs to a module. Logins, permissions, quotas, idle timeout, `WHO` and `@boot` work as they do for Telnet. The module only decides how to read the input and send the output:

```c
DESC *session_open(int fd, const char *addr, const SESSION_HANDLER *handler, void *data);
bool session_command(DESC *d, const char *command);
bool session_write(DESC *d, const char *data, size_t len);
void session_close(DESC *d, int reason);
```

| Function | Effect |
|----------|--------|
| `session_open()` | Turns a connected socket into a session, logged out. The server closes the socket at the end. Returns NULL if it refuses: then you close it. |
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

Your data is in `d->session_data`. A session does not survive `@restart`.

### Example

This complete module gives a plain text access on the Unix socket `line.sock`:

```c
#include "config.h"

#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"

#include <errno.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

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

## Example Modules

### Mail Module

Location: `src/modules/mail/`

**Features**:
- In-game mail delivery system
- Mailbox management
- Mail aliases
- PennMUSH-compatible syntax

**Configuration**:
- `mail_expiration`: Days before mail is deleted
- `mail_database`: Database file location

**Key Functions**:
- `@mail` - Send and manage messages
- `@malias` - Create mail aliases

### Comsys Module

Location: `src/modules/comsys/`

**Features**:
- Communication channels
- Channel management
- Moderated channels
- History storage

**Key Commands**:
- `@channel` - Manage channels
- `+channel` or `+ch` - Communicate on channels

## Best Practices

### 1. Memory Management

Always use server allocation macros:

```c
XMALLOC()  /* Allocate tracked memory */
XSTRDUP()  /* Duplicate string */
XFREE()    /* Free tracked memory */
```

`XSTRCPY()` fills the rest of the allocated block with zeros. Do not use it on a member in the middle of a structure: it clears the members that follow.

### 2. Error Handling

Check all return values and validate input:

```c
if (!notify(player, "error message"))
{
    return;
}
```

### 3. Hash Tables

Initialize and use hash tables for efficient lookups:

```c
hashinit(&mod_<name>_htab, 100);
hashfind(key, &mod_<name>_htab);
hashadd(key, data, &mod_<name>_htab, "source");
```

### 4. Database Integrity

Protect modifications to the database:

```c
db_touch(player);  /* Mark database as modified */
```

### 5. Testing

Test modules thoroughly:

- Unit tests for critical functions
- Integration tests with server
- Database corruption scenarios
- Memory leak detection

### 6. Documentation

Document your module:

- Configuration parameters
- Command syntax
- Function behavior
- Known limitations

### 7. Version Management

Define version information:

```c
MODVER mod_<name>_version = {
    "module_name",
    1,  /* major */
    0,  /* minor */
    0,  /* revision */
};
```

## Debugging Modules

### Compilation Errors

Check:
1. `api.h` is included
2. All symbols are declared or extern
3. Spelling and case sensitivity

### Runtime Errors

- Use `notify()` to log debug messages
- Check server logs for crash dumps
- Verify configuration parameters are correct

### Module Reload

Modules load at server start. After changes:

1. Rebuild (`cmake --build build --target install-upgrade`)
2. Restart the server to pick up the new `.so`

## Limitations and Constraints

- Modules cannot be reloaded without server restart
- Module symbols must not conflict with core or other modules
- Only one backup of old `.so` files is kept
- Modules have full access to database and server state

## References

- Mail module: `src/modules/mail/mail.c`, `src/modules/mail/mail.h`
- Comsys module: `src/modules/comsys/comsys.c`
- Server API: `src/netmush/api.h`

## Support and Contributions

For questions or to contribute module improvements:

1. Review existing module code
2. Follow the naming and coding conventions
3. Test thoroughly before publishing
4. Submit pull requests with documentation

---

**Note**: This guide applies to TinyMUSH 4.0 and later. Module API may change between versions.

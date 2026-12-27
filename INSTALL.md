# TinyMUSH Installation Guide

TinyMUSH 4.0 uses CMake as its build system. This guide covers installation, configuration, and basic setup.

## Quick Start

```bash
# Install dependencies (Ubuntu/Debian)
apt install build-essential cmake libcrypt-dev liblmdb-dev libgdbm-dev libpcre2-dev

# Build and install
mkdir -p build && cd build
cmake ..
cmake --build . --target install-upgrade -j$(nproc)

# Start server
cd ../game
./netmush
```

Default port: **6250**  
Default God password: **potrzebie**

## Prerequisites

### Ubuntu/Debian

```bash
apt install build-essential cmake libcrypt-dev liblmdb-dev libgdbm-dev libpcre2-dev
```

### macOS (Homebrew)

```bash
brew install cmake lmdb gdbm pcre2 libxcrypt
```

### Optional Tools

- `ccache` - Speeds up recompilation (enabled by default)
- `ninja-build` - Faster build system than Make

## Build Process

### 1. Configure

Create a build directory and configure the project:

```bash
mkdir -p build && cd build
cmake ..
```

### 2. Build

Compile the server and modules:

```bash
cmake --build . -j$(nproc)
```

Or use the Makefile wrapper:

```bash
make -j$(nproc)
```

### 3. Install

Two installation targets are available:

**Install/Upgrade (Preserves Config)**

```bash
cmake --build . --target install-upgrade
```

- Installs to `../game/`
- Preserves existing configuration files
- Backs up configs to `game/backups/upgrade-<timestamp>/`
- Replaces everything else that comes with the sources, such as the texts in `game/docs/`. If you changed `connect.txt` or `motd.txt`, copy them first

**Fresh Install (Clean Slate)**

```bash
cmake --build . --target install-fresh
```

- Removes `../game/` completely before installing
- Use for initial setup or when config corruption occurs

## Build Options

### Database backend selection

- LMDB (default):

```bash
cmake -DUSE_LMDB=ON -DUSE_GDBM=OFF ..
```

- GDBM (legacy/alternative):

```bash
cmake -DUSE_LMDB=OFF -DUSE_GDBM=ON ..
```

**Migrating between database backends:**

To migrate from GDBM to LMDB (or vice versa):

1. Export flatfile with current backend:
   ```bash
   # With GDBM backend
   mkdir ../migration
   ./dbconvert --file ../migration/netmush.db.FLAT db/netmush.db
   ```

2. Rebuild with new backend:
   ```bash
   cd build
   cmake -DUSE_LMDB=ON -DUSE_GDBM=OFF ..
   cmake --build . --target install-upgrade
   ```

3. Load flatfile with new backend:
   ```bash
   cd game
   ./netmush --load-flatfile ../migration/netmush.db.FLAT
   ```

**Note:** Direct conversion between GDBM and LMDB database files is not supported. You must export to flatfile first, recompile with the desired backend, then import the flatfile.

Configure CMake with these options:

```bash
cmake -DCMAKE_BUILD_TYPE=Release \
      -DTINYMUSH_USE_CCACHE=ON \
      -DTINYMUSH_USE_LTO=ON \
      -DTINYMUSH_PRESERVE_CONFIGS=ON \
      -DTINYMUSH_BACKUP_CONFIGS=ON \
      ..
```

### Available Options

| Option | Default | Description |
|--------|---------|-------------|
| `CMAKE_BUILD_TYPE` | `Release` | Build type: `Release` or `Debug` |
| `TINYMUSH_USE_CCACHE` | `ON` | Use ccache for faster rebuilds |
| `TINYMUSH_USE_LTO` | `ON` | Enable link-time optimization (Release only) |
| `TINYMUSH_PRESERVE_CONFIGS` | `ON` | Preserve existing config files during install |
| `TINYMUSH_BACKUP_CONFIGS` | `ON` | Backup configs before upgrading |
| `USE_LMDB` | `ON` | Build with LMDB backend (default) |
| `USE_GDBM` | `OFF` | Build with GDBM backend (alternative) |

### Using Ninja (Faster Builds)

```bash
cmake -G Ninja ..
ninja
ninja install-upgrade
```

## Module Configuration

Modules are enabled/disabled in `modules.cmake`:

```cmake
# List modules here; enable by leaving uncommented, disable by prefixing with '#'
add_subdirectory(src/modules/mail)
add_subdirectory(src/modules/comsys)
add_subdirectory(src/modules/api)
#add_subdirectory(src/modules/skeleton)
```

After changing `modules.cmake`, reconfigure and rebuild:

```bash
cmake ..
make
```

To load modules at runtime, add to `game/configs/netmush.conf`:

```
module mail
module comsys
```

The [api module](src/modules/api/README.md) is compiled but not loaded by default. It lets local programs use the game without Telnet.

See [docs/Code/MODULES_DEVELOPMENT.md](docs/Code/MODULES_DEVELOPMENT.md) for module development.

## Starting the Server

### Daemon Mode (Background)

By default, the server forks to background:

```bash
cd game
./netmush
```

### Foreground Mode (Debug)

Use `-d` or `--debug` to prevent forking (useful for debugging):

```bash
cd game
./netmush -d
# or
./netmush --debug
```

### Check Server Status

```bash
# Check if running
ps aux | grep netmush

# Check port
netstat -tuln | grep 6250

# View logs
tail -f game/logs/netmush.log
```

## Initial Setup

After first start:

1. Connect as God: `telnet localhost 6250`
2. Login: `connect #1 potrzebie`
3. Change the password: `@password potrzebie=<new password>`
4. Set up basic configuration via `@admin` commands

## Configuration Files

Located in `game/configs/`:

- `netmush.conf` - Main server configuration
- `alias.conf` - Command aliases
- `compat.conf` - Compatibility settings

Edit these after installation, then `@restart` or restart the server.

## Common Issues

### Build Errors

**Missing dependencies:**
```bash
# Verify installations
dpkg -l | grep -E 'cmake|gdbm|pcre|crypt'
```

**CMake cache issues:**
```bash
rm -rf build
mkdir build && cd build
cmake ..
```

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
- Check logs: `tail game/logs/netmush.log`

## Database Restoration

### Loading from Flatfile

The `--load-flatfile` option allows loading a database from a flat text file at startup. This is useful for:

- Database restoration from backups
- Database migration between instances
- Database reset to a known good state
- Loading test data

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

**How It Works:**

1. Server initializes with specified config
2. Database backend is initialized
3. Flatfile is loaded instead of existing database
4. Data is parsed and imported into active database
5. **Server continues running normally** with the loaded database

**Mail and Channels:**

`@dump/flatfile`, `@backup` and `dbconvert --file` write one more flatfile for each module that has data, such as `netmush_mod_mail.FLAT` and `netmush_mod_comsys.FLAT`. The server loads those that are in the same directory as the flatfile of the game. The previous files of `db/` are kept with the extension `.old`.

These files refer to objects by number, so they go with one flatfile of the game. If one of them is damaged, or if the flatfile of the game is not the one written with it, even after a small change by hand, the server refuses to start and changes nothing. You can then add:

- `--modules skip`: load only the game, and keep the present mail and channels.
- `--modules force`: load files from another dump. A damaged file is still refused.

**Important Notes:**

- Always backup current database before loading a flatfile:
  ```bash
  cp -r game/db game/db.backup
  ```
- The server reads its own flatfiles (typically `*.FLAT` files) and those of TinyMUSH 3. For TinyMUSH 2.2 and TinyMUX, see [CONVERTING.md](docs/CONVERTING.md)
- A flatfile has a checksum. If you change it by hand, replace its last line with `+END` alone. See the [format](docs/Code/FLATFILE_FORMAT.md)
- For TinyMUSH 3, or TinyMUSH 4 before v4.0.0.1072, write the older format: `./dbconvert -3 -q --file old.flat db/netmush.db`
- If the flatfile doesn't exist, is incomplete or is damaged, server exits with error message and the current database is left untouched
- Loading overwrites the current LMDB/GDBM database
- All changes are preserved when server shuts down normally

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
│   ├── modules/           Loadable modules
│   │   ├── mail/          Mail system module
│   │   ├── comsys/        Communication channels
│   │   ├── api/           API for local programs
│   │   └── skeleton/      Template for new modules
│   ├── configs/           Configuration templates
│   ├── scripts/           Converters for old databases
│   ├── docs/              Help files and texts of the game
│   └── systemd/           systemd service templates
├── docs/
│   ├── FAQ.md             Questions of game administrators
│   ├── CONVERTING.md      Conversion from TinyMUX and TinyMUSH 2.2
│   ├── Code/              Development documentation
│   └── Historical/        History of the old versions
└── scripts/               Tests, and clients of the api module
    └── regression/        Regression tests
```

### Game Directory Layout (after install)

```
game/
├── netmush                 Server executable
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
├── scripts/                Converters for old databases
└── systemd/                systemd service file
```

## Backup and Recovery

### Manual Backup

```bash
cd game
# Backup database
tar czf backups/db-$(date +%Y%m%d-%H%M%S).tar.gz db/

# Backup everything
tar czf backups/full-$(date +%Y%m%d-%H%M%S).tar.gz .
```

### Restore from Backup

```bash
cd game
tar xzf backups/db-<timestamp>.tar.gz
./netmush
```

### Automated Backups

Each backup is a `backups/netmush_<date>.txz` archive with the databases, configuration and text files. The game may freeze while it is created. Old archives are not deleted.

Set up `@daily` in-game on God (#1). It runs at the hour of `events_daily_hour` (7 by default):

```
@daily me = @backup
```

Or use cron, which asks the running server for a backup:

```bash
0 3 * * * cd /path/to/game && kill -INT $(cat netmush.pid)
```

To write only the flatfiles, `backups/netmush.db.FLAT` and those of the modules, use `@dump/flatfile` or `kill -USR2` instead.

## Upgrading

### From Previous Version

1. Stop the server: `kill $(cat game/netmush.pid)`
2. Backup database: `tar czf db-backup.tar.gz game/db/`
3. Pull latest code: `git pull`
4. Rebuild: `cd build && cmake .. && make install-upgrade`
5. Review config changes in `game/configs/netmush.conf.example`
6. Restart: `cd game && ./netmush`

### Config Migration

Config backups are stored in `game/backups/upgrade-<timestamp>/`:

```bash
# Compare old and new configs
diff game/backups/upgrade-*/netmush.conf game/configs/netmush.conf
```

## Development Setup

See [CONTRIBUTING.md](CONTRIBUTING.md#development-setup).

## Additional Resources

- **Main README**: [README.md](README.md)
- **Module Development**: [docs/Code/MODULES_DEVELOPMENT.md](docs/Code/MODULES_DEVELOPMENT.md)
- **Skeleton Module**: [src/modules/skeleton/README.md](src/modules/skeleton/README.md)
- **Known Issues**: [KNOWN_BUGS.md](KNOWN_BUGS.md)
- **Questions**: [docs/FAQ.md](docs/FAQ.md)
- **Conversion from TinyMUX or TinyMUSH 2.2**: [docs/CONVERTING.md](docs/CONVERTING.md)
- **Security**: [SECURITY.md](SECURITY.md)

## Support

For issues, questions, or contributions:

- **Issues**: https://github.com/TinyMUSH/TinyMUSH/issues
- **Email**: tinymush@googlegroups.com
- **Documentation**: Check `docs/` directory

---

**TinyMUSH 4.0** - Copyright (C) 1989-2025 TinyMUSH Development Team

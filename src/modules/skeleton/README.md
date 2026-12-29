# Skeleton Module

A small working module to copy when you start a new one. It has a configuration parameter, a command, a softcode function and a hash table.

The [Module Development Guide](../../../docs/Code/MODULES_DEVELOPMENT.md) explains the tables, the hooks, the storage and the network API. This page only covers the copy.

## Create Your Module

From the root of the sources, with `mymodule` as the name of the new module:

```bash
cp -r src/modules/skeleton src/modules/mymodule
cd src/modules/mymodule
mv skeleton.h mymodule.h
mv skeleton.c mymodule.c
sed -i 's/skeleton/mymodule/g; s/SKELETON/MYMODULE/g' mymodule.h mymodule.c CMakeLists.txt help.txt wizhelp.txt
cd ../../..
echo 'add_subdirectory(src/modules/mymodule)' >> modules.cmake
```

Build and install:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --target install-upgrade
```

Add this line to `game/configs/netmush.conf`, then start the server, or restart it if it runs:

```
module mymodule
```

## Try It

As a player:

```
mymodule hello
think mymodule(a,b)
```

The first line answers `Skeleton says: hello`. The second one lists the arguments that the function received. `version` lists the modules that are loaded.

If the commands are unknown, look for `CNF/MOD` in `game/logs/netmush.log`: the server writes there why it could not load a module.

## Files

| File | Content |
|------|---------|
| `skeleton.h` | Configuration structure and prototypes |
| `skeleton.c` | Version, tables, command, function, initialization |
| `CMakeLists.txt` | Build and installation |
| `help.txt` | Help for the players: the server adds it to `help` when the module is loaded |
| `wizhelp.txt` | Help for the wizards and the configuration, added to `wizhelp` |

## Then

1. Fill in `mod_mymodule_version`: `version` shows it to the players.
2. Replace the command and the function by yours, and their entries in `mod_mymodule_cmdtable` and `mod_mymodule_functable`.
3. Add your parameters to `mod_mymodule_confstorage`, with their default values in `mod_mymodule_init()` and their entries in `mod_mymodule_conftable`.
4. Remove the hash table and its functions if you do not need them.

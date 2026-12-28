# SQL Module

This module lets the softcode use a SQL database, with `@sql` and `sql()`. The commands and the functions are in `help sql()`, the parameters in `wizhelp sql_engine`, and the installation in [INSTALL.md](../../../INSTALL.md#sql).

The module never talks to the database itself: a long query would stop the game. It gives the queries to a slave, a program next to the server:

```
netmush + module sql ── control connection ──> netmush-sqlite ──> db/netmush.sqlite
```

| File | Content |
|------|---------|
| `sql.c` in this directory | Commands, functions, parameters, queries that wait |
| [sql.c](../../netmush/slaves/sql.c) of the slaves | Common part of the slaves: threads, time limits, results |
| [sql_sqlite.c](../../netmush/slaves/sql_sqlite.c) | SQLite, and what a query cannot do |
| [messages.h](../../netmush/slaves/messages.h) | What they say to each other: `VALUE_SQL_...` |

- `@sql` never waits. Its queries are done one after the other, and each player gets the result when it comes.
- `sql()` needs its result at once: the game waits, for `sql_wait` milliseconds at most in one command.
- The slave cancels a query by itself at the end of its time. The game waits a little longer for this answer, so that both agree on what was done.

The test is `sql` in `scripts/server_tests.py`.

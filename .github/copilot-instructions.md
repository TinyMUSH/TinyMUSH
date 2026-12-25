# Instructions for AI Assistants

TinyMUSH is a multi-player text game server, in C17. `src/netmush/` is the server, `src/modules/` its modules, `scripts/` the tests.

Read [CONTRIBUTING.md](../CONTRIBUTING.md) first: it has the code guidelines, the tests, and the documents for developers. This page only adds what assistants get wrong.

## Rules

- **Check that a macro or a function exists before you use it**, in `macros.h` and `prototypes.h`. Many plausible names do not exist.
- **Move code or change it, never both** in one commit. When you split a file, remove the old copy in the same commit.
- **Keep the behavior** that players and softcode see, unless the change is about it. The help texts of `src/docs/` say what the server must do.
- Fix a bug that you find on the way in its own commit, with a test that fails without the fix.
- Do not describe a vulnerability in a public issue, commit or pull request before its fix is published. See [SECURITY.md](../SECURITY.md).

## Build and Test

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --target install-upgrade
python3 scripts/server_tests.py game
python3 scripts/server_tests.py game --only regression
```

The tests run on copies of `game/`. Never run commands on the game itself, delete its directory, or stop a `netmush` that you did not start.

The server runs from the `game/` directory. `./netmush` goes to the background, `./netmush -d` stays in the foreground.

## Work in Progress

[plan-netmushRefactor.prompt.md](prompts/plan-netmushRefactor.prompt.md) (in French) lists the large files that remain to split, and the rules for this work.

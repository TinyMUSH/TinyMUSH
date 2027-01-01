# Instructions for AI Assistants

TinyMUSH is a multi-player text game server, in C17. `src/netmush/` is the server, `src/modules/` its modules, `scripts/` the tests.

Read [CONTRIBUTING.md](CONTRIBUTING.md) first: it has the code guidelines, the tests, and the documents for developers. This page adds how to work, step by step, and what assistants get wrong.

## Method

1. **Understand before you change.** Read the function, its callers and its help text. Find the real cause of a bug: do not hide its effect.
2. **Work in a local branch**, one per subject: `fix/...`, `refactor/...`, `cleanup/...`.
3. **Write the test first**, in `scripts/server_tests.py`. For a fix, check that the test fails on the old server. For a change that must not be visible, check that it passes on the old server.
4. **Make the smallest change** that solves the problem. If you find another bug on the way, note it, then fix it in its own commit with its own test.
5. **Test on the four builds** below, with no new compiler warning. Run every test, not only the new ones.
6. **Update the documents**: the help in `src/docs/` or in the directory of the module, [CHANGELOG.md](CHANGELOG.md) for each version, and [DESIGN.md](docs/Code/DESIGN.md) for a choice that the next person must know. Say each thing in one place: [docs/README.md](docs/README.md) lists the documents.
7. **Report what happened**: what changed, what you tested, what failed, what you did not check. Then propose the next step.
8. **Ask before anything public**: push, pull request, merge, tag, release, security advisory. An approval covers only what was asked.

## Rules

- **Check that a macro or a function exists before you use it**, in `macros.h` and the `*_prototypes.h` files. Many plausible names do not exist.
- **Move code or change it, never both** in one commit. When you split a file, remove the old copy in the same commit.
- **Keep the behavior** that players and softcode see, unless the change is about it. The help texts of `src/docs/` say what the server must do. When they are not clear, [TinyMUSH 3](https://github.com/TinyMUSH/Historical-TinyMUSH) shows what it did before.
- **A test that fails is information.** Find out why: the code, the test or the computer. Never remove a test, or change what it expects, only to make it pass.
- **Do not guess.** Reproduce a bug before you explain it, and correct yourself when a check proves you wrong.
- Do not describe a vulnerability in a public issue, commit or pull request before its fix is published. See [SECURITY.md](SECURITY.md).
- Never write passwords or personal data in a commit, a log or a public message.

## Build and Test

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --target install-upgrade
python3 scripts/server_tests.py game
python3 scripts/server_tests.py game --only regression
```

These commands install to `game/`. To leave this directory alone, build in a copy of the source. [server-tests.yml](.github/workflows/server-tests.yml) has the options of the four builds to test: AddressSanitizer with LMDB, Release with LMDB, Debug with GDBM, AddressSanitizer with the database in memory.

- The tests run on copies of the game. **Never run commands on the game itself, delete its directory, or stop a `netmush` that you did not start.** It may be in use.
- Each test uses 20 ports. Two runs at the same time need ranges that do not overlap: `--port 21000`, `--port 23000`...
- A new test must be added to the `TESTS` table, under a name that is not already used.
- The answer of a `$` command comes from the queue: wait for its text, not only for the end of the command.
- Put builds and test files on a disk, not in a `/tmp` that is in memory. Try huge sizes only with a memory limit (`ulimit -v`, which does not work with AddressSanitizer).

The server runs from the `game/` directory. `./netmush` goes to the background, `./netmush -d` stays in the foreground.

## Finding Bugs

Tests written by hand only find what their author thought of. These methods found most of the recent bugs:

- **Compare two servers with random commands**: the old and the new one after a refactoring, or TinyMUSH 3 and this one. Keep the seed, so that you can repeat a run. Set the `ANSI` flag on both sides: a hidden color code makes a text different from itself.
- **Call functions at random on the AddressSanitizer build**, nested, with long texts, colors, empty arguments and extreme numbers. Look for memory errors, but also for a server that stops answering or uses too much memory. `-ftrivial-auto-var-init=pattern` fills the local variables that are not initialized, so that these errors no longer depend on chance.
- **Run the examples of the help** and compare the answers.

Run TinyMUSH 3 only on an isolated network: it has known flaws and a default password.

## Versions

The version is `4.0.0.<number of commits since the tag v4.0.0.0>`. Its tag is on the merge commit in `master`. A change that nobody can see from the game, such as a refactoring, is merged without a new version.

## Work in Progress

[PLAN.md](docs/Code/PLAN.md) has what remains to do and the rules for this work, and [DESIGN.md](docs/Code/DESIGN.md) why the server is made as it is.

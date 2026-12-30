# Memory and Strings

The server allocates memory and writes strings through the macros of `src/netmush/macros.h`. The code behind them is in `src/netmush/core_alloc.c`. They record each block, detect writes past its end, and limit what the string functions write.

## Summary

| To | Use |
|----|-----|
| Allocate, always filled with zeros | `XMALLOC(size, "name")`, `XCALLOC(count, size, "name")` |
| Resize | `ptr = XREALLOC(ptr, size, "name")` |
| Allocate a buffer for a text: only the first bytes are zero | `XTEXT(size, "name")` |
| Free | `XFREE(ptr)` |
| Free when no command is running | `XFREE_LATER(ptr)` |
| Copy a string to a new block | `XSTRDUP(s, "name")` |
| Format to a new block | `XASPRINTF("name", "format", ...)` |
| Format to an existing block | `XSNPRINTF(s, size, "format", ...)` |
| Build the result of a function | `XSAFELBSTR()`, `XSAFELBCHR()`, `XSAFESPRINTF()` |

`"name"` is the name of the variable that receives the pointer. `@list raw_memory` shows it.

Do not use `malloc()`, `free()`, `strcpy()`, `strcat()` and `sprintf()`.

## Allocate and Free

```c
char *buff = XMALLOC(LBUF_SIZE, "buff");
int *list = XCALLOC(count, sizeof(int), "list");

/* ... */

XFREE(list);
XFREE(buff);
```

- A size of 0 returns NULL. `XREALLOC(ptr, 0, "name")` frees the block and returns NULL.
- `XCALLOC()` returns NULL if `count * size` is too large for a `size_t`. `XMALLOC(count * size, ...)` cannot see that this product is too large.
- `XREALLOC()` fills the added bytes with zeros. It returns NULL and keeps the block if there is not enough memory. A block that is not recorded stays so.
- Use `XFREE_LATER()` for what lives longer than a command: a connection, a channel, a message, an added command. A lock, a format or a signature is softcode, and `force()` can remove such a thing in the middle of the command that uses it. The block keeps its content until the main loop, and giving it twice is not an error.
- `XFREE()` does nothing with NULL. It does not set the pointer to NULL: do it yourself if the pointer remains visible.

**The macros whose name starts with `XN`** (`XNMALLOC`, `XNSTRDUP`, `XNASPRINTF` and so on) allocate blocks that are not recorded. Free these with `free()`: `XFREE()` does not find them, and leaves them allocated without a message.

## Standard Sizes

| Constant | Bytes | Use |
|----------|-------|-----|
| `LBUF_SIZE` | 16384 | Text of an attribute, output of a command or function |
| `MBUF_SIZE` | 512 | Messages, short strings |
| `SBUF_SIZE` | 64 | Names |

The text of an attribute can fill a whole `LBUF_SIZE`. Do not copy it to a smaller buffer.

## Strings

### New Strings

`XASPRINTF()` and `XAVSPRINTF()` (with a `va_list`) allocate exactly what the text needs. They return an empty text if the result is empty, and NULL if there is not enough memory. `XSTRDUP()` returns NULL if the source is NULL.

```c
char *path = XASPRINTF("path", "%s/%s.db", mushconf.dbhome, name);
/* ... */
XFREE(path);
```

### Existing Buffers

These macros look for the block of the destination, and stop at its end:

- `XSTRCPY(dest, src)`, `XSTRNCPY(dest, src, n)`
- `XSTRCAT(dest, src)`, `XSTRNCAT(dest, src, n)`, `XSTRCCAT(dest, c)`
- `XSPRINTF(dest, format, ...)`, `XSPRINTFCAT(dest, format, ...)`, `XSNPRINTF(dest, size, format, ...)`
- `XMEMCPY(dest, src, n)`, `XMEMMOVE(dest, src, n)`, `XMEMSET(dest, c, n)`

**They only protect recorded blocks.** For an array on the stack or in a structure, they cannot know the size: use a macro with a size, and give the right one.

On a member in the middle of a structure, they stop at the end of the whole block, not at the end of the member.

A text that is too long is cut, and always ends inside the block. The macros only write the text and its final zero: what follows in the block does not change. A cut never leaves a part of a UTF-8 code, and the macros that copy a text keep its last character whole. `XSTRNCPY(dest, src, n)` works as `strncpy()`: if `src` has `n` bytes or more, **it does not always write the final zero**. The source and the destination can overlap.

### Results Built Piece by Piece

Softcode functions receive a buffer of `LBUF_SIZE` bytes, `buff`, and a pointer to the current position, `bufc`. These macros write at this position, move it, and drop what does not fit:

```c
void fun_example(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    XSAFELBSTR("You are ", buff, bufc);
    XSAFELBSTR(Name(player), buff, bufc);
    XSAFELBCHR(' ', buff, bufc);
    XSAFESPRINTF(buff, bufc, "(#%d)", player);
}
```

The same macros serve for a buffer of your own:

```c
char *buff = XMALLOC(LBUF_SIZE, "buff");
char *bp = buff;

XSAFELBSTR("Contents:", buff, &bp);
notify(player, buff);
XFREE(buff);
```

| Macro | Writes |
|-------|--------|
| `XSAFELBSTR(s, buff, bufc)`, `XSAFELBCHR(c, buff, bufc)` | A string or a character, in `LBUF_SIZE` |
| `XSAFEMBSTR`, `XSAFEMBCHR`, `XSAFESBSTR`, `XSAFESBCHR` | The same, in `MBUF_SIZE` or `SBUF_SIZE` |
| `XSAFESPRINTF(buff, bufc, format, ...)` | Formatted text |
| `XSAFELTOS(buff, bufc, n, size)` | A number |
| `XSAFENOPERM(buff, bufc)`, `XSAFENOMATCH`, `XSAFENOTHING` | `#-1 PERMISSION DENIED`, `#-1 NO MATCH`, `#-1` |

The size only matters for a buffer that is not recorded. For a recorded block, its real size counts. `XSAFESPRINTF()` has no size: use it only with a recorded block, such as the buffer that a function receives.

**Never use a text that comes from a player as a format.** Write `notify_check(player, player, key, "%s", text)`, not `notify_check(player, player, key, text)`.

## How It Works

Each recorded block has a header in front of it (`MEMTRACK`, in `typedefs.h`) with its size, file, line, function and variable name, and a marker of 8 bytes after it (`XMAGIC`):

```
[header][data: size bytes][marker]
        ^ pointer that you receive
```

All the headers form a linked list, for `@list raw_memory`, and a table, to find a block from its start. A balanced tree, sorted by address, finds the block of a pointer to its middle: a new block only enters it when such a pointer is looked for. The last block found is remembered: a series of `XSAFELBCHR()` in the same buffer does not search again. For an address that is not in a block, such as an array on the stack, each call searches in the tree.

A changed marker proves that something wrote past the end. The check happens after the fact: it helps to find a bug, it does not prevent it.

- `__xcheck(ptr)` returns 1 if the block is intact, 0 if its marker changed, 2 if it is not recorded.
- `XFREE(ptr)` returns 1 if the marker changed, otherwise 0.

## Find a Problem

**AddressSanitizer** finds most errors at the exact line, including the use of freed memory. The tests on GitHub use it:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug \
      "-DCMAKE_C_FLAGS=-O1 -fsanitize=address -fno-omit-frame-pointer" \
      -DCMAKE_EXE_LINKER_FLAGS=-fsanitize=address \
      -DCMAKE_SHARED_LINKER_FLAGS=-fsanitize=address
cmake --build build --target install-upgrade
python3 scripts/server_tests.py game
```

**`@list raw_memory`** (wizards) shows the blocks in use, grouped by file, line and variable. If a line grows each time you repeat an operation, that operation forgets to free something. The command is slow on a large game.

**`malloc_logger yes`** in `netmush.conf` writes each allocation to the log. A freed block is only logged if its marker changed. This makes the log very large.

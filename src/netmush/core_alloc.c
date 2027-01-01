/**
 * @file core_alloc.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Tracked memory allocation, leak detection, and buffer safety helpers
 * @ingroup core
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#include "config.h"

#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"

#include <signal.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#ifdef __GLIBC__
#include <malloc.h>
#endif

/** @brief Name of a file without its directory */
static inline const char *filename_only(const char *path)
{
	if (!path)
	{
		return "";
	}

	const char *slash = strrchr(path, '/');
	const char *bslash = strrchr(path, '\\');
	const char *p = slash;

	if (bslash && (!p || bslash > p))
	{
		p = bslash;
	}

	return p ? p + 1 : path;
}

/**
 * @brief Helper function for logging memory allocation events
 *
 * This inline function replaces the XLOGALLOC macro with proper type-safe function
 * semantics while maintaining similar performance characteristics. It only performs
 * logging when mushconf.malloc_logger is enabled.
 *
 * @param log_level Log level (e.g., LOG_MALLOC, LOG_ALWAYS)
 * @param subsys    Subsystem identifier (e.g., "MEM")
 * @param event     Event type (e.g., "TRACE", "ERROR")
 * @param format    Printf-style format string
 * @param ...       Variable arguments for format string
 *
 * @note Uses a stack buffer of 1024 bytes for formatted messages. This should be
 *       sufficient for typical allocation tracking messages.
 */
__attribute__((format(printf, 4, 5)))
static inline void xlogalloc(int log_level, const char *subsys, const char *event, const char *format, ...)
{
	if (mushconf.malloc_logger)
	{
		va_list args;
		va_start(args, format);
		char buffer[1024];
		vsnprintf(buffer, sizeof(buffer), format, args);
		log_write(log_level, subsys, event, "%s", buffer);
		va_end(args);
	}
}

/**
 * @brief Keep the memory that commands use all the time
 *
 * A command needs a text buffer for each argument of each function that it is in. With more than 128 KB
 * of them, glibc gives the memory back to the system after each use, and asks for it again at the next
 * one: functions inside one another then take ten times longer. Here, it keeps 16 MB.
 */
void keep_memory(void)
{
#ifdef __GLIBC__
	mallopt(M_TRIM_THRESHOLD, 16 * 1024 * 1024);
	mallopt(M_TOP_PAD, 1024 * 1024);
	mallopt(M_MMAP_THRESHOLD, 4 * 1024 * 1024);
#endif
}

/** malloc() already gives this alignment. It is faster than aligned_alloc(), and realloc() keeps it. */
#define XMALLOC_IS_ALIGNED (MEMTRACK_ALIGNMENT <= _Alignof(max_align_t))

/**
 * @brief Allocate the memory of a tracked block, not initialized
 *
 * @param size Total size to allocate (including MEMTRACK header and magic)
 * @return void* Pointer to aligned memory, or NULL on failure
 */
static inline void *__xalloc_aligned(size_t size)
{
	if (XMALLOC_IS_ALIGNED)
	{
		return malloc(size);
	}

	// aligned_alloc() requires size to be a multiple of alignment
	return aligned_alloc(MEMTRACK_ALIGNMENT, ((size + MEMTRACK_ALIGNMENT - 1) / MEMTRACK_ALIGNMENT) * MEMTRACK_ALIGNMENT);
}

/**
 * @brief Write the end marker of a tracked buffer.
 *
 * The marker directly follows the buffer, so its address is not aligned.
 */
static inline void __xmagic_set(MEMTRACK *mtrk)
{
	const uint64_t magic = XMAGIC;
	memcpy(mtrk->magic, &magic, sizeof(magic));
}

/**
 * @brief Tell if the end marker of a tracked buffer is intact.
 */
static inline bool __xmagic_ok(const MEMTRACK *mtrk)
{
	uint64_t magic;
	memcpy(&magic, mtrk->magic, sizeof(magic));
	return magic == XMAGIC;
}

/**
 * All the tracked blocks, sorted by address, to find the one of a pointer without reading them all:
 * a game has hundreds of thousands of them, and most functions look for some.
 *
 * It is a treap: a binary search tree that stays balanced because each parent has a higher priority
 * than its children, and priorities look random.
 *
 * Only a pointer to the middle of a block needs it. Most blocks are freed before anything looks for
 * such a pointer: the last ones of the list mushstate.raw_allocs, which has all the blocks, are not in
 * the tree yet. __xfind() adds them when it needs the tree. Until then, their field left is their own address.
 */
static MEMTRACK *__xtree = NULL;

/** The tracked blocks by the address of their data, which is the pointer that nearly all the calls have. */
typedef struct
{
	size_t mask; /*!< Number of places, a power of 2, minus 1 */
	MEMTRACK *place[];
} XBLOCKS;

#define XBLOCKS_FIRST 16384 /*!< Places at the start */

static XBLOCKS *__xblocks = NULL;
static size_t __xblocks_count = 0;

/** The last block that __xfind() found. Most calls look for the same one as before, such as a buffer that a function fills. */
static MEMTRACK *__xlast = NULL;

/** The tree or the table is being changed: a signal handler cannot use them before __xtree_repair(). */
static volatile sig_atomic_t __xtree_busy = 0;

/** @brief Priority of a block: its address, well mixed. */
static inline uint64_t __xpriority(const MEMTRACK *mtrk)
{
	uint64_t x = (uint64_t)(uintptr_t)mtrk;

	x = (x ^ (x >> 31)) * 0x9E3779B97F4A7C15ULL;
	x = (x ^ (x >> 29)) * 0xBF58476D1CE4E5B9ULL;
	return x ^ (x >> 32);
}

/** @brief Add a block to the tree. */
static void __xtree_add(MEMTRACK *mtrk)
{
	MEMTRACK **link = &__xtree, **smaller = &mtrk->left, **greater = &mtrk->right, *node = NULL;
	uint64_t priority = __xpriority(mtrk);

	__xtree_busy = 1;
	atomic_signal_fence(memory_order_seq_cst);

	// Go down to the place of the block
	while (*link && __xpriority(*link) >= priority)
	{
		link = ((uintptr_t)mtrk < (uintptr_t)*link) ? &(*link)->left : &(*link)->right;
	}

	// Share out what was there between its two sides
	node = *link;
	*link = mtrk;

	while (node)
	{
		if ((uintptr_t)node < (uintptr_t)mtrk)
		{
			*smaller = node;
			smaller = &node->right;
			node = node->right;
		}
		else
		{
			*greater = node;
			greater = &node->left;
			node = node->left;
		}
	}

	*smaller = NULL;
	*greater = NULL;

	atomic_signal_fence(memory_order_seq_cst);
	__xtree_busy = 0;
}

/**
 * @brief Place in the table for this address.
 *
 * @param blocks Table
 * @param ptr    Address
 */
static inline MEMTRACK **__xplace(XBLOCKS *blocks, const void *ptr)
{
	return &blocks->place[(size_t)((((uint64_t)(uintptr_t)ptr >> 3) * 0x9E3779B97F4A7C15ULL) >> 32) & blocks->mask];
}

/**
 * @brief Add a block to the table that finds them by address
 *
 * @param blocks Table
 * @param mtrk   Block
 */
static inline void __xblocks_put(XBLOCKS *blocks, MEMTRACK *mtrk)
{
	MEMTRACK **place = __xplace(blocks, mtrk->bptr);

	mtrk->same = *place;
	*place = mtrk;
}

/**
 * @brief Add a block to the table, which grows with the number of blocks.
 *
 * Without memory for the table, the blocks that are not in it are found with the tree.
 */
static void __xblocks_add(MEMTRACK *mtrk)
{
	XBLOCKS *old = __xblocks;

	__xblocks_count++;

	if (!old || __xblocks_count > old->mask)
	{
		size_t places = old ? (old->mask + 1) * 2 : XBLOCKS_FIRST;
		XBLOCKS *blocks = (XBLOCKS *)calloc(1, sizeof(XBLOCKS) + places * sizeof(MEMTRACK *));

		if (blocks)
		{
			blocks->mask = places - 1;

			for (size_t i = 0; old && i <= old->mask; i++)
			{
				for (MEMTRACK *block = old->place[i], *next = NULL; block; block = next)
				{
					next = block->same;
					__xblocks_put(blocks, block);
				}
			}

			__xblocks = blocks;
			free(old);
		}
	}

	if (__xblocks)
	{
		__xblocks_put(__xblocks, mtrk);
	}
}

/** Remove a block from the table, if it is there. */
static void __xblocks_remove(MEMTRACK *mtrk)
{
	MEMTRACK **link = __xblocks ? __xplace(__xblocks, mtrk->bptr) : NULL;

	__xblocks_count--;

	while (link && *link && *link != mtrk)
	{
		link = &(*link)->same;
	}

	if (link && *link)
	{
		*link = mtrk->same;
	}
}

/** @brief Add a block to the list and to the tree. */
static void __xtrack(MEMTRACK *mtrk)
{
	__xtree_busy = 1;
	atomic_signal_fence(memory_order_seq_cst);

	mtrk->prev = NULL;
	mtrk->next = mushstate.raw_allocs;

	if (mtrk->next)
	{
		mtrk->next->prev = mtrk;
	}

	mushstate.raw_allocs = mtrk;
	mtrk->left = mtrk; // Not in the tree yet
	__xblocks_add(mtrk);
	atomic_signal_fence(memory_order_seq_cst);
	__xtree_busy = 0;
}

/** @brief Remove a block from the list and from the tree. */
static void __xuntrack(MEMTRACK *mtrk)
{
	MEMTRACK **link = &__xtree, *left = mtrk->left, *right = mtrk->right;

	__xtree_busy = 1;
	atomic_signal_fence(memory_order_seq_cst);

	if (__xlast == mtrk)
	{
		__xlast = NULL;
	}

	if (mtrk->prev)
	{
		mtrk->prev->next = mtrk->next;
	}
	else
	{
		mushstate.raw_allocs = mtrk->next;
	}

	if (mtrk->next)
	{
		mtrk->next->prev = mtrk->prev;
	}

	__xblocks_remove(mtrk);

	if (left == mtrk)
	{
		// It never was in the tree
		atomic_signal_fence(memory_order_seq_cst);
		__xtree_busy = 0;
		return;
	}

	while (*link != mtrk)
	{
		link = ((uintptr_t)mtrk < (uintptr_t)*link) ? &(*link)->left : &(*link)->right;
	}

	// Put its two sides together in its place
	while (left && right)
	{
		if (__xpriority(left) >= __xpriority(right))
		{
			*link = left;
			link = &left->right;
			left = left->right;
		}
		else
		{
			*link = right;
			link = &right->left;
			right = right->left;
		}
	}

	*link = left ? left : right;

	atomic_signal_fence(memory_order_seq_cst);
	__xtree_busy = 0;
}

/**
 * @brief Make the tree usable in the handler of a fatal signal, which can come while it is changed.
 *
 * The list can always be read from its start: each change of it is only one write.
 */
void __xtree_repair(void)
{
	MEMTRACK *prev = NULL;

	if (!__xtree_busy)
	{
		return;
	}

	__xtree = NULL;
	__xlast = NULL;

	if (__xblocks)
	{
		memset(__xblocks->place, 0, (__xblocks->mask + 1) * sizeof(MEMTRACK *));
	}

	for (MEMTRACK *mtrk = mushstate.raw_allocs; mtrk; prev = mtrk, mtrk = mtrk->next)
	{
		mtrk->prev = prev;

		if (__xblocks)
		{
			__xblocks_put(__xblocks, mtrk);
		}

		__xtree_add(mtrk);
	}
}

/**
 * @brief Fill the header of a new block, and track it.
 *
 * @param mtrk     Block
 * @param size     Size asked for
 * @param file     File of the caller
 * @param line     Its line
 * @param function Its function
 * @param var      What the block is for
 */
static void *__xregister(MEMTRACK *mtrk, size_t size, const char *file, int line, const char *function, const char *var)
{
	mtrk->bptr = (void *)((char *)mtrk + sizeof(MEMTRACK));
	mtrk->size = size;
	mtrk->file = file;
	mtrk->line = line;
	mtrk->later = 0;
	mtrk->function = function;
	mtrk->var = var;
	mtrk->magic = (char *)mtrk->bptr + size;
	__xmagic_set(mtrk);
	__xtrack(mtrk);
	xlogalloc(LOG_MALLOC, "MEM", "TRACE", "%s[%d]%s:%s Alloc %zu bytes", mtrk->file, mtrk->line, mtrk->function, mtrk->var, mtrk->size);
	return mtrk->bptr;
}

/**
 * @brief Allocate a block for a caller that fills it: its memory is not set to zero.
 *
 * @param size     Size asked for
 * @param file     File of the caller
 * @param line     Its line
 * @param function Its function
 * @param var      What the block is for
 */
static void *__xalloc_raw(size_t size, const char *file, int line, const char *function, const char *var)
{
	MEMTRACK *mtrk = NULL;

	if (size == 0 || size > SIZE_MAX / 2)
	{
		return NULL;
	}

	if (!var)
	{
		return malloc(size);
	}

	mtrk = (MEMTRACK *)__xalloc_aligned(size + sizeof(MEMTRACK) + sizeof(uint64_t));
	return mtrk ? __xregister(mtrk, size, file, line, function, var) : NULL;
}

/** @brief Number of bytes from a pointer to the end of its block, or SIZE_MAX if it is not tracked. */
static inline size_t __xspace(const void *ptr)
{
	const MEMTRACK *mtrk = __xfind((void *)ptr);

	return mtrk ? (size_t)(mtrk->magic - (const char *)ptr) : SIZE_MAX;
}

/**
 * Allocation functions
 *
 */

/**
 * @brief Tracked version of malloc().
 *
 * The __xmalloc() function allocates size bytes and returns a pointer to the allocated memory.
 * The memory is set to zero.  If size is 0, then malloc() returns NULL.
 *
 * This variant doesn't check if the multiplication of nmemb and size would result in integer
 * overflow, so don't be silly and don't try to allocate more than 18 exabytes of memory (or
 * 4 gigabytes if your still on 32 bits).
 *
 * Do not call this directly, use the wrapper macro XMALLOC(size_t size, const char *var) that
 * will fill most of the banks for you.
 *
 * @param size     Size of memory to allocate.
 * @param file     Filename where the allocation is done.
 * @param line     Line number where the allocation is done.
 * @param function Function where the allocation is done.
 * @param var      Name of the variable that will receive the pointer (not the variable itself).
 * @return void*   Pointer to the allocated buffer.
 */
void *__xmalloc(size_t size, const char *file, int line, const char *function, const char *var)
{
	void *ptr = __xalloc_raw(size, file, line, function, var);

	return ptr ? memset(ptr, 0, size) : NULL;
}

/**
 * @brief Allocate a buffer for a text, that contains an empty string.
 *
 * Only the first two bytes are set, because some functions look for a text of one character with
 * text[1], even when the text is empty. Clearing the rest of a large buffer takes longer than most
 * of the functions that write in it. Use XMALLOC() for anything else than a text.
 *
 * Do not call this directly, use the wrapper macro XTEXT(size_t size, const char *var).
 *
 * @param size     Size of memory to allocate.
 * @param file     Filename where the allocation is done.
 * @param line     Line number where the allocation is done.
 * @param function Function where the allocation is done.
 * @param var      Name of the variable that will receive the pointer (not the variable itself).
 * @return char*   Pointer to the allocated buffer.
 */
char *__xtext(size_t size, const char *file, int line, const char *function, const char *var)
{
	char *ptr = __xalloc_raw(size, file, line, function, var);

	return ptr ? memset(ptr, 0, size < 2 ? size : 2) : NULL;
}

/**
 * @brief Tracked version of calloc().
 *
 * The __xcalloc() function allocates memory for an array of nmemb elements of size bytes each and
 * returns a pointer to the allocated memory. The memory is set to zero.  If nmemb or size is 0, then
 * calloc() returns NULL. If the multiplication of nmemb and size would result in integer overflow,
 * then __xcalloc() returns NULL.
 *
 * This variant checks for integer overflow using SIZE_MAX bounds checking before performing
 * the multiplication to prevent security vulnerabilities.
 *
 * Do not call this directly, use the wrapper macro XCALLOC(size_t nmemb, size_t size, const char *var)
 * that will fill most of the banks for you.
 *
 * @param nmemb    Number of elements.
 * @param size     Size of each elements.
 * @param file     Filename where the allocation is done.
 * @param line     Line number where the allocation is done.
 * @param function Function where the allocation is done.
 * @param var      Name of the variable that will receive the pointer (not the variable itself).
 * @return void*   Pointer to the allocated buffer, or NULL if overflow detected.
 */
void *__xcalloc(size_t nmemb, size_t size, const char *file, int line, const char *function, const char *var)
{
	/**
	 * Check for integer overflow: if nmemb > SIZE_MAX / size, then nmemb * size would overflow.
	 * We check this before multiplication to avoid undefined behavior.
	 */
	if (nmemb > 0 && size > 0)
	{
		if (nmemb > SIZE_MAX / size)
		{
			xlogalloc(LOG_ALWAYS, "MEM", "ERROR", "Integer overflow detected in __xcalloc(%zu, %zu)", nmemb, size);
			return NULL;
		}
		return __xmalloc(nmemb * size, file, line, function, var);
	}

	return NULL;
}

/**
 * @brief Tracked version of realloc().
 *
 * The __xrealloc() function changes the size of the memory block pointed to by ptr to size bytes.  The
 * contents will be unchanged in the range from the start of the region up to the minimum of the old and
 * new sizes.  If the new size is larger than the old size, the added memory is set to zero.
 * If ptr is NULL, then the call is equivalent to malloc(size), for all values of size; if size is equal
 * to zero, and ptr is not NULL, then the call is equivalent to free(ptr).  Unless ptr is NULL, it must
 * have been returned by an earlier call to malloc(), calloc(), or realloc().  If the area pointed to was
 * moved, a free(ptr) is done.
 *
 * This variant doesn't check if the multiplication of nmemb and size would result in integer
 * overflow, so don't be silly and don't try to allocate more than 18 exabytes of memory (or
 * 4 gigabytes if your still on 32 bits).
 *
 * Do not call this directly, use the wrapper macro XREALLOC(void *ptr, size_t size, const char *var)
 * that will fill most of the banks for you.
 *
 * @param ptr      Pointer to the allocation to be resize.
 * @param size     Size of memory to allocate.
 * @param file     Filename where the allocation is done.
 * @param line     Line number where the allocation is done.
 * @param function Function where the allocation is done.
 * @param var      Name of the variable that will receive the pointer (not the variable itself).
 * @return void*   Pointer to the allocated buffer.
 */
void *__xrealloc(void *ptr, size_t size, const char *file, int line, const char *function, const char *var)
{
	MEMTRACK *mtrk = NULL, *resized = NULL;
	size_t before = 0;
	void *nptr = NULL;

	if (size == 0)
	{
		__xfree(ptr);
		return NULL;
	}

	if (!ptr)
	{
		return __xmalloc(size, file, line, function, var);
	}

	if ((mtrk = __xfind(ptr)) == NULL)
	{
		// Not tracked: it stays so
		return realloc(ptr, size);
	}

	before = mtrk->size;

	if (size > SIZE_MAX / 2)
	{
		return NULL;
	}

	// A block that waits in xfree_waiting() stays where it is: the text goes in a new one
	if (XMALLOC_IS_ALIGNED && var && ptr == mtrk->bptr && !mtrk->later)
	{
		// The block can move: nothing may point to it meanwhile
		__xuntrack(mtrk);

		if ((resized = (MEMTRACK *)realloc(mtrk, size + sizeof(MEMTRACK) + sizeof(uint64_t))) == NULL)
		{
			__xtrack(mtrk);
			return NULL;
		}

		nptr = __xregister(resized, size, file, line, function, var);
	}
	else
	{
		before = __xspace(ptr);

		if ((nptr = __xalloc_raw(size, file, line, function, var)) == NULL)
		{
			return NULL;
		}

		memcpy(nptr, ptr, before < size ? before : size);
		__xfree(ptr);
	}

	if (size > before)
	{
		memset((char *)nptr + before, 0, size - before);
	}

	return nptr;
}

/**
 * @brief Search the tracking list for a pointer and return it's information.
 *
 * __xfind searches the tree of allocated blocks for the address pointed by ptr,
 * if this address is within the start and end of the allocated block, it will return
 * the MEMTRACK information about that block.
 *
 * It return NULL if nothing found.
 *
 * @param ptr      Pointer to or somewhere in the allocated memory block.
 * @return         Pointer to a MEMTRACK structure with information on the memory block.
 *                 or NULL if not found.
 */
MEMTRACK *__xfind(void *ptr)
{
	MEMTRACK *node = NULL, *found = __xlast;

	if (!ptr)
	{
		return NULL;
	}

	if (found && (uintptr_t)ptr >= (uintptr_t)found->bptr && (uintptr_t)ptr < (uintptr_t)found->magic)
	{
		return found;
	}

	for (found = __xblocks ? *__xplace(__xblocks, ptr) : NULL; found; found = found->same)
	{
		if (found->bptr == ptr)
		{
			__xlast = found;
			return found;
		}
	}

	// Not the start of a block. The newest blocks, at the start of the list, can miss in the tree
	for (MEMTRACK *mtrk = mushstate.raw_allocs; mtrk && mtrk->left == mtrk; mtrk = mtrk->next)
	{
		__xtree_add(mtrk);
	}

	node = __xtree;

	// The last block that starts before the pointer is the only one that can hold it
	while (node)
	{
		if ((uintptr_t)node->bptr <= (uintptr_t)ptr)
		{
			found = node;
			node = node->right;
		}
		else
		{
			node = node->left;
		}
	}

	if (!found || (uintptr_t)ptr >= (uintptr_t)found->magic)
	{
		return NULL;
	}

	__xlast = found;
	return found;
}

/**
 * @brief Check if a buffer wasn't overrun.
 *
 * @param ptr      Pointer to check.
 * @return int     1, if everything is all right. 0, if buffer overrun, 2 if the buffer
 *                 isn't track.
 */
int __xcheck(void *ptr)
{
	MEMTRACK *mtrk = __xfind(ptr);

	return mtrk ? __xmagic_ok(mtrk) : 2;
}

/**
 * @brief Tracked version of free().
 *
 * The __xfree() function frees the memory space pointed to by ptr, which must have been returned
 * by a previous call to malloc()/__xmalloc(), calloc()/__xcalloc(), or realloc()/__xrealloc().
 * Otherwise, or if __xfree(ptr) has already been called before, undefined behavior occurs.
 * If ptr is NULL, no operation is performed.
 *
 * The wrapper macro XFREE(void *ptr) is identical to calling this function directly. Just keep
 * things more readable.
 *
 * @param ptr Pointer to the allocation to be freed.
 * @return 1 if the buffer was tracked and it has been overrun, else 0.
 */
int __xfree(void *ptr)
{
	MEMTRACK *mtrk = __xfind(ptr);
	int overrun = 0;

	if (mtrk && !mtrk->later)
	{
		if (!__xmagic_ok(mtrk))
		{
			overrun = 1;
			xlogalloc(LOG_MALLOC, "MEM", "TRACE", "%s[%d]%s:%s Free %ld bytes -- OVERRUN ---", mtrk->file, mtrk->line, mtrk->function, mtrk->var, mtrk->size);
		}

		__xuntrack(mtrk);
		free(mtrk);
	}

	return overrun;
}

static MEMTRACK **__xwaiting = NULL; /* Blocks to free when no command is running */
static size_t __xwaiting_count = 0;
static size_t __xwaiting_size = 0;

/**
 * @brief Free a block when no command is running.
 *
 * A command can run in the middle of another one: a lock, a format or a signature is softcode, and
 * force() does not wait. Nearly every function that tells something to a player evaluates a lock.
 * What lives longer than a command (a connection, a channel, a message...) must not disappear while
 * a function that called this softcode still uses it.
 *
 * The block keeps its content until then. Giving it several times is the same as once.
 *
 * @param ptr Pointer to the allocation, or NULL.
 */
void __xfree_later(void *ptr)
{
	MEMTRACK *mtrk = __xfind(ptr);

	if (!mtrk || mtrk->later)
	{
		return;
	}

	if (__xwaiting_count == __xwaiting_size)
	{
		size_t size = __xwaiting_size ? __xwaiting_size * 2 : 64;
		MEMTRACK **longer = (MEMTRACK **)realloc(__xwaiting, size * sizeof(MEMTRACK *));

		if (!longer)
		{
			return; /* It stays there: better than to free it too early */
		}

		__xwaiting = longer;
		__xwaiting_size = size;
	}

	mtrk->later = 1;
	__xwaiting[__xwaiting_count++] = mtrk;
}

/**
 * @brief Free the blocks that XFREE_LATER() received. Only call it when no command is running.
 */
void xfree_waiting(void)
{
	while (__xwaiting_count > 0)
	{
		MEMTRACK *mtrk = __xwaiting[--__xwaiting_count];

		mtrk->later = 0;
		__xfree(mtrk->bptr);
	}
}

/**
 * String functions
 *
 */

/**
 * @brief Tracked sprintf replacement that create a new formatted string buffer.
 *
 * Much like sprintf, but create a new buffer sized for the resulting string. Memory
 * for the new string is tracked, and must be freed with __xfree().
 *
 * Do not call this directly, use the wrapper macro XSPRINTF(const char *var, const char *format, ...)
 * that will fill most of the banks for you.
 *
 * @param file     Filename where the allocation is done.
 * @param line     Line number where the allocation is done.
 * @param function Function where the allocation is done.
 * @param var      Name of the variable that will receive the pointer (not the variable itself).
 * @param format   Format string.
 * @param ...      Variables arguments for the format string.
 * @return char*   Pointer to the new string buffer.
 */
char *__xasprintf(const char *file, int line, const char *function, const char *var, const char *format, ...)
{
	char *str = NULL;
	va_list ap;

	va_start(ap, format);
	str = __xavsprintf(file, line, function, var, format, ap);
	va_end(ap);

	return str;
}

/**
 * @brief Tracked vsprintf replacement that create a new formatted string buffer.
 *
 * Much like vsprintf, but create a new buffer sized for the resulting string. Memory
 * for the new string is tracked, and must be freed with __xfree().
 *
 * Do not call this directly, use the wrapper macro XAVSPRINTF(const char *var, const char *format, ...)
 * that will fill most of the banks for you.
 *
 * @param file     Filename where the allocation is done.
 * @param line     Line number where the allocation is done.
 * @param function Function where the allocation is done.
 * @param var      Name of the variable that will receive the pointer (not the variable itself).
 * @param format   Format string.
 * @param va       Variable argument list for the format string.
 * @return char*   Pointer to the new string buffer.
 */
char *__xavsprintf(const char *file, int line, const char *function, const char *var, const char *format, va_list va)
{
	char buffer[256]; // Most texts are short: format them only once
	char *str = NULL;
	int size = 0;
	va_list ap;

	va_copy(ap, va);
	size = vsnprintf(buffer, sizeof(buffer), format, ap);
	va_end(ap);

	if (size < 0 || (str = (char *)__xalloc_raw((size_t)size + 1, file, line, function, var)) == NULL)
	{
		return NULL;
	}

	if ((size_t)size < sizeof(buffer))
	{
		return memcpy(str, buffer, (size_t)size + 1);
	}

	va_copy(ap, va);
	vsnprintf(str, (size_t)size + 1, format, ap);
	va_end(ap);

	return str;
}

/**
 * @brief Remove the code that was cut at the end of a buffer
 *
 * @param str   Text that fills the buffer
 * @param space Size of the buffer
 * @return size_t Length of the text
 */
static size_t __xend(char *str, size_t space)
{
	size_t len = 0;

	if (space > 0)
	{
		len = space - 1;
		len -= utf8_unfinished(str, str + len);
		str[len] = '\0';
	}

	return len;
}

/**
 * @brief Tracked sprintf replacement.
 *
 * Like sprintf, but make sure that the buffer does not overflow if the buffer is tracked.
 * Else, act exactly like vsprintf.
 *
 * @param str     Buffer where to write the resulting string.
 * @param format  Format string.
 * @param ...     Variables argument list for the format string.
 * @return int    Number of byte written to the buffer.
 */
int __xsprintf(char *str, const char *format, ...)
{
	int size = 0;
	va_list ap;

	va_start(ap, format);
	size = __xvsprintf(str, format, ap);
	va_end(ap);

	return size;
}

/**
 * @brief Tracked vsprintf replacement.
 *
 * Like vsprintf, but make sure that the buffer does not overflow if the buffer is tracked.
 * Else, act exactly like vsprintf.
 *
 * @param str     Buffer where to write the resulting string.
 * @param format  Format string.
 * @param ap      Variables argument list for the format string.
 * @return int    Number of byte written to the buffer.
 */
int __xvsprintf(char *str, const char *format, va_list ap)
{
	size_t space = 0;
	int size = 0;
	va_list vp;

	if (!str)
	{
		return 0;
	}

	space = __xspace(str);
	va_copy(vp, ap);
	size = (space == SIZE_MAX) ? vsprintf(str, format, vp) : vsnprintf(str, space, format, vp);
	va_end(vp);

	if (size < 0)
	{
		return 0;
	}

	/* Return what is written, not what the text needs: callers move their pointer by this length */
	return ((size_t)size < space) ? size : (int)__xend(str, space);
}

/**
 * @brief Tracked snprintf replacement.
 *
 * Like snprintf, but make sure that the buffer does not overflow if the buffer is tracked.
 * Else, act exactly like snprintf.
 *
 * @param str      Buffer where to write the resulting string.
 * @param size     Maximum size to write to the buffer.
 * @param format   Format string.
 * @param ...      Variables arguments for the format string.
 * @return int     Number of byte written to the buffer.
 */
int __xsnprintf(char *str, size_t size, const char *format, ...)
{
	va_list ap;

	va_start(ap, format);
	size = __xvsnprintf(str, size, format, ap);
	va_end(ap);

	return size;
}

/**
 * @brief Tracked vsnprintf replacement.
 *
 * Like vsnprintf, but make sure that the buffer does not overflow if the buffer is tracked.
 * Else, act exactly like snprintf.
 *
 * @param str      Buffer where to write the resulting string.
 * @param size     Maximum size to write to the buffer.
 * @param format   Format string.
 * @param ap       Variables argument list for the format string.
 * @return int     Number of byte written to the buffer.
 */
int __xvsnprintf(char *str, size_t size, const char *format, va_list ap)
{
	if ((size > 0) && str)
	{
		size_t space = __xspace(str), room = (size < space) ? size : space;
		va_list vp;

		va_copy(vp, ap);
		int needed = vsnprintf(str, room, format, vp);
		va_end(vp);

		if (needed > 0 && (size_t)needed >= room)
		{
			__xend(str, room);
		}

		return needed;
	}

	return size;
}

/**
 * @brief Tracked sprintfcat
 *
 * Like sprintf, but append to the buffer and make sure it does not overflow
 * if the buffer is tracked.
 *
 * @param str     Buffer where to write the resulting string.
 * @param format  Format string.
 * @param ...     Variables argument list for the format string.
 * @return int    Number of byte written to the buffer.
 */
int __xsprintfcat(char *str, const char *format, ...)
{
	int size = 0;
	va_list ap;

	va_start(ap, format);
	size = __xvsprintf(str + strlen(str), format, ap);
	va_end(ap);

	return size;
}

/**
 * @brief tracked safe_printf replacement.
 *
 * @param buff		Buffer that will receive the result
 * @param bufp		Pointer to the location in the buffer
 * @param format	Format string.
 * @param ...		Variables argument list for the format string.
 * @return char*	Pointer to buffer
 */
char *__xsafesprintf(char *buff, char **bufp, const char *format, ...)
{
	va_list ap;

	va_start(ap, format);
	__xfind(buff); // Remembered, to find the block of *bufp at once
	*bufp += __xvsprintf(*bufp, format, ap);
	va_end(ap);
	return (buff);
}

/**
 * @brief Tracked version of strdup
 *
 * The __xstrdup() function returns a pointer to a new string which is a duplicate of the
 * string s. Memory for the new string is tracked, and must be freed with __xfree().
 *
 * Do not call this directly, use the wrapper macro XSTRDUP(const char *str, size_t size, const char *var)
 * that will fill most of the banks for you.
 *
 * @param s        String to duplicate.
 * @param file     Filename where the allocation is done.
 * @param line     Line number where the allocation is done.
 * @param function Function where the allocation is done.
 * @param var      Name of the variable that will receive the pointer (not the variable itself).
 * @return char*   Pointer to the new string buffer.
 */
char *__xstrdup(const char *s, const char *file, int line, const char *function, const char *var)
{
	size_t size = s ? strlen(s) + 1 : 0;
	char *r = (char *)__xalloc_raw(size, file, line, function, var);

	return r ? memcpy(r, s, size) : NULL;
}

/**
 * @brief Tracked stpcpy replacement.
 *
 * Copy a string from src to dest, returning a pointer to the end of the
 * resulting string at dest. For tracked allocation, make sure that the
 * destination buffer does not overrun.
 *
 * @param dest Pointer to destination buffer.
 * @param src Pointer to source buffer.
 * @return Pointer to the end of the string dest (that is, the address of the
 *         terminating null byte) rather than the beginning.
 */
static char *__xstpcpy(char *dest, const char *src)
{
	size_t size = 0, space = 0;

	if (!dest)
	{
		return NULL;
	}

	space = __xspace(dest);
	size = strnlen(src, space - 1);

	if (src[size])
	{
		size = utf8_cut(src, size);
	}

	memmove(dest, src, size);
	dest[size] = '\0';
	return dest + size;
}

/**
 * @brief Tracked strcat replacement.
 *
 * Append the string src to string dest, returning a pointer to dest. For
 * tracked allocation, make sure that the destination buffer does not overrun.
 *
 * @param dest Pointer to destination buffer.
 * @param src Pointer to source buffer.
 * @return Pointer to the destination string dest.
 */
char *__xstrcat(char *dest, const char *src)
{
	if (dest)
	{
		__xfind(dest); // As in __xsafesprintf()
		__xstpcpy(dest + strlen(dest), src);
	}

	return dest;
}

/**
 * @brief Tracked strncat replacement.
 *
 * Append at most n bytes from string src to string dest, returning a pointer
 * to dest. For tracked allocation, make sure that the destination buffer does
 * not overrun.
 *
 * @param dest Pointer to destination buffer.
 * @param src Pointer to source buffer.
 * @param n Maximum numbers of characters to copy.
 * @return Pointer to the destination string dest.
 */
char *__xstrncat(char *dest, const char *src, size_t n)
{
	if (dest)
	{
		__xfind(dest); // As in __xsafesprintf()

		char *end = dest + strlen(dest);
		size_t space = __xspace(end), size = strnlen(src, (n < space) ? n : space - 1);

		if (src[size])
		{
			size = utf8_cut(src, size);
		}

		memmove(end, src, size);
		end[size] = '\0';
	}

	return dest;
}

/**
 * @brief Tracked strccat.
 *
 * Append the character src to string dest, returning a pointer to dest. For
 * tracked allocation, make sure that the destination buffer does not overrun.
 *
 * @param dest Pointer to destination buffer.
 * @param src Source character.
 * @return Pointer to the end of destination string dest.
 */
char *__xstrccat(char *dest, const char src)
{
	return __xstrnccat(dest, src, SIZE_MAX);
}

/**
 * @brief Tracked strnccat.
 *
 * Append the character src to string dest and limit dest length to n, returning
 * a pointer to dest. For tracked allocation, make sure that the destination
 * buffer does not overrun.
 *
 * @param dest Pointer to destination buffer.
 * @param src Source character.
 * @param n Maximum length of dest.
 * @return Pointer to the end of destination string dest.
 */
char *__xstrnccat(char *dest, const char src, size_t n)
{
	size_t size = 0;

	if (!dest)
	{
		return NULL;
	}

	size = strlen(dest);

	if (size < n && __xspace(dest + size) >= 2)
	{
		dest[size++] = src;
		dest[size] = '\0';
	}

	return dest + size;
}

/**
 * @brief Tracked strcpy replacement.
 *
 * Copy the string src to dest, returning a pointer to dest. For tracked
 * allocation, make sure that the destination buffer does not overrun.
 *
 * @param dest Pointer to destination buffer.
 * @param src Pointer to source buffer.
 * @return Pointer to the destination string dest.
 */
char *__xstrcpy(char *dest, const char *src)
{
	__xstpcpy(dest, src);
	return dest;
}

/**
 * @brief Tracked strncpy replacement.
 *
 * Copy at most n bytes from string src to dest, returning a pointer to dest.
 * As strncpy(), it does not end the text if src has n bytes or more. But it
 * does not fill the rest of the n bytes with zeros, and never copies a part of
 * a character. src must be a text that ends with a zero.
 * For tracked allocation, make sure that the destination buffer does not
 * overrun.
 *
 * @param dest Pointer to destination buffer.
 * @param src Pointer to source buffer.
 * @param n Maximum numbers of characters to copy.
 * @return Pointer to the destination string dest.
 */
char *__xstrncpy(char *dest, const char *src, size_t n)
{
	size_t size = 0, space = 0;

	if (!src || !dest)
	{
		return NULL;
	}

	space = __xspace(dest);

	if (n > space)
	{
		// Cut, and keep the end of the text in the block
		n = space;
		size = strnlen(src, space - 1);
	}
	else
	{
		// The text can fill the block to its last byte: the blocks of output are full, without an end
		size = strnlen(src, n);
	}

	if (src[size])
	{
		size = utf8_cut(src, size);
	}

	memmove(dest, src, size);

	if (size < n)
	{
		dest[size] = '\0';
	}

	return dest;
}

/**
 * @brief Tracked memmove replacement.
 *
 * The __xmemmove() function copies n bytes from memory area src to memory area
 * dest. The memory areas may overlap: copying takes place as though the bytes
 * in src are first copied into a temporary array that does not overlap src or
 * dest, and the bytes are then copied from the temporary array to dest.
 *
 * @param dest Pointer to destination buffer.
 * @param src Pointer to source buffer.
 * @param n Number of bytes to copy.
 * @return Pointer to the destination buffer.
 */
void *__xmemmove(void *dest, const void *src, size_t n)
{
	void *ptr = NULL;

	if (dest)
	{
		MEMTRACK *mtrk = __xfind(dest);
		if (mtrk)
		{
			size_t size = ((char *)mtrk->magic) - (char *)dest;
			if (n < size)
			{
				size = n;
			}
			if (size > 0)
			{
				ptr = memmove(dest, src, size);
			}
		}
		else
		{
			ptr = memmove(dest, src, n);
		}
	}
	return ptr;
}

/**
 * @brief Tracked memset replacement.
 *
 * The __xmemset() function fills the first n bytes of the memory area pointed to by s
 * with the constant byte c. For tracked allocation, make sure that the buffer does not
 * overrun.
 *
 * @param s Pointer to the memory area to fill.
 * @param c Character to fill with.
 * @param n Size of the memory area to fill.
 * @return Pointer to the memory area.
 */
void *__xmemset(void *s, int c, size_t n)
{
	if (s)
	{
		MEMTRACK *mtrk = __xfind(s);
		if (mtrk)
		{
			size_t size = ((char *)mtrk->magic) - (char *)s;
			if (size < n)
			{
				n = size;
			}
		}
		if (n > 0)
		{
			memset(s, c, n);
		}
	}
	return (s);
}

/******************************************************************************
 * MUSH interfaces
 */

/**
 * @brief Function placeholder. Not used for now.
 *
 * @param player dbref of the player who did the command
 */
void list_bufstats(dbref player)
{
	list_rawmemory(player);
}

/**
 * @brief Function placeholder. Not used for now.
 *
 * @param player dbref of the player who did the command
 */
void list_buftrace(dbref player)
{
	list_rawmemory(player);
}

/** @brief What \@list raw_memory shows of a block. To show it can free blocks: their texts never change, they do */
typedef struct
{
	const char *file;	  /*!< Without its directory */
	const char *function; /*!< Function that asked for the block */
	const char *var;	  /*!< What the block is for */
	size_t size;		  /*!< Its size */
	int line;			  /*!< Line in the file */
} MEMLINE;

/**
 * @brief Helper function to sort the trace table.
 *
 * This function is used by list_rawmemory for sorting the trace table via qsort()
 *
 * @param p1       Pointer to the first MEMLINE struct to compare.
 * @param p2       Pointer to the second MEMLINE struct to compare.
 * @return int     Result of the comparison (see man qsort()).
 */
static int __xsorttrace(const void *p1, const void *p2)
{
	const MEMLINE *m1 = p1, *m2 = p2;
	int r = strncmp(m1->file, m2->file, 28);

	if (r == 0)
	{
		r = (m1->line > m2->line) - (m1->line < m2->line);
	}

	if (r == 0)
	{
		r = strncmp(m1->function, m2->function, 19);
	}

	return r ? r : strncmp(m1->var, m2->var, 20);
}

/**
 * @brief Show to the player a summary of all allocations.
 *
 * Called by \@list raw_memory. This is primary a debug function and
 * may cause lag on a very large game. Use with caution.
 *
 * @param player   Dbref of the player making the request.
 */

void list_rawmemory(dbref player)
{
	MEMTRACK *tptr = NULL;
	MEMLINE *t_array = NULL;
	size_t n_tags = 0, total = 0, c_tags = 0, c_total = 0, u_tags = 0;
	size_t i = 0, j = 0;
	char *s1 = NULL;

	notify(player, "File                           Line Function            Variable             Allocs    Bytes");
	notify(player, "---------------------------- ------ ------------------- -------------------- ------ --------");

	if (mushstate.raw_allocs != NULL)
	{
		for (tptr = mushstate.raw_allocs; tptr != NULL; tptr = tptr->next)
		{
			n_tags++;
			total += tptr->size;
		}

		if (n_tags > 1)
		{
			t_array = (MEMLINE *)calloc(n_tags, sizeof(MEMLINE));

			if (!t_array)
			{
				notify(player, "Not enough memory to sort this list.");
				return;
			}

			for (i = 0, tptr = mushstate.raw_allocs; tptr != NULL; i++, tptr = tptr->next)
			{
				t_array[i] = (MEMLINE){filename_only(tptr->file), tptr->function, tptr->var, tptr->size, tptr->line};
			}

			qsort(t_array, n_tags, sizeof(MEMLINE), __xsorttrace);

			for (i = 0; i < n_tags;)
			{
				u_tags++;
				c_tags = 0;
				c_total = 0;
				s1 = XNASPRINTF("%-28.28s %6d %-19.19s %-20.20s", t_array[i].file, t_array[i].line, t_array[i].function, t_array[i].var);

				// The same place in the code follows
				for (j = i; j < n_tags && !__xsorttrace(&t_array[i], &t_array[j]); j++)
				{
					c_tags++;
					c_total += t_array[j].size;
				}

				i = j;

				if (c_total < 1024)
				{
					raw_notify(player, "%-76.76s %6ld %8ld", s1, c_tags, c_total);
				}
				else if (c_total < 1048576)
				{
					raw_notify(player, "%-76.76s %6ld %7.2fK", s1, c_tags, (float)c_total / 1024.0);
				}
				else
				{
					raw_notify(player, "%-76.76s %6ld %7.2fM", s1, c_tags, (float)c_total / 1048576.0);
				}
				free(s1);
			}

			free(t_array);
		}
		else
		{
			u_tags = 1;
			s1 = XNASPRINTF("%s:%s", mushstate.raw_allocs->function, mushstate.raw_allocs->var);
			if (total < 1024)
			{
				raw_notify(player, "%-76.76s %6ld %8ld", s1, n_tags, total);
			}
			else if (total < 1048576)
			{
				raw_notify(player, "%-76.76s %6ld %7.2fK", s1, n_tags, (float)total / 1024.0);
			}
			else
			{
				raw_notify(player, "%-76.76s %6ld %7.2fM", s1, n_tags, (float)total / 1048576.0);
			}
			free(s1);
		}
	}

	notify(player, "--------------------------------------------------------------------------------------------");
	if (total < 1024)
	{
		raw_notify(player, "Total: %ld raw allocations in %ld unique tags, %ld bytes used.", n_tags, u_tags, total);
	}
	else if (total < 1048576)
	{
		raw_notify(player, "Total: %ld raw allocations in %ld unique tags, %0.2fK bytes used.", n_tags, u_tags, (float)total / 1024.0);
	}
	else
	{
		raw_notify(player, "Total: %ld raw allocations in %ld unique tags, %0.2fM bytes used.", n_tags, u_tags, (float)total / 1048576.0);
	}
}

/**
 * @brief Calculate the total size of all allocations.
 *
 * @return size_t  Memory usage.
 */
size_t total_rawmemory(void)
{
	MEMTRACK *tptr = NULL;
	size_t total_bytes = 0;

	for (tptr = mushstate.raw_allocs; tptr != NULL; tptr = tptr->next)
	{
		total_bytes += tptr->size;
	}

	return (total_bytes);
}

/**
 * Replacement for the safe_* functions.
 *
 */

/**
 * @brief Number of characters that can still be added to a buffer, without the end of the text.
 *
 * @param dest  Buffer
 * @param destp Where to write next in it
 * @param size  Size of the buffer
 */
static inline size_t __xroom(const char *dest, const char *destp, size_t size)
{
	size_t space = __xspace(dest), used = (size_t)(destp - dest);

	if (space != SIZE_MAX)
	{
		size = space - 1;
	}

	return (used < size) ? size - used : 0;
}

/**
 * @brief Copy a string with at most n character from src and update
 * the position pointer to the end of the destination buffer.
 *
 * @param dest Pointer to destination buffer.
 * @param destp Pointer tracking the desstination buffer.
 * @param src Pointer to the string to concatenate.
 * @param n Maximum number of characters to concatenate.
 * @param size Maximum size of dest buffer if untracked.
 * @return Number of characters that where not copied if the buffer
 *         (whichever is smaller) isn't big enough to hold the result.
 */
size_t __xsafestrncpy(char *dest, char **destp, const char *src, size_t n, size_t size)
{
	size_t len = 0, room = 0;

	if (src)
	{
		len = (n == SIZE_MAX) ? strlen(src) : strnlen(src, n);
	}

	if (len == 0 || !dest)
	{
		return len;
	}

	room = __xroom(dest, *destp, size);

	if (len <= room)
	{
		room = len;
	}
	else
	{
		room = utf8_cut(src, room);
	}

	if (room > 0)
	{
		memmove(*destp, src, room);
		*destp += room;
		**destp = '\0';
	}

	return len - room;
}

/**
 * @brief Copy char 'c' to dest and update the position pointer to the end of
 *        the destination buffer.
 *
 * @param c Char to copy
 * @param dest Pointer to destination buffer.
 * @param destp Pointer tracking the desstination buffer.
 * The bytes of a code come one by one. If the buffer is full before the last
 * one, the first ones are removed, and the others are refused.
 *
 * @param size Maximum size of the destination buffer.
 */
int __xsafestrcatchr(char *dest, char **destp, char c, size_t size)
{
	size_t room = dest ? __xroom(dest, *destp, size) : 0;

	/* Near the end of the buffer, a byte that continues a code needs the start of this code */
	if (room < 4 && ((unsigned char)c & 0xC0) == 0x80)
	{
		size_t unfinished = dest ? utf8_unfinished(dest, *destp) : 0;

		if (room == 0 && unfinished > 0)
		{
			*destp -= unfinished;
			**destp = '\0';
		}

		if (unfinished == 0)
		{
			return 1;
		}
	}

	if (room == 0)
	{
		return 1;
	}

	*(*destp)++ = c;
	**destp = '\0';
	return 0;
}

/**
 * @brief Concatenate two string with at most n character from src and update
 * the position pointer to the end of the destination buffer.
 *
 * @param dest Pointer to destination buffer.
 * @param destp Pointer tracking the desstination buffer.
 * @param src Pointer to the string to concatenate.
 * @param n Maximum number of characters to concatenate.
 * @param size Maximum size of dest buffer if untracked.
 * @return Number of characters that where not copied if the buffer
 *         (whichever is smaller) isn't big enough to hold the result.
 */
size_t __xsafestrncat(char *dest, char **destp, const char *src, size_t n, size_t size)
{
	return __xsafestrncpy(dest, destp, src, n, size);
}

/**
 * @brief Convert a long signed number into string.
 *
 * @param dest Pointer to destination buffer.
 * @param destp Pointer tracking the desstination buffer.
 * @param num Number to convert.
 * @param size Maximum size of the destination buffer.
 */
void __xsafeltos(char *dest, char **destp, long num, size_t size)
{
	char buff[32];

	snprintf(buff, sizeof(buff), "%ld", num);
	__xsafestrncpy(dest, destp, buff, sizeof(buff), size);
}

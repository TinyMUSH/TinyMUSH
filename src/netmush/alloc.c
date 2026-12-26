/**
 * @file alloc.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Tracked memory allocation, leak detection, and buffer safety helpers
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2025 TinyMUSH development team.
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
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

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
 * @brief Allocate aligned memory for MEMTRACK structure
 *
 * Uses C11 aligned_alloc if available, otherwise uses posix_memalign or malloc.
 * Ensures MEMTRACK structures are properly aligned for optimal cache performance.
 *
 * @param size Total size to allocate (including MEMTRACK header and magic)
 * @return void* Pointer to aligned memory, or NULL on failure
 */
static inline void *__xalloc_aligned(size_t size)
{
	void *ptr = NULL;

#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
	// C11 aligned_alloc requires size to be a multiple of alignment
	size_t aligned_size = ((size + MEMTRACK_ALIGNMENT - 1) / MEMTRACK_ALIGNMENT) * MEMTRACK_ALIGNMENT;
	ptr = aligned_alloc(MEMTRACK_ALIGNMENT, aligned_size);
#elif defined(_POSIX_C_SOURCE) && _POSIX_C_SOURCE >= 200112L
	// POSIX posix_memalign
	if (posix_memalign(&ptr, MEMTRACK_ALIGNMENT, size) != 0)
	{
		ptr = NULL;
	}
#else
	// Fallback to regular malloc - compiler will align MEMTRACK due to __attribute__((aligned(16)))
	ptr = malloc(size);
#endif

	return ptr;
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
 * than its children, and priorities look random. The list of mushstate.raw_allocs has the same blocks.
 */
static MEMTRACK *__xtree = NULL;

/** The tree is being changed: a signal handler cannot use it before __xtree_repair(). */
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
	__xtree_add(mtrk);
}

/** @brief Remove a block from the list and from the tree. */
static void __xuntrack(MEMTRACK *mtrk)
{
	MEMTRACK **link = &__xtree, *left = mtrk->left, *right = mtrk->right;

	__xtree_busy = 1;
	atomic_signal_fence(memory_order_seq_cst);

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

	for (MEMTRACK *mtrk = mushstate.raw_allocs; mtrk; prev = mtrk, mtrk = mtrk->next)
	{
		mtrk->prev = prev;
		__xtree_add(mtrk);
	}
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
	if (size > 0)
	{
		if (var)
		{
			MEMTRACK *mtrk = NULL;
			size_t total_size = size + sizeof(MEMTRACK) + sizeof(uint64_t);

			// Use aligned allocation for MEMTRACK structure
			mtrk = (MEMTRACK *)__xalloc_aligned(total_size);

			if (mtrk)
			{
				// Zero-initialize the allocated memory
				memset(mtrk, 0, total_size);

				mtrk->bptr = (void *)((char *)mtrk + sizeof(MEMTRACK));
				mtrk->size = size;
				mtrk->file = file;
				mtrk->line = line;
				mtrk->function = function;
				mtrk->var = var;
				mtrk->magic = (char *)mtrk->bptr + size;
				__xtrack(mtrk);
				__xmagic_set(mtrk);
				xlogalloc(LOG_MALLOC, "MEM", "TRACE", "%s[%d]%s:%s Alloc %ld bytes", mtrk->file, mtrk->line, mtrk->function, mtrk->var, mtrk->size);
				return mtrk->bptr;
			}
		}
		else
		{
			return calloc(size, sizeof(char));
		}
	}
	return NULL;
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
 * new sizes.  If the new size is larger than the old size, the added memory  will not be initialized.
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
	if (size > 0)
	{
		void *nptr = NULL;
		MEMTRACK *mtrk = NULL;

		if (var)
		{
			nptr = __xmalloc(size, file, line, function, var);
			if (ptr)
			{
				mtrk = __xfind(ptr);
				if (mtrk)
				{
					if (mtrk->size < size)
					{
						memmove(nptr, ptr, mtrk->size);
					}
					else
					{
						memmove(nptr, ptr, size);
					}
				}
				else
				{
					memmove(nptr, ptr, size);
				}
				__xfree(ptr);
			}
			ptr = nptr;
		}
		else
		{
			nptr = realloc(ptr, size);
			ptr = nptr;
		}
	}
	else
	{
		__xfree(ptr);
		ptr = NULL;
	}

	return ptr;
}

/**
 * @brief Search the tracking list for a pointer and return it's information.
 *
 * __xfind searches the tree of allocated blocks for the address pointed by ptr,
 * if this address is within the start and end of the allocaed block, it will return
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
	MEMTRACK *node = __xtree, *found = NULL;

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

	return (found && ((uintptr_t)ptr < (uintptr_t)found->magic)) ? found : NULL;
}

/**
 * @brief Check if a buffer wasn't overrun.
 *
 * @param ptr      Pointer to check.
 * @return int     1, if everything is allright. 0, if buffer overrun, 2 if the buffer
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
 * things more redeable.
 *
 * @param ptr Pointer to the allocation to be freed.
 * @return 1 if the buffer was tracked and it has been overrun, else 0.
 */
int __xfree(void *ptr)
{
	MEMTRACK *mtrk = __xfind(ptr);
	int overrun = 0;

	if (mtrk)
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
	int size = 0;
	char *str = NULL;
	va_list ap;

	va_start(ap, format);
	size = vsnprintf(str, size, format, ap);
	va_end(ap);

	if (size > 0)
	{
		size++;
		if (var)
		{
			str = (char *)__xmalloc(size, file, line, function, var);
		}
		else
		{
			str = (char *)calloc(size, sizeof(char));
		}

		if (str)
		{
			va_start(ap, format);
			size = vsnprintf(str, size, format, ap);
			va_end(ap);

			if (size < 0)
			{
				__xfree(str);
				str = NULL;
			}
		}
	}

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
	int size = 0;
	char *str = NULL;
	va_list ap;

	va_copy(ap, va);
	size = vsnprintf(str, size, format, ap);
	va_end(ap);

	if (size > 0)
	{
		size++;
		if (var)
		{
			str = (char *)__xmalloc(size, file, line, function, var);
		}
		else
		{
			str = (char *)calloc(size, sizeof(char));
		}

		if (str)
		{
			va_copy(ap, va);
			size = vsnprintf(str, size, format, ap);
			va_end(ap);

			if (size < 0)
			{
				__xfree(str);
				str = NULL;
			}
		}
	}

	return str;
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
	int size = 0;

	if (str)
	{
		va_list vp;
		va_copy(vp, ap);
		size = vsnprintf(str, size, format, vp);
		va_end(vp);

		if (size > 0)
		{
			size++;
			va_copy(vp, ap);
			MEMTRACK *mtrk = __xfind(str);
			if (mtrk)
			{
				/* Return what is written, not what the text needs: callers move their pointer by this length */
				ptrdiff_t space = (char *)mtrk->magic - str;

				if (space <= 0)
				{
					size = 0;
				}
				else
				{
					if (size > space)
					{
						size = (int)space;
					}

					vsnprintf(str, size, format, vp);
					size--;
				}
			}
			else
			{
				size = vsprintf(str, format, vp);
			}

			va_end(vp);
		}
	}

	return size;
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
		va_list vp;

		va_copy(vp, ap);
		MEMTRACK *mtrk = __xfind(str);
		if (mtrk)
		{
			if ((str + size) < ((char *)mtrk->magic))
			{
				size = vsnprintf(str, size, format, vp);
			}
			else
			{
				size = vsnprintf(str, (size_t)(((char *)mtrk->magic) - str), format, vp);
			}
		}
		else
		{
			size = vsnprintf(str, size, format, vp);
		}

		va_end(vp);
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
	char *r = NULL;

	if (s)
	{
		size_t l = strlen(s);
		r = (char *)__xmalloc(l + 1, file, line, function, var);
		if (r)
		{
			strncpy(r, s, l);
			r[l] = '\0'; // Ensure null termination
		}
	}

	return (r);
}

/**
 * @brief Tracked version of strndup
 *
 * The __xstrdup() function returns a pointer to a new string which is a duplicate of the
 * string s. Memory for the new string is tracked, and must be freed with __xfree().
 *
 * Do not call this directly, use the wrapper macro XSTRDUP(const char *str, size_t size, const char *var)
 * that will fill most of the banks for you.
 *
 * @param s        String to duplicate.
 * @param n        Number of bytes to replicates.
 * @param file     Filename where the allocation is done.
 * @param line     Line number where the allocation is done.
 * @param function Function where the allocation is done.
 * @param var      Name of the variable that will receive the pointer (not the variable itself).
 * @return char*   Pointer to the new string buffer.
 */
char *__xstrndup(const char *s, size_t n, const char *file, int line, const char *function, const char *var)
{
	char *r = NULL;

	if (s)
	{
		r = (char *)__xmalloc(n + 1, file, line, function, var);
		strncpy(r, s, n);
		*(r + n) = 0x00;
	}

	return (r);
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
char *__xstpcpy(char *dest, const char *src)
{
	char *ptr = NULL;

	if (dest)
	{
		size_t size = strlen(src);
		MEMTRACK *mtrk = __xfind(dest);

		if (mtrk)
		{
			if (dest + size < ((char *)mtrk->magic))
			{
				ptr = stpcpy(dest, src);
			}
			else
			{
				ptr = strncpy(dest, src, ((char *)mtrk->magic) - dest) + size;
			}
		}
		else
		{
			ptr = stpcpy(dest, src);
		}
	}
	return ptr;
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
	char *ptr = NULL;

	if (dest)
	{
		MEMTRACK *mtrk = __xfind(dest);
		if (mtrk)
		{
			size_t size = ((char *)mtrk->magic) - (dest + strlen(dest));
			if (size > 0)
			{
				ptr = strncat(dest, src, size);
			}
		}
		else
		{
			ptr = strcat(dest, src);
		}
	}
	return ptr;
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
	char *ptr = NULL;

	if (dest)
	{
		MEMTRACK *mtrk = __xfind(dest);
		if (mtrk)
		{
			size_t size = ((char *)mtrk->magic) - (dest + strlen(dest));
			if (size > n)
			{
				size = n;
			}
			if (size > 0)
			{
				ptr = strncat(dest, src, size);
			}
		}
		else
		{
			ptr = strncat(dest, src, n);
		}
	}
	return ptr;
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
	char *ptr = NULL;

	if (dest)
	{
		MEMTRACK *mtrk = __xfind(dest);
		ptr = dest + strlen(dest);
		if (mtrk)
		{
			size_t size = ((char *)mtrk->magic) - (dest + strlen(dest));
			if (size < 2)
			{
				return ptr;
			}
		}
		*(ptr++) = src;
		*(ptr) = 0x0;
	}
	return ptr;
}

/**
 * @brief Tracked strnccat.
 *
 * Append the character src to string dest and limit dest lengt to n, returning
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
	char *ptr = NULL;

	if (dest)
	{
		MEMTRACK *mtrk = __xfind(dest);
		ptr = dest + strlen(dest);
		if (mtrk)
		{
			size_t size = ((char *)mtrk->magic) - (dest + strlen(dest));
			if (size < 2)
			{
				return ptr;
			}
		}
		if (strlen(dest) + 1 <= n)
		{
			*(ptr++) = src;
			*(ptr) = 0x0;
		}
	}
	return ptr;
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
	char *ptr = NULL;

	if (dest)
	{
		MEMTRACK *mtrk = __xfind(dest);
		if (mtrk)
		{
			size_t size = ((char *)mtrk->magic) - dest;
			if (size > 0)
			{
				ptr = strncpy(dest, src, size);
			}
		}
		else
		{
			ptr = strcpy(dest, src);
		}
	}
	return ptr;
}

/**
 * @brief Tracked strncpy replacement.
 *
 * Copy at most n bytes from string src to dest, returning a pointer to dest.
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
	char *ptr = NULL;

	if (src)
	{
		if (dest)
		{
			MEMTRACK *mtrk = __xfind(dest);
			if (mtrk)
			{
				size_t size = ((char *)mtrk->magic) - dest;
				if (n < size)
				{
					size = n;
				}
				if (size > 0)
				{
					ptr = strncpy(dest, src, size);
				}
			}
			else
			{
				ptr = strncpy(dest, src, n);
			}
		}
	}

	return ptr;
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
 * @brief Tracked mempcpy replacement.
 *
 * The __xmempcpy() function is nearly identical to the memcpy(3) function. It
 * copies n bytes from the object beginning at src into the object pointed to
 * by dest. But instead of returning the value of dest it returns a pointer to
 * the byte following the last written byte. The memory areas may overlap:
 * copying takes place as though the bytes in src are first copied into a
 * temporary array that does not overlap src or dest, and the bytes are then
 * copied from the temporary array to dest.
 *
 * @param dest Pointer to destination buffer.
 * @param src Pointer to source buffer.
 * @param n Number of bytes to copy.
 * @return Pointer to the byte following the last written byte.
 */
void *__xmempcpy(void *dest, const void *src, size_t n)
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
				ptr = (void *)((char *)memmove(dest, src, size) + size);
			}
		}
		else
		{
			ptr = (void *)((char *)memmove(dest, src, n) + n);
		}
	}
	return ptr;
}

/**
 * @brief Tracked memccpy replacement.
 *
 * The memccpy() function copies no more than n bytes from memory area src to
 * memory area dest, stopping when the character c is found. The memory areas
 * may overlap: copying takes place as though the bytes in src are first copied
 * into a temporary array that does not overlap src or dest, and the bytes are
 * then copied from the temporary array to dest.
 *
 * @param dest Pointer to destination buffer.
 * @param src Pointer to source buffer.
 * @param c Character to stop copying at.
 * @param n Number of bytes to copy.
 * @return Pointer to the destination buffer.
 */
void *__xmemccpy(void *dest, const void *src, int c, size_t n)
{
	void *ptr = NULL;

	if (dest)
	{
		MEMTRACK *mtrk = __xfind(dest);
		if (mtrk)
		{
			void *ptr1 = __xmalloc(n, __FILE__, __LINE__, __func__, "ptr1");
			size_t size = ((char *)mtrk->magic) - (char *)dest;
			memmove(ptr1, src, n);
			if (n < size)
			{
				size = n;
			}
			if (size > 0)
			{
				ptr = memccpy(dest, ptr1, c, size);
			}
			__xfree(ptr1);
		}
		else
		{
			void *ptr1 = __xmalloc(n, __FILE__, __LINE__, __func__, "ptr1");
			memmove(ptr1, src, n);
			ptr = memccpy(dest, ptr1, c, n);
			__xfree(ptr1);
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

/**
 * @brief Helper function to sort the trace table.
 *
 * This function is used by list_rawmemory for sorting the trace table via qsort()
 *
 * @param p1       Pointer to the first MEMTRACK struct to compare.
 * @param p2       Pointer to the second MEMTRACK struct to compare.
 * @return int     Result of the comparison (see man qsort()).
 */
int __xsorttrace(const void *p1, const void *p2)
{
	char *s1 = NULL, *s2 = NULL;
	int r = 0;

	s1 = XNASPRINTF("%-15.15s %6d %-19.19s %-20.20s", filename_only((*(MEMTRACK **)p1)->file), (*(MEMTRACK **)p1)->line, (*(MEMTRACK **)p1)->function, (*(MEMTRACK **)p1)->var);
	s2 = XNASPRINTF("%-15.15s %6d %-19.19s %-20.20s", filename_only((*(MEMTRACK **)p2)->file), (*(MEMTRACK **)p2)->line, (*(MEMTRACK **)p2)->function, (*(MEMTRACK **)p2)->var);

	r = strcmp(s1, s2);

	free(s2);
	free(s1);

	return (r);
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
	MEMTRACK *tptr = NULL, **t_array = NULL;
	size_t n_tags = 0, total = 0, c_tags = 0, c_total = 0, u_tags = 0;
	size_t i = 0, j = 0;
	char *s1 = NULL, *s2 = NULL;

	notify(player, "File              Line Function            Variable             Allocs    Bytes");
	notify(player, "--------------- ------ ------------------- -------------------- ------ --------");

	if (mushstate.raw_allocs != NULL)
	{
		for (tptr = mushstate.raw_allocs; tptr != NULL; tptr = tptr->next)
		{
			n_tags++;
			total += tptr->size;
		}

		if (n_tags > 1)
		{
			t_array = (MEMTRACK **)calloc(total, sizeof(MEMTRACK *));

			for (i = 0, tptr = mushstate.raw_allocs; tptr != NULL; i++, tptr = tptr->next)
			{
				t_array[i] = tptr;
			}

			qsort((void *)t_array, n_tags, sizeof(MEMTRACK *), (int (*)(const void *, const void *))__xsorttrace);

			for (i = 0; i < n_tags;)
			{
				u_tags++;

				s1 = XNASPRINTF("%-15.15s %6d %-19.19s %-20.20s", filename_only(t_array[i]->file), t_array[i]->line, t_array[i]->function, t_array[i]->var);
				if (t_array[i + 1] != NULL)
				{
					s2 = XNASPRINTF("%-15.15s %6d %-19.19s %-20.20s", filename_only(t_array[i + 1]->file), t_array[i + 1]->line, t_array[i + 1]->function, t_array[i + 1]->var);
				}
				else
				{
					s2 = NULL;
				}

				if ((i < n_tags - 1) && !strcmp(s1, s2))
				{
					free(s2);
					c_tags = 2;
					c_total = t_array[i]->size + t_array[i + 1]->size;

					for (j = i + 2; (j < n_tags); j++)
					{

						s2 = XNASPRINTF("%-15.15s %6d %-19.19s %-20.20s", filename_only(t_array[j]->file), t_array[j]->line, t_array[j]->function, t_array[j]->var);

						if (strcmp(s1, s2))
						{
							free(s2);
							break;
						}
						free(s2);

						c_tags++;
						c_total += t_array[j]->size;
					}

					i = j;
				}
				else
				{
					free(s2);
					c_tags = 1;
					c_total = t_array[i]->size;
					i++;
				}

				if (c_total < 1024)
				{
					raw_notify(player, "%-63.63s %6ld %8ld", s1, c_tags, c_total);
				}
				else if (c_total < 1048576)
				{
					raw_notify(player, "%-63.63s %6ld %7.2fK", s1, c_tags, (float)c_total / 1024.0);
				}
				else
				{
					raw_notify(player, "%-63.63s %6ld %7.2fM", s1, c_tags, (float)c_total / 1048576.0);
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
				raw_notify(player, "%-63.63s %6ld %8ld", s1, n_tags, total);
			}
			else if (total < 1048576)
			{
				raw_notify(player, "%-63.63s %6ld %7.2fK", s1, n_tags, (float)total / 1024.0);
			}
			else
			{
				raw_notify(player, "%-63.63s %6ld %7.2fM", s1, n_tags, (float)total / 1048576.0);
			}
			free(s1);
		}
	}

	notify(player, "-------------------------------------------------------------------------------");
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
	if (src)
	{
		if (dest)
		{
			if (__xfind(dest))
			{
				size = n < XCALSIZE(XGETSIZE(dest), dest, destp) ? n : XCALSIZE(XGETSIZE(dest), dest, destp);
			}
			else
			{
				/* For untracked (stack) buffers, compute available space from provided size
				 * and current write position, then clamp to requested length. */
				size = n < XCALSIZE(size, dest, destp) ? n : XCALSIZE(size, dest, destp);
			}

			if (size > 0)
			{
				**destp = 0;
				strncpy(*destp, src, size);
				*destp += size;
				**destp = 0;
			}
		}
		return ((int64_t)(strlen(src) - size)) > 0 ? ((int64_t)(strlen(src) - size)) : 0;
	}
	return 0;
}

/**
 * @brief Copy char 'c' to dest and update the position pointer to the end of
 *        the destination buffer.
 *
 * @param c Char to copy
 * @param dest Pointer to destination buffer.
 * @param destp Pointer tracking the desstination buffer.
 * @param size Maximum size of the destination buffer.
 */
int __xsafestrcatchr(char *dest, char **destp, char c, size_t size)
{
	if (dest)
	{
		if (__xfind(dest))
		{
			size = XCALSIZE(XGETSIZE(dest), dest, destp);
		}
		else
		{
			size = XCALSIZE(size, dest, destp);
		}
		if (size > 0)
		{
			char *tp = *destp;
			*tp++ = c;
			*tp = 0;
			*destp = tp;
			return 0;
		}
	}
	return 1;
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
	if (src)
	{
		if (dest)
		{
			if (__xfind(dest))
			{
				size = n < XCALSIZE(XGETSIZE(dest), dest, destp) ? n : XCALSIZE(XGETSIZE(dest), dest, destp);
			}
			else
			{
				/* For untracked (stack) buffers, compute available space from provided size
				 * and current write position, then clamp to requested length. */
				size = n < XCALSIZE(size, dest, destp) ? n : XCALSIZE(size, dest, destp);
			}

			if (size > 0)
			{
				**destp = 0;
				strncat(*destp, src, size);
				*destp += size;
				**destp = 0;
			}
		}
		return ((int64_t)(strlen(src) - size)) > 0 ? ((int64_t)(strlen(src) - size)) : 0;
	}
	return 0;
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
	char *buff = XLTOS(num);

	__xsafestrncat(dest, destp, buff, strlen(buff), size);
	__xfree(buff);
}

/**
 * @brief Return a string with 'count' number of 'ch' characters.
 *
 * It is the responsibility of the caller to free the resulting buffer.
 *
 * @param size Size of the string to build.
 * @param c Character to fill the string with.
 * @return Pointer to the build string.
 */
char *__xrepeatchar(size_t size, char c)
{
	void *ptr = (char *)XMALLOC(size + 1, "ptr");

	if (ptr)
	{
		return (char *)__xmemset(ptr, c, size);
	}

	return NULL;
}

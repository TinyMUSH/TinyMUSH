/**
 * @file net_io.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Input/output processing and buffering for client connections
 * @ingroup net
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

#include <errno.h>
#include <string.h>
#include <unistd.h>

/**
 * @brief Static debug labels
 *
 */
static const char *DBG_PROCESS_OUTPUT = "< bsd_io_output_process >";

/**
 * @brief Process and send pending output data to a client socket
 *
 * Attempts to write all buffered output data to the client's socket in blocking mode,
 * handling partial writes, memory cleanup, and error conditions. This function is
 * responsible for flushing the output queue of a connection descriptor, ensuring
 * that text messages, prompts, and other data are delivered to the client.
 *
 * @param d Pointer to the DESC structure representing the client connection.
 *          Must not be NULL and should have a valid socket descriptor.
 *
 * @return int Status code indicating the result of the output processing.
 *         - Returns 1 if all data was successfully written or if the socket would block
 *         - Returns 0 if a fatal error occurred (connection should be closed)
 *
 * @note This function modifies the descriptor's output queue: removes completed blocks,
 *       updates counters, and frees memory for sent data
 * @note Blocking behavior: Uses blocking write() calls; returns 1 on EWOULDBLOCK to
 *       allow the event loop to retry later
 * @note Memory management: Frees TBLOCK structures and their data buffers after successful writes
 * @note Queue management: Maintains output_head/output_tail pointers, updates output_size counter
 * @note Error handling: Distinguishes between temporary (EWOULDBLOCK) and fatal errors
 * @note Thread safety: Safe to call from main thread only (accesses socket and descriptor)
 * @note Performance: Processes output in chunks to minimize system calls and memory usage
 *
 * Output processing flow:
 * 1. Save current debug context and set function-specific debug string
 * 2. Iterate through the output block queue (d->output_head)
 * 3. For each block, write remaining data to socket in a loop
 * 4. Handle partial writes by updating block pointers and counters
 * 5. When block is fully written, free it and move to next block
 * 6. Update queue pointers when head block is exhausted
 * 7. Restore debug context and return success status
 *
 * Error conditions:
 * - write() returns -1 with errno != EWOULDBLOCK: Fatal error, return 0
 * - write() returns -1 with errno == EWOULDBLOCK: Temporary block, return 1 (retry later)
 * - All data written successfully: Return 1
 */
int bsd_io_output_process(DESC *d)
{
	TBLOCK *tb = NULL, *save = NULL;
	int cnt = 0;
	char *cmdsave = NULL;

	/* Save debug context for error reporting */
	cmdsave = mushstate.debug_cmd;
	mushstate.debug_cmd = (char *)DBG_PROCESS_OUTPUT;

	/* Process each output block in the queue */
	tb = d->output_head;
	while (tb != NULL)
	{
		/* Write remaining data in current block */
		while (tb->hdr.nchars > 0)
		{
			cnt = write(d->descriptor, tb->hdr.start, tb->hdr.nchars);

			if (cnt < 0)
			{
				/* Restore debug context on error */
				mushstate.debug_cmd = cmdsave;

				/* Check if this is a temporary blocking condition */
				if (errno == EWOULDBLOCK)
				{
					/* Socket would block, retry later */
					return 1;
				}

				/* Fatal error, connection should be closed */
				return 0;
			}

			/* Update counters and pointers for partial write */
			d->output_size -= cnt;
			tb->hdr.nchars -= cnt;
			tb->hdr.start += cnt;
		}

		/* Block fully written, free it and move to next */
		save = tb;
		tb = tb->hdr.nxt;
		XFREE(save->data);
		XFREE(save);
		d->output_head = tb;

		/* Clear tail pointer if queue becomes empty */
		if (tb == NULL)
		{
			d->output_tail = NULL;
		}
	}

	/* Restore debug context and return success */
	mushstate.debug_cmd = cmdsave;
	return 1;
}

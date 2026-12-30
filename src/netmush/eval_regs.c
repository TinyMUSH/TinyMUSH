/**
 * @file eval_regs.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Global register save/restore for the expression evaluator
 * @ingroup eval
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 * Nested function calls inside the evaluator need to preserve the caller's
 * q-register (%q0-%qZ) and named x-register (%q\<name>) state so that
 * functions marked FN_PRES or FN_NOREGS do not corrupt the outer context.
 *
 * Public API:
 *  - save_global_regs()    – snapshot the current register state
 *  - restore_global_regs() – restore a previously snapshotted state
 *
 *  - free_gdata()          – free a set of registers
 */

#include "config.h"

#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"

#include <string.h>

/**
 * @brief Free a GDATA structure and all its allocated contents.
 *
 * Helper function to avoid code duplication in save_global_regs() and
 * restore_global_regs(). Frees all q-registers, x-registers, their arrays,
 * and the GDATA structure itself. Safe to call with NULL.
 *
 * @param gdata  Pointer to GDATA to free (can be NULL)
 */
void free_gdata(GDATA *gdata)
{
	if (!gdata)
	{
		return;
	}

	/* Free q-register contents */
	for (int z = 0; z < gdata->q_alloc; z++)
	{
		if (gdata->q_regs[z])
		{
			XFREE(gdata->q_regs[z]);
		}
	}

	/* Free x-register contents */
	for (int z = 0; z < gdata->xr_alloc; z++)
	{
		if (gdata->x_names[z])
		{
			XFREE(gdata->x_names[z]);
		}
		if (gdata->x_regs[z])
		{
			XFREE(gdata->x_regs[z]);
		}
	}

	/* Free arrays */
	if (gdata->q_regs)
	{
		XFREE(gdata->q_regs);
	}
	if (gdata->q_lens)
	{
		XFREE(gdata->q_lens);
	}
	if (gdata->x_names)
	{
		XFREE(gdata->x_names);
	}
	if (gdata->x_regs)
	{
		XFREE(gdata->x_regs);
	}
	if (gdata->x_lens)
	{
		XFREE(gdata->x_lens);
	}

	XFREE(gdata);
}

/**
 * @brief Copy a set of registers. The empty registers are left out.
 *
 * @param from     Set to copy, or NULL
 * @param funcname Caller tag used for allocation tracking
 * @return Copy to free with free_gdata(), or NULL when there is no register
 */
GDATA *copy_gdata(const GDATA *from, const char *funcname)
{
	if (!from || (!from->q_alloc && !from->xr_alloc))
	{
		return NULL;
	}

	GDATA *copy = (GDATA *)XCALLOC(1, sizeof(GDATA), funcname);

	copy->q_alloc = from->q_alloc;
	copy->xr_alloc = from->xr_alloc;
	copy->dirty = from->dirty;

	if (from->q_alloc)
	{
		copy->q_regs = XCALLOC(from->q_alloc, sizeof(char *), "q_regs");
		copy->q_lens = XCALLOC(from->q_alloc, sizeof(int), "q_lens");
	}

	for (int z = 0; z < from->q_alloc; z++)
	{
		if (from->q_regs[z] && *from->q_regs[z])
		{
			copy->q_regs[z] = XTEXT(LBUF_SIZE, funcname);
			XMEMCPY(copy->q_regs[z], from->q_regs[z], from->q_lens[z] + 1);
			copy->q_lens[z] = from->q_lens[z];
		}
	}

	if (from->xr_alloc)
	{
		copy->x_names = XCALLOC(from->xr_alloc, sizeof(char *), "x_names");
		copy->x_regs = XCALLOC(from->xr_alloc, sizeof(char *), "x_regs");
		copy->x_lens = XCALLOC(from->xr_alloc, sizeof(int), "x_lens");
	}

	for (int z = 0; z < from->xr_alloc; z++)
	{
		if (from->x_names[z] && *from->x_names[z] && (strlen(from->x_names[z]) < SBUF_SIZE) && from->x_regs[z] && *from->x_regs[z])
		{
			copy->x_names[z] = XMALLOC(SBUF_SIZE, "glob.x_name");
			XSTRCPY(copy->x_names[z], from->x_names[z]);
			copy->x_regs[z] = XTEXT(LBUF_SIZE, "glob.x_reg");
			XMEMCPY(copy->x_regs[z], from->x_regs[z], from->x_lens[z] + 1);
			copy->x_lens[z] = from->x_lens[z];
		}
	}

	return copy;
}

/**
 * @brief Copy the global registers, before an evaluation that may change them.
 *
 * @param funcname Caller tag used for allocation tracking
 * @return Copy to give to restore_global_regs(), or NULL when there is no register
 */
GDATA *save_global_regs(const char *funcname)
{
	return copy_gdata(mushstate.rdata, funcname);
}

/**
 * @brief Put the global registers back as they were.
 *
 * @param funcname Caller tag, not used
 * @param preserve Copy returned by save_global_regs(). It must not be used afterwards
 */
void restore_global_regs(const char *funcname __attribute__((unused)), GDATA *preserve)
{
	if (mushstate.rdata && preserve && (mushstate.rdata->dirty == preserve->dirty))
	{
		/* No change since the copy */
		free_gdata(preserve);
		return;
	}

	free_gdata(mushstate.rdata);
	mushstate.rdata = preserve;
}

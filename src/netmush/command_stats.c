/**
 * @file command_stats.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief @list for the server itself: hash tables, help files, process, memory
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

#include <dlfcn.h>
#include <libgen.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/time.h>
#include <unistd.h>

/**
 * @brief Display one-line statistics for a hash table.
 *
 * Retrieves a formatted, heap-allocated summary from `hashinfo(tab_name, htab)`,
 * sends it to the viewer, and frees the buffer afterward. If `hashinfo()`
 * returns `NULL`, emits a simple fallback line indicating that statistics are
 * unavailable.
 *
 * @param player   Database reference of the viewer
 * @param tab_name Label used by `hashinfo()` to identify the table in output
 * @param htab     Pointer to the hash table to summarize
 */
void list_hashstat(dbref player, const char *tab_name, HASHTAB *htab)
{
	/* Get a formatted summary line; ownership of the returned buffer is ours. */
	char *buff = XASPRINTF("hashinfo", "%-15s%8d%8d%8d%8d%8d%8d%8d%8d", tab_name, htab->hashsize, htab->entries, htab->deletes, htab->nulls, htab->scans, htab->hits, htab->checks, htab->max_scan);

	if (!buff)
	{
		/* Defensive fallback: avoid NULL dereference and still inform the user. */
		raw_notify(player, "%-15.15s %s", (tab_name ? tab_name : "(unknown)"), "No stats available");
		return;
	}

	/* Send the summary; raw_notify() appends CRLF automatically. */
	raw_notify(player, "%s", buff);

	/* Free the heap buffer provided by hashinfo(). */
	XFREE(buff);
}

/**
 * @brief Display statistics for all core and module-provided hash tables.
 *
 * Outputs a formatted table showing performance metrics (size, entries, deletes,
 * nulls, scans, hits, checks, max_scan) for all compiled-in hash tables managed
 * by `mushstate`, followed by any hash/nhash tables exported by loaded modules via
 * the `mod_<name>_hashtable` and `mod_<name>_nhashtable` symbols.
 *
 * The output is bracketed by a header and footer for readability.
 *
 * @param player Database reference of the viewer
 */
void list_hashstats(dbref player)
{
	MODULE *mp = NULL;
	MODHASHES *m_htab = NULL, *hp = NULL;
	MODHASHES *m_ntab = NULL, *np = NULL;
	char *s = NULL;

	/* Output header with column labels. */
	notify(player, "Hash Stats         Size Entries Deleted   Empty Lookups    Hits  Checks Longest");
	notify(player, "--------------- ------- ------- ------- ------- ------- ------- ------- -------");

	/* Display statistics for all core hash tables. */
	list_hashstat(player, "Commands", &mushstate.command_htab);
	list_hashstat(player, "Logged-out Cmds", &mushstate.logout_cmd_htab);
	list_hashstat(player, "Functions", &mushstate.func_htab);
	list_hashstat(player, "User Functions", &mushstate.ufunc_htab);
	list_hashstat(player, "Flags", &mushstate.flags_htab);
	list_hashstat(player, "Powers", &mushstate.powers_htab);
	list_hashstat(player, "Attr names", &mushstate.attr_name_htab);
	list_hashstat(player, "Vattr names", &mushstate.vattr_name_htab);
	list_hashstat(player, "Player Names", &mushstate.player_htab);
	list_hashstat(player, "References", &mushstate.nref_htab);
	list_hashstat(player, "Net Descriptors", &mushstate.desc_htab);
	list_hashstat(player, "Queue Entries", &mushstate.qpid_htab);
	list_hashstat(player, "Forwardlists", &mushstate.fwdlist_htab);
	list_hashstat(player, "Propdirs", &mushstate.propdir_htab);
	list_hashstat(player, "Redirections", &mushstate.redir_htab);
	list_hashstat(player, "Overlaid $-cmds", &mushstate.parent_htab);
	list_hashstat(player, "Object Stacks", &mushstate.objstack_htab);
	list_hashstat(player, "Object Grids", &mushstate.objgrid_htab);
	list_hashstat(player, "Variables", &mushstate.vars_htab);
	list_hashstat(player, "Structure Defs", &mushstate.structs_htab);
	list_hashstat(player, "Component Defs", &mushstate.cdefs_htab);
	list_hashstat(player, "Instances", &mushstate.instance_htab);
	list_hashstat(player, "Instance Data", &mushstate.instdata_htab);
	list_hashstat(player, "Module APIs", &mushstate.api_func_htab);

	/*
	 * Iterate through loaded modules and look up their exported hash table
	 * arrays via dynamic symbol resolution (dlsym). Each module may provide
	 * up to two symbol exports: "mod_<name>_hashtable" and "mod_<name>_nhashtable".
	 * These are arrays of MODHASHES structs terminated by a null entry.
	 */
	for (mp = mushstate.modules_list; mp != NULL; mp = mp->next)
	{
		/*
		 * Look up regular hash tables exported by this module.
		 * The symbol name is dynamically constructed as "mod_<name>_hashtable".
		 */
		s = XASPRINTF("s", "mod_%s_%s", mp->modname, "hashtable");
		m_htab = (MODHASHES *)dlsym(mp->handle, s);
		XFREE(s);

		if (m_htab)
		{
			/* Iterate through the MODHASHES array until the null terminator. */
			for (hp = m_htab; hp->htab != NULL; hp++)
			{
				list_hashstat(player, hp->tabname, hp->htab);
			}
		}

		/*
		 * Look up nhash (numeric hash) tables exported by this module.
		 * The symbol name is dynamically constructed as "mod_<name>_nhashtable".
		 */
		s = XASPRINTF("s", "mod_%s_%s", mp->modname, "nhashtable");
		m_ntab = (MODHASHES *)dlsym(mp->handle, s);
		XFREE(s);

		if (m_ntab)
		{
			/* Iterate through the MODHASHES array until the null terminator. */
			for (np = m_ntab; np->tabname != NULL; np++)
			{
				list_hashstat(player, np->tabname, np->htab);
			}
		}
	}

	/* Output footer separator. */
	notify(player, "-------------------------------------------------------------------------------");
}

/**
 * @brief List hash statistics for all loaded helpfiles.
 *
 * Produces a compact table with one row per helpfile, reporting the same
 * metrics as other hash-stat listings: size, entries, deletes, empty buckets,
 * scans/lookups, hits, checks, and longest probe chain. This helps admins
 * understand help index performance and load characteristics.
 *
 * The output uses `raw_notify()` for consistent CRLF line endings and includes
 * a header and footer. If no helpfiles are loaded, a short notice is emitted.
 *
 * @param player Database reference of the viewer
 */
void list_textfiles(dbref player)
{
	/* Early exit when the build has no helpfiles configured/loaded. */
	if (mushstate.helpfiles <= 0 || !mushstate.hfiletab || !mushstate.hfile_hashes)
	{
		raw_notify(player, "No help files are loaded.");
		return;
	}

	/* Column headers aligned to match other hash statistics listings. */
	raw_notify(player, "%-15s %7s %7s %7s %7s %7s %7s %7s %7s",
			   "Help File", "Size", "Entries", "Deleted", "Empty",
			   "Lookups", "Hits", "Checks", "Longest");
	raw_notify(player, "--------------- ------- ------- ------- ------- ------- ------- ------- -------");

	/* Walk each loaded helpfile and report its hash table stats in one line. */
	for (int i = 0; i < mushstate.helpfiles; i++)
	{
		/* Resolve a human-friendly filename. We duplicate before basename()
		 * because some implementations may modify the input buffer. */
		const char *path = mushstate.hfiletab[i];
		const char *name = "(unknown)";
		char *dup = NULL;

		if (path && *path)
		{
			dup = XSTRDUP(path, "helpfile_basename");
			char *base = basename(dup);
			name = base ? base : path;
		}

		const HASHTAB *stats = &mushstate.hfile_hashes[i];
		raw_notify(player, "%-15.15s %7d %7d %7d %7d %7d %7d %7d %7d",
				   name,
				   stats->hashsize,
				   stats->entries,
				   stats->deletes,
				   stats->nulls,
				   stats->scans,
				   stats->hits,
				   stats->checks,
				   stats->max_scan);

		/* name may point inside dup */
		if (dup)
		{
			XFREE(dup);
		}
	}

	/* Footer separator for readability. */
	raw_notify(player, "-------------------------------------------------------------------------------");
}

/**
 * @brief Report local resource usage of the running MUSH process.
 *
 * Prints a concise snapshot of process-level metrics obtained via
 * `getrusage(RUSAGE_SELF)` and related system queries. The report includes
 * CPU time, memory usage, page faults, disk and IPC counters, context switches,
 * and the current limit on open file descriptors.
 *
 * Notes on portability and units:
 * - Most `struct rusage` fields are of type `long`; we cast and format them
 *   with width-stable specifiers to avoid UB from mismatched printf formats.
 * - `ru_maxrss` is in bytes on macOS, and in kilobytes on Linux and the BSDs.
 *   We display both the raw value and the size in bytes.
 *
 * @param player Database reference of the viewer
 */
void list_process(dbref player)
{
	struct rusage usage;
	int rstat = getrusage(RUSAGE_SELF, &usage);

	/* Gather basic process/environment details. */
	const long pid = (long)getpid();
	const long psize = (long)getpagesize();
	const long maxfds = (long)getdtablesize();

	/* If getrusage fails, zero out the metrics to keep output predictable. */
	if (rstat != 0)
	{
		memset(&usage, 0, sizeof(usage));
	}

	/* Display identifiers and basic system parameters. */
	raw_notify(player, "      Process ID: %10ld        %10ld bytes per page", pid, psize);

	/* CPU time used in seconds (user and system). */
	raw_notify(player, "       Time used: %10ld user   %10ld sys",
			   (long)usage.ru_utime.tv_sec, (long)usage.ru_stime.tv_sec);

	/* Integral memory usage counters (platform-dependent semantics). */
	raw_notify(player, " Integral memory: %10ld shared %10ld private %10ld stack",
			   (long)usage.ru_ixrss, (long)usage.ru_idrss, (long)usage.ru_isrss);

	/* Resident set size: raw value and size in bytes. */
	{
		const long long maxrss_raw = (long long)usage.ru_maxrss;
#ifdef __APPLE__
		const long long maxrss_bytes = maxrss_raw;
#else
		const long long maxrss_bytes = maxrss_raw * 1024;
#endif
		raw_notify(player, "  Max res memory: %10lld raw    %10lld bytes", maxrss_raw, maxrss_bytes);
	}

	/* Page fault counts: major (hard) vs minor (soft) and swapouts. */
	raw_notify(player, "     Page faults: %10ld hard   %10ld soft    %10ld swapouts",
			   (long)usage.ru_majflt, (long)usage.ru_minflt, (long)usage.ru_nswap);

	/* Block I/O counters (may be filesystem dependent). */
	raw_notify(player, "        Disk I/O: %10ld reads  %10ld writes",
			   (long)usage.ru_inblock, (long)usage.ru_oublock);

	/* IPC message counters (typically zero for this process type). */
	raw_notify(player, "     Network I/O: %10ld in     %10ld out",
			   (long)usage.ru_msgrcv, (long)usage.ru_msgsnd);

	/* Context switches and signals received. */
	raw_notify(player, "  Context switch: %10ld vol    %10ld forced  %10ld sigs",
			   (long)usage.ru_nvcsw, (long)usage.ru_nivcsw, (long)usage.ru_nsignals);

	/* Current soft limit on open file descriptors. */
	raw_notify(player, " Descs available: %10ld", maxfds);
}

/**
 * @brief Format and print a human-readable memory size.
 *
 * Renders the provided count using binary multiples with two decimal places,
 * selecting among B/KiB/MiB/GiB The output aligns with the table produced 
 * by `list_memory()`.
 *
 * @param player  Database reference of the viewer
 * @param item    Left-column label (padded/truncated to 30 characters)
 * @param size    Size in bytes to format
 */
void print_memory(dbref player, const char *item, size_t size)
{
	/* Choose units and divisor thresholds using binary multiples. */
	const char *unit;
	double value;

	if (size < 1024) /* < 1 KiB */
	{
		unit = "B";
		value = (double)size;;
	}
	else if (size < 1048576) /* < 1 MiB */
	{
		unit = "KiB";
		value = (double)size / 1024.0;
	}
	else if (size < 1073741824) /* < 1 GiB */
	{
		unit = "MiB";
		value = (double)size / 1048576.0;
	}
	else
	{
		unit = "GiB";
		value = (double)size / 1073741824.0;
	}

	/* Emit aligned label and value with unit; raw_notify appends CRLF. */
	raw_notify(player, "%-30s %0.2f%s", item, value, unit);
}

/**
 * @brief Report a breakdown of in-memory structures used by the process.
 *
 * Walks key runtime data structures (objects, tables, caches, hash tables,
 * user vars, grids, structures) and emits a per-category size line plus a
 * final total. Sizes are computed in bytes and formatted via `print_memory()`
 * using binary units (B/KiB/MiB/GiB).
 *
 * @param player Database reference of the viewer
 */
void list_memory(dbref player)
{
	double total = 0, each = 0;
	int i = 0, j = 0;
	CMDENT *cmd = NULL;
	ADDENT *add = NULL;
	NAMETAB *name = NULL;
	ATTR *attr = NULL;
	UFUN *ufunc = NULL;
	HASHENT *htab = NULL;
	OBJSTACK *stack = NULL;
	OBJGRID *grid = NULL;
	VARENT *xvar = NULL;
	STRUCTDEF *this_struct = NULL;
	INSTANCE *inst_ptr = NULL;
	STRUCTDATA *data_ptr = NULL;

	/* Calculate size of object structures */
	each = mushstate.db_top * sizeof(OBJ);
	raw_notify(player, "Item                          Size");
	raw_notify(player, "----------------------------- ------------------------------------------------");
	print_memory(player, "Object structures", each);
	total += each;
	/* Calculate size of mushstate and mushconf structures */
	each = sizeof(CONFDATA) + sizeof(STATEDATA);
	print_memory(player, "mushconf/mushstate", each);
	total += each;
	/* Calculate size of object pipelines */
	each = 0;

	for (i = 0; i < NUM_OBJPIPES; i++)
	{
		if (mushstate.objpipes[i])
		{
			each += obj_siz(mushstate.objpipes[i]);
		}
	}

	print_memory(player, "Object pipelines", each);
	total += each;
	/* Calculate size of name caches */
	each = sizeof(NAME *) * mushstate.db_top * 2;

	for (i = 0; i < mushstate.db_top; i++)
	{
		if (purenames[i])
		{
			each += strlen(purenames[i]) + 1;
		}

		if (names[i])
		{
			each += strlen(names[i]) + 1;
		}
	}

	print_memory(player, "Name caches", each);
	total += each;
	/* Calculate size of Raw Memory allocations */
	each = total_rawmemory();

	print_memory(player, "Raw Memory", each);
	total += each;
	/* Calculate size of command hashtable */
	each = 0;
	each += sizeof(HASHENT *) * mushstate.command_htab.hashsize;

	for (i = 0; i < mushstate.command_htab.hashsize; i++)
	{
		htab = mushstate.command_htab.entry[i];

		while (htab != NULL)
		{
			each += sizeof(HASHENT);
			each += strlen(htab->target.s) + 1; /* Use the current entry, not the bucket head. */

			/* Add up all the little bits in the CMDENT. */

			if (!(htab->flags & HASH_ALIAS))
			{
				each += sizeof(CMDENT);
				cmd = (CMDENT *)htab->data;
				each += strlen(cmd->cmdname) + 1;

				if ((name = cmd->switches) != NULL)
				{
					for (j = 0; name[j].name != NULL; j++)
					{
						each += sizeof(NAMETAB);
						each += strlen(name[j].name) + 1;
					}
				}

				if (cmd->callseq & CS_ADDED)
				{
					add = cmd->info.added;

					while (add != NULL)
					{
						each += sizeof(ADDENT);
						each += strlen(add->name) + 1;
						add = add->next;
					}
				}
			}

			htab = htab->next;
		}
	}

	print_memory(player, "Command table", each);
	total += each;
	/* Calculate size of logged-out commands hashtable */
	each = 0;
	each += sizeof(HASHENT *) * mushstate.logout_cmd_htab.hashsize;

	for (i = 0; i < mushstate.logout_cmd_htab.hashsize; i++)
	{
		htab = mushstate.logout_cmd_htab.entry[i];

		while (htab != NULL)
		{
			each += sizeof(HASHENT);
			each += strlen(htab->target.s) + 1;

			if (!(htab->flags & HASH_ALIAS))
			{
				name = (NAMETAB *)htab->data;
				each += sizeof(NAMETAB);
				each += strlen(name->name) + 1;
			}

			htab = htab->next;
		}
	}

	print_memory(player, "Logout cmd htab", each);
	total += each;
	/* Calculate size of functions hashtable */
	each = 0;
	each += sizeof(HASHENT *) * mushstate.func_htab.hashsize;

	for (i = 0; i < mushstate.func_htab.hashsize; i++)
	{
		htab = mushstate.func_htab.entry[i];

		while (htab != NULL)
		{
			each += sizeof(HASHENT);
			each += strlen(htab->target.s) + 1;

			if (!(htab->flags & HASH_ALIAS))
			{
				each += sizeof(FUN);
			}

			/*
			 * We don't count func->name because we already got
			 * it with htab->target.s
			 *
			 */
			htab = htab->next;
		}
	}

	print_memory(player, "Functions htab", each);
	total += each;
	/* Calculate size of user-defined functions hashtable */
	each = 0;
	each += sizeof(HASHENT *) * mushstate.ufunc_htab.hashsize;

	for (i = 0; i < mushstate.ufunc_htab.hashsize; i++)
	{
		htab = mushstate.ufunc_htab.entry[i];

		while (htab != NULL)
		{
			each += sizeof(HASHENT);
			each += strlen(htab->target.s) + 1;

			if (!(htab->flags & HASH_ALIAS))
			{
				ufunc = (UFUN *)htab->data;

				while (ufunc != NULL)
				{
					each += sizeof(UFUN);
					each += strlen(ufunc->name) + 1;
					ufunc = ufunc->next;
				}
			}

			htab = htab->next;
		}
	}

	print_memory(player, "U-functions htab", each);
	total += each;
	/* Calculate size of flags hashtable */
	each = 0;
	each += sizeof(HASHENT *) * mushstate.flags_htab.hashsize;

	for (i = 0; i < mushstate.flags_htab.hashsize; i++)
	{
		htab = mushstate.flags_htab.entry[i];

		while (htab != NULL)
		{
			each += sizeof(HASHENT);
			each += strlen(htab->target.s) + 1;

			if (!(htab->flags & HASH_ALIAS))
			{
				each += sizeof(FLAGENT);
			}

			/*
			 * We don't count flag->flagname because we already
			 * got it with htab->target.s
			 *
			 */
			htab = htab->next;
		}
	}

	print_memory(player, "Flags htab", each);
	total += each;
	/* Calculate size of powers hashtable */
	each = 0;
	each += sizeof(HASHENT *) * mushstate.powers_htab.hashsize;

	for (i = 0; i < mushstate.powers_htab.hashsize; i++)
	{
		htab = mushstate.powers_htab.entry[i];

		while (htab != NULL)
		{
			each += sizeof(HASHENT);
			each += strlen(htab->target.s) + 1;

			if (!(htab->flags & HASH_ALIAS))
			{
				each += sizeof(POWERENT);
			}

			/*
			 * We don't count power->powername because we already
			 * got it with htab->target.s
			 *
			 */
			htab = htab->next;
		}
	}

	print_memory(player, "Powers htab", each);
	total += each;
	/* Calculate size of helpfile hashtables */
	each = 0;

	for (j = 0; j < mushstate.helpfiles; j++)
	{
		each += sizeof(HASHENT *) * mushstate.hfile_hashes[j].hashsize;

		for (i = 0; i < mushstate.hfile_hashes[j].hashsize; i++)
		{
			htab = mushstate.hfile_hashes[j].entry[i];

			while (htab != NULL)
			{
				each += sizeof(HASHENT);
				each += strlen(htab->target.s) + 1;

				if (!(htab->flags & HASH_ALIAS))
				{
					each += sizeof(struct help_entry);
				}

				htab = htab->next;
			}
		}
	}

	print_memory(player, "Helpfiles htabs", each);
	total += each;
	/* Calculate size of vattr name hashtable */
	each = 0;
	each += sizeof(HASHENT *) * mushstate.vattr_name_htab.hashsize;

	for (i = 0; i < mushstate.vattr_name_htab.hashsize; i++)
	{
		htab = mushstate.vattr_name_htab.entry[i];

		while (htab != NULL)
		{
			each += sizeof(HASHENT);
			each += strlen(htab->target.s) + 1;
			each += sizeof(VATTR);
			htab = htab->next;
		}
	}

	print_memory(player, "Vattr name htab", each);
	total += each;
	/* Calculate size of attr name hashtable */
	each = 0;
	each += sizeof(HASHENT *) * mushstate.attr_name_htab.hashsize;

	for (i = 0; i < mushstate.attr_name_htab.hashsize; i++)
	{
		htab = mushstate.attr_name_htab.entry[i];

		while (htab != NULL)
		{
			each += sizeof(HASHENT);
			each += strlen(htab->target.s) + 1;

			if (!(htab->flags & HASH_ALIAS))
			{
				attr = (ATTR *)htab->data;
				each += sizeof(ATTR);
				each += strlen(attr->name) + 1;
			}

			htab = htab->next;
		}
	}

	print_memory(player, "Attr name htab", each);
	total += each;
	/* Calculate the size of anum_table */
	each = sizeof(ATTR *) * anum_alc_top;
	print_memory(player, "Attr num table", each);
	total += each;

	/* After this point, we only report if it's non-zero. */

	/* Calculate size of object stacks */
	each = 0;

	for (stack = (OBJSTACK *)hash_firstentry((HASHTAB *)&mushstate.objstack_htab); stack != NULL; stack = (OBJSTACK *)hash_nextentry((HASHTAB *)&mushstate.objstack_htab))
	{
		for (OBJSTACK *item = stack; item != NULL; item = item->next)
		{
			each += sizeof(OBJSTACK);
			each += strlen(item->data) + 1;
		}
	}

	if (each)
	{
		print_memory(player, "Object stacks", each);
	}

	total += each;
	/* Calculate the size of grids */
	each = 0;

	for (grid = (OBJGRID *)hash_firstentry((HASHTAB *)&mushstate.objgrid_htab); grid != NULL; grid = (OBJGRID *)hash_nextentry((HASHTAB *)&mushstate.objgrid_htab))
	{
		each += sizeof(OBJGRID);
		each += sizeof(char **) * grid->rows * grid->cols;

		for (i = 0; i < grid->rows; i++)
		{
			for (j = 0; j < grid->cols; j++)
			{
				if (grid->data[i][j] != NULL)
				{
					each += strlen(grid->data[i][j]) + 1;
				}
			}
		}
	}

	if (each)
	{
		print_memory(player, "Object grids", each);
	}

	total += each;
	/* Calculate the size of xvars. */
	each = 0;

	for (xvar = (VARENT *)hash_firstentry(&mushstate.vars_htab); xvar != NULL; xvar = (VARENT *)hash_nextentry(&mushstate.vars_htab))
	{
		each += sizeof(VARENT);
		each += strlen(xvar->text) + 1;
	}

	if (each)
	{
		print_memory(player, "X-Variables", each);
	}

	total += each;
	/* Calculate the size of overhead associated with structures. */
	each = 0;

	for (this_struct = (STRUCTDEF *)hash_firstentry(&mushstate.structs_htab); this_struct != NULL; this_struct = (STRUCTDEF *)hash_nextentry(&mushstate.structs_htab))
	{
		each += sizeof(STRUCTDEF);
		each += strlen(this_struct->s_name) + 1;

		for (i = 0; i < this_struct->c_count; i++)
		{
			each += strlen(this_struct->c_names[i]) + 1;
			each += sizeof(COMPONENT);

			if (this_struct->c_array[i]->def_val) /* A default value is optional */
			{
				each += strlen(this_struct->c_array[i]->def_val) + 1;
			}
		}
	}

	for (inst_ptr = (INSTANCE *)hash_firstentry(&mushstate.instance_htab); inst_ptr != NULL; inst_ptr = (INSTANCE *)hash_nextentry(&mushstate.instance_htab))
	{
		each += sizeof(INSTANCE);
	}

	if (each)
	{
		print_memory(player, "Struct var defs", each);
	}

	total += each;
	/* Calculate the size of data associated with structures. */
	each = 0;

	for (data_ptr = (STRUCTDATA *)hash_firstentry(&mushstate.instdata_htab); data_ptr != NULL; data_ptr = (STRUCTDATA *)hash_nextentry(&mushstate.instdata_htab))
	{
		each += sizeof(STRUCTDATA);

		if (data_ptr->text)
		{
			each += strlen(data_ptr->text) + 1;
		}
	}

	if (each)
	{
		print_memory(player, "Struct var data", each);
	}

	total += each;
	/* Report end total. */
	raw_notify(player, "-------------------------------------------------------------------------------");
	print_memory(player, "Total", total);
}

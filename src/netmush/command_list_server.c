/**
 * @file command_list_server.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief \@list for the server itself: hash tables, help files, process, memory
 * @ingroup command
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
#include "db_storage.h"

#include <dlfcn.h>
#include <libgen.h>
#include <stdbool.h>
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
static void list_hashstat(dbref player, const char *tab_name, HASHTAB *htab)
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
static void print_memory(dbref player, const char *item, size_t size)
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
 * @brief Size of a text with its final zero; 0 if there is none.
 */
static size_t text_size(const char *text)
{
	return text ? strlen(text) + 1 : 0;
}

/**
 * @brief Size of a hash table and of its names.
 *
 * @param htab		Table, whose keys are texts
 * @param data_size Gives the size of the data of an entry; an alias shares the
 *					data of another entry, and is not asked
 */
static size_t htab_size(const HASHTAB *htab, size_t (*data_size)(const void *data))
{
	size_t size = sizeof(HASHENT *) * htab->hashsize;

	for (int i = 0; i < htab->hashsize; i++)
	{
		for (const HASHENT *entry = htab->entry[i]; entry != NULL; entry = entry->next)
		{
			size += sizeof(HASHENT) + text_size(entry->target.s);

			if (!(entry->flags & HASH_ALIAS))
			{
				size += data_size(entry->data);
			}
		}
	}

	return size;
}

/**
 * @brief Size of the data of an entry, for htab_size()
 *
 * A name that is also the key of the entry is not counted again.
 */
static size_t command_size(const void *data)
{
	const CMDENT *cmd = data;
	size_t size = sizeof(CMDENT) + text_size(cmd->cmdname);

	for (const NAMETAB *name = cmd->switches; name && name->name; name++)
	{
		size += sizeof(NAMETAB) + text_size(name->name);
	}

	if (cmd->callseq & CS_ADDED)
	{
		for (const ADDENT *add = cmd->info.added; add != NULL; add = add->next)
		{
			size += sizeof(ADDENT) + text_size(add->name);
		}
	}

	return size;
}

/** @brief Size of a command of the login screen, for htab_size() */
static size_t logout_command_size(const void *data)
{
	return sizeof(NAMETAB) + text_size(((const NAMETAB *)data)->name);
}

/** @brief Size of a built-in function, for htab_size() */
static size_t function_size(const void *data __attribute__((unused)))
{
	return sizeof(FUN);
}

/** @brief Size of the functions of a name made by \@function, for htab_size() */
static size_t ufunction_size(const void *data)
{
	size_t size = 0;

	for (const UFUN *ufunc = data; ufunc != NULL; ufunc = ufunc->next)
	{
		size += sizeof(UFUN) + text_size(ufunc->name);
	}

	return size;
}

/** @brief Size of a flag, for htab_size() */
static size_t flag_size(const void *data __attribute__((unused)))
{
	return sizeof(FLAGENT);
}

/** @brief Size of a power, for htab_size() */
static size_t power_size(const void *data __attribute__((unused)))
{
	return sizeof(POWERENT);
}

/** @brief Size of an entry of a help file, for htab_size() */
static size_t help_size(const void *data __attribute__((unused)))
{
	return sizeof(struct help_entry);
}

/** @brief Size of a user-named attribute, for htab_size() */
static size_t vattr_size(const void *data __attribute__((unused)))
{
	return sizeof(VATTR);
}

/** @brief Size of a built-in attribute, for htab_size() */
static size_t attr_size(const void *data)
{
	return sizeof(ATTR) + text_size(((const ATTR *)data)->name);
}

/** @brief Memory of the objects, without their names and attributes. One function for each line of \@list memory */
static size_t mem_objects(void)
{
	return mushstate.db_top * sizeof(OBJ);
}

/** @brief Memory of the configuration and of the state of the server */
static size_t mem_settings(void)
{
	return sizeof(CONFDATA) + sizeof(STATEDATA);
}

/** @brief Memory of the objects whose attributes were used last */
static size_t mem_pipelines(void)
{
	size_t size = 0;

	for (int i = 0; i < NUM_OBJPIPES; i++)
	{
		if (mushstate.objpipes[i])
		{
			size += obj_siz(mushstate.objpipes[i]);
		}
	}

	return size;
}

/** @brief Memory of the names, with and without colors */
static size_t mem_names(void)
{
	size_t size = sizeof(NAME *) * mushstate.db_top * 2;

	for (int i = 0; i < mushstate.db_top; i++)
	{
		size += text_size(purenames[i]) + text_size(names[i]);
	}

	return size;
}

/** @brief Memory of the table of the commands */
static size_t mem_commands(void)
{
	return htab_size(&mushstate.command_htab, command_size);
}

/** @brief Memory of the table of the commands of the login screen */
static size_t mem_logout_commands(void)
{
	return htab_size(&mushstate.logout_cmd_htab, logout_command_size);
}

/** @brief Memory of the table of the built-in functions */
static size_t mem_functions(void)
{
	return htab_size(&mushstate.func_htab, function_size);
}

/** @brief Memory of the functions made by \@function */
static size_t mem_ufunctions(void)
{
	return htab_size(&mushstate.ufunc_htab, ufunction_size);
}

/** @brief Memory of the table of the flags */
static size_t mem_flags(void)
{
	return htab_size(&mushstate.flags_htab, flag_size);
}

/** @brief Memory of the table of the powers */
static size_t mem_powers(void)
{
	return htab_size(&mushstate.powers_htab, power_size);
}

/** @brief Memory of the indexes of the help files */
static size_t mem_helpfiles(void)
{
	size_t size = 0;

	for (int i = 0; i < mushstate.helpfiles; i++)
	{
		size += htab_size(&mushstate.hfile_hashes[i], help_size);
	}

	return size;
}

/** @brief Memory of the names of the user-named attributes */
static size_t mem_vattrs(void)
{
	return htab_size(&mushstate.vattr_name_htab, vattr_size);
}

/** @brief Memory of the names of the built-in attributes */
static size_t mem_attrs(void)
{
	return htab_size(&mushstate.attr_name_htab, attr_size);
}

/** @brief Memory of the table that finds an attribute by its number */
static size_t mem_attr_numbers(void)
{
	return sizeof(ATTR *) * anum_alc_top;
}

/** @brief Memory of the stacks of the objects */
static size_t mem_stacks(void)
{
	size_t size = 0;

	for (OBJSTACK *stack = (OBJSTACK *)hash_firstentry(&mushstate.objstack_htab); stack != NULL; stack = (OBJSTACK *)hash_nextentry(&mushstate.objstack_htab))
	{
		for (const OBJSTACK *item = stack; item != NULL; item = item->next)
		{
			size += sizeof(OBJSTACK) + text_size(item->data);
		}
	}

	return size;
}

/** @brief Memory of the grids of the objects */
static size_t mem_grids(void)
{
	size_t size = 0;

	for (OBJGRID *grid = (OBJGRID *)hash_firstentry(&mushstate.objgrid_htab); grid != NULL; grid = (OBJGRID *)hash_nextentry(&mushstate.objgrid_htab))
	{
		size += sizeof(OBJGRID) + sizeof(char **) * grid->rows * grid->cols;

		for (int row = 0; row < grid->rows; row++)
		{
			for (int col = 0; col < grid->cols; col++)
			{
				size += text_size(grid->data[row][col]);
			}
		}
	}

	return size;
}

/** @brief Memory of the variables of the objects */
static size_t mem_xvars(void)
{
	size_t size = 0;

	for (VARENT *xvar = (VARENT *)hash_firstentry(&mushstate.vars_htab); xvar != NULL; xvar = (VARENT *)hash_nextentry(&mushstate.vars_htab))
	{
		size += sizeof(VARENT) + text_size(xvar->text);
	}

	return size;
}

/** @brief Memory of the definitions of structures */
static size_t mem_structures(void)
{
	size_t size = 0;

	for (STRUCTDEF *def = (STRUCTDEF *)hash_firstentry(&mushstate.structs_htab); def != NULL; def = (STRUCTDEF *)hash_nextentry(&mushstate.structs_htab))
	{
		size += sizeof(STRUCTDEF) + text_size(def->s_name);

		for (int i = 0; i < def->c_count; i++)
		{
			size += text_size(def->c_names[i]) + sizeof(COMPONENT) + text_size(def->c_array[i]->def_val);
		}
	}

	for (int *instance = hash_firstentry(&mushstate.instance_htab); instance != NULL; instance = hash_nextentry(&mushstate.instance_htab))
	{
		size += sizeof(INSTANCE);
	}

	return size;
}

/** @brief Memory of the values in the structures */
static size_t mem_structure_data(void)
{
	size_t size = 0;

	for (STRUCTDATA *data = (STRUCTDATA *)hash_firstentry(&mushstate.instdata_htab); data != NULL; data = (STRUCTDATA *)hash_nextentry(&mushstate.instdata_htab))
	{
		size += sizeof(STRUCTDATA) + text_size(data->text);
	}

	return size;
}

/**
 * @brief Lines of \@list memory, in order
 */
static const struct
{
	const char *label;	  /*!< Name of the line */
	size_t (*size)(void); /*!< Gives the size, in bytes */
	bool always;		  /*!< Shown even if the size is zero */
} memory_lines[] = {
	{"Object structures", mem_objects, true},
	{"mushconf/mushstate", mem_settings, true},
	{"Object pipelines", mem_pipelines, true},
	{"Database in memory", dddb_used, false},
	{"Name caches", mem_names, true},
	{"Raw Memory", total_rawmemory, true},
	{"Command table", mem_commands, true},
	{"Logout cmd htab", mem_logout_commands, true},
	{"Functions htab", mem_functions, true},
	{"U-functions htab", mem_ufunctions, true},
	{"Flags htab", mem_flags, true},
	{"Powers htab", mem_powers, true},
	{"Helpfiles htabs", mem_helpfiles, true},
	{"Vattr name htab", mem_vattrs, true},
	{"Attr name htab", mem_attrs, true},
	{"Attr num table", mem_attr_numbers, true},
	{"Object stacks", mem_stacks, false},
	{"Object grids", mem_grids, false},
	{"X-Variables", mem_xvars, false},
	{"Struct var defs", mem_structures, false},
	{"Struct var data", mem_structure_data, false},
};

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
	size_t total = 0;

	raw_notify(player, "Item                          Size");
	raw_notify(player, "----------------------------- ------------------------------------------------");

	for (size_t i = 0; i < sizeof(memory_lines) / sizeof(memory_lines[0]); i++)
	{
		size_t size = memory_lines[i].size();

		if (size || memory_lines[i].always)
		{
			print_memory(player, memory_lines[i].label, size);
		}

		total += size;
	}

	raw_notify(player, "-------------------------------------------------------------------------------");
	print_memory(player, "Total", total);
}

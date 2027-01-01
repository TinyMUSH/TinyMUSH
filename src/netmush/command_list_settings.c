/**
 * @file command_list_settings.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief The \@list command, and its lists of costs, parameters and default flags
 * @details This module is part of the command subsystem modularization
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

#include <stdbool.h>
#include <time.h>

/**
 * @brief List the default flag sets applied when new objects are created.
 *
 * Decodes the configured default flags for each object type (player, room,
 * exit, thing, robot, stripped) and emits a compact table showing what flags
 * new instances receive.
 *
 * @param player DBref of the viewer (used for decode_flags visibility)
 */
static void list_df_flags(dbref player)
{
	char *flags[6];

	/* Decode defaults for each object category so we can present a concise table. */
	flags[0] = decode_flags(player, mushconf.player_flags);
	flags[1] = decode_flags(player, mushconf.room_flags);
	flags[2] = decode_flags(player, mushconf.exit_flags);
	flags[3] = decode_flags(player, mushconf.thing_flags);
	flags[4] = decode_flags(player, mushconf.robot_flags);
	flags[5] = decode_flags(player, mushconf.stripped_flags);

	raw_notify(player, "%-14s %s", "Type", "Default flags");
	raw_notify(player, "-------------- ----------------------------------------------------------------");
	raw_notify(player, "%-14s P%s", "Players", flags[0]);
	raw_notify(player, "%-14s R%s", "Rooms", flags[1]);
	raw_notify(player, "%-14s E%s", "Exits", flags[2]);
	raw_notify(player, "%-14s %s", "Things", flags[3]);
	raw_notify(player, "%-14s P%s", "Robots", flags[4]);
	raw_notify(player, "%-14s %s", "Stripped", flags[5]);
	raw_notify(player, "-------------------------------------------------------------------------------");

	for (int i = 0; i < 6; i++)
	{
		XFREE(flags[i]);
	}
}

/**
 * @brief List per-action creation/operation costs and related quotas.
 *
 * Emits a table of common game actions with their configured minimum/maximum
 * costs and, when quotas are enabled, the associated quota consumption. Also
 * shows search/queue costs, sacrifice value rules, and clone value policy.
 *
 * @param player DBref of the viewer (used for decode/visibility)
 */
static void list_costs(dbref player)
{
	const bool show_quota = mushconf.quotas;

	notify(player, "Action                                            Minimum   Maximum   Quota");
	notify(player, "------------------------------------------------- --------- --------- ---------");

	/* Basic creation costs (quota-aware). */
	if (show_quota)
	{
		raw_notify(player, "%-49.49s %-9d           %-9d", "Digging Room", mushconf.digcost, mushconf.room_quota);
		raw_notify(player, "%-49.49s %-9d           %-9d", "Opening Exit", mushconf.opencost, mushconf.exit_quota);
	}
	else
	{
		raw_notify(player, "%-49.49s %-9d", "Digging Room", mushconf.digcost);
		raw_notify(player, "%-49.49s %-9d", "Opening Exit", mushconf.opencost);
	}
	raw_notify(player, "%-49.49s %-9d", "Linking Exit or DropTo", mushconf.linkcost);
	if (show_quota)
	{
		raw_notify(player, "%-49.49s %-9d %-9d %-9d", "Creating Thing", mushconf.createmin, mushconf.createmax, mushconf.thing_quota);
	}
	else
	{
		raw_notify(player, "%-49.49s %-9d %-9d", "Creating Thing", mushconf.createmin, mushconf.createmax);
	}
	if (show_quota)
	{
		raw_notify(player, "%-49.49s %-9d           %-9d", "Creating Robot", mushconf.robotcost, mushconf.player_quota);
	}
	else
	{
		raw_notify(player, "%-49.49s %-9d", "Creating Robot", mushconf.robotcost);
	}

	/* Killing and success chance. */
	raw_notify(player, "%-49.49s %-9d %-9d", "Killing Player", mushconf.killmin, mushconf.killmax);
	if (mushconf.killmin == mushconf.killmax)
	{
		raw_notify(player, "  Chance of success: %d%%", (mushconf.killmin * 100) / mushconf.killguarantee);
	}
	else
	{
		raw_notify(player, "%-49.49s %-9d", "Guaranteed Kill Success", mushconf.killguarantee);
	}

	/* Miscellaneous CPU/search and queue-related costs. */
	raw_notify(player, "%-49.49s %-9d", "Computationally expensive commands or functions", mushconf.searchcost);
	raw_notify(player, "  @entrances, @find, @search, @stats,");
	raw_notify(player, "  search() and stats()");

	if (mushconf.machinecost > 0)
	{
		raw_notify(player, "%-49.49s 1/%-7d", "Command run from Queue", mushconf.machinecost);
	}

	if (mushconf.waitcost > 0)
	{
		raw_notify(player, "%-49.49s %-9d", "Deposit for putting command in Queue", mushconf.waitcost);
		raw_notify(player, "  Deposit refund when command is run or cancel");
	}

	/* Sacrifice value math depends on sacfactor/sacadjust. */
	if (mushconf.sacfactor == 0)
	{
		raw_notify(player, "%-49.49s %-9d", "Object Value", mushconf.sacadjust);
	}
	else if (mushconf.sacfactor == 1)
	{
		if (mushconf.sacadjust < 0)
		{
			raw_notify(player, "%-49.49s Creation Cost - %d", "Object Value", -mushconf.sacadjust);
		}
		else if (mushconf.sacadjust > 0)
		{
			raw_notify(player, "%-49.49s Creation Cost + %d", "Object Value", mushconf.sacadjust);
		}
		else
		{
			raw_notify(player, "%-49.49s Creation Cost", "Object Value");
		}
	}
	else
	{
		if (mushconf.sacadjust < 0)
		{
			raw_notify(player, "%-49.49s (Creation Cost / %d) - %d", "Object Value", mushconf.sacfactor, -mushconf.sacadjust);
		}
		else if (mushconf.sacadjust > 0)
		{
			raw_notify(player, "%-49.49s (Creation Cost / %d) + %d", "Object Value", mushconf.sacfactor, mushconf.sacadjust);
		}
		else
		{
			raw_notify(player, "%-49.49s Creation Cost / %d", "Object Value", mushconf.sacfactor);
		}
	}

	if (mushconf.clone_copy_cost)
	{
		raw_notify(player, "%-49.49s Value Original Object", "Cloned Object Value");
	}
	else
	{
		raw_notify(player, "%-49.49s %-9d", "Cloned Object Value", mushconf.createmin);
	}

	notify(player, "-------------------------------------------------------------------------------");
	raw_notify(player, "All costs are in %s", mushconf.many_coins);
}

/**
 * @brief Display key configuration parameters for game setup and limits.
 *
 * Emits a structured overview of prototype objects, defaults, limits,
 * quotas, currency, and timers so admins can confirm current runtime
 * configuration. Adds wizard-only sections for queue sizing, dump/clean
 * intervals, and cache sizing.
 *
 * @param player Database reference of the viewer (visibility gates wizard-only sections)
 */
static void list_params(dbref player)
{
	time_t now = time(NULL); /* Capture current time once for timer deltas below. */

	raw_notify(player, "%-19s %s", "Prototype", "Value");
	raw_notify(player, "------------------- -----------------------------------------------------------");
	raw_notify(player, "%-19s #%d", "Room", mushconf.room_proto);
	raw_notify(player, "%-19s #%d", "Exit", mushconf.exit_proto);
	raw_notify(player, "%-19s #%d", "Thing", mushconf.thing_proto);
	raw_notify(player, "%-19s #%d", "Player", mushconf.player_proto);

	raw_notify(player, "\r\n%-19s %s", "Attr Default", "Value");
	raw_notify(player, "------------------- -----------------------------------------------------------");
	raw_notify(player, "%-19s #%d", "Room", mushconf.room_defobj);
	raw_notify(player, "%-19s #%d", "Exit", mushconf.exit_defobj);
	raw_notify(player, "%-19s #%d", "Thing", mushconf.thing_defobj);
	raw_notify(player, "%-19s #%d", "Player", mushconf.player_defobj);

	raw_notify(player, "\r\n%-19s %s", "Default Parents", "Value");
	raw_notify(player, "------------------- -----------------------------------------------------------");
	raw_notify(player, "%-19s #%d", "Room", mushconf.room_parent);
	raw_notify(player, "%-19s #%d", "Exit", mushconf.exit_parent);
	raw_notify(player, "%-19s #%d", "Thing", mushconf.thing_parent);
	raw_notify(player, "%-19s #%d", "Player", mushconf.player_parent);

	raw_notify(player, "\r\n%-19s %s", "Limits", "Value");
	raw_notify(player, "------------------- -----------------------------------------------------------");
	raw_notify(player, "%-19s %d", "Function recursion", mushconf.func_nest_lim);
	raw_notify(player, "%-19s %d", "Function invocation", mushconf.func_invk_lim);
	raw_notify(player, "%-19s %d", "Command recursion", mushconf.cmd_nest_lim);
	raw_notify(player, "%-19s %d", "Command invocation", mushconf.cmd_invk_lim);
	raw_notify(player, "%-19s %d", "Output", mushconf.output_limit);
	raw_notify(player, "%-19s %d", "Queue", mushconf.queuemax);
	raw_notify(player, "%-19s %d", "CPU", mushconf.func_cpu_lim_secs);
	raw_notify(player, "%-19s %d", "Wild", mushconf.wild_times_lim);
	raw_notify(player, "%-19s %d", "Aliases", mushconf.max_player_aliases);
	raw_notify(player, "%-19s %d", "Forwardlist", mushconf.fwdlist_lim);
	raw_notify(player, "%-19s %d", "Propdirs", mushconf.propdir_lim);
	raw_notify(player, "%-19s %d", "Registers", mushconf.register_limit);
	raw_notify(player, "%-19s %d", "Stacks", mushconf.stack_lim);
	raw_notify(player, "%-19s %d", "Variables", mushconf.numvars_lim);
	raw_notify(player, "%-19s %d", "Structures", mushconf.struct_lim);
	raw_notify(player, "%-19s %d", "Instances", mushconf.instance_lim);
	raw_notify(player, "%-19s %d", "Objects", mushconf.building_limit);
	raw_notify(player, "%-19s %d", "Allowance", mushconf.paylimit);
	raw_notify(player, "%-19s %d", "Trace levels", mushconf.trace_limit);
	raw_notify(player, "%-19s %d", "Connect tries", mushconf.retry_limit);
	raw_notify(player, "%-19s %d", "Wrong passwords", mushconf.login_fail_limit);
	if (mushconf.max_players >= 0)
	{
		raw_notify(player, "%-19s %d", "Logins", mushconf.max_players);
	}

	raw_notify(player, "\r\n%-19s %s", "Nesting", "Value");
	raw_notify(player, "------------------- -----------------------------------------------------------");
	raw_notify(player, "%-19s %d", "Locks", mushconf.lock_nest_lim);
	raw_notify(player, "%-19s %d", "Parents", mushconf.parent_nest_lim);
	raw_notify(player, "%-19s %d", "Messages", mushconf.ntfy_nest_lim);
	raw_notify(player, "%-19s %d", "Zones", mushconf.zone_nest_lim);

	raw_notify(player, "\r\n%-19s %s", "Timeouts", "Value");
	raw_notify(player, "------------------- -----------------------------------------------------------");
	raw_notify(player, "%-19s %d", "Idle", mushconf.idle_timeout);
	raw_notify(player, "%-19s %d", "Connect", mushconf.conn_timeout);
	raw_notify(player, "%-19s %d", "Tries", mushconf.retry_limit);
	raw_notify(player, "%-19s %d", "Wrong passwords", mushconf.login_fail_period);
	raw_notify(player, "%-19s %d", "Lag", mushconf.max_cmdsecs);

	raw_notify(player, "\r\n%-19s %s", "Money", "Value");
	raw_notify(player, "------------------- -----------------------------------------------------------");
	raw_notify(player, "%-19s %d", "Start", mushconf.paystart);
	raw_notify(player, "%-19s %d", "Daily", mushconf.paycheck);
	raw_notify(player, "%-19s %s", "Singular", mushconf.one_coin);
	raw_notify(player, "%-19s %s", "Plural", mushconf.many_coins);

	if (mushconf.payfind > 0)
	{
		raw_notify(player, "%-19s 1 chance in %d", "Find money", mushconf.payfind);
	}

	raw_notify(player, "\r\n%-19s %s", "Start Quotas", "Value");
	raw_notify(player, "------------------- -----------------------------------------------------------");
	raw_notify(player, "%-19s %d", "Total", mushconf.start_quota);
	raw_notify(player, "%-19s %d", "Rooms", mushconf.start_room_quota);
	raw_notify(player, "%-19s %d", "Exits", mushconf.start_exit_quota);
	raw_notify(player, "%-19s %d", "Things", mushconf.start_thing_quota);
	raw_notify(player, "%-19s %d", "Players", mushconf.start_player_quota);

	raw_notify(player, "\r\n%-19s %s", "Dbrefs", "Value");
	raw_notify(player, "------------------- -----------------------------------------------------------");
	raw_notify(player, "%-19s #%d", "Master Room", mushconf.master_room);
	raw_notify(player, "%-19s #%d", "Start Room", mushconf.start_room);
	raw_notify(player, "%-19s #%d", "Start Home", mushconf.start_home);
	raw_notify(player, "%-19s #%d", "Default Home", mushconf.default_home);

	if (Wizard(player))
	{
		raw_notify(player, "%-19s #%d", "Event Handler", mushconf.event_handler);
		raw_notify(player, "%-19s #%d", "Guest Char", mushconf.guest_char);
		raw_notify(player, "%-19s #%d", "GuestStart", mushconf.guest_start_room);
		raw_notify(player, "%-19s #%d", "Freelist", mushstate.freelist);

		raw_notify(player, "\r\n%-19s %s", "Queue run sizes", "Value");
		raw_notify(player, "------------------- -----------------------------------------------------------");
		raw_notify(player, "%-19s %d", "No net activity", mushconf.queue_chunk);
		raw_notify(player, "%-19s %d", "Activity", mushconf.active_q_chunk);

		raw_notify(player, "\r\n%-19s %s", "Intervals", "Value");
		raw_notify(player, "------------------- -----------------------------------------------------------");
		raw_notify(player, "%-19s %d", "Dump", mushconf.dump_interval);
		raw_notify(player, "%-19s %d", "Clean", mushconf.check_interval);
		raw_notify(player, "%-19s %d", "Idle Check", mushconf.idle_interval);
		raw_notify(player, "%-19s %d", "Optimize", mushconf.dbopt_interval);

		raw_notify(player, "\r\n%-19s %s", "Timers", "Value");
		raw_notify(player, "------------------- -----------------------------------------------------------");
		raw_notify(player, "%-19s %d", "Dump", (int)(mushstate.dump_counter - now));
		raw_notify(player, "%-19s %d", "Clean", (int)(mushstate.check_counter - now));
		raw_notify(player, "%-19s %d", "Idle Check", (int)(mushstate.idle_counter - now));

		raw_notify(player, "\r\n%-19s %s", "Scheduling", "Value");
		raw_notify(player, "------------------- -----------------------------------------------------------");
		raw_notify(player, "%-19s %d", "Timeslice", mushconf.timeslice);
		raw_notify(player, "%-19s %d", "Max_Quota", mushconf.cmd_quota_max);
		raw_notify(player, "%-19s %d", "Increment", mushconf.cmd_quota_incr);

		raw_notify(player, "\r\n%-19s %s", "Attribute cache", "Value");
		raw_notify(player, "------------------- -----------------------------------------------------------");
		raw_notify(player, "%-19s %d", "Width", mushconf.cache_width);
		raw_notify(player, "%-19s %d", "Size", mushconf.cache_size);
	}

	notify(player, "-------------------------------------------------------------------------------");
}

/**
 * @brief Dispatch \@list to the appropriate reporting helper.
 *
 * Parses the subcommand from arg, resolves it against list_names with
 * search_nametab(), and invokes the matching reporting routine (allocator
 * stats, hash tables, parameters, memory, process info, etc.). When the input
 * is missing or unknown, the valid options are displayed. Permission failures
 * are reported explicitly. The cause and extra parameters are kept for command
 * dispatcher compatibility and are otherwise unused.
 *
 * @param player Database reference of the viewer.
 * @param cause  Command cause (unused).
 * @param extra  Extra argument (unused).
 * @param arg    Subcommand to dispatch.
 */
void do_list(dbref player, dbref cause, int extra, char *arg)
{
	/* Resolve the subcommand; show choices on missing/unknown input. */
	if (!arg || !*arg)
	{
		display_nametab(player, list_names, true, (char *)"Unknown option.  Use one of:");
		return;
	}

	const int flagvalue = search_nametab(player, list_names, arg);

	if (flagvalue == -2)
	{
		notify(player, "Permission denied.");
		return;
	}

	if (flagvalue < 0)
	{
		display_nametab(player, list_names, true, (char *)"Unknown option.  Use one of:");
		return;
	}

	/* Dispatch to the specific listing helper. */
	switch (flagvalue)
	{
	case LIST_ALLOCATOR:
		list_bufstats(player);
		break;

	case LIST_BUFTRACE:
		list_buftrace(player);
		break;

	case LIST_ATTRIBUTES:
		list_attrtable(player);
		break;

	case LIST_COMMANDS:
		list_cmdtable(player);
		break;

	case LIST_SWITCHES:
		list_cmdswitches(player);
		break;

	case LIST_COSTS:
		list_costs(player);
		break;

	case LIST_OPTIONS:
		list_options(player);
		break;

	case LIST_HASHSTATS:
		list_hashstats(player);
		break;

	case LIST_PRONOUNS:
		list_pronouns(player);
		break;

	case LIST_SITEINFO:
		list_siteinfo(player);
		break;

	case LIST_FLAGS:
		display_flagtab(player);
		break;

	case LIST_FUNCPERMS:
		list_funcaccess(player);
		break;

	case LIST_FUNCTIONS:
		list_functable(player);
		break;

	case LIST_GLOBALS:
		interp_nametab(player, enable_names, mushconf.control_flags, (char *)"Global parameters", (char *)"Status", (char *)"enabled", (char *)"disabled", true);
		break;

	case LIST_DF_FLAGS:
		list_df_flags(player);
		break;

	case LIST_PERMS:
		list_cmdaccess(player);
		break;

	case LIST_CONF_PERMS:
		list_cf_access(player);
		break;

	case LIST_CF_RPERMS:
		list_cf_read_access(player);
		break;

	case LIST_POWERS:
		display_powertab(player);
		break;

	case LIST_ATTRPERMS:
		list_attraccess(player);
		break;

	case LIST_VATTRS:
		list_vattrs(player);
		break;

	case LIST_LOGGING:
		/* Two tables: event toggles, then data toggles. */
		interp_nametab(player, logoptions_nametab, mushconf.log_options, (char *)"Events Logged", (char *)"Status", (char *)"enabled", (char *)"disabled", true);
		raw_notify_newline(player);
		interp_nametab(player, logdata_nametab, mushconf.log_info, (char *)"Information Type", (char *)"Logged", (char *)"yes", (char *)"no", true);
		break;

	case LIST_DB_STATS:
		notify(player, "Database cache layer removed: database is accessed directly.");
		break;

	case LIST_PROCESS:
		list_process(player);
		break;

	case LIST_BADNAMES:
		badname_list(player, "Disallowed names:");
		break;

	case LIST_CACHEOBJS:
		notify(player, "Object cache removed: database is accessed directly.");
		break;

	case LIST_TEXTFILES:
		list_textfiles(player);
		break;

	case LIST_PARAMS:
		list_params(player);
		break;

	case LIST_ATTRTYPES:
		list_attrtypes(player);
		break;

	case LIST_MEMORY:
		list_memory(player);
		break;

	case LIST_CACHEATTRS:
		notify(player, "Attribute cache removed: database is accessed directly.");
		break;

	case LIST_RAWMEM:
		list_rawmemory(player);
		break;

	case LIST_SLAVES:
		list_slaves(player);
		break;

	default:
		display_nametab(player, list_names, true, (char *)"Unknown option.  Use one of:");
	}
}

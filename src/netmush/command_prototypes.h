/**
 * @file command_prototypes.h
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Functions of the files command_*.c: how commands work: parsing, permissions, hooks, @list
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2025 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "constants.h"
#include "typedefs.h"
#include "macros.h"

/* command_access.c */
extern bool check_access(dbref player, int mask);
extern bool check_mod_access(dbref player, EXTFUNCS *xperms);
extern bool check_userdef_access(dbref player, HOOKENT *hookp, char *cargs[], int ncargs);
extern bool check_cmd_access(dbref player, CMDENT *cmdp, char *cargs[], int ncargs);

/* command_conf.c */
extern int cf_access(int *vp, char *str, long extra, dbref player, char *cmd);
extern int cf_acmd_access(int *vp, char *str, long extra, dbref player, char *cmd);
extern int cf_attr_access(int *vp, char *str, long extra, dbref player, char *cmd);
extern int cf_attr_type(int *vp, char *str, long extra, dbref player, char *cmd);
extern int cf_cmd_alias(int *vp, char *str, long extra, dbref player, char *cmd);

/* command_core.c */
extern void init_cmdtab(void);
extern void reset_prefix_cmds(void);
extern void process_cmdent(CMDENT *cmdp, char *switchp, dbref player, dbref cause, bool interactive, char *arg, char *unp_command, char *cargs[], int ncargs);
extern char *process_command(dbref player, dbref cause, int interactive, char *command, char *args[], int nargs);
extern void process_cmdline(dbref player, dbref cause, char *cmdline, char *args[], int nargs, BQUE *qent);

/* command_hooks.c */
extern void process_hook(HOOKENT *hp, int save_globs, dbref player, dbref cause, char *cargs[], int ncargs);
extern void call_move_hook(dbref player, dbref cause, bool state);

/* command_list_names.c */
extern void list_cmdtable(dbref player);
extern void list_attrtable(dbref player);
extern void helper_list_cmdaccess(dbref player, CMDENT *ctab);
extern void list_cmdaccess(dbref player);
extern void list_cmdswitches(dbref player);
extern void list_attraccess(dbref player);
extern void list_attrtypes(dbref player);
extern void list_vattrs(dbref player);

/* command_list_server.c */
extern void list_hashstat(dbref player, const char *tab_name, HASHTAB *htab);
extern void list_hashstats(dbref player);
extern void list_textfiles(dbref player);
extern void list_process(dbref player);
extern void print_memory(dbref player, const char *item, size_t size);
extern void list_memory(dbref player);

/* command_list_settings.c */
extern void list_df_flags(dbref player);
extern void list_costs(dbref player);
extern void list_params(dbref player);
extern void do_list(dbref player, dbref cause, int extra, char *arg);

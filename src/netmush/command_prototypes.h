/**
 * @file command_prototypes.h
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Functions of the files command_*.c: how commands work: parsing, permissions, hooks, \@list
 * @ingroup command
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2026 TinyMUSH development team.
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
extern char *process_command(dbref player, dbref cause, int interactive, char *command, char *args[], int nargs);
extern void process_cmdline(dbref player, dbref cause, char *cmdline, char *args[], int nargs, BQUE *qent);

/* command_hooks.c */
extern void process_hook(HOOKENT *hp, int save_globs, dbref player, dbref cause, char *cargs[], int ncargs);
extern void call_move_hook(dbref player, dbref cause, bool state);

/* command_list_names.c */
extern void list_cmdtable(dbref player);
extern void list_attrtable(dbref player);
extern void list_cmdaccess(dbref player);
extern void list_cmdswitches(dbref player);
extern void list_attraccess(dbref player);
extern void list_attrtypes(dbref player);
extern void list_vattrs(dbref player);

/* command_list_server.c */
extern void list_hashstats(dbref player);
extern void list_textfiles(dbref player);
extern void list_process(dbref player);
extern void list_memory(dbref player);

/* command_list_settings.c */
extern void do_list(dbref player, dbref cause, int extra, char *arg);

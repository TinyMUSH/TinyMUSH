/**
 * @file conf_prototypes.h
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Functions of the files conf_*.c: configuration, loading of the modules, tables of names
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2025 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#pragma once

#include <stdbool.h>

#include "constants.h"
#include "typedefs.h"
#include "macros.h"

/* conf_core.c */
extern void cf_init(void);
extern void cf_log(dbref player, const char *primary, const char *secondary, char *cmd, const char *format, ...) PRINTF_FORMAT(5, 6);
extern CF_Result cf_const(int *vp, char *str, long extra, dbref player, char *cmd);
extern CF_Result cf_int(int *vp, char *str, long extra, dbref player, char *cmd);
extern CF_Result cf_int_factor(int *vp, char *str, long extra, dbref player, char *cmd);
extern CF_Result cf_dbref(int *vp, char *str, long extra, dbref player, char *cmd);
extern CF_Result cf_bool(int *vp, char *str, long extra, dbref player, char *cmd);
extern CF_Result cf_option(int *vp, char *str, long extra, dbref player, char *cmd);
extern CF_Result cf_string(int *vp, char *str, long extra, dbref player, char *cmd);
extern CF_Result cf_modify_bits(int *vp, char *str, long extra, dbref player, char *cmd);
extern CF_Result cf_parse_ext_access(int *perms, EXTFUNCS **xperms, char *str, NAMETAB *ntab, dbref player, char *cmd);
extern CF_Result cf_set_flags(int *vp, char *str, long extra, dbref player, char *cmd);
extern CF_Result cf_badname(int *vp, char *str, long extra, dbref player, char *cmd);

/* conf_directives.c */
extern CF_Result cf_alias(int *vp, char *str, long extra, dbref player, char *cmd);
extern CF_Result cf_infotext(int *vp, char *str, long extra, dbref player, char *cmd);
extern CF_Result cf_divert_log(int *vp, char *str, long extra, dbref player, char *cmd);
extern CF_Result cf_site(int *vp, char *str, long extra, dbref player, char *cmd);
extern CF_Result cf_cf_access(int *vp, char *str, long extra, dbref player, char *cmd);
extern void list_cf_access(dbref player);
extern void list_cf_read_access(dbref player);

/* conf_file.c */
extern CF_Result cf_add_helpfile(dbref player, char *confcmd, char *str, bool is_raw);
extern CF_Result cf_helpfile(int *vp, char *str, long extra, dbref player, char *cmd);
extern CF_Result cf_raw_helpfile(int *vp, char *str, long extra, dbref player, char *cmd);
extern CF_Result cf_include(int *vp, char *str, long extra, dbref player, char *cmd);
extern CF_Result cf_set(char *cp, char *ap, dbref player);
extern void cf_do_admin(dbref player, dbref cause, int extra, char *kw, char *value);
extern CF_Result cf_read(char *fn);
extern void cf_verify(void);
extern void cf_display(dbref player, char *param_name, char *buff, char **bufc);
extern void list_options(dbref player);

/* conf_modules.c */
extern CF_Result cf_module(int *vp, char *modname, long extra, dbref player, char *cmd);
extern void *dlopen_format(const char *filename, ...) PRINTF_FORMAT(1, 2);
extern void *dlsym_format(void *place, const char *symbol, ...) PRINTF_FORMAT(2, 3);

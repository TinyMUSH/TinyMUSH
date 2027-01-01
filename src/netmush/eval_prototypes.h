/**
 * @file eval_prototypes.h
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Functions of the files eval_*.c: evaluation of expressions
 * @ingroup eval
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#pragma once

#include "constants.h"
#include "typedefs.h"
#include "macros.h"

/* eval_gender.c */
extern int get_gender(dbref player);
extern bool is_plural_gender(int gender);
extern CF_Result cf_pronouns(int *vp, char *str, long extra, dbref player, char *cmd);
extern void list_pronouns(dbref player);

/* eval_main.c */
extern void mundane_char_table_init(void);
extern void start_cpu_limit(void);
extern bool too_much_cpu(void);
extern void set_regexp_tokens(REGEXP_TOKENS *tokens);
extern void stack_init(void);
extern bool stack_is_full(void);
extern void eval_expression_string(char *buff, char **bufc, dbref player, dbref caller, dbref cause, int eval, char **dstr, char *cargs[], int ncargs);

/* eval_parse.c */
extern char *parse_to(char **dstr, char delim, int eval);
extern char *parse_arglist(dbref player, dbref caller, dbref cause, char *dstr, char delim, int eval, char *fargs[], int nfargs, char *cargs[], int ncargs);

/* eval_regs.c */
extern void free_gdata(GDATA *gdata);
extern GDATA *copy_gdata(const GDATA *from, const char *funcname);
extern GDATA *save_global_regs(const char *funcname);
extern void restore_global_regs(const char *funcname, GDATA *preserve);

/* eval_tcache.c */
extern void tcache_init(void);
extern dbref trace_target(dbref player);

/* Only for the files eval_*.c */

/* eval_tcache.c */
extern bool _eval_tcache_empty(void);
extern void _eval_tcache_add(char *orig, char *result);
extern void _eval_tcache_finish(dbref player);
extern int tcache_count; /* trace cache entry count (defined in eval_tcache.c) */

/* eval_gender.c */
extern void _eval_gender_emit_pronoun(char code, int *gender, dbref cause, char *buff, char **bufc);

/* eval_subst.c */
extern void _eval_expand_percent(char **dstr, char *buff, char **bufc,
								 dbref player, dbref caller, dbref cause, int eval,
								 char *cargs[], int ncargs, bool *hilite_mode,
								 int *at_space, int *ansi, int *gender, char *xtbuf);

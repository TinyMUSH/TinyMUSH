/**
 * @file object_prototypes.h
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Functions of the files object_*.c: flags, powers, locks, names, messages to objects
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2025 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#pragma once

#include <stdarg.h>
#include <stdbool.h>

#include "constants.h"
#include "typedefs.h"
#include "macros.h"

/* object_attr_match.c */
extern int regexp_match(char *pattern, char *str, int case_opt, char *args[], int nargs);
extern int atr_match1(dbref thing, dbref parent, dbref player, char type, char *str, char *raw_str, int check_exclude, int hash_insert);
extern int atr_match(dbref thing, dbref player, char type, char *str, char *raw_str, int check_parents);
extern int list_check(dbref thing, dbref player, char type, char *str, char *raw_str, int check_parent, int *stop_status);
extern int Hearer(dbref thing);

/* object_costs.c */
extern int canpayquota(dbref player, dbref who, int cost, int objtype);
extern int pay_quota(dbref who, int cost, int objtype);
extern int canpayfees(dbref player, dbref who, int pennies, int quota, int objtype);
extern int type_quota(int objtype);
extern int payfor(dbref who, dbref cost);
extern int payfees(dbref who, int pennies, int quota, int objtype);
extern void add_quota(dbref who, int payment, int type);
extern void giveto(dbref who, int pennies);

/* object_flags.c */
extern int fh_any(dbref target, dbref player, FLAG flag, int fflags, int reset);
extern int fh_god(dbref target, dbref player, FLAG flag, int fflags, int reset);
extern int fh_wiz(dbref target, dbref player, FLAG flag, int fflags, int reset);
extern int fh_wizroy(dbref target, dbref player, FLAG flag, int fflags, int reset);
extern int fh_restrict_player(dbref target, dbref player, FLAG flag, int fflags, int reset);
extern int fh_privileged(dbref target, dbref player, FLAG flag, int fflags, int reset);
extern int fh_inherit(dbref target, dbref player, FLAG flag, int fflags, int reset);
extern int fh_dark_bit(dbref target, dbref player, FLAG flag, int fflags, int reset);
extern int fh_going_bit(dbref target, dbref player, FLAG flag, int fflags, int reset);
extern int fh_hear_bit(dbref target, dbref player, FLAG flag, int fflags, int reset);
extern int fh_player_bit(dbref target, dbref player, FLAG flag, int fflags, int reset);
extern int fh_power_bit(dbref target, dbref player, FLAG flag, int fflags, int reset);
extern void init_flagtab(void);
extern void display_flagtab(dbref player);
extern FLAGENT *find_flag(dbref thing, char *flagname);
extern void flag_set(dbref target, dbref player, char *flag, int key);
extern char *decode_flags(dbref player, FLAGSET flagset);
extern char *unparse_flags(dbref player, dbref thing);
extern int has_flag(dbref player, dbref it, char *flagname);
extern char *flag_description(dbref player, dbref target);
extern char *unparse_object_numonly(dbref target);
extern char *unparse_object(dbref player, dbref target, int obey_myopic);
extern FLAGENT *letter_to_flag(char this_letter);
extern int cf_flag_access(int *vp, char *str, long extra, dbref player, char *cmd);
extern int cf_flag_name(int *vp, char *str, long extra, dbref player, char *cmd);
extern int convert_flags(dbref player, char *flaglist, FLAGSET *fset, FLAG *p_type);
extern void decompile_flags(dbref player, dbref thing, char *thingname);

/* object_lifecycle.c */
extern dbref create_obj(dbref player, int objtype, const char *name, int cost);
extern void destroy_obj(dbref player, dbref obj);
extern void do_freelist(dbref player, dbref cause, int key, char *str);
extern void make_freelist(void);
extern void divest_object(dbref thing);
extern void empty_obj(dbref obj);
extern void destroy_exit(dbref exit);
extern void destroy_thing(dbref thing);
extern void destroy_player(dbref victim);
extern void purge_going(void);

/* object_locate.c */
extern dbref promote_dflt(dbref old, dbref new);
extern dbref match_possessed(dbref player, dbref thing, char *target, dbref dflt, int check_enter);
extern void parse_range(char **name, dbref *low_bound, dbref *high_bound);
extern int parse_thing_slash(dbref player, char *thing, char **after, dbref *it);
extern int get_obj_and_lock(dbref player, char *what, dbref *it, ATTR **attr, char *errmsg, char **bufc);
extern dbref where_is(dbref what);
extern dbref where_room(dbref what);
extern int locatable(dbref player, dbref it, dbref cause);
extern int nearby(dbref player, dbref thing);

/* object_locks.c */
extern bool boolexp_eval(dbref player, dbref thing, dbref from, BOOLEXP *b);
extern bool boolexp_eval_atr(dbref player, dbref thing, dbref from, char *key);
extern int could_doit(dbref player, dbref thing, int locknum);

/* object_locks_parse.c */
extern BOOLEXP *boolexp_alloc(void);
extern void boolexp_free(BOOLEXP *b);
extern BOOLEXP *boolexp_parse(dbref player, const char *buf, bool internal);

/* object_locks_unparse.c */
extern char *unparse_object_quiet(dbref loc);
extern void unparse_boolexp1(dbref player, BOOLEXP *b, char outer_type, int format, char *boolexp_buf, char **buftop);
extern char *unparse_boolexp_quiet(dbref player, BOOLEXP *b);
extern char *unparse_boolexp(dbref player, BOOLEXP *b);
extern char *unparse_boolexp_decompile(dbref player, BOOLEXP *b);
extern char *unparse_boolexp_function(dbref player, BOOLEXP *b);

/* object_match.c */
extern void init_mstate(void);
extern void promote_match(dbref what, int confidence);
extern void munge_space_for_match(const char *name);
extern void match_player(void);
extern dbref absolute_nref(char *str);
extern dbref absolute_name(int need_pound);
extern void match_absolute(void);
extern void match_numeric(void);
extern void match_me(void);
extern void match_home(void);
extern void match_here(void);
extern void match_list(dbref first, int local);
extern void match_possession(void);
extern void match_neighbor(void);
extern bool match_exit_internal(dbref loc, dbref baseloc, int local);
extern void match_exit(void);
extern void match_exit_with_parents(void);
extern void match_carried_exit(void);
extern void match_carried_exit_with_parents(void);
extern void match_master_exit(void);
extern void match_zone_exit(void);
extern void match_everything(int key);
extern dbref match_result(void);
extern dbref last_match_result(void);
extern dbref match_status(dbref player, dbref match);
extern dbref noisy_match_result(void);
extern void save_match_state(MSTATE *m_state);
extern void restore_match_state(MSTATE *m_state);
extern void init_match(dbref player, const char *name, int type);
extern void init_match_check_keys(dbref player, const char *name, int type);

/* object_messages.c */
extern char *master_attr(dbref player, dbref thing, int what, char **sargs, int nsargs, int *f_ptr);
extern void did_it(dbref player, dbref thing, int what, const char *def, int owhat, const char *odef, int awhat, int ctrl_flags, char *args[], int nargs, int msg_key);

/* object_names.c */
extern int ok_name(const char *name);
extern int ok_player_name(const char *name);
extern int ok_attr_name(const char *attrname);
extern int ok_password(const char *password, dbref player);
extern int ok_exit_name(const char *name);

/* object_notify.c */
extern int check_filter(dbref object, dbref player, int filter, const char *msg);
extern char *add_prefix(dbref object, dbref player, int prefix, const char *msg, const char *dflt);
extern char *dflt_from_msg(dbref sender, dbref sendloc);
extern void html_escape(const char *src, char *dest, char **destp);
extern void _notify_check_va(dbref target, dbref sender, int key, const char *format, va_list ap);
extern void notify_check(dbref target, dbref sender, int key, const char *format, ...) PRINTF_FORMAT(4, 5);
extern void notify_except(dbref loc, dbref player, dbref exception, int flags, const char *format, ...) PRINTF_FORMAT(5, 6);
extern void notify_except2(dbref loc, dbref player, dbref exc1, dbref exc2, int flags, const char *format, ...) PRINTF_FORMAT(6, 7);
extern void handle_ears(dbref thing, int could_hear, int can_hear);

/* object_powers.c */
extern int ph_any(dbref target, dbref player, POWER power, int fpowers, int reset);
extern int ph_god(dbref target, dbref player, POWER power, int fpowers, int reset);
extern int ph_wiz(dbref target, dbref player, POWER power, int fpowers, int reset);
extern int ph_wizroy(dbref target, dbref player, POWER power, int fpowers, int reset);
extern int ph_restrict_player(dbref target, dbref player, POWER power, int fpowers, int reset);
extern int ph_privileged(dbref target, dbref player, POWER power, int fpowers, int reset);
extern int ph_inherit(dbref target, dbref player, POWER power, int fpowers, int reset);
extern void init_powertab(void);
extern void display_powertab(dbref player);
extern POWERENT *find_power(dbref thing, const char *powername);
extern int decode_power(dbref player, char *powername, POWERSET *pset);
extern void power_set(dbref target, dbref player, char *power, int key);
extern int has_power(dbref player, dbref it, char *powername);
extern char *power_description(dbref player, dbref target);
extern void decompile_powers(dbref player, dbref thing, char *thingname);
extern int cf_power_access(int *vp, char *str, long extra, dbref player, char *cmd);

/* object_utils.c */
extern bool can_set_home(dbref player, dbref thing, dbref home);
extern dbref new_home(dbref player);
extern dbref clone_home(dbref player, dbref thing);
extern void update_newobjs(dbref player, dbref obj_num, int obj_type);
extern dbref insert_first(dbref head, dbref thing);
extern dbref remove_first(dbref head, dbref thing);
extern dbref reverse_list(dbref list);
extern int member(dbref thing, dbref list);

/**
 * @file object_prototypes.h
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Functions of the files object_*.c: flags, powers, locks, names, messages to objects
 * @ingroup object
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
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
#define REGEX_LIMIT 1000000		/*!< Work of a search in a function: some tens of ms at most */
#define REGEX_LIMIT_EACH 100000 /*!< The same for a search that is done for each attribute */

struct pcre2_real_code_8;
struct pcre2_real_match_data_8;
extern uint32_t regex_options(const char *pattern, const char *text);
extern int regex_search(const struct pcre2_real_code_8 *re, const char *text, size_t size, size_t start, uint32_t options, struct pcre2_real_match_data_8 *match, uint32_t limit);
extern int regexp_match(char *pattern, char *str, int case_opt, char *args[], int nargs);
extern char *cut_pattern(char *text);
extern char *matching_commands(dbref player, dbref thing, char *text, bool is_parent, int *count);
extern int atr_match(dbref thing, dbref player, char type, char *str, char *raw_str, int check_parents);
extern bool atr_match_hook(dbref thing, dbref player, char *text, const MATCHHOOK *hook);
extern int list_check(dbref thing, dbref player, char type, char *str, char *raw_str, int check_parent, int *stop_status);
extern int Hearer(dbref thing);

/* object_costs.c */
extern int canpayfees(dbref player, dbref who, int pennies, int quota, int objtype);
extern int payfor(dbref who, dbref cost);
extern int payfees(dbref who, int pennies, int quota, int objtype);
extern void giveto(dbref who, int pennies);

/* object_flags.c */
extern void init_flagtab(void);
extern int (*flag_handler(int set))(dbref, dbref, int, int, int);
extern FLAGENT *next_flag(const FLAGENT *fp);
extern FLAG *flagset_word(FLAGSET *fset, const FLAGENT *fp);
extern void display_flagtab(dbref player);
extern void flag_set(dbref target, dbref player, char *flag, int key);
extern char *decode_flags(dbref player, FLAGSET flagset);
extern bool hidden_from(dbref viewer, dbref player);
extern char *unparse_flags(dbref player, dbref thing);
extern int has_flag(dbref player, dbref it, char *flagname);
extern char *flag_description(dbref player, dbref target);
extern char *unparse_object_numonly(dbref target);
extern char *unparse_object(dbref player, dbref target, int obey_myopic);
extern int cf_flag_access(int *vp, char *str, long extra, dbref player, char *cmd);
extern int cf_flag_name(int *vp, char *str, long extra, dbref player, char *cmd);
extern int convert_flags(dbref player, char *flaglist, FLAGSET *fset, FLAG *p_type);
extern void decompile_flags(dbref player, dbref thing, char *thingname);

/* object_lifecycle.c */
extern dbref create_obj(dbref player, int objtype, const char *name, int cost);
extern dbref create_obj_from(dbref player, int objtype, const char *name, int cost, dbref source);
extern void destroy_obj(dbref player, dbref obj);
extern bool same_object(dbref thing, time_t created);
extern void do_freelist(dbref player, dbref cause, int key, char *str);
extern void make_freelist(void);
extern void divest_object(dbref thing);
extern void empty_obj(dbref obj);
extern void destroy_exit(dbref exit);
extern dbref free_number(void);
extern void object_copies_check(void);
extern void object_copies_load(void);
extern void keep_destroyed(dbref obj);
extern void keep_destroyed_end(void);
extern void do_recover(dbref player, dbref cause, int key, char *what, char *arg);
extern void do_snapshot(dbref player, dbref cause, int key, char *what, char *label);
extern bool flags_need_god(dbref thing);
extern bool powers_need_god(dbref thing);
extern void make_garbage(dbref obj);
extern void object_price(dbref obj, int *val, int *quota);
extern void destroy_room(dbref room);
extern void destroy_thing(dbref thing);
extern void destroy_player(dbref victim);
extern void purge_going(void);

/* object_locate.c */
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
extern int children_lock(int lock);
extern int lock_of_children(int attr);
extern char *object_lock(dbref thing, int lock, dbref *source);
extern int could_doit(dbref player, dbref thing, int locknum);

/* object_locks_parse.c */
extern BOOLEXP *boolexp_alloc(void);
extern void boolexp_free(BOOLEXP *b);
extern void boolexp_free_later(BOOLEXP *b);
extern BOOLEXP *boolexp_parse(dbref player, const char *buf, bool internal);

/* object_locks_unparse.c */
extern char *unparse_boolexp_quiet(dbref player, BOOLEXP *b);
extern char *unparse_boolexp(dbref player, BOOLEXP *b);
extern char *unparse_boolexp_decompile(dbref player, BOOLEXP *b);
extern char *unparse_boolexp_function(dbref player, BOOLEXP *b);

/* object_match.c */
extern void init_mstate(void);
extern void match_player(void);
extern void match_absolute(void);
extern void match_me(void);
extern void match_here(void);
extern void match_possession(void);
extern void match_neighbor(void);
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
extern void html_escape(const char *src, char *dest, char **destp);
extern void _notify_check_va(dbref target, dbref sender, int key, const char *format, va_list ap);
extern void notify_check(dbref target, dbref sender, int key, const char *format, ...) PRINTF_FORMAT(4, 5);
extern void notify_except(dbref loc, dbref player, dbref exception, int flags, const char *format, ...) PRINTF_FORMAT(5, 6);
extern void notify_except2(dbref loc, dbref player, dbref exc1, dbref exc2, int flags, const char *format, ...) PRINTF_FORMAT(6, 7);
extern void notify_except_list(dbref loc, dbref player, const dbref *except, int count, int flags, const char *message);
extern void handle_ears(dbref thing, int could_hear, int can_hear);

/* object_powers.c */
extern void init_powertab(void);
extern void display_powertab(dbref player);
extern int (*power_handler(int set))(dbref, dbref, int, int, int);
extern int decode_power(dbref player, char *powername, POWERSET *pset);
extern void power_set(dbref target, dbref player, char *power, int key);
extern int has_power(dbref player, dbref it, char *powername);
extern char *power_description(dbref player, dbref target);
extern void decompile_powers(dbref player, dbref thing, char *thingname);
extern int cf_power_access(int *vp, char *str, long extra, dbref player, char *cmd);

/* object_utils.c */
extern bool can_set_home(dbref player, dbref thing, dbref home);
extern bool is_within(dbref place, dbref thing);
extern dbref *copy_list(dbref first, int *count);
extern dbref way_home(dbref thing);
extern dbref new_home(dbref player);
extern dbref clone_home(dbref player, dbref thing);
extern void update_newobjs(dbref player, dbref obj_num, int obj_type);
extern dbref insert_first(dbref head, dbref thing);
extern dbref remove_first(dbref head, dbref thing);
extern dbref reverse_list(dbref list);
extern int member(dbref thing, dbref list);

/* object_module_flags.c */
extern void init_module_flags(void);
extern void init_module_powers(void);
extern FLAGENT *next_module_flag(const FLAGENT *fp);
extern POWERENT *next_module_power(const POWERENT *fp);
extern bool module_flag_is_loaded(const FLAGENT *fp);
extern bool module_power_is_loaded(const POWERENT *fp);
extern void module_flag_has_access(const FLAGENT *fp);
extern void module_power_has_access(const POWERENT *fp);
extern bool can_use_sql(dbref player);
extern void s_Module_flags(dbref thing, FLAG flags);
extern void s_Module_powers(dbref thing, POWER powers);
extern void set_module_flag(dbref thing, const MODULE_FLAG *flag, bool on);
extern bool register_flags(const char *module, MODULE_FLAG *table);
extern bool register_powers(const char *module, MODULE_POWER *table);
extern void move_old_module_bits(dbref thing);
extern FLAG old_flags2(dbref thing);
extern POWER old_powers(dbref thing);
extern POWER old_powers2(dbref thing);
extern bool module_bit_name(bool powers, dbref thing, int *last, char *buff);
extern bool set_module_bit_name(bool powers, dbref thing, const char *name);
extern bool module_flags_changed(void);
extern void module_flags_set_dirty(void);
extern bool module_flags_write(void);
extern void module_flags_read(void);


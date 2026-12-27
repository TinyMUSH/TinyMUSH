/**
 * @file cmd_prototypes.h
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Functions of the files cmd_*.c: the commands themselves
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2025 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#pragma once

#include <stdbool.h>
#include <stdio.h>

#include "constants.h"
#include "typedefs.h"
#include "macros.h"

/* cmd_addcommand.c */
extern void do_addcommand(dbref player, dbref cause, int key, char *name, char *command);
extern void do_listcommands(dbref player, dbref cause, int key, char *name);
extern void do_delcommand(dbref player, dbref cause, int key, char *name, char *command);

/* cmd_create.c */
extern void create_do_open(dbref player, dbref cause, int key, char *direction, char *links[], int nlinks);
extern void create_do_link(dbref player, dbref cause, int key, char *what, char *where);
extern void create_do_dig(dbref player, dbref cause, int key, char *name, char *args[], int nargs);
extern void create_do_clone(dbref player, dbref cause, int key, char *name, char *arg2);

/* cmd_create_object.c */
extern void create_do_parent(dbref player, dbref cause, int key, char *tname, char *pname);
extern void create_do_create(dbref player, dbref cause, int key, char *name, char *coststr);
extern void create_do_pcreate(dbref player, dbref cause, int key, char *name, char *pass);

/* cmd_decompile.c */
extern void do_decomp(dbref player, dbref cause, int key, char *name, char *qual);
extern void show_vrml_url(dbref thing, dbref loc);

/* cmd_destroy.c */
extern bool create_destroyable(dbref victim);
extern void create_do_destroy(dbref player, dbref cause, int key, char *what);

/* cmd_examine.c */
extern void debug_examine(dbref player, dbref thing);
extern void exam_wildattrs(dbref player, dbref thing, int do_parent, int is_special);
extern void do_examine(dbref player, dbref cause, int key, char *name);

/* cmd_flow.c */
extern void do_switch(dbref player, dbref cause, int key, char *expr, char *args[], int nargs, char *cargs[], int ncargs);
extern void do_end(dbref player, dbref cause, int key, char *condstr, char *cmdstr, char *args[], int nargs);
extern void do_comment(dbref player, dbref cause, int key);
extern void do_eval(dbref player, dbref cause, int key, char *str);
extern void do_include(dbref player, dbref cause, int key, char *object, char *argv[], int nargs, char *cargs[], int ncargs);
extern void bind_and_queue(dbref player, dbref cause, char *action, char *argstr, char *cargs[], int ncargs, int number, int now);
extern void do_dolist(dbref player, dbref cause, int key, char *list, char *command, char *cargs[], int ncargs);

/* cmd_help.c */
extern int helpmkindx_dump_entries(FILE *wfp, long pos, help_indx_list *entries);
extern int helpmkindx(dbref player, char *confcmd, char *helpfile);
extern int helpindex_read(HASHTAB *htab, char *filename);
extern void helpindex_load(dbref player);
extern void helpindex_init(void);
extern void help_write(dbref player, char *topic, HASHTAB *htab, char *filename, int eval);
extern void help_helper(dbref player, int hf_num, int eval, char *topic, char *buff, char **bufc);
extern void do_help(dbref player, dbref cause, int key, char *message);

/* cmd_hook.c */
extern void do_hook(dbref player, dbref cause, int key, char *cmdname, char *target);

/* cmd_look.c */
extern void view_atr(dbref player, dbref thing, ATTR *ap, char *raw_text, dbref aowner, int aflags, int skip_tag, int is_special);
extern void look_atrs1(dbref player, dbref thing, dbref othing, int check_exclude, int hash_insert, int is_special);
extern void look_atrs(dbref player, dbref thing, int check_parents, int is_special);
extern void look_simple(dbref player, dbref thing, int obey_terse);
extern void show_a_desc(dbref player, dbref loc, const char *msg);
extern void show_desc(dbref player, dbref loc, int key);
extern void look_in(dbref player, dbref loc, int key);
extern void look_here(dbref player, dbref thing, int key, int look_key);
extern void do_look(dbref player, dbref cause, int key, char *name);

/* cmd_look_content.c */
extern int did_attr(dbref player, dbref thing, int what);
extern void look_exits(dbref player, dbref loc, const char *exit_name);
extern void look_contents(dbref player, dbref loc, const char *contents_name, int style);
extern void do_score(dbref player, dbref cause, int key);
extern void do_inventory(dbref player, dbref cause, int key);
extern void do_entrances(dbref player, dbref cause, int key, char *name);

/* cmd_look_pretty.c */
extern void pairs_print(dbref player, char *atext, char *buff, char **bufc);
extern void pretty_format(char *dest, char **cp, char *p);
extern void pretty_print(char *dest, char *name, char *text);

/* cmd_mark.c */
extern void er_mark_disabled(dbref player);
extern void mark_place(dbref loc);
extern void do_floaters(dbref player, dbref cause, int key, char *name);
extern void do_markall(dbref player, dbref cause, int key);
extern void do_apply_marked(dbref player, dbref cause, int key, char *command, char *cargs[], int ncargs);

/* cmd_money.c */
extern void do_kill(dbref player, dbref cause, int key, char *what, char *costchar);
extern void give_thing(dbref giver, dbref recipient, int key, char *what);
extern void give_money(dbref giver, dbref recipient, int key, int amount);
extern void do_give(dbref player, dbref cause, int key, char *who, char *amnt);

/* cmd_move.c */
extern void process_leave_loc(dbref thing, dbref dest, dbref cause, int canhear, int hush);
extern void process_enter_loc(dbref thing, dbref src, dbref cause, int canhear, int hush);
extern void move_object(dbref thing, dbref dest);
extern void send_dropto(dbref thing, dbref player);
extern void process_sticky_dropto(dbref loc, dbref player);
extern void process_dropped_dropto(dbref thing, dbref player);
extern void move_via_generic(dbref thing, dbref dest, dbref cause, int hush);
extern void move_via_exit(dbref thing, dbref dest, dbref cause, dbref exit, int hush);
extern int move_via_teleport(dbref thing, dbref dest, dbref cause, int hush);
extern dbref find_var_dest(dbref player, dbref exit);
extern void move_exit(dbref player, dbref exit, int divest, const char *failmsg, int hush);
extern void do_move(dbref player, dbref cause, int key, char *direction);
extern void do_get(dbref player, dbref cause, int key, char *what);
extern void do_drop(dbref player, dbref cause, int key, char *name);
extern void do_enter_internal(dbref player, dbref thing, int quiet);
extern void do_enter(dbref player, dbref cause, int key, char *what);
extern void do_leave(dbref player, dbref cause, int key);

/* cmd_program.c */
extern void handle_prog(DESC *d, char *message);
extern int ok_program(dbref player, dbref doer);
extern void do_quitprog(dbref player, dbref cause, int key, char *name);
extern void do_prog(dbref player, dbref cause, int key, char *name, char *command);

/* cmd_quota.c */
extern void load_quota(int q_list[], dbref player, int qtype);
extern void save_quota(int q_list[], dbref player, int qtype);
extern void count_objquota(dbref player, int *aq, int *rq, int *eq, int *tq, int *pq);
extern void adjust_quota(dbref player, int qtype, int value, int key);
extern void mung_quotas(dbref player, int key, int value);
extern void show_quota(dbref player, dbref victim);
extern void show_quota_header(dbref player);
extern void do_quota(dbref player, dbref cause, int key, char *arg1, char *arg2);

/* cmd_redirect.c */
extern void do_redirect(dbref player, dbref cause, int key, char *from_name, char *to_name);

/* cmd_search.c */
extern int search_setup(dbref player, char *searchfor, SEARCH *parm);
extern void search_perform(dbref player, dbref cause, SEARCH *parm);
extern void search_mark(dbref player, int key);
extern void do_search(dbref player, dbref cause, int key, char *arg);
extern void do_find(dbref player, dbref cause, int key, char *name);

/* cmd_set.c */
extern dbref match_controlled(dbref player, const char *name);
extern dbref match_controlled_quiet(dbref player, const char *name);
extern dbref match_affected(dbref player, const char *name);
extern void do_unlink(dbref player, dbref cause, int key, char *name);
extern void do_set(dbref player, dbref cause, int key, char *name, char *flag);
extern void do_power(dbref player, dbref cause, int key, char *name, char *flag);
extern void do_trigger(dbref player, dbref cause, int key, char *object, char *argv[], int nargs);
extern void do_use(dbref player, dbref cause, int key, char *object);

/* cmd_set_attr.c */
extern void set_attr_internal(dbref player, dbref thing, int attrnum, char *attrtext, int key, char *buff, char **bufc);
extern void do_setattr(dbref player, dbref cause, int attrnum, char *name, char *attrtext);
extern void do_cpattr(dbref player, dbref cause, int key, char *oldpair, char *newpair[], int nargs);
extern void do_mvattr(dbref player, dbref cause, int key, char *what, char *args[], int nargs);
extern int parse_attrib(dbref player, char *str, dbref *thing, int *atr, int ok_structs);
extern void find_wild_attrs(dbref player, dbref thing, char *str, int check_exclude, int hash_insert, int get_locks, int ok_structs);
extern int parse_attrib_wild(dbref player, char *str, dbref *thing, int check_parents, int get_locks, int df_star, int ok_structs);
extern void do_edit(dbref player, dbref cause, int key, char *it, char *args[], int nargs);
extern void do_wipe(dbref player, dbref cause, int key, char *it);
extern void do_setvattr(dbref player, dbref cause, int key, char *arg1, char *arg2);

/* cmd_set_lock.c */
extern void do_lock(dbref player, dbref cause, int key, char *name, char *keytext);
extern void do_unlock(dbref player, dbref cause, int key, char *name);

/* cmd_set_name.c */
extern void do_name(dbref player, dbref cause, int key, const char *name, char *newname);
extern void set_player_aliases(dbref player, dbref target, char *oldalias, char *list, int aflags);
extern void do_alias(dbref player, dbref cause, int key, char *name, char *alias);
extern void do_reference(dbref player, dbref cause, int key, char *ref_name, char *obj_name);

/* cmd_set_owner.c */
extern void do_chzone(dbref player, dbref cause, int key, const char *name, const char *newobj);
extern void do_chown(dbref player, dbref cause, int key, char *name, char *newown);
extern int chown_all(dbref from_player, dbref to_player, dbref acting_player, int key);
extern void do_chownall(dbref player, dbref cause, int key, char *from, char *to);

/* cmd_speech.c */
extern int sp_ok(dbref player);
extern void say_shout(int target, const char *prefix, int flags, dbref player, char *message);
extern void do_think(dbref player, dbref cause, int key, char *message);
extern int check_speechformat(dbref player, dbref speaker, dbref loc, dbref thing, char *message, int key);
extern void format_speech(dbref player, dbref speaker, dbref loc, char *message, int key);
extern void do_say(dbref player, dbref cause, int key, char *message);
extern void page_return(dbref player, dbref target, const char *tag, int anum, const char *format, ...) PRINTF_FORMAT(5, 6);
extern int page_check(dbref player, dbref target);
extern void do_page(dbref player, dbref cause, int key, char *tname, char *message);
extern void do_reply_page(dbref player, dbref cause, int key, char *msg);
extern void whisper_pose(dbref player, dbref target, char *message);
extern void do_pemit_list(dbref player, char *list, const char *message, int do_contents);
extern void do_pemit(dbref player, dbref cause, int key, char *recipient, char *message);

/* cmd_stats.c */
extern int get_stats(dbref player, dbref who, STATS *info);
extern void do_stats(dbref player, dbref cause, int key, char *name);

/* cmd_sweep.c */
extern void sweep_check(dbref player, dbref what, int key, int is_loc);
extern void do_sweep(dbref player, dbref cause, int key, char *where);

/* cmd_verb.c */
extern void do_verb(dbref player, dbref cause, int key, char *victim_str, char *args[], int nargs);

/* cmd_wizard.c */
extern void do_teleport(dbref player, dbref cause, int key, char *arg1, char *arg2);
extern void do_force_prefixed(dbref player, dbref cause, int key, char *command, char *args[], int nargs);
extern void do_force(dbref player, dbref cause, int key, char *what, char *command, char *args[], int nargs);
extern void do_toad(dbref player, dbref cause, int key, char *toad, char *newowner);
extern void do_newpassword(dbref player, dbref cause, int key, char *name, char *password);
extern void do_boot(dbref player, dbref cause, int key, char *name);
extern void do_poor(dbref player, dbref cause, int key, char *arg1);
extern void do_cut(dbref player, dbref cause, int key, char *thing);
extern void do_motd(dbref player, dbref cause, int key, char *message);
extern void do_global(dbref player, dbref cause, int key, char *flag);
extern void do_restart(dbref player, dbref cause, int key);

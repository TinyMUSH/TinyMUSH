/**
 * @file cmd_prototypes.h
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Functions of the files cmd_*.c: the commands themselves
 * @ingroup cmd
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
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
extern void do_examine(dbref player, dbref cause, int key, char *name);

/* cmd_flow.c */
extern void do_switch(dbref player, dbref cause, int key, char *expr, char *args[], int nargs, char *cargs[], int ncargs);
extern void do_end(dbref player, dbref cause, int key, char *condstr, char *cmdstr, char *args[], int nargs);
extern void do_comment(dbref player, dbref cause, int key);
extern void do_eval(dbref player, dbref cause, int key, char *str);
extern void do_retry(dbref player, dbref cause, int key, char *condition, char *argv[], int nargs, char *cargs[], int ncargs);
extern void free_retry_args(char *args[], int nargs);
extern void do_include(dbref player, dbref cause, int key, char *object, char *argv[], int nargs, char *cargs[], int ncargs);
extern void bind_and_queue(dbref player, dbref cause, char *action, char *argstr, char *cargs[], int ncargs, int number, int now);
extern void do_dolist(dbref player, dbref cause, int key, char *list, char *command, char *cargs[], int ncargs);
extern void queue_notify(dbref player, dbref cause, char *cargs[], int ncargs);

/* cmd_walk.c */
extern void do_walk(dbref player, dbref cause, int key, char *what, char *where);
extern int walk_halt(dbref owner, dbref object);
extern void do_follow(dbref player, dbref cause, int key, char *what);
extern void follow_leader(dbref leader, dbref from, dbref way);
extern void follow_forget(dbref object);
extern void follow_list(dbref object, bool followers, char *buff, char **bufc);
extern void do_grep(dbref player, dbref cause, int key, char *what, char *pattern);
extern char *message_format(dbref thing, dbref speaker, const char *name, char *args[], int nargs);
extern void message_send(const MESSAGE *message, dbref player, dbref who);
extern void message_send_inside(const MESSAGE *message, dbref player, dbref place, const dbref *except, int count);
extern void do_message(dbref player, dbref cause, int key, char *list, char *args[], int nargs);
extern void do_message_format(dbref player, dbref cause, int key, char *what, char *text);
extern void walk_do_second(void);

/* cmd_help.c */
extern int helpmkindx(dbref player, char *confcmd, char *helpfile);
extern char *helpindex_path(const char *helpfile);
extern void helpindex_load(dbref player);
extern void helpindex_init(void);
extern const char *help_text_path(int number);
extern void help_helper(dbref player, int hf_num, int eval, char *topic, char *buff, char **bufc);
extern void help_search(int hf_num, const char *pattern, const char *separator, char *buff, char **bufc);
extern void do_help(dbref player, dbref cause, int key, char *message);

/* cmd_hook.c */
extern void do_hook(dbref player, dbref cause, int key, char *cmdname, char *target);

/* cmd_look.c */
extern void view_atr(dbref player, dbref thing, ATTR *ap, char *raw_text, dbref aowner, int aflags, int skip_tag, int is_special);
extern void look_atrs(dbref player, dbref thing, int check_parents, int is_special);
extern void show_desc(dbref player, dbref loc, int key);
extern void look_in(dbref player, dbref loc, int key);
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
extern void pretty_print(char *dest, char *name, char *text);

/* cmd_mark.c */
extern void er_mark_disabled(dbref player);
extern void do_floaters(dbref player, dbref cause, int key, char *name);
extern void do_markall(dbref player, dbref cause, int key);
extern void do_apply_marked(dbref player, dbref cause, int key, char *command, char *cargs[], int ncargs);

/* cmd_money.c */
extern void do_kill(dbref player, dbref cause, int key, char *what, char *costchar);
extern void do_give(dbref player, dbref cause, int key, char *who, char *amnt);

/* cmd_move.c */
extern void move_object(dbref thing, dbref dest);
extern void move_via_generic(dbref thing, dbref dest, dbref cause, int hush);
extern int move_via_teleport(dbref thing, dbref dest, dbref cause, int hush);
extern void move_exit(dbref player, dbref exit, int divest, const char *failmsg, int hush);
extern void do_move(dbref player, dbref cause, int key, char *direction);
extern void do_get(dbref player, dbref cause, int key, char *what);
extern void do_drop(dbref player, dbref cause, int key, char *name);
extern void do_enter_internal(dbref player, dbref thing, int quiet);
extern void do_enter(dbref player, dbref cause, int key, char *what);
extern void do_leave(dbref player, dbref cause, int key);

/* cmd_program.c */
extern void handle_prog(DESC *d, char *message);
extern void do_quitprog(dbref player, dbref cause, int key, char *name);
extern void do_prog(dbref player, dbref cause, int key, char *name, char *command);

/* cmd_quota.c */
extern void load_quota(int q_list[], dbref player, int qtype);
extern void save_quota(int q_list[], dbref player, int qtype);
extern void fix_remaining_quota(dbref player);
extern void do_quota(dbref player, dbref cause, int key, char *arg1, char *arg2);

/* cmd_redirect.c */
extern void do_redirect(dbref player, dbref cause, int key, char *from_name, char *to_name);

/* cmd_search.c */
extern int search_setup(dbref player, char *searchfor, SEARCH *parm);
extern void search_perform(dbref player, dbref cause, SEARCH *parm);
extern void do_search(dbref player, dbref cause, int key, char *arg);
extern void do_find(dbref player, dbref cause, int key, char *name);
extern void do_whereis(dbref player, dbref cause, int key, char *name);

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
extern int parse_attrib_wild(dbref player, char *str, dbref *thing, int check_parents, int get_locks, int df_star, int ok_structs);
extern void do_edit(dbref player, dbref cause, int key, char *it, char *args[], int nargs);
extern void do_wipe(dbref player, dbref cause, int key, char *it);
extern void do_setvattr(dbref player, dbref cause, int key, char *arg1, char *arg2);

/* cmd_set_lock.c */
extern void do_lock(dbref player, dbref cause, int key, char *name, char *keytext);
extern void do_unlock(dbref player, dbref cause, int key, char *name);

/* cmd_set_name.c */
extern void do_name(dbref player, dbref cause, int key, const char *name, char *newname);
extern void rename_object(dbref player, dbref thing, char *name);
extern void do_alias(dbref player, dbref cause, int key, char *name, char *alias);
extern void do_reference(dbref player, dbref cause, int key, char *ref_name, char *obj_name);

/* cmd_set_owner.c */
extern void do_chzone(dbref player, dbref cause, int key, const char *name, const char *newobj);
extern void do_chown(dbref player, dbref cause, int key, char *name, char *newown);
extern int chown_all(dbref from_player, dbref to_player, dbref acting_player, int key);
extern void do_chownall(dbref player, dbref cause, int key, char *from, char *to);

/* cmd_speech.c */
extern void do_think(dbref player, dbref cause, int key, char *message);
extern void do_say(dbref player, dbref cause, int key, char *message);
extern void do_page(dbref player, dbref cause, int key, char *tname, char *message);
extern void do_reply_page(dbref player, dbref cause, int key, char *msg);
extern void do_pemit_list(dbref player, char *list, const char *message, int do_contents, const MESSAGE *format);
extern void do_oemit_list(dbref player, char *list, const char *message, int flags, const MESSAGE *format);
extern void do_pemit(dbref player, dbref cause, int key, char *recipient, char *message);

/* cmd_stats.c */
extern int get_stats(dbref player, dbref who, STATS *info);
extern void do_stats(dbref player, dbref cause, int key, char *name);

/* cmd_sweep.c */
extern void do_scan(dbref player, dbref cause, int key, char *text);
extern void do_sweep(dbref player, dbref cause, int key, char *where);

/* cmd_verb.c */
extern void do_verb(dbref player, dbref cause, int key, char *victim_str, char *args[], int nargs);

/* cmd_warnings.c */
extern void do_warnings(dbref player, dbref cause, int key, char *name, char *list);
extern void do_wcheck(dbref player, dbref cause, int key, char *name);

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

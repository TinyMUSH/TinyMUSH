/**
 * @file player_prototypes.h
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Functions of the files player_*.c: players and their passwords
 * @ingroup player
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

/* player_cache.c */
extern void pcache_init(void);
extern void pcache_reload(dbref player);
extern void pcache_forget(dbref player);
extern void pcache_trim(void);
extern void pcache_sync(void);
extern int a_Queue(dbref player, int adj);
extern void s_Queue(dbref player, int val);
extern int QueueMax(dbref player);
extern int Pennies(dbref obj);
extern void s_Pennies(dbref obj, int howfew);

/* player_sshkeys.c */
extern int count_ssh_keys(dbref player);
extern dbref find_ssh_key(char *name, const char *data);
extern void do_sshkey(dbref player, dbref cause, int key, char *first, char *second);

/* player_main.c */
extern void record_login(dbref player, int isgood, char *ldate, char *lhost, char *lusername);
extern char *hash_password(const char *password);
extern bool new_password_setting(char *setting, size_t size);
extern bool is_password_hash(const char *stored);
extern dbref connect_player(char *name, char *password, char *host, char *username, char *ip_addr);
extern dbref create_player(char *name, char *password, dbref creator, int isrobot, int isguest);
extern bool is_password(dbref player, char *password);
extern void log_in_player(dbref player, char *ip_addr);
extern void do_password(dbref player, dbref cause, int key, char *oldpass, char *newpass);
extern void do_last(dbref player, dbref cause, int key, char *who);
extern int add_player_name(dbref player, char *name);
extern int delete_player_name(dbref player, char *name);
extern char *player_key(const char *name);
extern char *old_password(const char *password);
extern dbref lookup_player(dbref doer, char *name, int check_who);
extern void load_player_names(void);
extern void badname_add(char *bad_name);
extern void badname_remove(char *bad_name);
extern int badname_check(char *bad_name);
extern void badname_list(dbref player, const char *prefix);

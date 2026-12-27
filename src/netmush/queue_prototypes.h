/**
 * @file queue_prototypes.h
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Functions of the files queue_*.c: queue of commands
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

/* queue_entry.c */
extern void cque_delete_qentry(BQUE *qptr);
extern int cque_add_to(dbref doer, dbref player, int am, int attrnum);
extern void cque_give_que(BQUE *tmp);
extern void cque_remove_waitq(BQUE *qptr);

/* queue_exec.c */
extern int cque_qpid_next(void);
extern int cque_que_next(void);
extern void cque_do_second(void);
extern int cque_do_top(int ncmds);

/* queue_halt.c */
extern bool cque_que_want(BQUE *entry, dbref ptarg, dbref otarg);
extern int halt_que(dbref player, dbref object);
extern void cque_do_halt_pid(dbref player, dbref cause, int key, char *pidstr);
extern void cque_do_halt(dbref player, dbref cause, int key, char *target);

/* queue_list.c */
extern void cque_show_que(dbref player, int key, BQUE *queue, int *qtot, int *qent, int *qdel, dbref player_targ, dbref obj_targ, const char *header);
extern void cque_do_ps(dbref player, dbref cause, int key, char *target);
extern void cque_do_queue(dbref player, dbref cause, int key, char *arg);

/* queue_main.c */
extern BQUE *cque_setup_que(dbref player, dbref cause, char *command, char *args[], int nargs, GDATA *gargs);

/* queue_notify.c */
extern int cque_nfy_que(dbref player, dbref sem, int attr, int key, int count);
extern void cque_do_notify(dbref player, dbref cause, int key, char *what, char *count);

/* queue_wait.c */
extern void cque_wait_que(dbref player, dbref cause, int wait, dbref sem, int attr, char *command, char *args[], int nargs, GDATA *gargs);
extern void cque_do_wait_pid(dbref player, int key, char *pidstr, char *timestr);
extern void cque_do_wait(dbref player, dbref cause, int key, char *event, char *cmd, char *cargs[], int ncargs);

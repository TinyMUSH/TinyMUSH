/**
 * @file mail.h
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Interfaces and data structures for the PennMUSH-style mail subsystem
 * @ingroup modules
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 * @note This code was taken from Kalkin's DarkZone code, which was originally
 * taken from PennMUSH 1.50 p10, and has been heavily modified since being
 * included in MUX (and then being imported wholesale into 3.0).
 *
 */

#pragma once

/* Some of this isn't implemented yet, but heralds the future! */
#define M_ISREAD 0x0001 /*!< It was read */
#define M_CLEARED 0x0002 /*!< It will be removed */
#define M_URGENT 0x0004 /*!< Urgent */
#define M_MASS 0x0008 /*!< For many players */
#define M_SAFE 0x0010 /*!< It does not expire */
#define M_TAG 0x0040 /*!< Marked for the next command */
#define M_FORWARD 0x0080 /*!< Sent by a player who got it before */
/* 0x0100 - 0x0F00 reserved for folder numbers */
#define M_FMASK 0xF0FF /*!< All but the number of the folder */
/** Selection: all the messages */
#define M_ALL 0x1000      /* Used in mail_selectors */
/** Selection: those that were not read */
#define M_MSUNREAD 0x2000 /* Mail selectors */
#define M_REPLY 0x4000 /*!< Answer to another one */
/* 0x8000 available */

#define MAX_FOLDERS 15 /*!< Last folder */
#define FOLDER_NAME_LEN MBUF_SIZE /*!< Longest name of a folder */
#define FolderBit(f) (256 * (f)) /*!< Bits of a folder */

#define Urgent(m) (m->read & M_URGENT) /*!< Is it urgent? */
#define Mass(m) (m->read & M_MASS) /*!< Is it for many players? */
#define M_Safe(m) (m->read & M_SAFE) /*!< Does it never expire? */
#define Forward(m) (m->read & M_FORWARD) /*!< Was it sent by a player who got it before? */
#define Tagged(m) (m->read & M_TAG) /*!< Is it marked? */
#define Folder(m) ((m->read & ~M_FMASK) >> 8) /*!< Its folder */
#define Read(m) (m->read & M_ISREAD) /*!< Was it read? */
#define Cleared(m) (m->read & M_CLEARED) /*!< Will it be removed? */
#define Unread(m) (!Read(m)) /*!< Was it not read? */
#define All(ms) (ms.flags & M_ALL) /*!< Does the selection have all the messages? */
#define ExpMail(x) (Wizard(x)) /*!< Does the mail of this player never expire? */
#define Reply(m) (m->read & M_REPLY) /*!< Is it an answer? */

/** How many places to add to the list of the malias */
#define MA_INC 2 /* what interval to increase the malias list */

/** Line between two parts of the text */
#define DASH_LINE \
    "---------------------------------------------------------------------------"

/** For each message of each player */
#define MAIL_ITER_ALL(mp, thing)                             \
    for ((thing) = 0; (thing) < mushstate.db_top; (thing)++) \
        for (mp = (struct mail *)nhashfind((int)thing, &mod_mail_msg_htab); mp != NULL; mp = mp->next)

/* This macro requires you to put nextp = mp->next at
 * the beginning of the loop.
 */

/** The same, when the message can be removed: put `nextp = mp->next` at the start of the loop */
#define MAIL_ITER_SAFE(mp, thing, nextp)                     \
    for ((thing) = 0; (thing) < mushstate.db_top; (thing)++) \
        for (mp = (struct mail *)nhashfind((int)thing, &mod_mail_msg_htab); mp != NULL; mp = nextp)

typedef unsigned int mail_flag;

/** @brief Message */
struct mail
{
    struct mail *next; /*!< Next message of the same player, or NULL */
    struct mail *prev; /*!< Previous one, or NULL */
    dbref to; /*!< Player who has it */
    dbref from; /*!< Sender */
    int number; /*!< Number of its text: the copies of a message have the same */
    unsigned int id; /*!< For the API: it never changes, until the server restarts */
    char *time; /*!< Date, as a text */
    char *subject; /*!< Subject */
    char *tolist; /*!< Those who got it */
    char *cclist; /*!< Those who got a copy */
    char *bcclist; /*!< Those who got a hidden copy */
    int read; /*!< M_*, and the folder */
};

/** @brief Which messages a command is about */
struct mail_selector
{
    int low, high; /*!< First and last number, or 0 */
    mail_flag flags; /*!< M_* that they have */
    dbref player; /*!< Sender, or 0 */
    int days, day_comp; /*!< Age in days, or -1, and how to compare it: -1 less, 0 the same, 1 more */
};

typedef struct mail_entry MENT;
/** @brief Text of a message, which all its copies share */
struct mail_entry
{
    char *message; /*!< Text */
    int count; /*!< How many copies */
};

extern void set_player_folder(dbref, int);
extern struct malias *get_malias(dbref, char *);
extern bool load_malias(FILE *);
extern void save_malias(FILE *);
extern bool malias_read(FILE *);
extern void malias_write(FILE *);
extern void do_malias_chown(dbref, char *, char *);
extern void do_malias_desc(dbref, char *, char *);
extern void do_mail_quick(dbref, char *, char *);
extern void do_malias_rename(dbref, char *, char *);
extern void do_malias_adminlist(dbref);
extern void do_malias_delete(dbref, char *);
extern void do_malias_status(dbref);
extern void do_malias_create(dbref, char *, char *);
extern void do_malias_list(dbref, char *);
extern void do_malias_list_all(dbref);
extern void do_malias_add(dbref, char *, char *);
extern void do_malias_remove(dbref, char *, char *);


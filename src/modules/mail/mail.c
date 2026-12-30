/**
 * @file mail.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief PennMUSH-compatible in-game mail delivery and mailbox management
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

#include "config.h"

#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"

#include "mail.h"
#include "net_api_requests.h"

#include <ctype.h>
#include <limits.h>
#include <string.h>
#include <time.h>

/* --------------------------------------------------------------------------
 * Configuration.
 */

/** Flags of this module */
static MODULE_FLAG mod_mail_flags[] = {
    {"PLAYER_MAILS", '`', CA_GOD, CA_GOD | CA_NO_DECOMP, 0}, /*!< Mail message in progress */
    {NULL, 0, 0, 0, 0}};

#define Sending_Mail(x) Has_module_flag(x, mod_mail_flags[0])

#define MAIL_STATS 1     /* Mail stats */
#define MAIL_DSTATS 2    /* More mail stats */
#define MAIL_FSTATS 3    /* Even more mail stats */
#define MAIL_DEBUG 4     /* Various debugging options */
#define MAIL_NUKE 5      /* Nuke the post office */
#define MAIL_FOLDER 6    /* Do folder stuff */
#define MAIL_LIST 7      /* List @mail by time */
#define MAIL_READ 8      /* Read @mail message */
#define MAIL_CLEAR 9     /* Clear @mail message */
#define MAIL_UNCLEAR 10  /* Unclear @mail message */
#define MAIL_PURGE 11    /* Purge cleared @mail messages */
#define MAIL_FILE 12     /* File @mail in folders */
#define MAIL_TAG 13      /* Tag @mail messages */
#define MAIL_UNTAG 14    /* Untag @mail messages */
#define MAIL_FORWARD 15  /* Forward @mail messages */
#define MAIL_SEND 16     /* Send @mail messages in progress */
#define MAIL_EDIT 17     /* Edit @mail messages in progress */
#define MAIL_URGENT 18   /* Sends a @mail message as URGENT */
#define MAIL_ALIAS 19    /* Creates an @mail alias */
#define MAIL_ALIST 20    /* Lists @mail aliases */
#define MAIL_PROOF 21    /* Proofs @mail messages in progress */
#define MAIL_ABORT 22    /* Aborts @mail messages in progress */
#define MAIL_QUICK 23    /* Sends a quick @mail message */
#define MAIL_REVIEW 24   /* Reviews @mail sent to a player */
#define MAIL_RETRACT 25  /* Retracts @mail sent to a player */
#define MAIL_CC 26       /* Carbon copy */
#define MAIL_SAFE 27     /* Defines a piece of mail as safe. */
#define MAIL_REPLY 28    /* Replies to a message. */
#define MAIL_REPLYALL 29 /* Replies to all recipients of msg */
#define MAIL_TO 30       /* Set recipient list */
#define MAIL_BCC 31      /* Blind Carbon copy */
#define MAIL_QUOTE 0x100 /* Quote back original in the reply? */

/* Note that we don't use all hex for mail flags, because the upper 3 bits
 * of the switch word gets occupied by SW_<foo>.
 */

#define MALIAS_DESC 1   /* Describes a mail alias */
#define MALIAS_CHOWN 2  /* Changes a mail alias's owner */
#define MALIAS_ADD 3    /* Adds a player to an alias */
#define MALIAS_REMOVE 4 /* Removes a player from an alias */
#define MALIAS_DELETE 5 /* Deletes a mail alias */
#define MALIAS_RENAME 6 /* Renames a mail alias */
#define MALIAS_LIST 8   /* Lists mail aliases */
#define MALIAS_STATUS 9 /* Status of mail aliases */

MODVER mod_mail_version;

static unsigned int last_mail_id = 0;

HASHTAB mod_mail_msg_htab;

MODHASHES mod_mail_nhashtable[] = {
    {"Mail messages", &mod_mail_msg_htab, 50, 8},
    {NULL, NULL, 0, 0}};

struct mod_mail_confstorage
{
    int mail_expiration; /* Number of days to wait to delete mail */
    int mail_freelist;   /* The next free mail number */
    MENT *mail_list;     /* The mail database */
    int mail_db_top;     /* Like db_top */
    int mail_db_size;    /* Like db_size */
} mod_mail_config;

CONF mod_mail_conftable[] = {
    {(char *)"mail_expiration", cf_int, CA_GOD, CA_PUBLIC, &mod_mail_config.mail_expiration, 0},
    {NULL, NULL, 0, 0, NULL, 0}};

static int sign(int);
static void do_mail_flags(dbref, char *, mail_flag, int);
static void mail_changed(dbref);
static void send_mail(dbref, dbref, char *, char *, char *, char *, int, mail_flag, int);
static int player_folder(dbref);
static int parse_msglist(char *, struct mail_selector *, dbref);
static int mail_match(struct mail *, struct mail_selector, int);
static int parse_folder(dbref, char *);
static char *status_chars(struct mail *);
static char *status_string(struct mail *);
void add_folder_name(dbref, int, char *);
static int get_folder_number(dbref, char *);
void check_mail(dbref, int, int);
static char *get_folder_name(dbref, int);
static char *mail_list_time(char *);
static char *make_numlist(dbref, char *);
static char *make_namelist(dbref, char *);
static int mail_to_list(dbref, char *, char *, char *, char *, char *, int, int);
static void do_edit_msg(dbref, char *, char *);
static void do_mail_proof(dbref);
static void do_mail_to(dbref, char *, int);
static int do_expmail_start(dbref, char *, char *, char *);
static void do_expmail_stop(dbref, int);
static void do_expmail_abort(dbref);
struct mail *mail_fetch(dbref, int);

#define MALIAS_LEN 100

/* Highest message number accepted from the mail file */
#define MAIL_MAX_NUMBER 0xFFFFFF

struct malias
{
    int owner;
    char *name;
    char *desc;
    int numrecep;
    dbref list[MALIAS_LEN];
};

int ma_size = 0;
int ma_top = 0;

struct malias **malias;

static const char mail_missing[] = "MAIL: This mail message does not exist in the database. Please alert your admin.";

/**
 * @brief Name of a player found in a message or an alias
 *
 * The player may not exist anymore: the mail file and the database are separate files.
 */
static char *mail_name(dbref who)
{
    return Good_dbref(who) ? Name(who) : (char *)"*UNKNOWN*";
}

/**
 * @brief Is this player connected, as far as another one can see?
 *
 * @param who    Player
 * @param viewer Who looks
 */
static bool mail_connected(dbref who, dbref viewer)
{
    return Good_dbref(who) && Connected(who) && (!Hidden(who) || See_Hidden(viewer));
}

/*
 * Handling functions for the database of mail messages.
 */

/**
 * @brief We keep a database of mail text, so if we send a message to more than one player, we won't have to duplicate
 * the text
 */
static void mail_db_grow(int newtop)
{
    int newsize, i;
    MENT *newdb;

    if (newtop <= mod_mail_config.mail_db_top)
    {
        return;
    }

    if (newtop <= mod_mail_config.mail_db_size)
    {
        for (i = mod_mail_config.mail_db_top; i < newtop; i++)
        {
            mod_mail_config.mail_list[i].count = 0;
            mod_mail_config.mail_list[i].message = NULL;
        }

        mod_mail_config.mail_db_top = newtop;
        return;
    }

    if (newtop <= mod_mail_config.mail_db_size + 100)
    {
        newsize = mod_mail_config.mail_db_size + 100;
    }
    else
    {
        newsize = newtop;
    }

    newdb = (MENT *)XMALLOC((newsize + 1) * sizeof(MENT), "newdb");

    if (!newdb)
    {
        log_write_raw(1, "ABORT! mail.c, unable to malloc new db in mail_db_grow().\n");
        abort();
    }

    if (mod_mail_config.mail_list)
    {
        mod_mail_config.mail_list -= 1;
        memcpy((char *)newdb, (char *)mod_mail_config.mail_list,
               (mod_mail_config.mail_db_top + 1) * sizeof(MENT));
        XFREE(mod_mail_config.mail_list);
    }

    mod_mail_config.mail_list = newdb + 1;
    newdb = NULL;

    for (i = mod_mail_config.mail_db_top; i < newtop; i++)
    {
        mod_mail_config.mail_list[i].count = 0;
        mod_mail_config.mail_list[i].message = NULL;
    }

    mod_mail_config.mail_db_top = newtop;
    mod_mail_config.mail_db_size = newsize;
}

/** @brief Move the freelist to the first empty slot in the mail database */
static void make_mail_freelist(void)
{
    int i;

    for (i = 0; i < mod_mail_config.mail_db_top; i++)
    {
        if (mod_mail_config.mail_list[i].message == NULL)
        {
            mod_mail_config.mail_freelist = i;
            return;
        }
    }

    mail_db_grow(i + 1);
    mod_mail_config.mail_freelist = i;
}

/** @brief Adds a new text message to the mail database, and returns a unique number for that message */
static int add_mail_message(dbref player, char *message)
{
    int number;
    char *atrstr, *execstr, *bp, *str, *s;
    int aflags, alen;
    dbref aowner;

    if (!mod_mail_config.mail_list)
    {
        mail_db_grow(1);
    }

    atrstr = atr_get(player, A_SIGNATURE, &aowner, &aflags, &alen);
    execstr = bp = XMALLOC(LBUF_SIZE, "execstr");
    str = atrstr;
    eval_expression_string(execstr, &bp, player, player, player, EV_STRIP | EV_FCHECK | EV_EVAL, &str, (char **)NULL, 0);
    s = XMALLOC(LBUF_SIZE, "s");
    XSNPRINTF(s, LBUF_SIZE, "%s %s", message, execstr);

    /*
     * Look for a place after the signature: its softcode can send mail too.
     * Add an extra bit of protection here
     */
    while (mod_mail_config.mail_list[mod_mail_config.mail_freelist].message != NULL)
    {
        make_mail_freelist();
    }

    number = mod_mail_config.mail_freelist;
    mod_mail_config.mail_list[number].message = XSTRDUP(s, "mod_mail_config.mail_list[number].message");
    remove_link_codes(mod_mail_config.mail_list[number].message);
    XFREE(s);
    XFREE(atrstr);
    XFREE(execstr);
    make_mail_freelist();
    return number;
}

/** @brief Used for reading in old style messages from disk */
static int add_mail_message_nosig(char *message)
{
    int number;
    number = mod_mail_config.mail_freelist;

    if (!mod_mail_config.mail_list)
    {
        mail_db_grow(1);
    }

    mod_mail_config.mail_list[number].message = XSTRDUP(message, "mod_mail_config.mail_list[number].message");
    remove_link_codes(mod_mail_config.mail_list[number].message);
    make_mail_freelist();
    return number;
}

/**
 * @brief Used for reading messages in from disk which already have a number assigned to them
 *
 * @param message Text
 * @param number  Its number
 */
static void new_mail_message(char *message, int number)
{
    mod_mail_config.mail_list[number].message = XSTRDUP(message, "mod_mail_config.mail_list[number].message");
    remove_link_codes(mod_mail_config.mail_list[number].message);
}

/** @brief Increments the reference count for any particular message */
static void add_count(int number)
{
    mod_mail_config.mail_list[number].count++;
}

/** @brief Decrements the reference count for a message, and deletes the message if the counter reaches 0 */
static void delete_mail_message(int number)
{
    mod_mail_config.mail_list[number].count--;

    if (mod_mail_config.mail_list[number].count < 1)
    {
        XFREE_LATER(mod_mail_config.mail_list[number].message);
        mod_mail_config.mail_list[number].message = NULL;
        mod_mail_config.mail_list[number].count = 0;
    }
}

/**
 * @brief Returns the text for a particular number
 *
 * This text should NOT be modified.
 */
char *get_mail_message(int number)
{
    if (number < 0 || number >= mod_mail_config.mail_db_top || mod_mail_config.mail_list[number].message == NULL)
    {
        return (char *)mail_missing;
    }

    return mod_mail_config.mail_list[number].message;
}

/**
 * @brief Frees a message which is not in a list
 *
 * Softcode can do it in the middle of a command that uses it
 */
static void free_mail(struct mail *mp)
{
    XFREE_LATER(mp->subject);
    XFREE_LATER(mp->time);
    XFREE_LATER(mp->tolist);
    XFREE_LATER(mp->cclist);
    XFREE_LATER(mp->bcclist);
    XFREE_LATER(mp);
}

/**
 * @brief Removes a message from the mailbox of its recipient
 *
 * The recipient must not keep an empty entry in the hash table: new messages could not be added anymore.
 */
static void remove_mail(struct mail *mp)
{
    /* Already done, by the softcode that a command evaluated */
    if (mp->number < 0)
    {
        return;
    }

    if (mp->prev != NULL)
    {
        mp->prev->next = mp->next;
    }
    else if (mp->next != NULL)
    {
        nhashrepl((int)mp->to, (int *)mp->next, &mod_mail_msg_htab);
    }
    else
    {
        nhashdelete((int)mp->to, &mod_mail_msg_htab);
    }

    if (mp->next != NULL)
    {
        mp->next->prev = mp->prev;
    }

    delete_mail_message(mp->number);
    mp->number = -1;
    free_mail(mp);
}

/*-------------------------------------------------------------------------*
 *   User mail functions (these are called from core_main.c)
 *
 * do_mail - cases
 * do_mail_read - read messages
 * do_mail_list - list messages
 * do_mail_flags - tagging, untagging, clearing, unclearing of messages
 * do_mail_file - files messages into a new folder
 * do_mail_fwd - forward messages to another player(s)
 * do_mail_reply - reply to a message
 * do_mail_purge - purge cleared messages
 * do_mail_change_folder - change current folder
 *-------------------------------------------------------------------------*/

/**
 * @brief Change or rename a folder
 *
 * @param player  Who does it
 * @param fld     Folder
 * @param newname New name, or nothing to go to the folder
 */
void do_mail_change_folder(dbref player, char *fld, char *newname)
{
    int pfld;
    char *p;

    if (!fld || !*fld)
    {
        /*
         * Check mail in all folders
         */
        for (pfld = MAX_FOLDERS; pfld >= 0; pfld--)
            check_mail(player, pfld, 1);

        pfld = player_folder(player);
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "MAIL: Current folder is %d [%s].", pfld, get_folder_name(player, pfld));
        return;
    }

    pfld = parse_folder(player, fld);

    if (pfld < 0)
    {
        notify(player, "MAIL: What folder is that?");
        return;
    }

    if (newname && *newname)
    {
        /*
         * We're changing a folder name here
         */
        if (strlen(newname) > FOLDER_NAME_LEN)
        {
            notify(player, "MAIL: Folder name too long");
            return;
        }

        for (p = newname; p && *p; p++)
        {
            if (!isalnum((unsigned char)*p))
            {
                notify(player, "MAIL: Illegal folder name");
                return;
            }
        }

        add_folder_name(player, pfld, newname);
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "MAIL: Folder %d now named '%s'", pfld, newname);
    }
    else
    {
        /*
         * Set a new folder
         */
        set_player_folder(player, pfld);
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "MAIL: Current folder set to %d [%s].", pfld, get_folder_name(player, pfld));
    }
}

/**
 * @brief The command \@mail/tag: mark messages, for the next command
 *
 * @param player  Who types it
 * @param msglist Messages
 */
void do_mail_tag(dbref player, char *msglist)
{
    do_mail_flags(player, msglist, M_TAG, 0);
}

/**
 * @brief The command \@mail/safe: messages that do not expire
 *
 * @param player  Who types it
 * @param msglist Messages
 */
void do_mail_safe(dbref player, char *msglist)
{
    do_mail_flags(player, msglist, M_SAFE, 0);
}

/**
 * @brief The command \@mail/clear: messages to delete at the next purge
 *
 * @param player  Who types it
 * @param msglist Messages
 */
void do_mail_clear(dbref player, char *msglist)
{
    do_mail_flags(player, msglist, M_CLEARED, 0);
}

/**
 * @brief The command \@mail/untag
 *
 * @param player  Who types it
 * @param msglist Messages
 */
void do_mail_untag(dbref player, char *msglist)
{
    do_mail_flags(player, msglist, M_TAG, 1);
}

/**
 * @brief The command \@mail/unclear
 *
 * @param player  Who types it
 * @param msglist Messages
 */
void do_mail_unclear(dbref player, char *msglist)
{
    do_mail_flags(player, msglist, M_CLEARED, 1);
}

/**
 * @brief Adjust the flags of a set of messages
 *
 * @param player  Who does it
 * @param msglist Messages
 * @param flag    M_*
 * @param negate  Remove the flag
 */
static void do_mail_flags(dbref player, char *msglist, mail_flag flag, int negate)
{
    struct mail *mp;
    struct mail_selector ms;
    int i = 0, j = 0, folder;

    if (!parse_msglist(msglist, &ms, player))
    {
        return;
    }

    folder = player_folder(player);

    for (mp = (struct mail *)nhashfind((int)player, &mod_mail_msg_htab);
         mp; mp = mp->next)
    {
        if (All(ms) || (Folder(mp) == folder))
        {
            i++;

            if (mail_match(mp, ms, i))
            {
                j++;

                if (negate)
                {
                    mp->read &= ~flag;
                }
                else
                {
                    mp->read |= flag;
                }

                switch (flag)
                {
                case M_TAG:
                    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "MAIL: Msg #%d %s.", i, negate ? "untagged" : "tagged");
                    break;

                case M_CLEARED:
                    if (Unread(mp) && !negate)
                    {
                        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "MAIL: Unread Msg #%d cleared! Use @mail/unclear %d to recover.", i, i);
                    }
                    else
                    {
                        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "MAIL: Msg #%d %s.", i, negate ? "uncleared" : "cleared");
                    }

                    break;

                case M_SAFE:
                    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "MAIL: Msg #%d marked safe.", i);
                    break;
                }
            }
        }
    }

    if (!j)
    {
        /*
         * ran off the end of the list without finding anything
         */
        notify(player, "MAIL: You don't have any matching messages!");
    }
}

/**
 * @brief Change a message's folder
 *
 * @param player  Who does it
 * @param msglist Messages
 * @param folder  New folder
 */
void do_mail_file(dbref player, char *msglist, char *folder)
{
    struct mail *mp;
    struct mail_selector ms;
    int foldernum, origfold;
    int i = 0, j = 0;

    if (!parse_msglist(msglist, &ms, player))
    {
        return;
    }

    if ((foldernum = parse_folder(player, folder)) == -1)
    {
        notify(player, "MAIL: Invalid folder specification");
        return;
    }

    origfold = player_folder(player);

    for (mp = (struct mail *)nhashfind((int)player, &mod_mail_msg_htab);
         mp; mp = mp->next)
    {
        if (All(ms) || (Folder(mp) == origfold))
        {
            i++;

            if (mail_match(mp, ms, i))
            {
                j++;
                mp->read &= M_FMASK; /*
                                      * Clear the folder
                                      */
                mp->read |= FolderBit(foldernum);
                notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "MAIL: Msg %d filed in folder %d", i, foldernum);
            }
        }
    }

    if (!j)
    {
        /*
         * ran off the end of the list without finding anything
         */
        notify(player, "MAIL: You don't have any matching messages!");
    }
}

/** @brief Print a mail message(s) */
void do_mail_read(dbref player, char *msglist)
{
    struct mail *mp;
    const char *msgtext;
    char *status, *names, *ccnames;
    struct mail_selector ms;
    int i = 0, j = 0, folder;
    if (!parse_msglist(msglist, &ms, player))
    {
        return;
    }

    folder = player_folder(player);

    for (mp = (struct mail *)nhashfind((int)player, &mod_mail_msg_htab);
         mp; mp = mp->next)
    {
        if (Folder(mp) == folder)
        {
            i++;

            if (mail_match(mp, ms, i))
            {
                /*
                 * Read it
                 */
                j++;
                msgtext = get_mail_message(mp->number);
                notify(player, DASH_LINE);
                status = status_string(mp);
                names = make_namelist(player, (char *)mp->tolist);
                ccnames = make_namelist(player, (char *)mp->cclist);
                notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%-3d         From:  %-*s  At: %-25s  %s\r\nFldr   : %-2d Status: %s\r\nTo     : %-*s", i, FIELD(mail_name(mp->from), mushconf.player_name_length - 6), mp->time, mail_connected(mp->from, player) ? " (Conn)" : "      ", folder, status, FIELD(names, 65));

                if (*ccnames)
                    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Cc     : %-*s", FIELD(ccnames, 65));

                notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Subject: %-*s", FIELD(mp->subject, 65));
                XFREE(names);
                XFREE(ccnames);
                XFREE(status);
                notify(player, DASH_LINE);
                if (msgtext)
                {
                    notify(player, msgtext);
                }
                notify(player, DASH_LINE);

                if (Unread(mp))
                {
                    /* mark message as read */
                    mp->read |= M_ISREAD;
                }
            }
        }
    }

    if (!j)
    {
        /*
         * ran off the end of the list without finding anything
         */
        notify(player, "MAIL: You don't have that many matching messages!");
    }
}

/**
 * @brief The command \@mail/retract: take back messages that the recipient did not read
 *
 * @param player  Who types it
 * @param name    Recipient
 * @param msglist Messages
 */
void do_mail_retract(dbref player, char *name, char *msglist)
{
    dbref target;
    struct mail *mp, *nextp;
    struct mail_selector ms;
    int i = 0, j = 0;
    target = lookup_player(player, name, 1);

    if (target == NOTHING)
    {
        notify(player, "MAIL: No such player.");
        return;
    }

    if (!parse_msglist(msglist, &ms, player))
    {
        return;
    }

    for (mp = (struct mail *)nhashfind((int)target, &mod_mail_msg_htab);
         mp; mp = nextp)
    {
        if (mp->from == player)
        {
            i++;

            if (mail_match(mp, ms, i))
            {
                j++;

                if (Unread(mp))
                {
                    nextp = mp->next;
                    remove_mail(mp);
                    notify(player, "MAIL: Mail retracted.");
                }
                else
                {
                    notify(player, "MAIL: That message has been read.");
                    nextp = mp->next;
                }
            }
            else
            {
                nextp = mp->next;
            }
        }
        else
        {
            nextp = mp->next;
        }
    }

    if (!j)
    {
        /*
         * ran off the end of the list without finding anything
         */
        notify(player, "MAIL: No matching messages.");
    }
}

/**
 * @brief The command \@mail/review: show the messages that the player sent
 *
 * @param player  Who types it
 * @param name    Recipient, or `all`
 * @param msglist Messages, or nothing for a list
 */
void do_mail_review(dbref player, char *name, char *msglist)
{
    struct mail *mp;
    struct mail_selector ms;
    int i = 0, j = 0;
    dbref target, thing;
    char *status, *names, *ccnames, *bccnames;
    int all = 0;

    if (!*name || !strcmp(name, "all"))
    {
        target = player;
        all = 1;
    }
    else
    {
        target = lookup_player(player, name, 1);

        if (target == NOTHING)
        {
            notify(player, "MAIL: No such player.");
            return;
        }
    }

    if (!msglist || !*msglist)
    {
        /* no specific list of messages to review -- either see all to
         * one player, or all sent
         */
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%.*s   MAIL: %s   %.*s", (int)(63 - utf8_columns(Name(target))) >> 1, "--------------------------------", Name(target), (int)(64 - utf8_columns(Name(target))) >> 1, "--------------------------------");

        if (all)
        {
            /* ok, review all sent messages */
            MAIL_ITER_ALL(mp, thing)
            {
                if (mp->from == player)
                {
                    i++;
                    /*
                     * list it
                     */
                    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "[%s] %-3d (%4d) To: %-*s Sub: %.*s", status_chars(mp), i, (int)strlen(get_mail_message(mp->number)), FIELD(Name(mp->to), mushconf.player_name_length - 6), (int)utf8_fit(mp->subject, 25), mp->subject);
                }
            }
        }
        else
        {
            /* review all messages we sent to the target */
            for (mp = (struct mail *)nhashfind((int)target, &mod_mail_msg_htab); mp; mp = mp->next)
            {
                if (mp->from == player)
                {
                    i++;
                    /*
                     * list it
                     */
                    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "[%s] %-3d (%4d) To: %-*s Sub: %.*s", status_chars(mp), i, (int)strlen(get_mail_message(mp->number)), FIELD(Name(mp->to), mushconf.player_name_length - 6), (int)utf8_fit(mp->subject, 25), mp->subject);
                }
            }
        }

        notify(player, DASH_LINE);
    }
    else
    {
        /* specific list of messages, either chosen from all our sent
         * messages, or from messages sent to a particular player
         */
        if (!parse_msglist(msglist, &ms, player))
        {
            return;
        }

        if (all)
        {
            /* ok, choose messages from among all sent */
            MAIL_ITER_ALL(mp, thing)
            {
                if (mp->from == player)
                {
                    i++;

                    if (mail_match(mp, ms, i))
                    {
                        /*
                         * Read it
                         */
                        j++;
                        status = status_string(mp);
                        names = make_namelist(player, (char *)mp->tolist);
                        ccnames = make_namelist(player, (char *)mp->cclist);
                        bccnames = make_namelist(player, (char *)mp->bcclist);
                        notify(player, DASH_LINE);
                        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%-3d         From:  %-*s  At: %-25s\r\nFldr   : %-2d Status: %s\r\nTo     : %-*s", i, FIELD(mail_name(mp->from), mushconf.player_name_length - 6), mp->time, 0, status, FIELD(names, 65));

                        if (*ccnames)
                            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Cc     : %-*s", FIELD(ccnames, 65));

                        if (*bccnames)
                            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Bcc    : %-*s", FIELD(bccnames, 65));

                        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Subject: %-*s", FIELD(mp->subject, 65));
                        XFREE(status);
                        XFREE(names);
                        XFREE(ccnames);
                        XFREE(bccnames);
                        notify(player, DASH_LINE);
                        notify(player, get_mail_message(mp->number));
                        notify(player, DASH_LINE);
                    }
                }
            }
        }
        else
        {
            /* choose messages from among those sent to a
             * particular player
             */
            for (mp = (struct mail *)nhashfind((int)target, &mod_mail_msg_htab); mp; mp = mp->next)
            {
                if (mp->from == player)
                {
                    i++;

                    if (mail_match(mp, ms, i))
                    {
                        /*
                         * Read it
                         */
                        j++;
                        status = status_string(mp);
                        names = make_namelist(player, (char *)mp->tolist);
                        ccnames = make_namelist(player, (char *)mp->cclist);
                        bccnames = make_namelist(player, (char *)mp->bcclist);
                        notify(player, DASH_LINE);
                        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%-3d         From:  %-*s  At: %-25s\r\nFldr   : %-2d Status: %s\r\nTo     : %-*s", i, FIELD(mail_name(mp->from), mushconf.player_name_length - 6), mp->time, 0, status, FIELD(names, 65));

                        if (*ccnames)
                            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Cc     : %-*s", FIELD(ccnames, 65));

                        if (*bccnames)
                            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Bcc    : %-*s", FIELD(bccnames, 65));

                        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Subject: %-*s", FIELD(mp->subject, 65));
                        XFREE(status);
                        XFREE(names);
                        XFREE(ccnames);
                        XFREE(bccnames);
                        notify(player, DASH_LINE);
                        notify(player, get_mail_message(mp->number));
                        notify(player, DASH_LINE);
                    }
                }
            }
        }

        if (!j)
        {
            /*
             * ran off the end of the list without finding
             * anything
             */
            notify(player, "MAIL: You don't have that many matching messages!");
        }
    }
}

/**
 * @brief The command \@mail/list
 *
 * @param player  Who types it
 * @param msglist Messages
 * @param sub     Show the subjects, or else the dates
 */
void do_mail_list(dbref player, char *msglist, int sub)
{
    struct mail *mp;
    struct mail_selector ms;
    int i = 0, folder;
    char *time;

    if (!parse_msglist(msglist, &ms, player))
    {
        return;
    }

    folder = player_folder(player);
    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "--------------------------%s   MAIL: Folder %d   ----------------------------", ((folder > 9) ? "" : "-"), folder);

    for (mp = (struct mail *)nhashfind((int)player, &mod_mail_msg_htab);
         mp; mp = mp->next)
    {
        if (Folder(mp) == folder)
        {
            i++;

            if (mail_match(mp, ms, i))
            {
                /*
                 * list it
                 */
                time = mail_list_time(mp->time);

                if (sub)
                    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "[%s] %-3d (%4d) From: %-*s Sub: %.*s", status_chars(mp), i, (int)strlen(get_mail_message(mp->number)), FIELD(mail_name(mp->from), mushconf.player_name_length - 6), (int)utf8_fit(mp->subject, 25), mp->subject);
                else
                    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "[%s] %-3d (%4d) From: %-*s At: %s %s", status_chars(mp), i, (int)strlen(get_mail_message(mp->number)), FIELD(mail_name(mp->from), mushconf.player_name_length - 6), time, (mail_connected(mp->from, player) ? "Conn" : " "));

                XFREE(time);
            }
        }
    }

    notify(player, DASH_LINE);
}

/**
 * @brief Remove the seconds from a date
 *
 * @param the_time Date of a message
 * @return Date, to free with XFREE()
 */
static char *mail_list_time(char *the_time)
{
    char *new;
    char *p, *q;
    int i;
    p = (char *)the_time;
    q = new = XMALLOC(LBUF_SIZE, "new");

    if (!p || !*p)
    {
        *new = '\0';
        return new;
    }

    /*
     * Format of the_time is: day mon dd hh:mm:ss yyyy
     */
    /*
     * Chop out :ss
     */
    for (i = 0; i < 16; i++)
    {
        if (*p)
            *q++ = *p++;
    }

    for (i = 0; i < 3; i++)
    {
        if (*p)
            p++;
    }

    for (i = 0; i < 5; i++)
    {
        if (*p)
            *q++ = *p++;
    }

    *q = '\0';
    return new;
}

/** @brief The command \@mail/purge: remove the messages marked by \@mail/clear */
void do_mail_purge(dbref player)
{
    struct mail *mp, *nextp;

    /*
     * Go through player's mail, and remove anything marked cleared
     */
    for (mp = (struct mail *)nhashfind((int)player, &mod_mail_msg_htab);
         mp; mp = nextp)
    {
        if (Cleared(mp))
        {
            nextp = mp->next;
            remove_mail(mp);
        }
        else
        {
            nextp = mp->next;
        }
    }

    notify(player, "MAIL: Mailbox purged.");
}

/** @brief Add flags to those of the message that a player writes. */
static void add_mail_flags(dbref player, int flags)
{
    dbref aowner;
    int aflags, alen;
    char *text = atr_get(player, A_MAILFLAGS, &aowner, &aflags, &alen);

    flags |= (int)strtol(text, NULL, 10);
    XSNPRINTF(text, LBUF_SIZE, "%d", flags);
    atr_add_raw(player, A_MAILFLAGS, text);
    XFREE(text);
}

/**
 * @brief The command \@mail/fwd: start a message with the text of another one
 *
 * @param player Who types it
 * @param msg    Number of the message
 * @param tolist Recipients
 */
void do_mail_fwd(dbref player, char *msg, char *tolist)
{
    struct mail *mp;
    int num, mail_ok;
    char *s;

    if (Sending_Mail(player))
    {
        notify(player, "MAIL: Mail message already in progress.");
        return;
    }

    if (!msg || !*msg)
    {
        notify(player, "MAIL: No message list.");
        return;
    }

    if (!tolist || !*tolist)
    {
        notify(player, "MAIL: To whom should I forward?");
        return;
    }

    num = atoi(msg);

    if (!num)
    {
        notify(player, "MAIL: I don't understand that message number.");
        return;
    }

    mp = mail_fetch(player, num);

    if (!mp)
    {
        notify(player, "MAIL: You can't forward non-existent messages.");
        return;
    }

    s = XMALLOC(LBUF_SIZE, "s");
    XSNPRINTF(s, LBUF_SIZE, "%s (fwd from %s)", mp->subject, mail_name(mp->from));
    mail_ok = do_expmail_start(player, tolist, NULL, s);
    XFREE(s);

    if (mail_ok)
    {
        atr_add_raw(player, A_MAILMSG, get_mail_message(mp->number));
        add_mail_flags(player, M_FORWARD);
    }
}

/**
 * @brief The command \@mail/reply
 *
 * @param player Who types it
 * @param msg    Number of the message
 * @param all    Also answer to the other recipients
 * @param key    MAIL_QUOTE to put the text of the message in the answer
 */
void do_mail_reply(dbref player, char *msg, int all, int key)
{
    struct mail *mp;
    int num, mail_ok;
    char *ccnames, *bp, *p, *oldlist, *tokst, *s;
    char tolist_buf[LBUF_SIZE];

    if (Sending_Mail(player))
    {
        notify(player, "MAIL: Mail message already in progress.");
        return;
    }

    if (!msg || !*msg)
    {
        notify(player, "MAIL: No message list.");
        return;
    }

    num = atoi(msg);

    if (!num)
    {
        notify(player, "MAIL: I don't understand that message number.");
        return;
    }

    mp = mail_fetch(player, num);

    if (!mp)
    {
        notify(player, "MAIL: You can't reply to non-existent messages.");
        return;
    }

    ccnames = NULL;

    if (all)
    {
        bp = oldlist = XMALLOC(LBUF_SIZE, "oldlist");
        XSAFELBSTR((char *)mp->tolist, oldlist, &bp);

        if (*mp->cclist)
            XSAFESPRINTF(oldlist, &bp, " %s", mp->cclist);

        bp = ccnames = XMALLOC(LBUF_SIZE, "ccnames");

        for (p = strtok_r(oldlist, " ", &tokst);
             p != NULL;
             p = strtok_r(NULL, " ", &tokst))
        {
            if (bp != ccnames)
            {
                XSAFELBCHR(' ', ccnames, &bp);
            }

            if (*p == '*')
            {
                /* The alias may belong to the sender only */
                if (get_malias(player, p))
                {
                    XSAFELBSTR(p, ccnames, &bp);
                }
                else
                {
                    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "MAIL: You cannot use the alias '%s', its members will not receive the reply.", p);
                }
            }
            else if (atoi(p) != mp->from && Good_obj(atoi(p)) && isPlayer(atoi(p)))
            {
                XSAFESPRINTF(ccnames, &bp, "#%d", atoi(p));
            }
        }

        XFREE(oldlist);
    }

    /* In a list of recipients, a number is a message: its sender gets the reply */
    XSNPRINTF(tolist_buf, LBUF_SIZE, "%d", num);
    s = XMALLOC(LBUF_SIZE, "s");

    if (strncmp(mp->subject, "Re:", 3))
    {
        XSNPRINTF(s, LBUF_SIZE, "Re: %s", mp->subject);
        mail_ok = do_expmail_start(player, tolist_buf, ccnames, s);
    }
    else
    {
        XSNPRINTF(s, LBUF_SIZE, "%s", mp->subject);
        mail_ok = do_expmail_start(player, tolist_buf, ccnames, s);
    }

    if (mail_ok)
    {
        if (key & MAIL_QUOTE)
        {
            XSNPRINTF(s, LBUF_SIZE, "On %s, %s wrote:\r\n\r\n%s\r\n\r\n********** End of included message from %s\r\n", mp->time, mail_name(mp->from), get_mail_message(mp->number), mail_name(mp->from));
            atr_add_raw(player, A_MAILMSG, s);
        }

        add_mail_flags(player, M_REPLY);
    }

    XFREE(s);

    if (ccnames)
    {
        XFREE(ccnames);
    }
}

/*-------------------------------------------------------------------------*
 *   Admin mail functions
 *
 * do_mail_nuke - clear & purge mail for a player, or all mail in db.
 * do_mail_debug - fix mail with a sledgehammer
 * do_mail_stats - stats on mail for a player, or for all db.
 *-------------------------------------------------------------------------*/

/**
 * @brief Find a message by its number in the current folder
 *
 * @param player Owner of the message
 * @param num    Its number
 * @return The message, or NULL
 */
struct mail *mail_fetch(dbref player, int num)
{
    struct mail *mp;
    int i = 0, folder = player_folder(player);

    for (mp = (struct mail *)nhashfind((int)player, &mod_mail_msg_htab);
         mp; mp = mp->next)
    {
        if (Folder(mp) == folder)
        {
            i++;

            if (i == num)
                return mp;
        }
    }

    return NULL;
}

/**
 * @brief Returns count of read, unread, & cleared messages as rcount, ucount, ccount
 *
 * @param player Who does it
 * @param folder Folder
 * @param rcount Gets the messages read
 * @param ucount Those not read
 * @param ccount Those cleared
 */
void count_mail(dbref player, int folder, int *rcount, int *ucount, int *ccount)
{
    struct mail *mp;
    int rc, uc, cc;
    cc = rc = uc = 0;

    for (mp = (struct mail *)nhashfind((int)player, &mod_mail_msg_htab);
         mp; mp = mp->next)
    {
        if (Folder(mp) == folder)
        {
            if (Read(mp))
                rc++;
            else
                uc++;

            if (Cleared(mp))
                cc++;
        }
    }

    *rcount = rc;
    *ucount = uc;
    *ccount = cc;
}

/**
 * @brief Count the urgent messages that are not read
 *
 * @param player Player
 * @param folder Folder
 * @param ucount Result
 */
void urgent_mail(dbref player, int folder, int *ucount)
{
    struct mail *mp;
    int uc;
    uc = 0;

    for (mp = (struct mail *)nhashfind((int)player, &mod_mail_msg_htab);
         mp; mp = mp->next)
    {
        if (Folder(mp) == folder)
        {
            if (!(Read(mp)) && (Urgent(mp)))
                uc++;
        }
    }

    *ucount = uc;
}

/**
 * @brief Put a message in the mailbox of a player, and tell them
 *
 * @param player  Who sends it
 * @param target  Recipient
 * @param tolist  All the recipients
 * @param cclist  Those who get a copy
 * @param bcclist Those who get a hidden copy
 * @param subject Subject
 * @param number  Number of the text in the mail database
 * @param flags   M_*
 * @param silent  Tell nothing to the sender
 */
static void send_mail(dbref player, dbref target, char *tolist, char *cclist, char *bcclist, char *subject, int number, mail_flag flags, int silent)
{
    struct mail *newp;
    struct mail *mp;
    time_t tt;
    char tbuf1[30];

    if (!Good_obj(target) || !isPlayer(target))
    {
        notify(player, "MAIL: You cannot send mail to non-existent people.");
        return;
    }

    tt = time(NULL);
    XSTRCPY(tbuf1, ctime(&tt));
    tbuf1[strlen(tbuf1) - 1] = '\0'; /*
                                      * whack the newline
                                      */
    /*
     * initialize the appropriate fields
     */
    newp = (struct mail *)XMALLOC(sizeof(struct mail), "newp");
    newp->to = target;
    newp->id = ++last_mail_id;
    newp->from = player;
    newp->tolist = XSTRDUP(tolist, "newp->tolist");

    if (!cclist)
    {
        newp->cclist = XSTRDUP("", "newp->cclist");
    }
    else
    {
        newp->cclist = XSTRDUP(cclist, "newp->cclist");
    }

    if (!bcclist)
    {
        newp->bcclist = XSTRDUP("", "newp->bcclist");
    }
    else
    {
        newp->bcclist = XSTRDUP(bcclist, "newp->bcclist");
    }

    newp->number = number;
    add_count(number);
    newp->time = XSTRDUP(tbuf1, "newp->time");
    newp->subject = XSTRDUP(subject, "newp->subject");
    newp->read = flags & M_FMASK; /*
                                   * Send to folder 0
                                   */

    /*
     * if this is the first message, it is the head and the tail
     */
    if (!nhashfind((int)target, &mod_mail_msg_htab))
    {
        nhashadd((int)target, (int *)newp, &mod_mail_msg_htab);
        newp->next = NULL;
        newp->prev = NULL;
    }
    else
    {
        for (mp = (struct mail *)nhashfind((int)target, &mod_mail_msg_htab);
             mp->next; mp = mp->next)
            ;

        mp->next = newp;
        newp->next = NULL;
        newp->prev = mp;
    }

    /*
     * notify people
     */
    if (!silent)
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "MAIL: You sent your message to %s.", Name(target));

    notify_check(target, target, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "MAIL: You have a new message from %s.", Name(player));
    mail_changed(target);
    did_it(player, target, A_MAIL, NULL, A_NULL, NULL, A_AMAIL, 0,
           (char **)NULL, 0, 0);
    return;
}

/** @brief The command \@mail/nuke: remove all the messages of the game */
void do_mail_nuke(dbref player)
{
    struct mail *mp, *nextp;
    dbref thing;

    if (!God(player))
    {
        notify(player, "The postal service issues a warrant for your arrest.");
        return;
    }

    /*
     * walk the list
     */
    for (thing = 0; thing < mushstate.db_top; thing++)
    {
        for (mp = (struct mail *)nhashfind((int)thing,
                                           &mod_mail_msg_htab);
             mp != NULL; mp = nextp)
        {
            nextp = mp->next;
            remove_mail(mp);
        }
    }
    log_write(LOG_ALWAYS, "WIZ", "MNUKE", "** MAIL PURGE ** done by %s(#%d)", Name(player), player);
    notify(player, "You annihilate the post office. All messages cleared.");
}

/**
 * @brief The command \@mail/debug: check the mailboxes, or repair one
 *
 * @param player Who types it
 * @param action `clear`, `sanity` or `fix`
 * @param victim Player
 */
void do_mail_debug(dbref player, char *action, char *victim)
{
    dbref target, thing;
    struct mail *mp, *nextp;

    if (!Wizard(player))
    {
        notify(player, "Go get some bugspray.");
        return;
    }

    if (string_prefix("clear", action))
    {
        target = lookup_player(player, victim, 1);

        if (target == NOTHING)
        {
            init_match(player, victim, NOTYPE);
            match_absolute();
            target = match_result();
        }

        if (target == NOTHING)
        {
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%s: no such player.", victim);
            return;
        }

        do_mail_clear(target, NULL);
        do_mail_purge(target);
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Mail cleared for %s(#%d).", Name(target), target);
        return;
    }
    else if (string_prefix("sanity", action))
    {
        MAIL_ITER_ALL(mp, thing)
        {
            if (!Good_obj(mp->to))
                notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Bad object #%d has mail.", mp->to);
            else if (Typeof(mp->to) != TYPE_PLAYER)
                notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%s(#%d) has mail but is not a player.", Name(mp->to), mp->to);
        }
        notify(player, "Mail sanity check completed.");
    }
    else if (string_prefix("fix", action))
    {
        MAIL_ITER_SAFE(mp, thing, nextp)
        {
            if (!Good_obj(mp->to) || (Typeof(mp->to) != TYPE_PLAYER))
            {
                notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Fixing mail for #%d.", mp->to);

                nextp = mp->next;
                remove_mail(mp);
            }
            else
                nextp = mp->next;
        }
        notify(player, "Mail sanity fix completed.");
    }
    else
    {
        notify(player, "That is not a debugging option.");
        return;
    }
}

/**
 * @brief The commands \@mail/stats, \@mail/dstats and \@mail/fstats
 *
 * @param player Who types it
 * @param name   Player, or `all`
 * @param full   0 for the totals, 1 for the messages read and unread, 2 for their size too
 */
void do_mail_stats(dbref player, char *name, int full)
{
    dbref target, thing;
    int fc, fr, fu, tc, tr, tu, fchars, tchars, cchars, count;
    char last[50];
    struct mail *mp;
    fc = fr = fu = tc = tr = tu = cchars = fchars = tchars = count = 0;

    /*
     * find player
     */

    if (!name || (*name == '\0'))
    {
        if Wizard (player)
            target = AMBIGUOUS;
        else
            target = player;
    }
    else if (*name == NUMBER_TOKEN)
    {
        target = atoi(&name[1]);

        if (!Good_obj(target) || (Typeof(target) != TYPE_PLAYER))
            target = NOTHING;
    }
    else if (!strcasecmp(name, "me"))
    {
        target = player;
    }
    else
    {
        target = lookup_player(player, name, 1);
    }

    if (target == NOTHING)
    {
        init_match(player, name, NOTYPE);
        match_absolute();
        target = match_result();
    }

    if (target == NOTHING)
    {
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%s: No such player.", name);
        return;
    }

    if (!Wizard(player) && (target != player))
    {
        notify(player, "The post office protects privacy!");
        return;
    }

    /*
     * this command is computationally expensive
     */

    if (!payfor(player, mushconf.searchcost))
    {
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Finding mail stats costs %d %s.", mushconf.searchcost, (mushconf.searchcost == 1) ? mushconf.one_coin : mushconf.many_coins);
        return;
    }

    if (target == AMBIGUOUS)
    {
        /*
         * stats for all
         */
        if (full == 0)
        {
            MAIL_ITER_ALL(mp, thing)
            {
                count++;
            }
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "There are %d messages in the mail spool.", count);
            return;
        }
        else if (full == 1)
        {
            MAIL_ITER_ALL(mp, thing)
            {
                if (Cleared(mp))
                    fc++;
                else if (Read(mp))
                    fr++;
                else
                    fu++;
            }
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "MAIL: There are %d msgs in the mail spool, %d unread, %d cleared.", fc + fr + fu, fu, fc);
            return;
        }
        else
        {
            MAIL_ITER_ALL(mp, thing)
            {
                if (Cleared(mp))
                {
                    fc++;
                    cchars += strlen(get_mail_message(mp->number));
                }
                else if (Read(mp))
                {
                    fr++;
                    fchars += strlen(get_mail_message(mp->number));
                }
                else
                {
                    fu++;
                    tchars += strlen(get_mail_message(mp->number));
                }
            }
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "MAIL: There are %d old msgs in the mail spool, totalling %d characters.", fr, fchars);
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "MAIL: There are %d new msgs in the mail spool, totalling %d characters.", fu, tchars);
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "MAIL: There are %d cleared msgs in the mail spool, totalling %d characters.", fc, cchars);
            return;
        }
    }

    /*
     * individual stats
     */

    if (full == 0)
    {
        /*
         * just count number of messages
         */
        MAIL_ITER_ALL(mp, thing)
        {
            if (mp->from == target)
                fr++;

            if (mp->to == target)
                tr++;
        }
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%s sent %d messages.", Name(target), fr);
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%s has %d messages.", Name(target), tr);
        return;
    }

    /*
     * more detailed message count
     */
    MAIL_ITER_ALL(mp, thing)
    {
        if (mp->from == target)
        {
            if (Cleared(mp))
                fc++;
            else if (Read(mp))
                fr++;
            else
                fu++;

            if (full == 2)
                fchars += strlen(get_mail_message(mp->number));
        }

        if (mp->to == target)
        {
            if (!tr && !tu)
            {
                XSNPRINTF(last, sizeof(last), "%s", mp->time);
            }

            if (Cleared(mp))
                tc++;
            else if (Read(mp))
                tr++;
            else
                tu++;

            if (full == 2)
            {
                tchars += strlen(get_mail_message(mp->number));
            }
        }
    }
    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Mail statistics for %s:", Name(target));

    if (full == 1)
    {
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%d messages sent, %d unread, %d cleared.", fc + fr + fu, fu, fc);
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%d messages received, %d unread, %d cleared.", tc + tr + tu, tu, tc);
    }
    else
    {
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%d messages sent, %d unread, %d cleared, totalling %d characters.", fc + fr + fu, fu, fc, fchars);
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%d messages received, %d unread, %d cleared, totalling %d characters.", tc + tr + tu, tu, tc, tchars);
    }

    if (tc + tr + tu > 0)
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Last is dated %s", last);

    return;
}

/**
 * @brief Main mail routine for \@mail w/o a switch
 *
 * @param player Who does it
 * @param arg1   Before the `=`
 * @param arg2   After the `=`
 */
void do_mail_stub(dbref player, char *arg1, char *arg2)
{
    if (Typeof(player) != TYPE_PLAYER)
    {
        notify(player, "MAIL: Only players may send and receive mail.");
        return;
    }

    if (!arg1 || !*arg1)
    {
        if (arg2 && *arg2)
        {
            notify(player, "MAIL: Invalid mail command.");
            return;
        }

        /*
         * just the "@mail" command
         */
        do_mail_list(player, arg1, 1);
        return;
    }

    /*
     * purge a player's mailbox
     */
    if (!strcasecmp(arg1, "purge"))
    {
        do_mail_purge(player);
        return;
    }

    /*
     * clear message
     */
    if (!strcasecmp(arg1, "clear"))
    {
        do_mail_clear(player, arg2);
        return;
    }

    if (!strcasecmp(arg1, "unclear"))
    {
        do_mail_unclear(player, arg2);
        return;
    }

    if (arg2 && *arg2)
    {
        /*
         * Sending mail
         */
        (void)do_expmail_start(player, arg1, NULL, arg2);
        return;
    }
    else
    {
        /*
         * Must be reading or listing mail - no arg2
         */
        if (isdigit(*arg1) && !strchr(arg1, '-'))
            do_mail_read(player, arg1);
        else
            do_mail_list(player, arg1, 1);

        return;
    }
}

/**
 * @brief The command \@mail
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    MAIL_*
 * @param arg1   Text before `=`
 * @param arg2   Text after it
 */
void do_mail(dbref player, dbref cause __attribute__((unused)), int key, char *arg1, char *arg2)
{
    switch (key & ~MAIL_QUOTE)
    {
    case 0:
        do_mail_stub(player, arg1, arg2);
        break;

    case MAIL_STATS:
        do_mail_stats(player, arg1, 0);
        break;

    case MAIL_DSTATS:
        do_mail_stats(player, arg1, 1);
        break;

    case MAIL_FSTATS:
        do_mail_stats(player, arg1, 2);
        break;

    case MAIL_DEBUG:
        do_mail_debug(player, arg1, arg2);
        break;

    case MAIL_NUKE:
        do_mail_nuke(player);
        break;

    case MAIL_FOLDER:
        do_mail_change_folder(player, arg1, arg2);
        break;

    case MAIL_LIST:
        do_mail_list(player, arg1, 0);
        break;

    case MAIL_READ:
        do_mail_read(player, arg1);
        break;

    case MAIL_CLEAR:
        do_mail_clear(player, arg1);
        break;

    case MAIL_UNCLEAR:
        do_mail_unclear(player, arg1);
        break;

    case MAIL_PURGE:
        do_mail_purge(player);
        break;

    case MAIL_FILE:
        do_mail_file(player, arg1, arg2);
        break;

    case MAIL_TAG:
        do_mail_tag(player, arg1);
        break;

    case MAIL_UNTAG:
        do_mail_untag(player, arg1);
        break;

    case MAIL_FORWARD:
        do_mail_fwd(player, arg1, arg2);
        break;

    case MAIL_REPLY:
        do_mail_reply(player, arg1, 0, key);
        break;

    case MAIL_REPLYALL:
        do_mail_reply(player, arg1, 1, key);
        break;

    case MAIL_SEND:
        do_expmail_stop(player, 0);
        break;

    case MAIL_EDIT:
        do_edit_msg(player, arg1, arg2);
        break;

    case MAIL_URGENT:
        do_expmail_stop(player, M_URGENT);
        break;

    case MAIL_ALIAS:
        do_malias_create(player, arg1, arg2);
        break;

    case MAIL_ALIST:
        do_malias_list_all(player);
        break;

    case MAIL_PROOF:
        do_mail_proof(player);
        break;

    case MAIL_ABORT:
        do_expmail_abort(player);
        break;

    case MAIL_QUICK:
        do_mail_quick(player, arg1, arg2);
        break;

    case MAIL_REVIEW:
        do_mail_review(player, arg1, arg2);
        break;

    case MAIL_RETRACT:
        do_mail_retract(player, arg1, arg2);
        break;

    case MAIL_TO:
        do_mail_to(player, arg1, A_MAILTO);
        break;

    case MAIL_CC:
        do_mail_to(player, arg1, A_MAILCC);
        break;

    case MAIL_BCC:
        do_mail_to(player, arg1, A_MAILBCC);
        break;

    case MAIL_SAFE:
        do_mail_safe(player, arg1);
        break;
    }

    switch (key & ~MAIL_QUOTE)
    {
    case MAIL_FOLDER:
    case MAIL_READ:
    case MAIL_CLEAR:
    case MAIL_UNCLEAR:
    case MAIL_PURGE:
    case MAIL_FILE:
        mail_changed(player);
        break;
    }
}

/** @brief Write the mail file: called by the server at each dump */
void mod_mail_dump_database(FILE *fp)
{
    struct mail *mp, *mptr;
    dbref thing;
    int count = 0, i;
    /* Write out version number */
    fprintf(fp, "+V6\n");
    putref(fp, mod_mail_config.mail_db_top);
    for (thing = 0; thing < mushstate.db_top; thing++)
    {
        if (isPlayer(thing))
        {
            mptr = (struct mail *)nhashfind((int)thing, &mod_mail_msg_htab);

            if (mptr != NULL)
                for (mp = mptr; mp; mp = mp->next)
                {
                    putref(fp, mp->to);
                    putref(fp, mp->from);
                    putref(fp, mp->number);
                    putstring(fp, mp->tolist);
                    putstring(fp, mp->cclist);
                    putstring(fp, mp->bcclist);
                    putstring(fp, mp->time);
                    putstring(fp, mp->subject);
                    putref(fp, mp->read);
                    count++;
                }
        }
    }
    fprintf(fp, "*** END OF DUMP ***\n");

    /*
     * Add the db of mail messages
     */
    for (i = 0; i < mod_mail_config.mail_db_top; i++)
    {
        if (mod_mail_config.mail_list[i].count > 0)
        {
            putref(fp, i);
            putstring(fp, get_mail_message(i));
        }
    }

    fprintf(fp, "+++ END OF DUMP +++\n");
    save_malias(fp);
    fflush(fp);
}

/** @brief Read the mail file, whatever its version: called by the server when it starts */
void mod_mail_load_database(FILE *fp)
{
    char nbuf1[SBUF_SIZE];
    char *text = NULL;
    int new = 0;
    int pennsub = 0;
    int read_tolist = 0;
    int read_cclist = 0;
    int read_newdb = 0;
    int read_new_strings = 0;
    int number = 0;
    int dropped = 0;
    bool damaged = false, truncated = false, bad_number;
    struct mail *mp, *mptr;

    /*
     * Read the version number
     */
    if (fgets(nbuf1, sizeof(nbuf1), fp) == NULL)
    {
        log_write(LOG_ALWAYS, "INI", "MAIL", "The mail file is empty.");
        db_module_keep_damaged("mail");
        return;
    }

    if (!strncmp(nbuf1, "+V1", 3))
    {
        new = 0;
    }
    else if (!strncmp(nbuf1, "+V2", 3))
    {
        new = 1;
    }
    else if (!strncmp(nbuf1, "+V3", 3))
    {
        new = 1;
        read_tolist = 1;
    }
    else if (!strncmp(nbuf1, "+V4", 3))
    {
        new = 1;
        read_tolist = 1;
        read_newdb = 1;
    }
    else if (!strncmp(nbuf1, "+V5", 3))
    {
        new = 1;
        read_tolist = 1;
        read_newdb = 1;
        read_new_strings = 1;
    }
    else if (!strncmp(nbuf1, "+V6", 3))
    {
        new = 1;
        read_tolist = 1;
        read_cclist = 1;
        read_newdb = 1;
        read_new_strings = 1;
    }
    else if (!strncmp(nbuf1, "+1", 2))
    {
        pennsub = 1;
    }
    else
    {
        log_write(LOG_ALWAYS, "INI", "MAIL", "Unrecognized mail format.");
        db_module_keep_damaged("mail");
        return;
    }

    if (pennsub)
    {
        /* Toss away the number of messages */
        if (fgets(nbuf1, sizeof(nbuf1), fp) == NULL)
        {
            return;
        }
    }

    mail_db_grow(1);

    if (read_newdb)
    {
        /* The size is a hint: the table grows with the messages */
        (void)getref(fp);
    }

    /*
     * The headers of the messages. A message with something missing is
     * dropped, the file ends there.
     */
    while (!truncated)
    {
        if (fgets(nbuf1, sizeof(nbuf1), fp) == NULL)
        {
            truncated = true;
            break;
        }

        if (!strncmp(nbuf1, "*** END OF DUMP ***", 19))
        {
            break;
        }

        mp = (struct mail *)XCALLOC(1, sizeof(struct mail), "mp");
        mp->to = atoi(nbuf1);
        mp->id = ++last_mail_id;
        mp->from = getref(fp);

        if (read_newdb)
        {
            mp->number = getref(fp);
        }

        if (read_tolist)
        {
            mp->tolist = getstring(fp, read_new_strings);
        }
        else
        {
            mp->tolist = XASPRINTF("mp->tolist", "%d", mp->to);
        }

        if (read_cclist)
        {
            mp->cclist = getstring(fp, read_new_strings);
            mp->bcclist = getstring(fp, read_new_strings);
        }
        else
        {
            mp->cclist = XSTRDUP("", "mp->cclist");
            mp->bcclist = XSTRDUP("", "mp->bcclist");
        }

        mp->time = getstring(fp, read_new_strings);

        if (pennsub)
        {
            mp->subject = getstring(fp, read_new_strings);
        }

        if (!read_newdb)
        {
            text = getstring(fp, read_new_strings);
        }

        if (new)
        {
            mp->subject = getstring(fp, read_new_strings);
        }
        else if (!pennsub)
        {
            mp->subject = XSTRDUP("No subject", "mp->subject");
        }

        mp->read = getref(fp);
        truncated = feof(fp);
        bad_number = read_newdb && (mp->number < 0 || mp->number > MAIL_MAX_NUMBER);
        damaged |= bad_number;

        if (truncated || bad_number || !Good_obj(mp->to) || !isPlayer(mp->to))
        {
            /* The mail file and the database may come from different backups */
            dropped++;
            free_mail(mp);
        }
        else
        {
            if (!read_newdb)
            {
                mp->number = add_mail_message_nosig(text);
            }

            mail_db_grow(mp->number + 1);
            add_count(mp->number);
            mptr = (struct mail *)nhashfind((int)mp->to, &mod_mail_msg_htab);

            if (mptr == NULL)
            {
                nhashadd((int)mp->to, (int *)mp, &mod_mail_msg_htab);
            }
            else
            {
                while (mptr->next != NULL)
                {
                    mptr = mptr->next;
                }

                mptr->next = mp;
                mp->prev = mptr;
            }
        }

        if (!read_newdb)
        {
            XFREE(text);
        }
    }

    /*
     * The texts of the messages
     */
    while (read_newdb && !truncated)
    {
        if (fgets(nbuf1, sizeof(nbuf1), fp) == NULL)
        {
            truncated = true;
            break;
        }

        if (!strncmp(nbuf1, "+++ END OF DUMP +++", 19))
        {
            break;
        }

        number = atoi(nbuf1);
        text = getstring(fp, read_new_strings);
        truncated = feof(fp);

        /* Only keep the texts used by a message */
        if (!truncated && number >= 0 && number < mod_mail_config.mail_db_top && mod_mail_config.mail_list[number].count > 0)
        {
            XFREE(mod_mail_config.mail_list[number].message);
            new_mail_message(text, number);
        }

        XFREE(text);
    }

    /*
     * The number of a message without its text would be given to the next
     * message, which could then be read by somebody else.
     */
    for (number = 0; number < mod_mail_config.mail_db_top; number++)
    {
        if (mod_mail_config.mail_list[number].count > 0 && mod_mail_config.mail_list[number].message == NULL)
        {
            new_mail_message((char *)mail_missing, number);
        }
    }

    if (dropped)
    {
        log_write(LOG_ALWAYS, "INI", "MAIL", "%d mail messages ignored: incomplete, or without a valid recipient.", dropped);
    }

    if (truncated || !load_malias(fp))
    {
        damaged = true;
    }

    if (damaged)
    {
        log_write(LOG_ALWAYS, "INI", "MAIL", "The mail file is damaged or incomplete.");
        db_module_keep_damaged("mail");
    }
}

/**
 * @brief Reads one "number:NAME:number" word of the list of folders, and returns what follows it, or NULL at the end
 * of the list
 *
 * @param list    Where we are in the list
 * @param word    Gets the start of the word
 * @param len     Gets its length
 * @param number  Gets the number of the folder
 * @param name    Gets its name, without an end
 * @param namelen Gets the length of the name
 */
static char *next_folder(char *list, char **word, int *len, int *number, char **name, int *namelen)
{
    char *end;

    while (isspace((unsigned char)*list))
    {
        list++;
    }

    if (!*list)
    {
        return NULL;
    }

    *word = list;
    *len = strcspn(list, " \t\r\n");
    *number = (int)strtol(list, &end, 10);
    *name = NULL;
    *namelen = 0;

    if (end != list && *end == ':')
    {
        *name = end + 1;
        *namelen = strcspn(*name, ": \t\r\n");
    }

    return list + *len;
}

/**
 * @brief Number of a folder
 *
 * @param player Its owner
 * @param name   Its name
 * @return The number, or -1
 */
static int get_folder_number(dbref player, char *name)
{
    /* Look up a folder name and return the appropriate number */
    int aflags, alen, len, number, namelen, found = -1;
    dbref aowner;
    char *atrstr, *p, *word, *fname;

    atrstr = atr_get(player, A_MAILFOLDERS, &aowner, &aflags, &alen);

    for (p = atrstr; found < 0 && (p = next_folder(p, &word, &len, &number, &fname, &namelen)) != NULL;)
    {
        if (fname && namelen == (int)strlen(name) && !strncasecmp(fname, name, namelen) && number >= 0 && number <= MAX_FOLDERS)
        {
            found = number;
        }
    }

    XFREE(atrstr);
    return found;
}

/**
 * @brief Name of a folder
 *
 * @param player Its owner
 * @param fld    Its number
 * @return The name, or `unnamed`. The next call replaces it
 */
static char *get_folder_name(dbref player, int fld)
{
    /* Get the name of the folder, or "unnamed" */
    static char str[LBUF_SIZE];
    int aflags, alen, len, number, namelen;
    dbref aowner;
    char *atrstr, *p, *word, *fname;

    XSTRCPY(str, "unnamed");
    atrstr = atr_get(player, A_MAILFOLDERS, &aowner, &aflags, &alen);

    for (p = atrstr; (p = next_folder(p, &word, &len, &number, &fname, &namelen)) != NULL;)
    {
        if (fname && number == fld)
        {
            XSNPRINTF(str, LBUF_SIZE, "%.*s", namelen, fname);
            break;
        }
    }

    XFREE(atrstr);
    return str;
}

/**
 * @brief Give a name to a folder, instead of the one it had
 *
 * @param player Its owner
 * @param fld    Its number
 * @param name   Name
 */
void add_folder_name(dbref player, int fld, char *name)
{
    /*
     * Muck with the player's MAILFOLDERS attrib to add a string of the
     * form: number:name:number to it, replacing any such string with a
     * matching number.
     */
    int aflags, alen, len, number, namelen;
    dbref aowner;
    char *atrstr, *res, *bp, *p, *word, *fname;

    bp = res = XMALLOC(LBUF_SIZE, "res");
    atrstr = atr_get(player, A_MAILFOLDERS, &aowner, &aflags, &alen);

    for (p = atrstr; (p = next_folder(p, &word, &len, &number, &fname, &namelen)) != NULL;)
    {
        if (fname && number != fld)
        {
            XSAFESPRINTF(res, &bp, "%.*s ", len, word);
        }
    }

    XSAFESPRINTF(res, &bp, "%d:%s:%d ", fld, upcasestr(name), fld);

    /* put the attrib back */
    atr_add(player, A_MAILFOLDERS, res, player,
            AF_MDARK | AF_WIZARD | AF_NOPROG | AF_LOCK);
    XFREE(atrstr);
    XFREE(res);
}

/**
 * @brief Current folder of a player
 *
 * @return Its number, 0 if they did not choose one
 */
static int player_folder(dbref player)
{
    /*
     * Return the player's current folder number. If they don't have one,
     * set it to 0
     */
    dbref aowner;
    int flags, number, alen;
    char *atrstr;
    atrstr = atr_pget(player, A_MAILCURF, &aowner, &flags, &alen);

    if (!*atrstr)
    {
        XFREE(atrstr);
        set_player_folder(player, 0);
        return 0;
    }

    number = atoi(atrstr);
    XFREE(atrstr);
    return number;
}

/** @brief Change the current folder of a player */
void set_player_folder(dbref player, int fnum)
{
    /*
     * Set a player's folder to fnum
     */
    ATTR *a;
    char *tbuf1;
    tbuf1 = XMALLOC(LBUF_SIZE, "tbuf1");
    XSNPRINTF(tbuf1, LBUF_SIZE, "%d", fnum);
    a = (ATTR *)atr_num(A_MAILCURF);

    if (a)
        atr_add(player, A_MAILCURF, tbuf1, GOD, a->flags);
    else
    {
        /*
         * Shouldn't happen, but...
         */
        atr_add(player, A_MAILCURF, tbuf1, GOD, AF_WIZARD | AF_NOPROG | AF_LOCK);
    }

    XFREE(tbuf1);
}

/**
 * @brief Read a folder that a player typed
 *
 * @param player        Player
 * @param folder_string Number or name
 * @return The number, or -1
 */
static int parse_folder(dbref player, char *folder_string)
{
    int fnum;

    /*
     * Given a string, return a folder #, or -1 The string is just a * *
     * * number, * for now. Later, this will be where named folders are *
     * *  * handled
     */
    if (!folder_string || !*folder_string)
        return -1;

    if (isdigit(*folder_string))
    {
        fnum = atoi(folder_string);

        if ((fnum < 0) || (fnum > MAX_FOLDERS))
            return -1;
        else
            return fnum;
    }

    /*
     * Handle named folders here
     */
    return get_folder_number(player, folder_string);
}

/**
 * @brief Is this message one of those that the player asked for?
 *
 * @param mp  Message
 * @param ms  What they asked for
 * @param num Number of the message in its folder
 * @return 1 or 0
 */
static int mail_match(struct mail *mp, struct mail_selector ms, int num)
{
    mail_flag mpflag;

    /*
     * Does a piece of mail match the mail_selector?
     */
    if (ms.low && num < ms.low)
        return 0;

    if (ms.high && num > ms.high)
        return 0;

    if (ms.player && mp->from != ms.player)
        return 0;

    mpflag = Read(mp) ? mp->read : (mp->read | M_MSUNREAD);

    if (!(ms.flags & M_ALL) && !(ms.flags & mpflag))
        return 0;

    if (ms.days != -1)
    {
        time_t now, msgtime, diffdays;
        char *msgtimestr;
        struct tm msgtm;
        /*
         * Get the time now, subtract mp->time, and compare the * * *
         * results with * ms.days (in manner of ms.day_comp)
         */
        time(&now);
        msgtimestr = XMALLOC(LBUF_SIZE, "msgtimestr");
        XSTRCPY(msgtimestr, mp->time);

        if (do_convtime(msgtimestr, &msgtm))
        {
            msgtime = timelocal(&msgtm);
            diffdays = (now - msgtime) / 86400;
            XFREE(msgtimestr);

            if (sign(diffdays - ms.days) != ms.day_comp)
            {
                return 0;
            }
        }
        else
        {
            XFREE(msgtimestr);
            return 0;
        }
    }

    return 1;
}

/**
 * @brief Read which messages a player asks for: numbers, `*player`, `~2`, `unread`
 *
 * @param msglist Text
 * @param ms      Result
 * @param player  Who gets the message of an error
 * @return 0 if the text is not valid
 */
static int parse_msglist(char *msglist, struct mail_selector *ms, dbref player)
{
    char *p, *q;
    char tbuf1[LBUF_SIZE];
    /*
     * Take a message list, and return the appropriate mail_selector
     * setup. For now, msglists are quite restricted. That'll change
     * once all this is working. Returns 0 if couldn't parse, and
     * also notifies player of why.
     */
    /*
     * Initialize the mail selector - this matches all messages
     */
    ms->low = 0;
    ms->high = 0;
    ms->flags = 0x0FFF | M_MSUNREAD;
    ms->player = 0;
    ms->days = -1;
    ms->day_comp = 0;

    /*
     * Now, parse the message list
     */
    if (!msglist || !*msglist)
    {
        /*
         * All messages
         */
        return 1;
    }

    /*
     * Don't mess with msglist itself
     */
    XSTRNCPY(tbuf1, msglist, LBUF_SIZE - 1);
    tbuf1[LBUF_SIZE - 1] = '\0';
    p = tbuf1;

    while (p && *p && isspace(*p))
        p++;

    if (!p || !*p)
    {
        return 1; /*
                   * all messages
                   */
    }

    if (isdigit(*p))
    {
        /*
         * Message or range
         */
        q = strchr(p, '-');

        if (q)
        {
            /*
             * We have a subrange, split it up and test to see if
             * it is valid
             */
            *q++ = '\0';
            ms->low = atoi(p);

            if (ms->low <= 0)
            {
                notify(player, "MAIL: Invalid message range");
                return 0;
            }

            if (!*q)
            {
                /*
                 * Unbounded range
                 */
                ms->high = 0;
            }
            else
            {
                ms->high = atoi(q);

                if ((ms->low > ms->high) || (ms->high <= 0))
                {
                    notify(player, "MAIL: Invalid message range");
                    return 0;
                }
            }
        }
        else
        {
            /*
             * A single message
             */
            ms->low = ms->high = atoi(p);
        }
    }
    else
    {
        switch (*p)
        {
        case '-': /*
                   * Range with no start
                   */
            p++;

            if (!p || !*p)
            {
                notify(player, "MAIL: Invalid message range");
                return 0;
            }

            ms->high = atoi(p);

            if (ms->high <= 0)
            {
                notify(player, "MAIL: Invalid message range");
                return 0;
            }

            break;

        case '~': /*
                   * exact # of days old
                   */
            p++;

            if (!p || !*p)
            {
                notify(player, "MAIL: Invalid age");
                return 0;
            }

            ms->day_comp = 0;
            ms->days = atoi(p);

            if (ms->days < 0)
            {
                notify(player, "MAIL: Invalid age");
                return 0;
            }

            break;

        case '<': /*
                   * less than # of days old
                   */
            p++;

            if (!p || !*p)
            {
                notify(player, "MAIL: Invalid age");
                return 0;
            }

            ms->day_comp = -1;
            ms->days = atoi(p);

            if (ms->days < 0)
            {
                notify(player, "MAIL: Invalid age");
                return 0;
            }

            break;

        case '>': /*
                   * greater than # of days old
                   */
            p++;

            if (!p || !*p)
            {
                notify(player, "MAIL: Invalid age");
                return 0;
            }

            ms->day_comp = 1;
            ms->days = atoi(p);

            if (ms->days < 0)
            {
                notify(player, "MAIL: Invalid age");
                return 0;
            }

            break;

        case '#': /*
                   * From db#
                   */
            p++;

            if (!p || !*p)
            {
                notify(player, "MAIL: Invalid dbref #");
                return 0;
            }

            ms->player = atoi(p);

            if (!Good_obj(ms->player) || !(ms->player))
            {
                notify(player, "MAIL: Invalid dbref #");
                return 0;
            }

            break;

        case '*': /*
                   * From player name
                   */
            p++;

            if (!p || !*p)
            {
                notify(player, "MAIL: Invalid player");
                return 0;
            }

            ms->player = lookup_player(player, p, 1);

            if (ms->player == NOTHING)
            {
                notify(player, "MAIL: Invalid player");
                return 0;
            }

            break;

        case 'u': /* Urgent, Unread */
        case 'U':
            p++;

            if (!p || !*p)
            {
                notify(player, "MAIL: U is ambiguous (urgent or unread?)");
                return 0;
            }

            switch (*p)
            {
            case 'r': /*
                       * Urgent
                       */
            case 'R':
                ms->flags = M_URGENT;
                break;

            case 'n': /*
                       * Unread
                       */
            case 'N':
                ms->flags = M_MSUNREAD;
                break;

            default: /* bad */
                notify(player, "MAIL: Invalid message specification");
                return 0;
            }

            break;

        case 'r': /* read */
        case 'R':
            ms->flags = M_ISREAD;
            break;

        case 'c': /* cleared */
        case 'C':
            ms->flags = M_CLEARED;
            break;

        case 't': /* tagged */
        case 'T':
            ms->flags = M_TAG;
            break;

        case 'm':
        case 'M': /*
                   * Mass, me
                   */
            p++;

            if (!p || !*p)
            {
                notify(player, "MAIL: M is ambiguous (mass or me?)");
                return 0;
            }

            switch (*p)
            {
            case 'a':
            case 'A':
                ms->flags = M_MASS;
                break;

            case 'e':
            case 'E':
                ms->player = player;
                break;

            default:
                notify(player, "MAIL: Invalid message specification");
                return 0;
            }

            break;

        default: /* Bad news */
            notify(player, "MAIL: Invalid message specification");
            return 0;
        }
    }

    return 1;
}

/** @brief Remove the messages that are too old, except those that are safe */
void check_mail_expiration(void)
{
    struct mail *mp, *nextp;
    struct tm then_tm;
    time_t then, now = time(0);
    time_t expire_secs = (time_t)mod_mail_config.mail_expiration * 86400;
    dbref thing;

    /*
     * negative values for expirations never expire
     */
    if (0 > mod_mail_config.mail_expiration)
        return;

    MAIL_ITER_SAFE(mp, thing, nextp)
    {
        if (do_convtime((char *)mp->time, &then_tm))
        {
            then = timelocal(&then_tm);

            if (((now - then) > expire_secs) && !(M_Safe(mp)))
            {
                nextp = mp->next;
                remove_mail(mp);
            }
            else
                nextp = mp->next;
        }
        else
            nextp = mp->next;
    }
}

/**
 * @brief State of a message, one letter for each mark
 *
 * @return The text. The next call replaces it
 */
static char *status_chars(struct mail *mp)
{
    /*
     * Return a short description of message flags
     */
    static char res[10];
    char *p;
    XSTRCPY(res, "");
    p = res;
    *p++ = Read(mp) ? '-' : 'N';
    *p++ = M_Safe(mp) ? 'S' : '-';
    *p++ = Cleared(mp) ? 'C' : '-';
    *p++ = Urgent(mp) ? 'U' : '-';
    *p++ = Mass(mp) ? 'M' : '-';
    *p++ = Forward(mp) ? 'F' : '-';
    *p++ = Tagged(mp) ? '+' : '-';
    *p = '\0';
    return res;
}

/**
 * @brief State of a message, in words
 *
 * @return The text, to free with XFREE()
 */
static char *status_string(struct mail *mp)
{
    /*
     * Return a longer description of message flags
     */
    char *tbuf1;
    tbuf1 = XMALLOC(LBUF_SIZE, "tbuf1");
    XSTRCPY(tbuf1, "");

    if (Read(mp))
        XSTRCAT(tbuf1, "Read ");
    else
        XSTRCAT(tbuf1, "Unread ");

    if (Cleared(mp))
        XSTRCAT(tbuf1, "Cleared ");

    if (Urgent(mp))
        XSTRCAT(tbuf1, "Urgent ");

    if (Mass(mp))
        XSTRCAT(tbuf1, "Mass ");

    if (Forward(mp))
        XSTRCAT(tbuf1, "Fwd ");

    if (Tagged(mp))
        XSTRCAT(tbuf1, "Tagged ");

    if (M_Safe(mp))
        XSTRCAT(tbuf1, "Safe");

    return tbuf1;
}

/**
 * @brief Tell a player how many messages they have
 *
 * @param player Player
 * @param folder Folder
 * @param silent Say nothing if there is none
 */
void check_mail(dbref player, int folder, int silent)
{
    /*
     * Check for new @mail
     */
    int rc; /*

                 * read messages
                 */
    int uc; /*

                 * unread messages
                 */
    int cc; /*

                 * cleared messages
                 */
    int gc; /*

                 * urgent messages
                 */
    /*
     * just count messages
     */
    count_mail(player, folder, &rc, &uc, &cc);
    urgent_mail(player, folder, &gc);
    if (rc + uc > 0)
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "MAIL: %d messages in folder %d [%s] (%d unread, %d cleared).", rc + uc, folder, get_folder_name(player, folder), uc, cc);
    else if (!silent)
        notify(player, "MAIL: You have no mail.");

    if (gc > 0)
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "URGENT MAIL: You have %d urgent messages in folder %d [%s].", gc, folder, get_folder_name(player, folder));
    return;
}

/** @brief Sign of a number: -1, 0 or 1 */
static int sign(int x)
{
    if (x == 0)
    {
        return 0;
    }
    else if (x < 0)
    {
        return -1;
    }
    else
    {
        return 1;
    }
}

/**
 * @brief The command \@malias without a switch: create an alias, or show one or all
 *
 * @param player Who types it
 * @param a1     Alias
 * @param a2     Its members
 */
void do_malias_switch(dbref player, char *a1, char *a2)
{
    if ((!a2 || !*a2) && a1 && *a1)
        do_malias_list(player, a1);
    else if ((!a1 || !*a1) && (!a2 || !*a2))
        do_malias_list_all(player);
    else
        do_malias_create(player, a1, a2);
}

/**
 * @brief The command \@malias
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    Switch
 * @param arg1   Text before `=`
 * @param arg2   Text after it
 */
void do_malias(dbref player, dbref cause __attribute__((unused)), int key, char *arg1, char *arg2)
{
    switch (key)
    {
    case 0:
        do_malias_switch(player, arg1, arg2);
        break;

    case 1:
        do_malias_desc(player, arg1, arg2);
        break;

    case 2:
        do_malias_chown(player, arg1, arg2);
        break;

    case 3:
        do_malias_add(player, arg1, arg2);
        break;

    case 4:
        do_malias_remove(player, arg1, arg2);
        break;

    case 5:
        do_malias_delete(player, arg1);
        break;

    case 6:
        do_malias_rename(player, arg1, arg2);
        break;

    case 7:
        /*
         * empty
         */
        break;

    case 8:
        do_malias_adminlist(player);
        break;

    case 9:
        do_malias_status(player);
    }
}

/**
 * @brief Find an alias that the player can use
 *
 * @param player Player
 * @param alias  `*name`, or `#number` for a manager of the mail
 * @return The alias, or NULL
 */
struct malias *get_malias(dbref player, char *alias)
{
    char *mal;
    struct malias *m;
    int i = 0;
    int x = 0;

    if ((*alias == '#') && ExpMail(player))
    {
        x = atoi(alias + 1);

        if (x < 0 || x >= ma_top)
            return NULL;
        else
            return malias[x];
    }
    else
    {
        if (*alias != '*')
            return NULL;

        mal = alias + 1;

        for (i = 0; i < ma_top; i++)
        {
            m = malias[i];

            if ((m->owner == player) || God(m->owner))
            {
                if (!strcmp(mal, m->name)) /*
                                            * Found it!
                                            */
                    return m;
            }
        }
    }

    return NULL;
}

/** @brief An alias is one word: the lists of recipients are separated by spaces, and the mail file has one name by line */
static bool ok_malias_name(const char *name)
{
    const char *p;

    for (p = name; *p; p++)
    {
        if (isspace((unsigned char)*p) || iscntrl((unsigned char)*p) || *p == '"')
        {
            return false;
        }
    }

    return p != name;
}

/** @brief Makes room for one more alias */
static void malias_grow(void)
{
    struct malias **nm;
    int i;

    if (ma_top < ma_size)
    {
        return;
    }

    ma_size += MA_INC;
    nm = (struct malias **)XMALLOC(sizeof(struct malias *) * ma_size, "nm");

    for (i = 0; i < ma_top; i++)
    {
        nm[i] = malias[i];
    }

    XFREE(malias);
    malias = nm;
}

/** @brief Free an alias, once no command uses it */
static void free_malias(struct malias *m)
{
    XFREE_LATER(m->name);
    XFREE_LATER(m->desc);
    XFREE_LATER(m);
}

/**
 * @brief Create an alias
 *
 * @param player Who types it
 * @param alias  Its name, after `*`
 * @param tolist Its members
 */
void do_malias_create(dbref player, char *alias, char *tolist)
{
    char *head, *tail, spot;
    struct malias *m;
    char *na, *buff;
    int i = 0;
    dbref target;

    if (Typeof(player) != TYPE_PLAYER)
    {
        notify(player, "MAIL: Only players may create mail aliases.");
        return;
    }

    if (!alias || !*alias || !tolist || !*tolist)
    {
        notify(player, "MAIL: What alias do you want to create?.");
        return;
    }

    if (*alias != '*')
    {
        notify(player, "MAIL: All Mail aliases must begin with '*'.");
        return;
    }

    if (strlen(alias) > 31)
    {
        notify(player, "MAIL: Alias name too long, truncated.");
        alias[31] = '\0';
    }

    if (!ok_malias_name(alias + 1))
    {
        notify(player, "MAIL: Bad alias.");
        return;
    }

    m = get_malias(player, alias);

    if (m)
    {
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "MAIL: Mail Alias '%s' already exists.", alias);
        return;
    }

    malias_grow();
    malias[ma_top] = (struct malias *)XMALLOC(sizeof(struct malias), "malias[ma_top]");
    i = 0;
    /* Parse the player list */
    head = (char *)tolist;

    while (head && *head && (i < (MALIAS_LEN - 1)))
    {
        while (*head == ' ')
            head++;

        tail = head;

        while (*tail && (*tail != ' '))
        {
            if (*tail == '"')
            {
                head++;
                tail++;

                while (*tail && (*tail != '"'))
                    tail++;
            }

            if (*tail)
                tail++;
        }

        tail--;

        if (*tail != '"')
            tail++;

        spot = *tail;
        *tail = '\0';

        /*
         * Now locate a target
         */
        if (!strcasecmp(head, "me"))
            target = player;
        else if (*head == '#')
        {
            target = atoi(head + 1);

            if (!Good_obj(target))
                target = NOTHING;
        }
        else
            target = lookup_player(player, head, 1);

        if ((target == NOTHING) || (Typeof(target) != TYPE_PLAYER))
        {
            notify(player, "MAIL: No such player.");
        }
        else
        {
            buff = unparse_object(player, target, 0);
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "MAIL: %s added to alias %s", buff, alias);
            malias[ma_top]->list[i] = target;
            i++;
            XFREE(buff);
        }

        /*
         * Get the next recip
         */
        *tail = spot;
        head = tail;

        if (*head == '"')
            head++;
    }

    malias[ma_top]->list[i] = NOTHING;
    na = alias + 1;
    malias[ma_top]->name = (char *)XMALLOC(sizeof(char) * (strlen(na) + 1), "malias[ma_top]->name");
    malias[ma_top]->numrecep = i;
    malias[ma_top]->owner = player;
    XSTRCPY(malias[ma_top]->name, na);
    malias[ma_top]->desc = (char *)XMALLOC(sizeof(char) * (strlen(na) + 1), "malias[ma_top]->desc");
    XSTRCPY(malias[ma_top]->desc, na); /*
                                        * For now do this.
                                        */
    ma_top++;
    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "MAIL: Alias set '%s' defined.", alias);
}

/**
 * @brief Show the members of an alias
 *
 * @param player Who types it
 * @param alias  Alias
 */
void do_malias_list(dbref player, char *alias)
{
    struct malias *m;
    int i = 0;
    char *buff, *bp;
    m = get_malias(player, alias);

    if (!m)
    {
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "MAIL: Alias '%s' not found.", alias);
        return;
    }

    if (!ExpMail(player) && (player != m->owner) && !(God(m->owner)))
    {
        notify(player, "MAIL: Permission denied.");
        return;
    }

    bp = buff = XMALLOC(LBUF_SIZE, "bp");
    XSAFESPRINTF(buff, &bp, "MAIL: Alias *%s: ", m->name);

    for (i = m->numrecep - 1; i > -1; i--)
    {
        XSAFELBSTR(mail_name(m->list[i]), buff, &bp);
        XSAFELBCHR(' ', buff, &bp);
    }

    *bp = '\0';
    notify(player, buff);
    XFREE(buff);
}

/** @brief Show the aliases of #1, which are for everybody, and those of the player */
void do_malias_list_all(dbref player)
{
    struct malias *m;
    int i = 0;
    int notified = 0;

    for (i = 0; i < ma_top; i++)
    {
        m = malias[i];

        if (God(m->owner) || (m->owner == player) || God(player))
        {
            if (!notified)
            {
                notify(player, "Name         Description                         Owner");
                notified++;
            }

            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%-*.*s %-*.*s %-*.*s", CUT_FIELD(m->name, 12), CUT_FIELD(m->desc, 35), CUT_FIELD(mail_name(m->owner), 15));
        }
    }

    notify(player, "*****  End of Mail Aliases *****");
}

/**
 * @brief Reads one whole line, without its end
 *
 * @param fp     File
 * @param buffer Gets the line, of LBUF_SIZE
 */
static bool malias_line(FILE *fp, char *buffer)
{
    char *end;

    if (fgets(buffer, LBUF_SIZE, fp) == NULL || (end = strchr(buffer, '\n')) == NULL)
    {
        return false;
    }

    *end = '\0';
    return true;
}

/**
 * @brief Read the aliases of the mail file, from their first line
 *
 * @return false if they are damaged
 */
bool load_malias(FILE *fp)
{
    char buffer[LBUF_SIZE];

    if (!malias_line(fp, buffer) || strcmp(buffer, "*** Begin MALIAS ***"))
    {
        log_write_raw(1, "ERROR: Couldn't find Begin MALIAS.\n");
        return false;
    }

    return malias_read(fp);
}

/** @brief Write the aliases in the mail file, with their first line */
void save_malias(FILE *fp)
{
    fprintf(fp, "*** Begin MALIAS ***\n");
    malias_write(fp);
}

/**
 * @brief Read the aliases of the mail file
 *
 * @return false if they are damaged
 */
bool malias_read(FILE *fp)
{
    int i, j, total, owner, count;
    char name[LBUF_SIZE], desc[LBUF_SIZE];
    dbref who;
    struct malias *m;

    ma_top = ma_size = 0;
    malias = NULL;

    if (!malias_line(fp, name) || sscanf(name, "%d", &total) != 1)
    {
        return false;
    }

    for (i = 0; i < total; i++)
    {
        if (!malias_line(fp, name) || sscanf(name, "%d %d", &owner, &count) != 2)
        {
            return false;
        }

        if (!malias_line(fp, name) || strncmp(name, "N:", 2) || !malias_line(fp, desc) || strncmp(desc, "D:", 2))
        {
            return false;
        }

        m = (struct malias *)XMALLOC(sizeof(struct malias), "m");
        m->owner = owner;
        m->name = XSTRDUP(name + 2, "m->name");
        m->desc = XSTRDUP(desc + 2, "m->desc");
        m->numrecep = 0;

        for (j = 0; j < count; j++)
        {
            if (!malias_line(fp, name))
            {
                free_malias(m);
                return false;
            }

            who = atoi(name);

            if (Good_obj(who) && isPlayer(who) && m->numrecep < MALIAS_LEN - 1)
            {
                m->list[m->numrecep++] = who;
            }
        }

        if (!Good_obj(owner) || !isPlayer(owner))
        {
            log_write(LOG_ALWAYS, "INI", "MAIL", "Mail alias %s ignored: its owner #%d is not a player.", m->name, owner);
            free_malias(m);
            continue;
        }

        malias_grow();
        malias[ma_top++] = m;
    }

    return true;
}

/** @brief Write the aliases in the mail file */
void malias_write(FILE *fp)
{
    int i, j;
    struct malias *m;
    fprintf(fp, "%d\n", ma_top);

    for (i = 0; i < ma_top; i++)
    {
        m = malias[i];
        fprintf(fp, "%d %d\n", m->owner, m->numrecep);
        fprintf(fp, "N:%s\n", m->name);
        fprintf(fp, "D:%s\n", m->desc);

        for (j = 0; j < m->numrecep; j++)
            fprintf(fp, "%d\n", m->list[j]);
    }
}

/**
 * @brief Start a message, that the player writes with several commands
 *
 * @param player  Who writes it
 * @param arg     Recipients
 * @param arg2    Those who get a copy, or NULL
 * @param subject Subject
 * @return 0 if it cannot start
 */
static int do_expmail_start(dbref player, char *arg, char *arg2, char *subject)
{
    char *tolist, *cclist, *names, *ccnames;

    if (!arg || !*arg)
    {
        notify(player, "MAIL: I do not know whom you want to mail.");
        return 0;
    }

    if (!subject || !*subject)
    {
        notify(player, "MAIL: No subject.");
        return 0;
    }

    if (Sending_Mail(player))
    {
        notify(player, "MAIL: Mail message already in progress.");
        return 0;
    }

    if (!(tolist = make_numlist(player, arg)))
    {
        return 0;
    }

    atr_add_raw(player, A_MAILTO, tolist);
    names = make_namelist(player, tolist);
    XFREE(tolist);

    if (arg2 && *arg2)
    {
        if (!(cclist = make_numlist(player, arg2)))
        {
            XFREE(names);
            return 0;
        }

        atr_add_raw(player, A_MAILCC, cclist);
        ccnames = make_namelist(player, cclist);
        XFREE(cclist);
    }
    else
    {
        atr_clr(player, A_MAILCC);
        ccnames = NULL;
    }

    atr_clr(player, A_MAILBCC);
    atr_add_raw(player, A_MAILSUB, subject);
    atr_add_raw(player, A_MAILFLAGS, "0");
    atr_clr(player, A_MAILMSG);
    set_module_flag(player, &mod_mail_flags[0], true);

    if (ccnames && *ccnames)
    {
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "MAIL: You are sending mail to '%s', carbon-copied to '%s'.", names, ccnames);
    }
    else
    {
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "MAIL: You are sending mail to '%s'.", names);
    }

    XFREE(names);

    if (ccnames)
    {
        XFREE(ccnames);
    }

    return 1;
}

/**
 * @brief The commands \@mail/to, \@mail/cc and \@mail/bcc: change the recipients of the message being written
 *
 * @param player Who types it
 * @param arg    Recipients
 * @param attr   Attribute that keeps this list
 */
static void do_mail_to(dbref player, char *arg, int attr)
{
    char *tolist, *names, *cclist, *ccnames, *bcclist, *bccnames;
    dbref aowner;
    int aflags, alen;

    if (!Sending_Mail(player))
    {
        notify(player, "MAIL: No mail message in progress.");
        return;
    }

    if (!arg || !*arg)
    {
        if (attr == A_MAILTO)
        {
            notify(player, "MAIL: I do not know whom you want to mail.");
        }
        else
        {
            atr_clr(player, attr);
            notify_quiet(player, "Cleared.");
        }
    }
    else if ((tolist = make_numlist(player, arg)))
    {
        atr_add_raw(player, attr, tolist);
        notify_quiet(player, "Set.");
        XFREE(tolist);
    }

    tolist = atr_get(player, A_MAILTO, &aowner, &aflags, &alen);
    cclist = atr_get(player, A_MAILCC, &aowner, &aflags, &alen);
    bcclist = atr_get(player, A_MAILBCC, &aowner, &aflags, &alen);
    names = make_namelist(player, tolist);
    ccnames = make_namelist(player, cclist);
    bccnames = make_namelist(player, bcclist);

    if (*ccnames)
    {
        if (*bccnames)
        {
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "MAIL: You are sending mail to '%s', carbon-copied to '%s', blind carbon-copied to '%s'.", names, ccnames, bccnames);
        }
        else
        {
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "MAIL: You are sending mail to '%s', carbon-copied to '%s'.", names, ccnames);
        }
    }
    else
    {
        if (*bcclist)
        {
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "MAIL: You are sending mail to '%s', blind carbon-copied to '%s'.", names, bccnames);
        }
        else
        {
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "MAIL: You are sending mail to '%s'.", names);
        }
    }

    XFREE(names);
    XFREE(ccnames);
    XFREE(bccnames);
    XFREE(tolist);
    XFREE(cclist);
    XFREE(bcclist);
}

/**
 * @brief Names of the recipients, from their numbers
 *
 * @param player Not used
 * @param arg    List of numbers and aliases
 * @return The names, to free with XFREE()
 */
static char *make_namelist(dbref player __attribute__((unused)), char *arg)
{
    char *names, *oldarg;
    char *bp, *p, *tokst;
    oldarg = XMALLOC(LBUF_SIZE, "oldarg");
    names = XMALLOC(LBUF_SIZE, "names");
    bp = names;
    XSTRCPY(oldarg, arg);

    for (p = strtok_r(oldarg, " ", &tokst);
         p != NULL;
         p = strtok_r(NULL, " ", &tokst))
    {
        if (bp != names)
        {
            XSAFELBSTR(", ", names, &bp);
        }

        if (*p == '*')
        {
            XSAFELBSTR(p, names, &bp);
        }
        else
        {
            XSAFELBSTR(mail_name(atoi(p)), names, &bp);
        }
    }

    XFREE(oldarg);
    return names;
}

/**
 * @brief List the messages of the current folder of a player: message N is the entry N - 1
 *
 * @param player Player
 * @param count  Number of messages
 * @return List, to release with XFREE()
 */
static struct mail **folder_messages(dbref player, int *count)
{
    int folder = player_folder(player);
    struct mail *first = (struct mail *)nhashfind((int)player, &mod_mail_msg_htab), **list = NULL;

    *count = 0;

    for (struct mail *mp = first; mp; mp = mp->next)
    {
        *count += (Folder(mp) == folder);
    }

    list = (struct mail **)XCALLOC(*count + 1, sizeof(struct mail *), "list");
    *count = 0;

    for (struct mail *mp = first; mp; mp = mp->next)
    {
        if (Folder(mp) == folder)
        {
            list[(*count)++] = mp;
        }
    }

    return list;
}

/**
 * @brief Numbers of the recipients, from what the player typed
 *
 * @param player Who gets the messages of errors
 * @param arg    Names, aliases, or numbers of messages to answer
 * @return The numbers, to free with XFREE(), or NULL
 */
static char *make_numlist(dbref player, char *arg)
{
    char *head, *tail, spot;
    char *numbuf;
    char *numbp;
    struct malias *m;
    struct mail *temp, **messages = NULL;
    int n_messages = 0;
    dbref target;
    int num;
    numbuf = XMALLOC(LBUF_SIZE, "numbuf");
    numbp = numbuf;
    *numbp = '\0';
    head = (char *)arg;

    while (head && *head)
    {
        if (numbp - numbuf > LBUF_SIZE - SBUF_SIZE)
        {
            /* A number that is cut would be another player */
            notify(player, "MAIL: Too many recipients.");
            XFREE(messages);
            XFREE(numbuf);
            return NULL;
        }

        while (*head == ' ')
            head++;

        tail = head;

        while (*tail && (*tail != ' '))
        {
            if (*tail == '"')
            {
                head++;
                tail++;

                while (*tail && (*tail != '"'))
                    tail++;
            }

            if (*tail)
                tail++;
        }

        tail--;

        if (*tail != '"')
            tail++;

        spot = *tail;
        *tail = 0;

        if (strlen(head) == 0)
            continue;

        /* A name may begin with digits: only a whole number is a message */
        num = (strspn(head, "0123456789") == strlen(head)) ? atoi(head) : 0;

        if (num)
        {
            if (!messages)
            {
                messages = folder_messages(player, &n_messages);
            }

            temp = (num > 0 && num <= n_messages) ? messages[num - 1] : NULL;

            if (temp && (!Good_obj(temp->from) || !isPlayer(temp->from)))
            {
                notify(player, "MAIL: The sender of that message does not exist anymore.");
                XFREE(messages);
                XFREE(numbuf);
                return NULL;
            }

            if (!temp)
            {
                notify(player, "MAIL: You can't reply to nonexistent mail.");
                XFREE(messages);
                XFREE(numbuf);
                return NULL;
            }

            XSAFESPRINTF(numbuf, &numbp, "%d ", temp->from);
        }
        else if (*head == '*')
        {
            m = get_malias(player, head);

            if (!m)
            {
                notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "MAIL: Alias '%s' does not exist.", head);
                XFREE(messages);
                XFREE(numbuf);
                return NULL;
            }

            XSAFELBSTR(head, numbuf, &numbp);
            XSAFELBCHR(' ', numbuf, &numbp);
        }
        else
        {
            target = lookup_player(player, head, 1);

            if (target != NOTHING)
            {
                XSAFESPRINTF(numbuf, &numbp, "%d ", target);
            }
            else
            {
                notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "MAIL: '%s' does not exist.", head);
                XFREE(messages);
                XFREE(numbuf);
                return NULL;
            }
        }

        /*
         * Get the next recip
         */
        *tail = spot;
        head = tail;

        if (*head == '"')
            head++;
    }

    XFREE(messages);

    if (!*numbuf)
    {
        notify(player, "MAIL: No players specified.");
        XFREE(numbuf);
        return NULL;
    }
    else
    {
        *(numbp - 1) = '\0';
        return numbuf;
    }
}

/**
 * @brief The command \@mail/quick: send a message at once
 *
 * @param player Who types it
 * @param arg1   `<recipients>/<subject>`
 * @param arg2   Text
 */
void do_mail_quick(dbref player, char *arg1, char *arg2)
{
    char *buf, *bp, *tolist;

    if (!arg1 || !*arg1)
    {
        notify(player, "MAIL: I don't know who you want to mail.");
        return;
    }

    if (!arg2 || !*arg2)
    {
        notify(player, "MAIL: No message.");
        return;
    }

    if (Sending_Mail(player))
    {
        notify(player, "MAIL: Mail message already in progress.");
        return;
    }

    buf = XMALLOC(LBUF_SIZE, "buf");
    bp = buf;
    XSTRCPY(bp, arg1);
    parse_to(&bp, '/', 1);

    if (!bp)
    {
        notify(player, "MAIL: No subject.");
        XFREE(buf);
        return;
    }

    if (!(tolist = make_numlist(player, buf)))
    {
        XFREE(buf);
        return;
    }

    mail_to_list(player, tolist, NULL, NULL, bp, arg2, 0, 0);
    XFREE(buf);
    XFREE(tolist);
}

/**
 * @brief Send a message to lists of players, and return how many received it
 *
 * @param player  Who does it
 * @param tolist  Numbers of the players
 * @param cclist  Those of the copies
 * @param bcclist Those of the hidden copies
 * @param subject Subject
 * @param message Text
 * @param flags   M_*
 * @param silent  Do not tell the sender
 */
static int mail_to_list(dbref player, char *tolist, char *cclist, char *bcclist, char *subject, char *message, int flags, int silent)
{
    char *head, *tail, spot, *list, *bp, *s;
    struct malias *m;
    dbref target;
    int number, errnum, i, j, n_recips, max_recips, *recip_array, *tmp;

    if (!tolist || !*tolist)
    {
        return 0;
    }

    /* Room for the three lists: a number that is cut would be another player */
    bp = list = XMALLOC(3 * LBUF_SIZE, "bp");
    XSAFESTRCAT(list, &bp, tolist, 3 * LBUF_SIZE - 1);

    if (cclist && *cclist)
    {
        XSAFESTRCAT(list, &bp, " ", 3 * LBUF_SIZE - 1);
        XSAFESTRCAT(list, &bp, cclist, 3 * LBUF_SIZE - 1);
    }

    if (bcclist && *bcclist)
    {
        XSAFESTRCAT(list, &bp, " ", 3 * LBUF_SIZE - 1);
        XSAFESTRCAT(list, &bp, bcclist, 3 * LBUF_SIZE - 1);
    }

    number = add_mail_message(player, message);
    add_count(number); /* keep the text until everything is sent */
    n_recips = 0;
    max_recips = SBUF_SIZE;
    recip_array = (int *)XCALLOC(max_recips, sizeof(int), "recip_array");
    head = (char *)list;

    while (head && *head)
    {
        while (*head == ' ')
            head++;

        tail = head;

        while (*tail && (*tail != ' '))
        {
            if (*tail == '"')
            {
                head++;
                tail++;

                while (*tail && (*tail != '"'))
                    tail++;
            }

            if (*tail)
                tail++;
        }

        tail--;

        if (*tail != '"')
            tail++;

        spot = *tail;
        *tail = '\0';

        if (*head == '*')
        {
            m = get_malias(player, head);

            if (!m)
            {
                notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "MAIL: Alias '%s' does not exist. Message not sent.", head);
                delete_mail_message(number);
                XFREE(list);
                XFREE(recip_array);
                return 0;
            }

            for (i = 0; i < m->numrecep; i++)
            {
                if (Good_obj(m->list[i]) && isPlayer(m->list[i]) && !Going(m->list[i]))
                {
                    if (n_recips >= max_recips)
                    {
                        max_recips += SBUF_SIZE;
                        tmp = (int *)XREALLOC(recip_array, max_recips * sizeof(int), "tmp");

                        if (!tmp)
                        {
                            delete_mail_message(number);
                            XFREE(list);
                            XFREE(recip_array);
                            return 0;
                        }

                        recip_array = tmp;
                    }

                    recip_array[n_recips] = m->list[i];
                    n_recips++;
                }
                else
                {
                    s = XMALLOC(LBUF_SIZE, "s");
                    XSNPRINTF(s, LBUF_SIZE, "Alias Error: Bad Player %d for %s", m->list[i], head);
                    errnum = add_mail_message(player, s);
                    add_count(errnum);
                    send_mail(GOD, GOD, tolist, NULL, NULL, subject, errnum, flags, silent);
                    delete_mail_message(errnum);
                    XFREE(s);
                }
            }
        }
        else
        {
            target = atoi(head);

            if (Good_obj(target) && !Going(target))
            {
                if (n_recips >= max_recips)
                {
                    max_recips += SBUF_SIZE;
                    tmp = (int *)XREALLOC(recip_array, max_recips * sizeof(int), "tmp");

                    if (!tmp)
                    {
                        delete_mail_message(number);
                        XFREE(list);
                        XFREE(recip_array);
                        return 0;
                    }

                    recip_array = tmp;
                }

                recip_array[n_recips] = target;
                n_recips++;
            }
        }

        /*
         * Get the next recip
         */
        *tail = spot;
        head = tail;

        if (*head == '"')
            head++;
    }

    /* Eliminate duplicates. */

    for (i = 0; i < n_recips; i++)
    {
        for (j = i + 1;
             (recip_array[i] != NOTHING) && (j < n_recips);
             j++)
        {
            if (recip_array[i] == recip_array[j])
                recip_array[i] = NOTHING;
        }

        if (recip_array[i] != NOTHING && !isPlayer(recip_array[i]))
            recip_array[i] = NOTHING;
    }

    /* Send it. */

    for (i = 0, j = 0; i < n_recips; i++)
    {
        if (recip_array[i] != NOTHING)
        {
            j++;
            send_mail(player, recip_array[i], tolist, cclist, bcclist, subject, number,
                      flags, silent);
        }
    }

    if (!j)
    {
        notify(player, "MAIL: None of the recipients exist. Message not sent.");
    }

    /* Clean up. */
    delete_mail_message(number);
    XFREE(list);
    XFREE(recip_array);
    return j;
}

/**
 * @brief End the message being written, and send it
 *
 * @param player Who writes it
 * @param flags  M_* to add
 */
void do_expmail_stop(dbref player, int flags)
{
    char *tolist, *cclist, *bcclist, *mailsub, *mailmsg, *mailflags;
    dbref aowner;
    int aflags, alen;
    tolist = atr_get(player, A_MAILTO, &aowner, &aflags, &alen);
    cclist = atr_get(player, A_MAILCC, &aowner, &aflags, &alen);
    bcclist = atr_get(player, A_MAILBCC, &aowner, &aflags, &alen);
    mailmsg = atr_get(player, A_MAILMSG, &aowner, &aflags, &alen);
    mailsub = atr_get(player, A_MAILSUB, &aowner, &aflags, &alen);
    mailflags = atr_get(player, A_MAILFLAGS, &aowner, &aflags, &alen);

    if (!*tolist || !*mailmsg || !Sending_Mail(player))
    {
        notify(player, "MAIL: No such message to send.");
    }
    else
    {
        mail_to_list(player, tolist, cclist, bcclist, mailsub, mailmsg, flags | atoi(mailflags), 0);
    }

    XFREE(tolist);
    XFREE(cclist);
    XFREE(bcclist);
    XFREE(mailmsg);
    XFREE(mailsub);
    XFREE(mailflags);
    set_module_flag(player, &mod_mail_flags[0], false);
}

/** @brief The command \@mail/abort: forget the message being written */
static void do_expmail_abort(dbref player)
{
    set_module_flag(player, &mod_mail_flags[0], false);
    notify(player, "MAIL: Message aborted.");
}

/**
 * @brief The command `~`: add text before the message being written
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    Not used
 * @param text   Text
 */
void do_prepend(dbref player, dbref cause __attribute__((unused)), int key __attribute__((unused)), char *text)
{
    char *oldmsg, *newmsg, *bp, *attr;
    dbref aowner;
    int aflags, alen;

    if (Sending_Mail(player))
    {
        oldmsg = atr_get(player, A_MAILMSG, &aowner, &aflags, &alen);

        if (*oldmsg)
        {
            bp = newmsg = XMALLOC(LBUF_SIZE, "newmsg");
            XSAFELBSTR(text + 1, newmsg, &bp);
            XSAFELBCHR(' ', newmsg, &bp);
            XSAFELBSTR(oldmsg, newmsg, &bp);
            *bp = '\0';
            atr_add_raw(player, A_MAILMSG, newmsg);
            XFREE(newmsg);
        }
        else
            atr_add_raw(player, A_MAILMSG, text + 1);

        XFREE(oldmsg);
        attr = atr_get_raw(player, A_MAILMSG);
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%d/%d characters prepended.", attr ? (int)strlen(attr) : 0, LBUF_SIZE);
        XFREE(attr);
    }
    else
    {
        notify(player, "MAIL: No message in progress.");
    }
}

/**
 * @brief The command `-`: add text to the message being written. `--` sends it
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    Not used
 * @param text   Text
 */
void do_postpend(dbref player, dbref cause __attribute__((unused)), int key __attribute__((unused)), char *text)
{
    char *oldmsg, *newmsg, *bp, *attr;
    dbref aowner;
    int aflags, alen;

    if ((*(text + 1) == '-') && !(*(text + 2)))
    {
        do_expmail_stop(player, 0);
        return;
    }

    if (Sending_Mail(player))
    {
        oldmsg = atr_get(player, A_MAILMSG, &aowner, &aflags, &alen);

        if (*oldmsg)
        {
            bp = newmsg = XMALLOC(LBUF_SIZE, "newmsg");
            XSAFELBSTR(oldmsg, newmsg, &bp);
            XSAFELBCHR(' ', newmsg, &bp);
            XSAFELBSTR(text + 1, newmsg, &bp);
            *bp = '\0';
            atr_add_raw(player, A_MAILMSG, newmsg);
            XFREE(newmsg);
        }
        else
            atr_add_raw(player, A_MAILMSG, text + 1);

        XFREE(oldmsg);
        attr = atr_get_raw(player, A_MAILMSG);
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%d/%d characters added.", attr ? (int)strlen(attr) : 0, LBUF_SIZE);
        XFREE(attr);
    }
    else
    {
        notify(player, "MAIL: No message in progress.");
    }
}

/**
 * @brief The command \@mail/edit: replace a text in the message being written
 *
 * @param player Who types it
 * @param from   Text to replace
 * @param to     New text
 */
static void do_edit_msg(dbref player, char *from, char *to)
{
    char *result, *msg;
    dbref aowner;
    int aflags, alen;

    if (Sending_Mail(player))
    {
        msg = atr_get(player, A_MAILMSG, &aowner, &aflags, &alen);
        result = replace_string(from, to, msg);
        atr_add(player, A_MAILMSG, result, aowner, aflags);
        notify(player, "Text edited.");
        XFREE(result);
        XFREE(msg);
    }
    else
    {
        notify(player, "MAIL: No message in progress.");
    }
}

/** @brief The command \@mail/proof: show the message being written */
static void do_mail_proof(dbref player)
{
    char *mailto, *names, *ccnames, *bccnames, *message, *subject;
    dbref aowner;
    int aflags, alen;

    if (Sending_Mail(player))
    {
        mailto = atr_get(player, A_MAILTO, &aowner, &aflags, &alen);
        names = make_namelist(player, mailto);
        XFREE(mailto);
        mailto = atr_get(player, A_MAILCC, &aowner, &aflags, &alen);
        ccnames = make_namelist(player, mailto);
        XFREE(mailto);
        mailto = atr_get(player, A_MAILBCC, &aowner, &aflags, &alen);
        bccnames = make_namelist(player, mailto);
        XFREE(mailto);
        subject = atr_get(player, A_MAILSUB, &aowner, &aflags, &alen);
        notify(player, DASH_LINE);
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "From:  %-*s  Subject: %-*s\nTo: %s", FIELD(Name(player), mushconf.player_name_length - 6), FIELD(subject, 35), names);
        XFREE(subject);

        if (*ccnames)
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Cc: %s", ccnames);

        if (*bccnames)
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Bcc: %s", bccnames);

        notify(player, DASH_LINE);

        if (!(message = atr_get_raw(player, A_MAILMSG)))
        {
            notify(player, "MAIL: No text.");
        }
        else
        {
            notify(player, message);
            notify(player, DASH_LINE);
            XFREE(message);
        }

        XFREE(names);
        XFREE(ccnames);
        XFREE(bccnames);
    }
    else
    {
        notify(player, "MAIL: No message in progress.");
    }
}

/**
 * @brief Change the description of an alias
 *
 * @param player Who types it
 * @param alias  Alias
 * @param desc   Description
 */
void do_malias_desc(dbref player, char *alias, char *desc)
{
    struct malias *m;

    if (!(m = get_malias(player, alias)))
    {
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "MAIL: Alias %s not found.", alias);
        return;
    }
    else if ((m->owner != GOD) || ExpMail(player))
    {
        XFREE_LATER(m->desc); /* free it up */

        if (strlen(desc) > 63)
        {
            notify(player, "MAIL: Description too long, truncated.");
            desc[63] = '\0';
        }

        m->desc = (char *)XMALLOC(sizeof(char) * (strlen(desc) + 1), "m->desc");
        XSTRCPY(m->desc, desc);

        /* The mail file has one description by line */
        for (desc = m->desc; *desc; desc++)
        {
            if (*desc == '\r' || *desc == '\n')
            {
                *desc = ' ';
            }
        }

        notify(player, "MAIL: Description changed.");
    }
    else
        notify(player, "MAIL: Permission denied.");

    return;
}

/**
 * @brief Change the owner of an alias
 *
 * @param player Who types it
 * @param alias  Alias
 * @param owner  New owner
 */
void do_malias_chown(dbref player, char *alias, char *owner)
{
    struct malias *m;
    dbref no = NOTHING;

    if (!(m = get_malias(player, alias)))
    {
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "MAIL: Alias %s not found.", alias);
        return;
    }
    else
    {
        if (!ExpMail(player))
        {
            notify(player, "MAIL: You cannot do that!");
            return;
        }
        else
        {
            if ((no = lookup_player(player, owner, 1)) == NOTHING)
            {
                notify(player, "MAIL: I do not see that here.");
                return;
            }

            m->owner = no;
            notify(player, "MAIL: Owner changed for alias.");
        }
    }
}

/**
 * @brief Add a member to an alias
 *
 * @param player Who types it
 * @param alias  Alias
 * @param person Player
 */
void do_malias_add(dbref player, char *alias, char *person)
{
    int i = 0;
    dbref thing;
    struct malias *m;
    thing = NOTHING;

    if (!(m = get_malias(player, alias)))
    {
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "MAIL: Alias %s not found.", alias);
        return;
    }

    thing = lookup_player(player, person, 1);

    if (!Good_obj(thing))
    {
        notify(player, "MAIL: I do not see that person here.");
        return;
    }

    if (!isPlayer(thing))
    {
        notify(player, "MAIL: Only players may be added.");
        return;
    }

    if (God(m->owner) && !ExpMail(player))
    {
        notify(player, "MAIL: Permission denied.");
        return;
    }

    for (i = 0; i < m->numrecep; i++)
    {
        if (m->list[i] == thing)
        {
            notify(player, "MAIL: That person is already on the list.");
            return;
        }
    }

    if (i >= (MALIAS_LEN - 1))
    {
        notify(player, "MAIL: The list is full.");
        return;
    }

    m->list[m->numrecep] = thing;
    m->numrecep = m->numrecep + 1;
    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "MAIL: %s added to %s", Name(thing), m->name);
}

/**
 * @brief Remove a member from an alias
 *
 * @param player Who types it
 * @param alias  Alias
 * @param person Player
 */
void do_malias_remove(dbref player, char *alias, char *person)
{
    int i, ok = 0;
    dbref thing;
    struct malias *m;
    thing = NOTHING;

    if (!(m = get_malias(player, alias)))
    {
        notify(player, "MAIL: Alias not found.");
        return;
    }

    if (God(m->owner) && !ExpMail(player))
    {
        notify(player, "MAIL: Permission denied.");
        return;
    }

    if (*person == '#')
        thing = parse_dbref(person + 1);

    if (thing == NOTHING)
        thing = lookup_player(player, person, 1);

    if (thing == NOTHING)
    {
        notify(player, "MAIL: I do not see that person here.");
        return;
    }

    for (i = 0; i < m->numrecep; i++)
    {
        if (ok)
            m->list[i] = m->list[i + 1];
        else if ((m->list[i] == thing) && !ok)
        {
            m->list[i] = m->list[i + 1];
            ok = 1;
        }
    }

    if (!ok)
    {
        notify(player, "MAIL: That person is not on the list.");
        return;
    }

    m->numrecep--;
    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "MAIL: %s removed from alias %s.", mail_name(thing), alias);
}

/**
 * @brief Change the name of an alias
 *
 * @param player  Who types it
 * @param alias   Alias
 * @param newname New name, after `*`
 */
void do_malias_rename(dbref player, char *alias, char *newname)
{
    struct malias *m;

    if ((m = get_malias(player, alias)) == NULL)
    {
        notify(player, "MAIL: I cannot find that alias!");
        return;
    }

    if (!ExpMail(player) && !(m->owner == player))
    {
        notify(player, "MAIL: Permission denied.");
        return;
    }

    if (*newname != '*')
    {
        notify(player, "MAIL: Bad alias.");
        return;
    }

    if (strlen(newname) > 31)
    {
        notify(player, "MAIL: Alias name too long, truncated.");
        newname[31] = '\0';
    }

    if (!ok_malias_name(newname + 1))
    {
        notify(player, "MAIL: Bad alias.");
        return;
    }

    if (get_malias(player, newname) != NULL)
    {
        notify(player, "MAIL: That name already exists!");
        return;
    }

    XFREE_LATER(m->name);
    m->name = (char *)XMALLOC(sizeof(char) * strlen(newname), "m->name");
    XSTRCPY(m->name, newname + 1);
    notify(player, "MAIL: Mailing Alias renamed.");
}

/**
 * @brief Remove an alias from the list
 *
 * @param which Its place in the list
 */
static void remove_malias(int which)
{
    free_malias(malias[which]);
    ma_top--;

    for (; which < ma_top; which++)
    {
        malias[which] = malias[which + 1];
    }
}

/**
 * @brief Delete an alias
 *
 * @param player Who types it
 * @param alias  Alias
 */
void do_malias_delete(dbref player, char *alias)
{
    int i = 0;
    struct malias *m;
    m = get_malias(player, alias);

    if (!m)
    {
        notify(player, "MAIL: Not a valid alias. Remember to prefix the alias name with *.");
        return;
    }

    if ((m->owner != player) && !ExpMail(player))
    {
        notify(player, "MAIL: Alias not found.");
        return;
    }

    for (i = 0; i < ma_top; i++)
    {
        if (malias[i] == m)
        {
            remove_malias(i);
            notify(player, "MAIL: Alias Deleted.");
            return;
        }
    }
}

/** @brief Show all the aliases of the game, to a manager of the mail */
void do_malias_adminlist(dbref player)
{
    struct malias *m;
    int i;

    if (!ExpMail(player))
    {
        do_malias_list_all(player);
        return;
    }

    notify(player, "Num  Name       Description                              Owner");

    for (i = 0; i < ma_top; i++)
    {
        m = malias[i];
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%-4d %-*.*s %-*.*s %-*.*s", i, CUT_FIELD(m->name, 10), CUT_FIELD(m->desc, 40), CUT_FIELD(mail_name(m->owner), 11));
    }

    notify(player, "***** End of Mail Aliases *****");
}

/** @brief Show how many aliases there are, and the room for them */
void do_malias_status(dbref player)
{
    if (!ExpMail(player))
        notify(player, "MAIL: Permission denied.");
    else
    {
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "MAIL: Number of mail aliases defined: %d", ma_top);
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "MAIL: Allocated slots %d", ma_size);
    }
}

/** @brief mail([\<player>,][\<number>]): number of messages, or text of one of them */
void fun_mail(char *buff, char **bufc, dbref player, dbref caller __attribute__((unused)), dbref cause __attribute__((unused)), char *fargs[], int nfargs, char *cargs[] __attribute__((unused)), int ncargs __attribute__((unused)))
{
    /* This function can take one of three formats: 1.  mail(num)  -->
     * returns message <num> for privs. 2.  mail(player)  -->
     * returns number of messages for <player>. 3.
     * mail(player, num)  -->  returns message <num> for
     * <player>.
     *
     * It can now take one more format: 4.  mail() --> returns number of
     * messages for executor
     */
    struct mail *mp;
    dbref playerask;
    int num, rc, uc, cc;

    if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 0, 2, buff, bufc))
    {
        return;
    }

    if ((nfargs == 0) || !fargs[0] || !fargs[0][0])
    {
        count_mail(player, 0, &rc, &uc, &cc);
        XSAFELTOS(buff, bufc, rc + uc, LBUF_SIZE);
        return;
    }

    if (nfargs == 1)
    {
        if (!is_number(fargs[0]))
        {
            /* handle the case of wanting to count the number of
             * messages
             */
            if ((playerask = lookup_player(player, fargs[0], 1)) == NOTHING)
            {
                XSAFELBSTR("#-1 NO SUCH PLAYER", buff, bufc);
                return;
            }
            else if ((player != playerask) && !Wizard(player))
            {
                XSAFENOPERM(buff, bufc);
                return;
            }
            else
            {
                count_mail(playerask, 0, &rc, &uc, &cc);
                XSAFESPRINTF(buff, bufc, "%d %d %d", rc, uc, cc);
                return;
            }
        }
        else
        {
            playerask = player;
            num = atoi(fargs[0]);
        }
    }
    else
    {
        if ((playerask = lookup_player(player, fargs[0], 1)) == NOTHING)
        {
            XSAFELBSTR("#-1 NO SUCH PLAYER", buff, bufc);
            return;
        }
        else if ((player != playerask) && !God(player))
        {
            XSAFENOPERM(buff, bufc);
            return;
        }

        num = atoi(fargs[1]);
    }

    if ((num < 1) || (Typeof(playerask) != TYPE_PLAYER))
    {
        XSAFELBSTR("#-1 NO SUCH MESSAGE", buff, bufc);
        return;
    }

    mp = mail_fetch(playerask, num);

    if (mp != NULL)
    {
        XSAFELBSTR(get_mail_message(mp->number), buff, bufc);
        return;
    }

    /* ran off the end of the list without finding anything */
    XSAFELBSTR("#-1 NO SUCH MESSAGE", buff, bufc);
}

/** @brief mailfrom([\<player>,]\<number>): who sent a message */
void fun_mailfrom(char *buff, char **bufc, dbref player, dbref caller __attribute__((unused)), dbref cause __attribute__((unused)), char *fargs[], int nfargs, char *cargs[] __attribute__((unused)), int ncargs __attribute__((unused)))
{
    /* This function can take these formats: 1) mailfrom(<num>) 2)
     * mailfrom(<player>,<num>) It returns the dbref of the player the
     * mail is from
     */
    struct mail *mp;
    dbref playerask;
    int num;

    if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 1, 2, buff, bufc))
    {
        return;
    }

    if (nfargs == 1)
    {
        playerask = player;
        num = atoi(fargs[0]);
    }
    else
    {
        if ((playerask = lookup_player(player, fargs[0], 1)) == NOTHING)
        {
            XSAFELBSTR("#-1 NO SUCH PLAYER", buff, bufc);
            return;
        }
        else if ((player != playerask) && !Wizard(player))
        {
            XSAFENOPERM(buff, bufc);
            return;
        }

        num = atoi(fargs[1]);
    }

    if ((num < 1) || (Typeof(playerask) != TYPE_PLAYER))
    {
        XSAFELBSTR("#-1 NO SUCH MESSAGE", buff, bufc);
        return;
    }

    mp = mail_fetch(playerask, num);

    if (mp != NULL)
    {
        XSAFELBCHR('#', buff, bufc);
        XSAFELTOS(buff, bufc, mp->from, LBUF_SIZE);
        return;
    }

    /* ran off the end of the list without finding anything */
    XSAFELBSTR("#-1 NO SUCH MESSAGE", buff, bufc);
}

/**
 * @brief Player whose mailbox a function reads
 *
 * @param name     Name given to the function: the one who calls it if there is none
 * @param god_only Only God reads this in the mailbox of somebody else
 * @param player Who asks
 * @param buff   Buffer for an error
 * @param bufc   Where to write next in it
 * @return NOTHING after an error, which is written in the answer
 */
static dbref mailbox_owner(dbref player, const char *name, bool god_only, char *buff, char **bufc)
{
    dbref owner = (name && *name) ? lookup_player(player, (char *)name, 1) : player;

    if (owner == NOTHING)
    {
        XSAFELBSTR("#-1 NO SUCH PLAYER", buff, bufc);
    }
    else if (owner != player && !(god_only ? God(player) : Wizard(player)))
    {
        XSAFENOPERM(buff, bufc);
        owner = NOTHING;
    }

    return owner;
}

/**
 * @brief Message of the current folder of a player. The answer has the error if there is none
 *
 * @param owner  Player
 * @param number Number of the message
 * @param buff   Buffer of the result
 * @param bufc   Where to write next in it
 */
static struct mail *mailbox_message(dbref owner, const char *number, char *buff, char **bufc)
{
    int num = (int)strtol(number, NULL, 10);
    struct mail *mp = (num > 0 && isPlayer(owner)) ? mail_fetch(owner, num) : NULL;

    if (!mp)
    {
        XSAFELBSTR("#-1 NO SUCH MESSAGE", buff, bufc);
    }

    return mp;
}

/** @brief Write a list of recipients: the dbrefs of the players, and the names of the aliases */
static void safe_recipients(const char *list, char *buff, char **bufc)
{
    bool word = false;

    for (; *list; list++)
    {
        if (*list != ' ' && !word && *list != '*')
        {
            XSAFELBCHR('#', buff, bufc);
        }

        word = (*list != ' ');
        XSAFELBCHR(*list, buff, bufc);
    }
}

/** @brief mailcount([\<player>]): number of messages in the current folder */
static void fun_mailcount(char *buff, char **bufc, dbref player, dbref caller __attribute__((unused)), dbref cause __attribute__((unused)), char *fargs[], int nfargs, char *cargs[] __attribute__((unused)), int ncargs __attribute__((unused)))
{
    dbref owner = NOTHING;
    int read = 0, unread = 0, cleared = 0;

    if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 0, 1, buff, bufc) || (owner = mailbox_owner(player, nfargs ? fargs[0] : NULL, false, buff, bufc)) == NOTHING)
    {
        return;
    }

    if (isPlayer(owner))
    {
        count_mail(owner, player_folder(owner), &read, &unread, &cleared);
    }

    XSAFELTOS(buff, bufc, read + unread, LBUF_SIZE);
}

/** @brief maillist([\<player>][, \<offset>[, \<limit>]]): numbers of the messages of the current folder */
static void fun_maillist(char *buff, char **bufc, dbref player, dbref caller __attribute__((unused)), dbref cause __attribute__((unused)), char *fargs[], int nfargs, char *cargs[] __attribute__((unused)), int ncargs __attribute__((unused)))
{
    dbref owner = NOTHING;
    int read = 0, unread = 0, cleared = 0;

    if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 0, 3, buff, bufc) || (owner = mailbox_owner(player, nfargs ? fargs[0] : NULL, false, buff, bufc)) == NOTHING)
    {
        return;
    }

    if (isPlayer(owner))
    {
        count_mail(owner, player_folder(owner), &read, &unread, &cleared);
    }

    long count = read + unread, offset = (nfargs > 1) ? strtol(fargs[1], NULL, 10) : 0, limit = (nfargs > 2) ? strtol(fargs[2], NULL, 10) : 0;

    offset = (offset < 0) ? 0 : offset;

    if (offset < count && limit > 0 && limit < count - offset)
    {
        count = offset + limit;
    }

    /* A number that is cut would be another message */
    for (long number = offset + 1; offset < count && number <= count && *bufc - buff < LBUF_SIZE - SBUF_SIZE; number++)
    {
        if (number > offset + 1)
        {
            XSAFELBCHR(' ', buff, bufc);
        }

        XSAFELTOS(buff, bufc, number, LBUF_SIZE);
    }
}

/** @brief mailinfo(\<number>, \<field>[, \<player>]): one information about a message */
static void fun_mailinfo(char *buff, char **bufc, dbref player, dbref caller __attribute__((unused)), dbref cause __attribute__((unused)), char *fargs[], int nfargs, char *cargs[] __attribute__((unused)), int ncargs __attribute__((unused)))
{
    if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 2, 3, buff, bufc))
    {
        return;
    }

    const char *field = fargs[1];
    dbref owner = mailbox_owner(player, (nfargs > 2) ? fargs[2] : NULL, !strcasecmp(field, "body"), buff, bufc);
    struct mail *mp = (owner == NOTHING) ? NULL : mailbox_message(owner, fargs[0], buff, bufc);

    if (!mp)
    {
        return;
    }

    if (!strcasecmp(field, "from") || !strcasecmp(field, "to"))
    {
        XSAFELBCHR('#', buff, bufc);
        XSAFELTOS(buff, bufc, strcasecmp(field, "to") ? mp->from : mp->to, LBUF_SIZE);
    }
    else if (!strcasecmp(field, "tolist"))
    {
        safe_recipients(mp->tolist, buff, bufc);
    }
    else if (!strcasecmp(field, "cc"))
    {
        safe_recipients(mp->cclist, buff, bufc);
    }
    else if (!strcasecmp(field, "subject"))
    {
        XSAFELBSTR(mp->subject, buff, bufc);
    }
    else if (!strcasecmp(field, "time"))
    {
        XSAFELBSTR(mp->time, buff, bufc);
    }
    else if (!strcasecmp(field, "body"))
    {
        XSAFELBSTR(get_mail_message(mp->number), buff, bufc);
    }
    else if (!strcasecmp(field, "size"))
    {
        XSAFELTOS(buff, bufc, (long)strlen(get_mail_message(mp->number)), LBUF_SIZE);
    }
    else if (!strcasecmp(field, "read"))
    {
        XSAFELTOS(buff, bufc, Read(mp) ? 1 : 0, LBUF_SIZE);
    }
    else if (!strcasecmp(field, "flags"))
    {
        /* The letters of TinyMUX, then ours */
        const struct
        {
            int flag;
            char letter;
        } letters[] = {{M_ISREAD, 'R'}, {M_URGENT, 'U'}, {M_CLEARED, 'C'}, {M_TAG, 'T'}, {M_FORWARD, 'F'}, {M_REPLY, 'P'}, {M_SAFE, 'S'}, {M_MASS, 'M'}};

        for (size_t i = 0; i < sizeof(letters) / sizeof(letters[0]); i++)
        {
            if (mp->read & letters[i].flag)
            {
                XSAFELBCHR(letters[i].letter, buff, bufc);
            }
        }
    }
    else
    {
        XSAFELBSTR("#-1 UNKNOWN FIELD", buff, bufc);
    }
}

/** @brief mailsubj([\<player>, ]\<number>): subject of a message */
static void fun_mailsubj(char *buff, char **bufc, dbref player, dbref caller __attribute__((unused)), dbref cause __attribute__((unused)), char *fargs[], int nfargs, char *cargs[] __attribute__((unused)), int ncargs __attribute__((unused)))
{
    dbref owner = NOTHING;
    struct mail *mp = NULL;

    if (fn_range_check(((FUN *)fargs[-1])->name, nfargs, 1, 2, buff, bufc) &&
        (owner = mailbox_owner(player, (nfargs > 1) ? fargs[0] : NULL, false, buff, bufc)) != NOTHING &&
        (mp = mailbox_message(owner, fargs[nfargs - 1], buff, bufc)) != NULL)
    {
        XSAFELBSTR(mp->subject, buff, bufc);
    }
}

/** @brief mailsend(\<players>, \<subject>, \<text>): send a message, and return the number of players who received it */
static void fun_mailsend(char *buff, char **bufc, dbref player, dbref caller __attribute__((unused)), dbref cause __attribute__((unused)), char *fargs[], int nfargs __attribute__((unused)), char *cargs[] __attribute__((unused)), int ncargs __attribute__((unused)))
{
    static bool sending = false;
    char *tolist = NULL;

    /* The signature of the sender and the @mail of who receives are softcode */
    if (sending)
    {
        XSAFELBSTR("#-1 MAIL ALREADY IN PROGRESS", buff, bufc);
    }
    else if (!*fargs[0])
    {
        XSAFELBSTR("#-1 NO RECIPIENTS", buff, bufc);
    }
    else if (!*fargs[1])
    {
        XSAFELBSTR("#-1 NO SUBJECT", buff, bufc);
    }
    else if (!*fargs[2])
    {
        XSAFELBSTR("#-1 NO MESSAGE", buff, bufc);
    }
    else if ((tolist = make_numlist(player, fargs[0])) == NULL)
    {
        XSAFELBSTR("#-1 NO VALID RECIPIENTS", buff, bufc);
    }
    else
    {
        sending = true;

        int count = mail_to_list(player, tolist, NULL, NULL, fargs[1], fargs[2], 0, 1);

        sending = false;
        XFREE(tolist);

        if (count)
        {
            XSAFELTOS(buff, bufc, count, LBUF_SIZE);
        }
        else
        {
            XSAFELBSTR("#-1 NO VALID RECIPIENTS", buff, bufc);
        }
    }
}

FUN mod_mail_functable[] = {
    {"MAIL", fun_mail, 0, FN_VARARGS, CA_PUBLIC, NULL},
    {"MAILCOUNT", fun_mailcount, 0, FN_VARARGS, CA_PUBLIC, NULL},
    {"MAILFROM", fun_mailfrom, 0, FN_VARARGS, CA_PUBLIC, NULL},
    {"MAILINFO", fun_mailinfo, 0, FN_VARARGS, CA_PUBLIC, NULL},
    {"MAILLIST", fun_maillist, 0, FN_VARARGS, CA_PUBLIC, NULL},
    {"MAILSEND", fun_mailsend, 3, FN_DBFX | FN_OUTFX, CA_NO_SLAVE | CA_NO_GUEST, NULL},
    {"MAILSUBJ", fun_mailsubj, 0, FN_VARARGS, CA_PUBLIC, NULL},
    {NULL, NULL, 0, 0, 0, NULL}};

/* --------------------------------------------------------------------------
 * Operations of the API: the mail panel of the web client uses them.
 */

#define MAIL_PAGE 100 /*!< Messages in one answer of mail_list */

/** @brief Tell the clients of a player that their mail changed, with the number of unread messages */
static void mail_changed(dbref player)
{
    int read = 0, unread = 0, cleared = 0;
    char data[64];

    if (!Connected(player))
    {
        return;
    }

    count_mail(player, player_folder(player), &read, &unread, &cleared);
    XSNPRINTF(data, sizeof(data), "Mail.Changed {\"unread\":%d}", unread);
    send_client_data(player, data);
}

/** @brief Message of a request, in any folder. The reply has the error if there is none */
static struct mail *requested_mail(dbref player, const JSON_OBJECT *request, TEXT *reply)
{
    long id = api_read_number(request, "mail", UINT_MAX);
    struct mail *mp = (struct mail *)nhashfind((int)player, &mod_mail_msg_htab);

    while (mp && (id < 0 || mp->id != (unsigned long)id))
    {
        mp = mp->next;
    }

    if (!mp)
    {
        api_fail(reply, "not_found", "There is no such message.");
    }

    return mp;
}

/** @brief What a list and a message both have */
static void describe_mail(TEXT *reply, struct mail *mp)
{
    char *subject = ansi_strip_ansi(mp->subject), *when = XSTRDUP(mp->time, "when");
    struct tm parts = {0};

    api_add_dbref(reply, "from", (Good_obj(mp->from) && isPlayer(mp->from)) ? mp->from : NOTHING);
    api_add_text(reply, "name", mail_name(mp->from));
    api_add_text(reply, "subject", subject);

    if (do_convtime(when, &parts))
    {
        parts.tm_isdst = -1;
        api_add_number(reply, "sent", (long long)mktime(&parts));
    }

    api_add_bool(reply, "read", Read(mp));
    api_add_bool(reply, "urgent", Urgent(mp));
    api_add_bool(reply, "cleared", Cleared(mp));
    XFREE(subject);
    XFREE(when);
}

/** @brief mail_list: the current folder, the last messages first */
static bool run_mail_list(dbref player, const JSON_OBJECT *request, TEXT *reply)
{
    long before = json_find(request, "before") ? api_read_number(request, "before", UINT_MAX) : UINT_MAX;
    int count = 0, unread = 0, written = 0, i = 0;
    struct mail **messages = NULL;

    if (before < 0)
    {
        return api_fail(reply, "invalid_field", "'before' is the number 'mail' of a message.");
    }

    messages = folder_messages(player, &count);
    api_add_number(reply, "folder", player_folder(player));
    api_add_number(reply, "count", count);
    api_add_name(reply, "messages");
    text_puts(reply, "[");

    for (i = count - 1; i >= 0; i--)
    {
        unread += Unread(messages[i]) ? 1 : 0;

        if (messages[i]->id < (unsigned long)before && written <= MAIL_PAGE && written++ < MAIL_PAGE)
        {
            char start[64];

            XSNPRINTF(start, sizeof(start), "%s{\"mail\":%u", written > 1 ? "," : "", messages[i]->id);
            text_puts(reply, start);
            api_add_number(reply, "number", i + 1);
            describe_mail(reply, messages[i]);
            text_puts(reply, "}");
        }
    }

    text_puts(reply, "]");
    api_add_number(reply, "unread", unread);
    api_add_bool(reply, "more", written > MAIL_PAGE);
    XFREE(messages);
    return true;
}

/** @brief mail_read: a message, which is then read */
static bool run_mail_read(dbref player, const JSON_OBJECT *request, TEXT *reply)
{
    struct mail *mp = requested_mail(player, request, reply);

    if (!mp)
    {
        return false;
    }

    char *to = make_namelist(player, mp->tolist), *cc = make_namelist(player, mp->cclist);
    bool unread = Unread(mp);

    mp->read |= M_ISREAD;
    describe_mail(reply, mp);
    api_add_text(reply, "to", to);
    api_add_text(reply, "cc", cc);
    api_add_colored_text(reply, "text", player, get_mail_message(mp->number));
    XFREE(to);
    XFREE(cc);

    if (unread)
    {
        mail_changed(player);
    }

    return true;
}

/** @brief mail_clear and mail_unclear: a cleared message goes away when the player disconnects */
static bool change_cleared(dbref player, const JSON_OBJECT *request, TEXT *reply, bool cleared)
{
    struct mail *mp = requested_mail(player, request, reply);

    if (!mp)
    {
        return false;
    }

    mp->read = cleared ? mp->read | M_CLEARED : mp->read & ~M_CLEARED;
    mail_changed(player);
    return true;
}

/** @brief Operation `mail_clear` of the API: mark messages to delete */
static bool run_mail_clear(dbref player, const JSON_OBJECT *request, TEXT *reply)
{
    return change_cleared(player, request, reply, true);
}

/** @brief Operation `mail_unclear` of the API: remove this mark */
static bool run_mail_unclear(dbref player, const JSON_OBJECT *request, TEXT *reply)
{
    return change_cleared(player, request, reply, false);
}

/** @brief mail_send: the text is not evaluated */
static bool run_mail_send(dbref player, const JSON_OBJECT *request, TEXT *reply)
{
    const JSON_FIELD *to = json_find(request, "to"), *subject = json_find(request, "subject"), *lines = json_find(request, "text");
    TEXT text = {0};
    char *names = NULL, *list = NULL;
    int count = 0;

    if (!api_is_plain(to, "") || !api_is_plain(subject, "") || !api_is_plain(lines, "\t\r\n"))
    {
        return api_fail(reply, "invalid_text", "A text has a character that the game does not accept.");
    }

    if (!to->value[strspn(to->value, " ")] || !subject->value[strspn(subject->value, " ")] || !lines->value[strspn(lines->value, " \t\r\n")])
    {
        return api_fail(reply, "invalid_field", "A message needs a recipient, a subject and a text.");
    }

    if (to->len >= LBUF_SIZE || subject->len >= MBUF_SIZE || !api_read_lines(lines, &text))
    {
        return api_fail(reply, "too_long", "The message is too long.");
    }

    names = XMALLOC(LBUF_SIZE, "names");
    XSTRCPY(names, to->value);

    /* They tell the player what is wrong */
    if ((list = make_numlist(player, names)) != NULL)
    {
        char *title = XSTRDUP(subject->value, "title");

        count = mail_to_list(player, list, NULL, NULL, title, text.data, 0, 1);
        XFREE(title);
        XFREE(list);
    }

    XFREE(names);
    text_free(&text);

    if (!count)
    {
        return api_fail(reply, "not_sent", "The message was not sent.");
    }

    api_add_number(reply, "recipients", count);
    return true;
}

static const API_OPERATION mod_mail_operations[] = {
    {"mail_list", "@mail", run_mail_list, {NULL}, true, true},
    {"mail_read", "@mail", run_mail_read, {NULL}, true, true},
    {"mail_clear", "@mail", run_mail_clear, {NULL}, true, true},
    {"mail_unclear", "@mail", run_mail_unclear, {NULL}, true, true},
    {"mail_send", "@mail", run_mail_send, {"to", "subject", "text"}, true, true},
    {NULL, NULL, NULL, {NULL}, false, false}};

/* --------------------------------------------------------------------------
 * Command tables.
 */

NAMETAB mail_sw[] = {
    {(char *)"abort", 1, CA_NO_SLAVE | CA_NO_GUEST, MAIL_ABORT},
    {(char *)"alias", 4, CA_NO_SLAVE | CA_NO_GUEST, MAIL_ALIAS},
    {(char *)"alist", 2, CA_NO_SLAVE | CA_NO_GUEST, MAIL_ALIST},
    {(char *)"bcc", 2, CA_NO_SLAVE | CA_NO_GUEST, MAIL_BCC},
    {(char *)"cc", 2, CA_NO_SLAVE | CA_NO_GUEST, MAIL_CC},
    {(char *)"clear", 1, CA_NO_SLAVE | CA_NO_GUEST, MAIL_CLEAR},
    {(char *)"debug", 1, CA_NO_SLAVE | CA_NO_GUEST, MAIL_DEBUG},
    {(char *)"dstats", 2, CA_NO_SLAVE | CA_NO_GUEST, MAIL_DSTATS},
    {(char *)"edit", 2, CA_NO_SLAVE | CA_NO_GUEST, MAIL_EDIT},
    {(char *)"file", 2, CA_NO_SLAVE | CA_NO_GUEST, MAIL_FILE},
    {(char *)"folder", 3, CA_NO_SLAVE | CA_NO_GUEST, MAIL_FOLDER},
    {(char *)"forward", 2, CA_NO_SLAVE | CA_NO_GUEST, MAIL_FORWARD},
    {(char *)"fstats", 2, CA_NO_SLAVE | CA_NO_GUEST, MAIL_FSTATS},
    {(char *)"fwd", 2, CA_NO_SLAVE | CA_NO_GUEST, MAIL_FORWARD},
    {(char *)"list", 1, CA_NO_SLAVE | CA_NO_GUEST, MAIL_LIST},
    {(char *)"nuke", 1, CA_NO_SLAVE | CA_NO_GUEST, MAIL_NUKE},
    {(char *)"proof", 2, CA_NO_SLAVE | CA_NO_GUEST, MAIL_PROOF},
    {(char *)"purge", 1, CA_NO_SLAVE | CA_NO_GUEST, MAIL_PURGE},
    {(char *)"quick", 1, CA_NO_SLAVE | CA_NO_GUEST, MAIL_QUICK},
    {(char *)"quote", 3, CA_NO_SLAVE | CA_NO_GUEST, MAIL_QUOTE | SW_MULTIPLE},
    {(char *)"read", 1, CA_NO_SLAVE | CA_NO_GUEST, MAIL_READ},
    {(char *)"reply", 3, CA_NO_SLAVE | CA_NO_GUEST, MAIL_REPLY},
    {(char *)"replyall", 6, CA_NO_SLAVE | CA_NO_GUEST, MAIL_REPLYALL},
    {(char *)"retract", 3, CA_NO_SLAVE | CA_NO_GUEST, MAIL_RETRACT},
    {(char *)"review", 3, CA_NO_SLAVE | CA_NO_GUEST, MAIL_REVIEW},
    {(char *)"safe", 2, CA_NO_SLAVE | CA_NO_GUEST, MAIL_SAFE},
    {(char *)"send", 0, CA_NO_SLAVE | CA_NO_GUEST, MAIL_SEND},
    {(char *)"stats", 2, CA_NO_SLAVE | CA_NO_GUEST, MAIL_STATS},
    {(char *)"tag", 1, CA_NO_SLAVE | CA_NO_GUEST, MAIL_TAG},
    {(char *)"to", 2, CA_NO_SLAVE | CA_NO_GUEST, MAIL_TO},
    {(char *)"unclear", 1, CA_NO_SLAVE | CA_NO_GUEST, MAIL_UNCLEAR},
    {(char *)"untag", 3, CA_NO_SLAVE | CA_NO_GUEST, MAIL_UNTAG},
    {(char *)"urgent", 2, CA_NO_SLAVE | CA_NO_GUEST, MAIL_URGENT},
    {NULL, 0, 0, 0}};

NAMETAB malias_sw[] = {
    {(char *)"desc", 1, CA_NO_SLAVE | CA_NO_GUEST, MALIAS_DESC},
    {(char *)"chown", 1, CA_NO_SLAVE | CA_NO_GUEST, MALIAS_CHOWN},
    {(char *)"add", 1, CA_NO_SLAVE | CA_NO_GUEST, MALIAS_ADD},
    {(char *)"remove", 1, CA_NO_SLAVE | CA_NO_GUEST, MALIAS_REMOVE},
    {(char *)"delete", 1, CA_NO_SLAVE | CA_NO_GUEST, MALIAS_DELETE},
    {(char *)"rename", 1, CA_NO_SLAVE | CA_NO_GUEST, MALIAS_RENAME},
    {(char *)"list", 1, CA_NO_SLAVE | CA_NO_GUEST, MALIAS_LIST},
    {(char *)"status", 1, CA_NO_SLAVE | CA_NO_GUEST, MALIAS_STATUS},
    {NULL, 0, 0, 0}};

CMDENT mod_mail_cmdtable[] = {
    {(char *)"@mail", mail_sw, CA_NO_SLAVE | CA_NO_GUEST, 0, CS_TWO_ARG | CS_INTERP, NULL, NULL, NULL, {do_mail}},
    {(char *)"@malias", malias_sw, CA_NO_SLAVE | CA_NO_GUEST, 0, CS_TWO_ARG | CS_INTERP, NULL, NULL, NULL, {do_malias}},
    {(char *)"-", NULL, CA_NO_GUEST | CA_NO_SLAVE | CF_DARK, 0, CS_ONE_ARG | CS_INTERP | CS_LEADIN, NULL, NULL, NULL, {do_postpend}},
    {(char *)"~", NULL, CA_NO_GUEST | CA_NO_SLAVE | CF_DARK, 0, CS_ONE_ARG | CS_INTERP | CS_LEADIN, NULL, NULL, NULL, {do_prepend}},
    {(char *)NULL, NULL, 0, 0, 0, NULL, NULL, NULL, {NULL}}};

/**
 * @brief A player connects: tell them about their mail. The functions from here to the end are called by the server
 *
 * @param player Who does it
 * @param reason Why
 * @param num    Number of connections of the player
 */
void mod_mail_announce_connect(dbref player, char *reason __attribute__((unused)), int num __attribute__((unused)))
{
    check_mail(player, 0, 0);

    if (Sending_Mail(player))
    {
        notify(player, "MAIL: You have a mail message in progress.");
    }
}

/**
 * @brief A player disconnects: remove the messages that they marked with \@mail/clear
 *
 * @param player Who does it
 * @param reason Why
 * @param num    Number of connections of the player
 */
void mod_mail_announce_disconnect(dbref player, char *reason __attribute__((unused)), int num __attribute__((unused)))
{
    do_mail_purge(player);
}

/** @brief A player is destroyed: their number can be given to a new player, who must inherit nothing */
void mod_mail_destroy_player(dbref player __attribute__((unused)), dbref victim)
{
    struct mail *mp;
    dbref thing;
    int i, j, k;

    /*
     * The number of the victim can be given to a new player, who must not
     * inherit the mailbox, the sent messages nor the aliases.
     */
    while ((mp = (struct mail *)nhashfind((int)victim, &mod_mail_msg_htab)) != NULL)
    {
        remove_mail(mp);
    }

    MAIL_ITER_ALL(mp, thing)
    {
        if (mp->from == victim)
        {
            mp->from = NOTHING;
        }
    }

    for (i = ma_top - 1; i >= 0; i--)
    {
        if (malias[i]->owner == victim)
        {
            remove_malias(i);
            continue;
        }

        for (j = k = 0; j < malias[i]->numrecep; j++)
        {
            if (malias[i]->list[j] != victim)
            {
                malias[i]->list[k++] = malias[i]->list[j];
            }
        }

        malias[i]->numrecep = k;
    }
}

/** @brief The server started: remove the messages that are too old */
void mod_mail_cleanup_startup(void)
{
    check_mail_expiration();
}

/** @brief Start of the module: settings, commands, functions, flags and operations of the API */
void mod_mail_init(void)
{
    mod_mail_config.mail_expiration = 14;
    mod_mail_config.mail_db_top = 0;
    mod_mail_config.mail_db_size = 0;
    mod_mail_config.mail_freelist = 0;

    use_server_version(&mod_mail_version, "Mail system for TinyMUSH");
    register_flags("mail", mod_mail_flags);
    register_commands(mod_mail_cmdtable);
    register_prefix_cmds("-~");
    register_functions(mod_mail_functable);
    register_operations("mail", mod_mail_operations);
    register_hashtables(NULL, mod_mail_nhashtable);
}

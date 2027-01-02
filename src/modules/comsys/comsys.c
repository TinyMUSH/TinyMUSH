/**
 * @file comsys.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief DarkZone-style channel subsystem for player-to-player communication
 * @ingroup modules
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#include "module.h"

#include <ctype.h>
#include <string.h>
#include <errno.h>
#include <limits.h>
#include <time.h>

MODULE_FUNCTIONS(comsys);

/* --------------------------------------------------------------------------
 * Constants.
 */

/** Powers of this module */
static MODULE_POWER mod_comsys_powers[] = {
    {"comm_all", CA_WIZARD, CA_PUBLIC, 0}, /*!< Channel wizard */
    {NULL, 0, 0, 0}};

#define Comm_All(c) (Has_module_power(c, mod_comsys_powers[0]) || Wizard(c))

#define NO_CHAN_MSG "That is not a valid channel name."

#define CHAN_FLAG_PUBLIC 0x00000010
#define CHAN_FLAG_LOUD 0x00000020
#define CHAN_FLAG_P_JOIN 0x00000040
#define CHAN_FLAG_P_TRANS 0x00000080
#define CHAN_FLAG_P_RECV 0x00000100
#define CHAN_FLAG_O_JOIN 0x00000200
#define CHAN_FLAG_O_TRANS 0x00000400
#define CHAN_FLAG_O_RECV 0x00000800
#define CHAN_FLAG_SPOOF 0x00001000

#define CBOOT_QUIET 1      /* No boot message, just has left */
#define CEMIT_NOHEADER 1   /* Channel emit without header */
#define CHANNEL_SET 1      /* Set channel flag */
#define CHANNEL_CHARGE 2   /* Set channel charge */
#define CHANNEL_DESC 4     /* Set channel desc */
#define CHANNEL_LOCK 8     /* Set channel lock */
#define CHANNEL_OWNER 16   /* Set channel owner */
#define CHANNEL_JOIN 32    /* Channel lock: join */
#define CHANNEL_TRANS 64   /* Channel lock: transmit */
#define CHANNEL_RECV 128   /* Channel lock: receive */
#define CHANNEL_HEADER 256 /* Set channel header */
#define CHANNEL_HISTORY 512 /* Set how many messages the channel keeps */
#define CLIST_FULL 1       /* Full listing of channels */
#define CLIST_HEADER 2     /* Header listing of channels */
#define CWHO_ALL 1         /* Show disconnected players on channel */

#define MAX_CHAN_NAME_LEN 20
#define MAX_CHAN_ALIAS_LEN 10
#define MAX_CHAN_DESC_LEN 256
#define MAX_CHAN_HEAD_LEN 64
#define DEFAULT_RECALL 10 /* Messages shown by "<alias> last" */

/* --------------------------------------------------------------------------
 * Configuration and hash tables.
 */

struct mod_comsys_confstorage
{
    char *public_channel; /* Name of public channel */
    char *guests_channel; /* Name of guests channel */
    char *public_calias;  /* Alias of public channel */
    char *guests_calias;  /* Alias of guests channel */
    int history_limit;    /* Most messages that a channel can keep */
} mod_comsys_config;

CONF mod_comsys_conftable[] = {
    {(char *)"channel_history_limit", cf_int, CA_GOD, CA_PUBLIC, &mod_comsys_config.history_limit, 0},
    {(char *)"guests_calias", cf_string, CA_STATIC, CA_PUBLIC, (int *)&mod_comsys_config.guests_calias, SBUF_SIZE},
    {(char *)"guests_channel", cf_string, CA_STATIC, CA_PUBLIC, (int *)&mod_comsys_config.guests_channel, SBUF_SIZE},
    {(char *)"public_calias", cf_string, CA_STATIC, CA_PUBLIC, (int *)&mod_comsys_config.public_calias, SBUF_SIZE},
    {(char *)"public_channel", cf_string, CA_STATIC, CA_PUBLIC, (int *)&mod_comsys_config.public_channel, SBUF_SIZE},
    {NULL, NULL, 0, 0, NULL, 0}};

HASHTAB mod_comsys_comsys_htab;
HASHTAB mod_comsys_calias_htab;
HASHTAB mod_comsys_comlist_htab;

MODHASHES mod_comsys_hashtable[] = {
    {"Channels", &mod_comsys_comsys_htab, 15, 8},
    {"Channel aliases", &mod_comsys_calias_htab, 500, 16},
    {NULL, NULL, 0, 0}};

MODHASHES mod_comsys_nhashtable[] = {
    {"Channel lists", &mod_comsys_comlist_htab, 100, 16},
    {NULL, NULL, 0, 0}};

MODVER mod_comsys_version;

/* --------------------------------------------------------------------------
 * Structure definitions.
 */

typedef struct com_player CHANWHO;
struct com_player
{
    dbref player;
    int is_listening;
    CHANWHO *next;
};

/** A message that a channel keeps */
typedef struct com_message
{
    struct com_message *next; /*!< The one after it, more recent */
    time_t sent;
    dbref sender; /*!< NOTHING once it is destroyed */
    char *text;
} CHANMSG;

typedef struct com_channel CHANNEL;
struct com_channel
{
    char *name;
    dbref owner;
    unsigned int flags;
    char *header;          /* channel header prefixing messages */
    int num_who;           /* number of people on the channel */
    CHANWHO *who;          /* linked list of players on channel */
    int num_connected;     /* number of connected players on channel */
    CHANWHO **connect_who; /* array of connected player who structs */
    int charge;            /* cost to use channel */
    int charge_collected;  /* amount paid thus far */
    int num_sent;          /* number of messages sent */
    char *descrip;         /* description */
    BOOLEXP *join_lock;    /* who can join */
    BOOLEXP *trans_lock;   /* who can transmit */
    BOOLEXP *recv_lock;    /* who can receive */
    int history_size;      /* messages to keep, 0 for none */
    int history_count;     /* messages in the list */
    CHANMSG *history;      /* oldest message */
    CHANMSG *history_last; /* newest message */
};

typedef struct com_alias COMALIAS;
struct com_alias
{
    dbref player;
    char *alias;
    char *title;
    CHANNEL *channel;
};

typedef struct com_list COMLIST;
struct com_list
{
    COMALIAS *alias_ptr;
    COMLIST *next;
};

/* --------------------------------------------------------------------------
 * Macros.
 */

#define lookup_channel(s) ((CHANNEL *)hashfind((s), &mod_comsys_comsys_htab))

#define lookup_clist(d) \
    ((COMLIST *)nhashfind((int)(d), &mod_comsys_comlist_htab))

#define ok_joinchannel(d, c) \
    ok_chanperms((d), (c), CHAN_FLAG_P_JOIN, CHAN_FLAG_O_JOIN, (c)->join_lock)

#define ok_recvchannel(d, c) \
    ok_chanperms((d), (c), CHAN_FLAG_P_RECV, CHAN_FLAG_O_RECV, (c)->recv_lock)

#define ok_sendchannel(d, c) \
    ok_chanperms((d), (c), CHAN_FLAG_P_TRANS, CHAN_FLAG_O_TRANS, (c)->trans_lock)

/**
 * @brief Find a channel, or tell the player that it does not exist
 *
 * @return NULL without this channel
 */
static CHANNEL *find_channel(dbref player, char *name)
{
    CHANNEL *chp = lookup_channel(name);

    if (!chp)
    {
        notify(player, NO_CHAN_MSG);
    }

    return chp;
}

/**
 * @brief Find a channel that the player can change, or tell them why not
 *
 * @return NULL without this channel, or without the permission
 */
static CHANNEL *find_owned_channel(dbref player, char *name)
{
    CHANNEL *chp = find_channel(player, name);

    if (chp && !Comm_All(player) && player != chp->owner)
    {
        notify(player, NOPERM_MESSAGE);
        return NULL;
    }

    return chp;
}

/**
 * @brief Remove an alias of a channel
 *
 * A message evaluates locks, whose softcode can change the channels: the functions that send it still use what is removed.
 */
static void clear_chan_alias(char *name, COMALIAS *alias)
{
    XFREE_LATER(alias->alias);
    XFREE_LATER(alias->title);
    XFREE_LATER(alias);
    hashdelete(name, &mod_comsys_calias_htab);
}

/**
 * @brief Is this object a member of the channel, connected or not?
 *
 * @return 1 or 0
 */
static int is_onchannel(dbref player, CHANNEL *chp)
{
    CHANWHO *wp;

    for (wp = chp->who; wp != NULL; wp = wp->next)
    {
        if (wp->player == player)
            return 1;
    }

    return 0;
}

/**
 * @brief Is this object connected, and does it listen to the channel?
 *
 * @return 1 or 0
 */
static int is_listenchannel(dbref player, CHANNEL *chp)
{
    int i;

    if (!chp->connect_who)
        return 0;

    for (i = 0; i < chp->num_connected; i++)
    {
        if (chp->connect_who[i] && chp->connect_who[i]->player == player)
            return (chp->connect_who[i]->is_listening);
    }

    return 0;
}

/**
 * @brief Does this member listen to the channel, connected or not?
 *
 * @return 1 or 0
 */
static int is_listening_disconn(dbref player, CHANNEL *chp)
{
    CHANWHO *wp;

    for (wp = chp->who; wp != NULL; wp = wp->next)
    {
        if (wp->player == player)
            return (wp->is_listening);
    }

    return 0;
}

/**
 * @brief Can this text be the name of a channel, an alias or a title?
 *
 * @param str       Text
 * @param maxlen    Size of the buffer that keeps it
 * @param ok_spaces Accept spaces
 * @param ok_ansi   Accept colors
 * @return 1 or 0
 */
static int ok_channel_string(char *str, int maxlen, int ok_spaces, int ok_ansi)
{
    char *p;

    if (!str || !*str)
        return 0;

    if ((int)strlen(str) > maxlen - 1)
        return 0;

    for (p = str; *p; p++)
    {
        if ((!ok_spaces && isspace(*p)) ||
            (!ok_ansi && (*p == C_ANSI_ESC)))
        {
            return 0;
        }
    }

    return 1;
}

/**
 * @brief Copy a title, and end its colors
 *
 * @param title Title
 * @return The copy. The next call replaces it
 */
static char *munge_comtitle(char *title)
{
    static char tbuf[MBUF_SIZE];
    char *tp;
    tp = tbuf;

    *tbuf = 0x00;

    if (strchr(title, C_ANSI_ESC))
    {
        XSAFESTRCAT(tbuf, &tp, title, MBUF_SIZE - (strlen(C_ANSI_NORMAL_SEQ) + 1));
        XSAFEMBSTR(C_ANSI_NORMAL_SEQ, tbuf, &tp);
    }
    else
    {
        XSAFEMBSTR(title, tbuf, &tp);
    }

    return tbuf;
}

/**
 * @brief Does the channel allow something to this object?
 *
 * @param player Object
 * @param chp    Channel
 * @param pflag  Flag of the channel that allows it to players
 * @param oflag  The one that allows it to objects
 * @param c_lock Lock that also allows it
 * @return 1 or 0
 */
static int ok_chanperms(dbref player, CHANNEL *chp, int pflag, int oflag, BOOLEXP *c_lock)
{
    if (Comm_All(player))
        return 1;

    if (!Good_obj(player))
        return 0;

    switch (Typeof(player))
    {
    case TYPE_PLAYER:
        if (chp->flags & pflag)
            return 1;

        break;

    case TYPE_THING:
        if (chp->flags & oflag)
            return 1;

        break;

    default: /* only players and things on channels */
        return 0;
    }

    /* If we don't have a flag, and we don't have a lock, we default to
     * permission denied.
     */
    if (!c_lock)
        return 0;

    /* Channel locks are evaluated with respect to the channel owner. */

    if (boolexp_eval(player, chp->owner, chp->owner, c_lock))
        return 1;

    return 0;
}

/**
 * @brief Find an alias of a player
 *
 * @param player    Player
 * @param alias_str Alias
 * @return The alias, or NULL
 */
static COMALIAS *lookup_calias(dbref player, char *alias_str)
{
    char *s;
    COMALIAS *cas;
    s = XTEXT(LBUF_SIZE, "s");
    if (!s)
    {
        return NULL;
    }
    XSNPRINTF(s, LBUF_SIZE, "%d.%s", player, alias_str);
    cas = (COMALIAS *)hashfind(s, &mod_comsys_calias_htab);
    XFREE(s);
    return (cas);
}

/** @brief Make again the list of the members of a channel who are connected */
static void update_comwho(CHANNEL *chp)
{
    /* We have to call this every time a channel is joined or left,
     * explicitly, as well as when players connect and disconnect.
     * This is a candidate for optimization; we should really just update
     * the list in-place, but this will do.
     */
    CHANWHO *wp;
    int i, count;
    /* We're only interested in whether or not a player is connected,
     * not whether or not they're actually listening to the channel.
     */
    count = 0;

    for (wp = chp->who; wp != NULL; wp = wp->next)
    {
        if (!isPlayer(wp->player) || Connected(wp->player))
            count++;
    }

    if (chp->connect_who)
        XFREE_LATER(chp->connect_who);

    chp->num_connected = count;

    if (count > 0)
    {
        chp->connect_who = (CHANWHO **)XCALLOC(count, sizeof(CHANWHO *), "chp->connect_who");
        if (!chp->connect_who)
        {
            chp->num_connected = 0;
            return;
        }
        i = 0;

        for (wp = chp->who; wp != NULL; wp = wp->next)
        {
            if (!isPlayer(wp->player) || Connected(wp->player))
            {
                if (i < count)
                {
                    chp->connect_who[i] = wp;
                    i++;
                }
            }
        }
    }
    else
    {
        chp->connect_who = NULL;
    }
}

/** What Chatformat gets about something that was said */
typedef struct
{
    const char *type;  /*!< " for a text, : or ; for a pose, | for \@cemit, @ for the channel itself */
    const char *text;  /*!< Text as it was typed */
    const char *name;  /*!< Name of the speaker, or nothing if the channel hides it */
    const char *title; /*!< Title of the speaker on this channel */
} COMTEXT;

/** @brief Write who really sent a message, for those with the flag NOSPOOF */
static void com_source(dbref cause, char *buff, char **bufc)
{
    XSAFELBCHR('[', buff, bufc);
    safe_name(cause, buff, bufc);
    XSAFELBCHR('(', buff, bufc);
    XSAFELBCHR('#', buff, bufc);
    XSAFELTOS(buff, bufc, cause, LBUF_SIZE - 1);
    XSAFELBCHR(')', buff, bufc);

    if (Good_obj(cause) && cause != Owner(cause))
    {
        XSAFELBCHR('{', buff, bufc);
        safe_name(Owner(cause), buff, bufc);
        XSAFELBCHR('}', buff, bufc);
    }

    if (cause != mushstate.curr_enactor)
    {
        XSAFELBSTR("<-(#", buff, bufc);
        XSAFELTOS(buff, bufc, mushstate.curr_enactor, LBUF_SIZE - 1);
        XSAFELBCHR(')', buff, bufc);
    }

    XSAFELBSTR("] ", buff, bufc);
}

/** @brief Send a text to a player, with the entities of HTML if the client of this player needs them */
static void com_tell(dbref player, const char *text)
{
    if (mushconf.have_pueblo == 1 && Html(player))
    {
        char *html = XMALLOC(LBUF_SIZE, "html");
        html_escape(text, html, 0);
        raw_notify(player, "%s", html);
        XFREE(html);
    }
    else
    {
        raw_notify(player, "%s", text);
    }
}

/**
 * @brief Send a message to those who listen to a channel, each one in the form of its Chatformat
 *
 * @param chp Channel. The softcode of the locks and of the formats can destroy it
 * @param msg Usual message
 * @param cause Who speaks
 * @param said What was said, or NULL for a message of the channel itself
 */
static void com_message_as(CHANNEL *chp, char *msg, dbref cause, const COMTEXT *said)
{
    static const COMTEXT nobody = {"@", NULL, "", ""};
    char *source = NULL, speaker[SBUF_SIZE];
    int count = 0;

    if (chp->num_sent < INT_MAX)
        chp->num_sent++;

    if (!chp->connect_who)
        return;

    said = said ? said : &nobody;
    XSPRINTF(speaker, "#%d", cause);

    /* The list first: what follows can change it */
    dbref *who = XCALLOC(chp->num_connected + 1, sizeof(dbref), "who");
    char *args[] = {XSTRDUP(chp->name, "args"), msg, speaker, XSTRDUP(said->type, "args"), XSTRDUP(said->text ? said->text : msg, "args"), XSTRDUP(said->name, "args"), XSTRDUP(said->title, "args")};

    for (int i = 0; i < chp->num_connected; i++)
    {
        CHANWHO *wp = chp->connect_who[i];

        if (wp && wp->is_listening && ok_recvchannel(wp->player, chp))
        {
            who[count++] = wp->player;
        }
    }

    for (int i = 0; i < count; i++)
    {
        const dbref player = who[i];

        if (!Good_obj(player))
        {
            continue;
        }

        char *formatted = message_format(player, cause, "CHATFORMAT", args, 7);
        const char *text = formatted ? formatted : msg;

        if (!*text && formatted)
        {
            XFREE(formatted);
            continue;
        }

        if (!isPlayer(player))
        {
            notify_with_cause(player, cause, text);
        }
        else if (Nospoof(player) && (player != cause) && (player != mushstate.curr_enactor) && (player != mushstate.curr_player))
        {
            char *end = source = XMALLOC(LBUF_SIZE, "source");
            com_source(cause, source, &end);
            XSAFELBSTR(text, source, &end);
            com_tell(player, source);
            XFREE(source);
        }
        else
        {
            com_tell(player, text);
        }

        XFREE(formatted);
    }

    XFREE(who);
    XFREE(args[0]);

    for (int i = 3; i < 7; i++)
    {
        XFREE(args[i]);
    }
}

/**
 * @brief Send a message of the channel itself: who comes, who goes...
 *
 * @param chp   Channel
 * @param msg   Text
 * @param cause Object that started everything
 */
static void com_message(CHANNEL *chp, char *msg, dbref cause)
{
    com_message_as(chp, msg, cause, NULL);
}

/* --------------------------------------------------------------------------
 * History of a channel.
 */

/** @brief Messages that this channel keeps now: the limit of the game can be lower than what its owner asked */
static int history_size(const CHANNEL *chp)
{
    int limit = (mod_comsys_config.history_limit > 0) ? mod_comsys_config.history_limit : 0;

    return (chp->history_size < limit) ? chp->history_size : limit;
}

/**
 * @brief Forget the oldest messages, until this number is left
 *
 * @param chp   Channel
 * @param count How many to keep
 */
static void trim_history(CHANNEL *chp, int count)
{
    while (chp->history && chp->history_count > count)
    {
        CHANMSG *oldest = chp->history;

        chp->history = oldest->next;
        chp->history_count--;
        XFREE_LATER(oldest->text);
        XFREE_LATER(oldest);
    }

    if (!chp->history)
    {
        chp->history_last = NULL;
    }
}

/**
 * @brief Add a message at the end. The text then belongs to the channel
 *
 * @param chp    Channel
 * @param sent   When
 * @param sender Who said it
 * @param text   Text
 */
static void add_history(CHANNEL *chp, time_t sent, dbref sender, char *text)
{
    CHANMSG *message = (CHANMSG *)XMALLOC(sizeof(CHANMSG), "message");

    message->next = NULL;
    message->sent = sent;
    message->sender = sender;
    message->text = text;

    if (chp->history_last)
    {
        chp->history_last->next = message;
    }
    else
    {
        chp->history = message;
    }

    chp->history_last = message;
    chp->history_count++;
}

/**
 * @brief Send what somebody said, and keep it if the channel has a history. Who comes and goes is not kept
 *
 * @param chp   Channel
 * @param msg   Text as it is shown
 * @param cause Object that started everything
 * @param said  The same in parts, for the formats
 */
static void say_on_channel(CHANNEL *chp, char *msg, dbref cause, const COMTEXT *said)
{
    com_message_as(chp, msg, cause, said);

    if (history_size(chp) > 0)
    {
        const size_t room = LBUF_SIZE - strlen(C_ANSI_NORMAL_SEQ) - 1;
        char *text = XMALLOC(LBUF_SIZE, "text");
        size_t length = strlen(msg);

        if (length > room)
        {
            length = utf8_cut(msg, room);
        }

        XMEMCPY(text, msg, length);
        text[length] = '\0';
        remove_link_codes(text); /* As in an attribute: a link does not outlive the server */

        /* Its colors must not go on in the next message */
        if (strchr(text, C_ANSI_ESC))
        {
            strcat(text, C_ANSI_NORMAL_SEQ);
        }

        add_history(chp, time(NULL), cause, XSTRDUP(text, "text"));
        XFREE(text);
    }

    trim_history(chp, history_size(chp));
}

/** @brief Can this player or object read the history? It must be a member, with the right to receive */
static bool can_recall(dbref player, CHANNEL *chp)
{
    return is_onchannel(player, chp) && ok_recvchannel(player, chp);
}

/**
 * @brief First of the last messages of a channel
 *
 * @param chp   Channel
 * @param count How many
 */
static const CHANMSG *last_messages(CHANNEL *chp, int count)
{
    trim_history(chp, history_size(chp));

    const CHANMSG *message = chp->history;

    for (int skip = chp->history_count - ((count > 0) ? count : 0); message && skip > 0; skip--)
    {
        message = message->next;
    }

    return message;
}

/**
 * @brief Show the last messages: "\<alias> last"
 *
 * @param player Who does it
 * @param chp    Channel
 * @param count  How many
 */
static void show_history(dbref player, CHANNEL *chp, int count)
{
    if (!can_recall(player, chp))
    {
        notify(player, "You cannot receive on that channel.");
        return;
    }

    if (history_size(chp) == 0)
    {
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Channel %s keeps no messages.", chp->name);
        return;
    }

    const CHANMSG *message = last_messages(chp, count);
    char *line = XMALLOC(LBUF_SIZE, "line"), *html = XMALLOC(LBUF_SIZE, "html");

    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "-- %s: last messages --", chp->name);

    for (; message; message = message->next)
    {
        char *end = line, date[SBUF_SIZE] = "?";
        struct tm when;

        if (localtime_r(&message->sent, &when))
        {
            strftime(date, sizeof(date), "%b %d %H:%M", &when);
        }

        XSAFELBCHR('(', line, &end);
        XSAFELBSTR(date, line, &end);
        XSAFELBSTR(") ", line, &end);

        if (Nospoof(player) && Good_obj(message->sender))
        {
            XSAFELBCHR('[', line, &end);
            safe_name(message->sender, line, &end);
            XSAFELBSTR("(#", line, &end);
            XSAFELTOS(line, &end, message->sender, LBUF_SIZE);
            XSAFELBSTR(")] ", line, &end);
        }

        XSAFELBSTR(message->text, line, &end);
        *end = '\0';

        /* As in com_message() */
        if (!isPlayer(player))
        {
            notify(player, line);
        }
        else if (mushconf.have_pueblo == 1 && Html(player))
        {
            html_escape(line, html, 0);
            raw_notify(player, "%s", html);
        }
        else
        {
            raw_notify(player, "%s", line);
        }
    }

    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "-- %s --", chp->name);
    XFREE(line);
    XFREE(html);
}

/**
 * @brief Tell if a text is "last" or "last \<number>", and read the number. Anything else is a message to send
 *
 * @param text  Text
 * @param count Gets the number
 */
static bool is_recall(const char *text, int *count)
{
    if (strncmp(text, "last", 4))
    {
        return false;
    }

    text += 4;
    *count = DEFAULT_RECALL;

    if (!*text)
    {
        return true;
    }

    const char *digits = text + strspn(text, " ");
    size_t length = strspn(digits, "0123456789");

    if (digits == text || length == 0 || length > 9 || digits[length + strspn(digits + length, " ")])
    {
        return false;
    }

    *count = (int)strtol(digits, NULL, 10);
    return true;
}

/** @brief The messages of an object that is destroyed: another one can take its number */
static void forget_sender(dbref sender)
{
    for (CHANNEL *chp = (CHANNEL *)hash_firstentry(&mod_comsys_comsys_htab); chp != NULL; chp = (CHANNEL *)hash_nextentry(&mod_comsys_comsys_htab))
    {
        for (CHANMSG *message = chp->history; message; message = message->next)
        {
            if (message->sender == sender)
            {
                message->sender = NOTHING;
            }
        }
    }
}

/**
 * @brief Remove a member from a channel, and tell the others
 *
 * @param player   Member, whose aliases are already gone
 * @param chp      Channel
 * @param is_quiet Tell nothing to the others
 */
static void remove_from_channel(dbref player, CHANNEL *chp, int is_quiet)
{
    /* We assume that the player's channel aliases have already been
     * removed, and that other cleanup that is not directly related to
     * the channel structure itself has been accomplished. (We also
     * do no sanity-checking.)
     */
    char *s;
    CHANWHO *wp, *prev;

    /* Should never happen, but just in case... */

    if ((chp->num_who == 0) || !chp->who)
        return;

    for (wp = chp->who, prev = NULL; wp != NULL && wp->player != player; wp = wp->next)
    {
        prev = wp;
    }

    if (!wp)
    {
        return;
    }

    if (prev)
    {
        prev->next = wp->next;
    }
    else
    {
        chp->who = wp->next;
    }

    XFREE_LATER(wp);
    chp->num_who--;
    update_comwho(chp);

    if (!is_quiet && Good_obj(player) &&
        (!isPlayer(player) || (Connected(player) && !Hidden(player))))
    {
        s = XMALLOC(LBUF_SIZE, "remove_from_channel.s");
        if (s)
        {
            XSNPRINTF(s, LBUF_SIZE, "%s %s has left this channel.", chp->header, Name(player));
            com_message(chp, s, player);
            XFREE(s);
        }
    }
}

/** @brief Remove an alias from the list of its player */
static void zorch_alias_from_list(COMALIAS *cap)
{
    COMLIST *clist, *cl_ptr, *prev;
    clist = lookup_clist(cap->player);

    if (!clist)
        return;

    prev = NULL;

    for (cl_ptr = clist; cl_ptr != NULL; cl_ptr = cl_ptr->next)
    {
        if (cl_ptr->alias_ptr == cap)
        {
            if (prev)
                prev->next = cl_ptr->next;
            else
            {
                clist = cl_ptr->next;

                if (clist)
                    nhashrepl((int)cap->player, (int *)clist,
                              &mod_comsys_comlist_htab);
                else
                    nhashdelete((int)cap->player, &mod_comsys_comlist_htab);
            }

            XFREE_LATER(cl_ptr);
            return;
        }

        prev = cl_ptr;
    }
}

/**
 * @brief Run what follows an alias: `on`, `off`, `who`, `last`, or a text to say
 *
 * @param player Who types it
 * @param arg    What follows the alias
 * @param cap    Alias
 */
static void process_comsys(dbref player, char *arg, COMALIAS *cap)
{
    CHANWHO *wp;
    char *buff, *name_buf, tbuf[LBUF_SIZE], *tp, *s;
    int i, count;

    if (!arg || !*arg)
    {
        notify(player, "No message.");
        return;
    }

    if (!strcmp(arg, (char *)"on"))
    {
        for (wp = cap->channel->who; wp != NULL; wp = wp->next)
        {
            if (wp->player == player)
                break;
        }

        if (!wp)
        {
            log_write(LOG_ALWAYS, "BUG", "COM", "Object #%d with alias %s is on channel %s but not on its player list.", player, cap->alias, cap->channel->name);
            notify(player, "An unusual channel error has been detected.");
            return;
        }

        if (wp->is_listening)
        {
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "You are already on channel %s.", cap->channel->name);
            return;
        }

        wp->is_listening = 1;

        /* Only tell people that we've joined if we're an object, or
         * we're a connected and non-hidden player.
         */
        if (!isPlayer(player) || (Connected(player) && !Hidden(player)))
        {
            s = XMALLOC(LBUF_SIZE, "process_comsys.s");
            if (s)
            {
                XSNPRINTF(s, LBUF_SIZE, "%s %s has joined this channel.", cap->channel->header, Name(player));
                com_message(cap->channel, s, player);
                XFREE(s);
            }
        }

        return;
    }
    else if (!strcmp(arg, (char *)"off"))
    {
        for (wp = cap->channel->who; wp != NULL; wp = wp->next)
        {
            if (wp->player == player)
                break;
        }

        if (!wp)
        {
            log_write(LOG_ALWAYS, "BUG", "COM", "Object #%d with alias %s is on channel %s but not on its player list.", player, cap->alias, cap->channel->name);
            notify(player, "An unusual channel error has been detected.");
            return;
        }

        if (wp->is_listening == 0)
        {
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "You are not on channel %s.", cap->channel->name);
            return;
        }

        wp->is_listening = 0;
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "You leave channel %s.", cap->channel->name);

        /* Only tell people about it if we're an object, or we're a
         * connected and non-hidden player.
         */
        if (!isPlayer(player) || (Connected(player) && !Hidden(player)))
        {
            s = XMALLOC(LBUF_SIZE, "process_comsys.s");
            if (s)
            {
                XSNPRINTF(s, LBUF_SIZE, "%s %s has left this channel.", cap->channel->header, Name(player));
                com_message(cap->channel, s, player);
                XFREE(s);
            }
        }

        return;
    }
    else if (!strcmp(arg, (char *)"who"))
    {
        /* Allow players who have an alias for a channel to see who is
         * on it, even if they are not actively receiving.
         */
        notify(player, "-- Players --");

        if (cap->channel->connect_who)
        {
            for (i = 0; i < cap->channel->num_connected; i++)
            {
                wp = cap->channel->connect_who[i];
                if (!wp)
                    continue;

                if (isPlayer(wp->player))
                {
                    if (wp->is_listening && Connected(wp->player) &&
                        (!Hidden(wp->player) || See_Hidden(player)))
                    {
                        buff = unparse_object(player, wp->player, 0);
                        notify(player, buff);
                        XFREE(buff);
                    }
                }
            }
        }

        notify(player, "-- Objects -- ");

        if (cap->channel->connect_who)
        {
            for (i = 0; i < cap->channel->num_connected; i++)
            {
                wp = cap->channel->connect_who[i];
                if (!wp)
                    continue;

                if (!isPlayer(wp->player))
                {
                    if (wp->is_listening)
                    {
                        buff = unparse_object(player, wp->player, 0);
                        notify(player, buff);
                        XFREE(buff);
                    }
                }
            }
        }

        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "-- %s --", cap->channel->name);
        return;
    }
    else if (is_recall(arg, &count))
    {
        show_history(player, cap->channel, count);
        return;
    }
    else
    {
        if (Gagged(player))
        {
            notify(player, NOPERM_MESSAGE);
            return;
        }

        if (!is_listenchannel(player, cap->channel))
        {
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "You must be on %s to do that.", cap->channel->name);
            return;
        }

        if (!ok_sendchannel(player, cap->channel))
        {
            notify(player, "You cannot transmit on that channel.");
            return;
        }

        if (!payfor(player, Guest(player) ? 0 : cap->channel->charge))
        {
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "You don't have enough %s.", mushconf.many_coins);
            return;
        }

        if (cap->channel->charge_collected < INT_MAX - cap->channel->charge)
            cap->channel->charge_collected += cap->channel->charge;
        if (Good_obj(cap->channel->owner))
            giveto(cap->channel->owner, cap->channel->charge);

        if (cap->title)
        {
            if (cap->channel->flags & CHAN_FLAG_SPOOF)
            {
                name_buf = cap->title;
            }
            else
            {
                tp = tbuf;
                XSAFELBSTR(cap->title, tbuf, &tp);
                XSAFELBCHR(' ', tbuf, &tp);
                safe_name(player, tbuf, &tp);
                *tp = '\0';
                name_buf = tbuf;
            }
        }
        else
        {
            name_buf = NULL;
        }

        s = XMALLOC(LBUF_SIZE * 2, "process_comsys");
        if (s)
        {
            if (*arg == ':')
            {
                XSNPRINTF(s, LBUF_SIZE * 2, "%s %s %s", cap->channel->header, (name_buf) ? name_buf : Name(player), arg + 1);
            }
            else if (*arg == ';')
            {
                XSNPRINTF(s, LBUF_SIZE * 2, "%s %s%s", cap->channel->header, (name_buf) ? name_buf : Name(player), arg + 1);
            }
            else
            {
                XSNPRINTF(s, LBUF_SIZE * 2, "%s %s says, \"%s\"", cap->channel->header, (name_buf) ? name_buf : Name(player), arg);
            }

            const COMTEXT said = {(*arg == ':') ? ":" : ((*arg == ';') ? ";" : "\""), (*arg == ':' || *arg == ';') ? arg + 1 : arg,
                                  (cap->title && (cap->channel->flags & CHAN_FLAG_SPOOF)) ? "" : Name(player), cap->title ? cap->title : ""};

            say_on_channel(cap->channel, s, player, &said);
            XFREE(s);
            return;
        }
    }
}

/**
 * @brief Make a player join a channel, or give them one more alias for it
 *
 * @param player    Player
 * @param chan_name Channel
 * @param alias_str Alias
 * @param title_str Title, or NULL
 */
static void join_channel(dbref player, char *chan_name, char *alias_str, char *title_str)
{
    CHANNEL *chp;
    COMALIAS *cap;
    CHANWHO *wp;
    COMLIST *clist;
    int has_joined;
    char *s;

    if (!ok_channel_string(alias_str, MAX_CHAN_ALIAS_LEN, 0, 0))
    {
        notify(player, "That is not a valid channel alias.");
        return;
    }

    if (lookup_calias(player, alias_str) != NULL)
    {
        notify(player, "You are already using that channel alias.");
        return;
    }

    chp = find_channel(player, chan_name);

    if (!chp)
    {
        return;
    }
    has_joined = is_onchannel(player, chp);

    if (!has_joined && !ok_joinchannel(player, chp))
    {
        notify(player, "You cannot join that channel.");
        return;
    }

    /* The softcode of the lock can change the channels, and make this player join */
    if (lookup_channel(chan_name) != chp || lookup_calias(player, alias_str) != NULL)
    {
        notify(player, "You cannot join that channel now.");
        return;
    }

    has_joined = is_onchannel(player, chp);

    /* Construct the alias. */
    cap = (COMALIAS *)XMALLOC(sizeof(COMALIAS), "join_channel.cap");
    cap->player = player;
    cap->alias = XSTRDUP(alias_str, "join_channel.cap->alias");

    if (!cap->alias)
    {
        notify(player, "Out of memory.");
        XFREE(cap);
        return;
    }

    /* Note that even if the player is already on this channel,
     * we do not inherit the channel title from other aliases.
     */
    if (title_str && *title_str)
    {
        cap->title = XSTRDUP(munge_comtitle(title_str), "join_channel.cap->title");

        if (!cap->title)
        {
            notify(player, "Out of memory.");
            XFREE(cap->alias);
            XFREE(cap);
            return;
        }
    }
    else
        cap->title = NULL;

    cap->channel = chp;
    s = XMALLOC(LBUF_SIZE, "join_channel.s");
    if (!s)
    {
        notify(player, "Out of memory.");
        if (cap->title)
            XFREE(cap->title);
        XFREE(cap->alias);
        XFREE(cap);
        return;
    }
    XSNPRINTF(s, LBUF_SIZE, "%d.%s", player, alias_str);
    hashadd(s, (int *)cap, &mod_comsys_calias_htab, 0);
    /* Add this to the list of all aliases for the player. */
    clist = (COMLIST *)XMALLOC(sizeof(COMLIST), "join_channel.clist");
    if (!clist)
    {
        notify(player, "Out of memory.");
        hashdelete(s, &mod_comsys_calias_htab);
        XFREE(s);
        if (cap->title)
            XFREE(cap->title);
        XFREE(cap->alias);
        XFREE(cap);
        return;
    }
    XFREE(s);
    clist->alias_ptr = cap;
    clist->next = lookup_clist(player);

    if (clist->next == NULL)
        nhashadd((int)player, (int *)clist, &mod_comsys_comlist_htab);
    else
        nhashrepl((int)player, (int *)clist, &mod_comsys_comlist_htab);

    /* If we haven't joined the channel, go do that. */

    if (!has_joined)
    {
        wp = (CHANWHO *)XMALLOC(sizeof(CHANWHO), "join_channel.wp");
        if (!wp)
        {
            notify(player, "Out of memory.");
            /* Remove the alias we just added */
            zorch_alias_from_list(cap);
            s = XMALLOC(LBUF_SIZE, "join_channel.cleanup");
            if (s)
            {
                XSNPRINTF(s, LBUF_SIZE, "%d.%s", player, alias_str);
                clear_chan_alias(s, cap);
                XFREE(s);
            }
            return;
        }
        wp->player = player;
        wp->is_listening = 1;

        if ((chp->num_who == 0) || (chp->who == NULL))
        {
            wp->next = NULL;
        }
        else
        {
            wp->next = chp->who;
        }

        chp->who = wp;
        if (chp->num_who < INT_MAX)
            chp->num_who++;
        update_comwho(chp);

        if (!isPlayer(player) || (Connected(player) && !Hidden(player)))
        {
            s = XMALLOC(LBUF_SIZE, "join_channel.s");
            if (s)
            {
                XSNPRINTF(s, LBUF_SIZE, "%s %s has joined this channel.", chp->header, Name(player));
                com_message(chp, s, player);
                XFREE(s);
            }
        }

        if (cap->title)
        {
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Channel '%s' added with alias '%s' and title '%s'.", chp->name, alias_str, cap->title);
        }
        else
        {
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Channel '%s' added with alias '%s'.", chp->name, alias_str);
        }

        if (history_size(chp) > 0)
        {
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "This channel keeps its last messages. To read them: %s last", alias_str);
        }
    }
    else
    {
        if (cap->title)
        {
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Alias '%s' with title '%s' added for channel '%s'.", alias_str, cap->title, chp->name);
        }
        else
        {
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Alias '%s' added for channel '%s'.", alias_str, chp->name);
        }
    }
}

/** @brief Remove an object from all its channels, with its aliases */
static void channel_clr(dbref player)
{
    CHANNEL **ch_array;
    COMLIST *clist, *cl_ptr, *next;
    int i, found, pos;
    char tbuf[SBUF_SIZE];
    /* We do not check if the comsys is enabled, because we want to clean
     * up our mess regardless.
     */
    clist = lookup_clist(player);

    if (!clist)
        return;

    /* Figure out all the channels we're on, then free up aliases. */
    ch_array = (CHANNEL **)XCALLOC(mod_comsys_comsys_htab.entries, sizeof(CHANNEL *), "ch_array");
    if (!ch_array)
    {
        return;
    }
    pos = 0;

    for (cl_ptr = clist; cl_ptr != NULL; cl_ptr = next)
    {
        /* Bug #76: Check for NULL alias_ptr before dereferencing */
        if (!cl_ptr->alias_ptr)
        {
            next = cl_ptr->next;
            XFREE_LATER(cl_ptr);
            continue;
        }

        /* This is unnecessarily redundant, but it's not as if
         * a player is going to be on tons of channels.
         */
        found = 0;

        for (i = 0;
             (i < mod_comsys_comsys_htab.entries) && (ch_array[i] != NULL);
             i++)
        {
            if (ch_array[i] == cl_ptr->alias_ptr->channel)
            {
                found = 1;
                break;
            }
        }

        if (!found)
        {
            if (pos >= mod_comsys_comsys_htab.entries)
            {
                log_write(LOG_BUGS, "BUG", "CHR", "ch_array overflow in mod_comsys_cleanup_player");
                break;
            }

            ch_array[pos] = cl_ptr->alias_ptr->channel;
            pos++;
        }

        XSNPRINTF(tbuf, SBUF_SIZE, "%d.%s", player, cl_ptr->alias_ptr->alias);
        clear_chan_alias(tbuf, cl_ptr->alias_ptr);
        next = cl_ptr->next;
        XFREE_LATER(cl_ptr);
    }

    nhashdelete((int)player, &mod_comsys_comlist_htab);

    /* Remove from channels. */

    for (i = 0; i < pos; i++)
        remove_from_channel(player, ch_array[i], 0);

    XFREE(ch_array);
}

/**
 * @brief List the channels
 *
 * hash_nextentry() has only one position for each table. A message can evaluate the softcode of a
 * lock, which can call comlist() and move this position.
 *
 * @param count Number of channels
 * @return List, to release with XFREE()
 */
static CHANNEL **list_channels(int *count)
{
    CHANNEL **list = (CHANNEL **)XCALLOC(mod_comsys_comsys_htab.entries + 1, sizeof(CHANNEL *), "list");

    *count = 0;

    for (CHANNEL *chp = (CHANNEL *)hash_firstentry(&mod_comsys_comsys_htab); chp != NULL && *count < mod_comsys_comsys_htab.entries; chp = (CHANNEL *)hash_nextentry(&mod_comsys_comsys_htab))
    {
        list[(*count)++] = chp;
    }

    return list;
}

/**
 * @brief A player connects: tell their channels. Called by the server
 *
 * @param player Who does it
 * @param reason Why
 * @param num    Number of connections of the player
 */
void mod_comsys_announce_connect(dbref player, const char *reason __attribute__((unused)), int num __attribute__((unused)))
{
    CHANNEL **channels, *chp;
    int count = 0;
    char *s;

    /* It's slightly easier to just go through the channels and see
     * which ones the player is on, for announcement purposes.
     */

    channels = list_channels(&count);

    for (int i = 0; i < count; i++)
    {
        chp = channels[i];

        if (is_onchannel(player, chp))
        {
            update_comwho(chp);

            if ((chp->flags & CHAN_FLAG_LOUD) && !Hidden(player) &&
                is_listenchannel(player, chp))
            {
                s = XMALLOC(LBUF_SIZE, "mod_comsys_announce_connect.s");
                if (s)
                {
                    XSNPRINTF(s, LBUF_SIZE, "%s %s has connected.", chp->header, Name(player));
                    com_message(chp, s, player);
                    XFREE(s);
                }
            }
        }
    }

    XFREE(channels);
}

/**
 * @brief A player disconnects: tell their channels. Called by the server
 *
 * @param player Who does it
 * @param reason Why
 * @param num    Number of connections of the player
 */
void mod_comsys_announce_disconnect(dbref player, const char *reason __attribute__((unused)), int num __attribute__((unused)))
{
    CHANNEL **channels, *chp;
    int count = 0;
    char *s;

    channels = list_channels(&count);

    for (int i = 0; i < count; i++)
    {
        chp = channels[i];

        if (is_onchannel(player, chp))
        {
            if ((chp->flags & CHAN_FLAG_LOUD) && !Hidden(player) &&
                is_listenchannel(player, chp))
            {
                s = XMALLOC(LBUF_SIZE, "mod_comsys_announce_disconnect.s");
                if (s)
                {
                    XSNPRINTF(s, LBUF_SIZE, "%s %s has disconnected.", chp->header, Name(player));
                    com_message(chp, s, player);
                    XFREE(s);
                }
            }

            /* The player may not be connected anymore */
            update_comwho(chp);
        }
    }

    XFREE(channels);
}

/** @brief Make again the lists of the members who are connected, for all the channels */
static void update_comwho_all(void)
{
    CHANNEL *chp;

    for (chp = (CHANNEL *)hash_firstentry(&mod_comsys_comsys_htab);
         chp != NULL;
         chp = (CHANNEL *)hash_nextentry(&mod_comsys_comsys_htab))
    {
        update_comwho(chp);
    }
}

/**
 * @brief Give all the channels of a player to another one
 *
 * @param from_player Old owner
 * @param to_player   New owner
 */
static void comsys_chown(dbref from_player, dbref to_player)
{
    CHANNEL *chp;

    for (chp = (CHANNEL *)hash_firstentry(&mod_comsys_comsys_htab);
         chp != NULL;
         chp = (CHANNEL *)hash_nextentry(&mod_comsys_comsys_htab))
    {
        if (chp->owner == from_player)
            chp->owner = to_player;
    }
}

/**
 * @brief The command \@ccreate: create a channel
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    Not used
 * @param name   Name of the channel
 */
static void do_ccreate(dbref player, dbref cause __attribute__((unused)), int key __attribute__((unused)), char *name)
{
    CHANNEL *chp;
    char buf[LBUF_SIZE];

    if (!Comm_All(player))
    {
        notify(player, NOPERM_MESSAGE);
        return;
    }

    if (!ok_channel_string(name, MAX_CHAN_NAME_LEN, 1, 0))
    {
        notify(player, NO_CHAN_MSG);
        return;
    }

    if (lookup_channel(name) != NULL)
    {
        notify(player, "That channel name is in use.");
        return;
    }

    chp = (CHANNEL *)XMALLOC(sizeof(CHANNEL), "do_ccreate.chp");

    if (!chp)
    {
        notify(player, "Out of memory.");
        return;
    }

    chp->name = XSTRDUP(name, "do_ccreate.chp->name");

    if (!chp->name)
    {
        notify(player, "Out of memory.");
        XFREE(chp);
        return;
    }

    chp->owner = Good_obj(player) ? Owner(player) : GOD;
    chp->flags = CHAN_FLAG_P_JOIN | CHAN_FLAG_P_TRANS | CHAN_FLAG_P_RECV |
                 CHAN_FLAG_O_JOIN | CHAN_FLAG_O_TRANS | CHAN_FLAG_O_RECV;
    chp->who = NULL;
    chp->num_who = 0;
    chp->connect_who = NULL;
    chp->num_connected = 0;
    chp->charge = 0;
    chp->charge_collected = 0;
    chp->num_sent = 0;
    chp->descrip = NULL;
    chp->join_lock = chp->trans_lock = chp->recv_lock = NULL;
    chp->history_size = chp->history_count = 0;
    chp->history = chp->history_last = NULL;
    XSNPRINTF(buf, MBUF_SIZE, "[%s]", chp->name);
    chp->header = XSTRDUP(buf, "do_ccreate.chp->header");

    if (!chp->header)
    {
        notify(player, "Out of memory.");
        XFREE(chp->name);
        XFREE(chp);
        return;
    }

    hashadd(name, (int *)chp, &mod_comsys_comsys_htab, 0);
    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Channel %s created.", name);
}

/** @brief Free a channel, its members and its messages, once no command uses it */
static void free_channel(CHANNEL *chp)
{
    CHANWHO *wp, *next;

    for (wp = chp->who; wp != NULL; wp = next)
    {
        next = wp->next;
        XFREE_LATER(wp);
    }

    trim_history(chp, 0);
    XFREE_LATER(chp->connect_who);
    XFREE_LATER(chp->name);
    XFREE_LATER(chp->descrip);
    XFREE_LATER(chp->header);
    boolexp_free_later(chp->join_lock);
    boolexp_free_later(chp->trans_lock);
    boolexp_free_later(chp->recv_lock);

    /* A command in progress can still have this channel: nobody is on it, and it keeps nothing */
    chp->who = NULL;
    chp->num_who = 0;
    chp->connect_who = NULL;
    chp->num_connected = 0;
    chp->history_size = 0;
    XFREE_LATER(chp);
}

/**
 * @brief The command \@cdestroy
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    Not used
 * @param name   Channel
 */
static void do_cdestroy(dbref player, dbref cause __attribute__((unused)), int key __attribute__((unused)), char *name)
{
    CHANNEL *chp;
    COMALIAS **alias_array;
    COMALIAS *cap;
    char **name_array;
    HASHTAB *htab;
    HASHENT *hptr;
    int i, count;
    char *s;
    chp = find_owned_channel(player, name);

    if (!chp)
    {
        return;
    }
    /* We have the wonderful joy of cleaning out all the aliases
     * that are currently pointing to this channel. We begin by
     * warning everyone that it's going away, and then we obliterate
     * it. We have to delete the pointers one by one or we run into
     * hashtable chaining issues.
     */
    s = XMALLOC(LBUF_SIZE, "do_cdestroy.s");
    if (s)
    {
        XSNPRINTF(s, LBUF_SIZE, "Channel %s has been destroyed by %s.", chp->name, Name(player));
        com_message(chp, s, player);
        XFREE(s);
    }

    /* The softcode of a lock can do it first */
    if (lookup_channel(name) != chp)
    {
        return;
    }

    htab = &mod_comsys_calias_htab;
    /* One more, because an empty array is NULL */
    alias_array = (COMALIAS **)XCALLOC(htab->entries + 1, sizeof(COMALIAS *), "alias_array");
    name_array = (char **)XCALLOC(htab->entries + 1, sizeof(char *), "name_array");
    if (!alias_array || !name_array)
    {
        notify(player, "Out of memory - cannot clean up channel aliases.");
        XFREE(alias_array);
        XFREE(name_array);
        return;
    }
    count = 0;

    for (i = 0; i < htab->hashsize; i++)
    {
        for (hptr = htab->entry[i]; hptr != NULL; hptr = hptr->next)
        {
            cap = (COMALIAS *)hptr->data;

            if (cap->channel == chp)
            {
                if (count >= htab->entries)
                {
                    log_write(LOG_BUGS, "BUG", "CHR", "alias_array overflow in do_cdestroy");
                    break;
                }

                name_array[count] = hptr->target.s;
                alias_array[count] = cap;
                count++;
            }
        }
    }

    /* Delete the aliases from the players' lists, then wipe them out. */

    if (count > 0)
    {
        for (i = 0; i < count; i++)
        {
            zorch_alias_from_list(alias_array[i]);
            clear_chan_alias(name_array[i], alias_array[i]);
        }
    }

    XFREE(name_array);
    XFREE(alias_array);
    /* Zap the channel itself. */
    hashdelete(name, &mod_comsys_comsys_htab);
    free_channel(chp);
    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Channel %s destroyed.", name);
}

/**
 * @brief The command \@channel: change the settings of a channel
 *
 * @param player    Who types it
 * @param cause     Object that started everything
 * @param key       CHANNEL_*
 * @param chan_name Channel
 * @param arg       New value
 */
static void do_channel(dbref player, dbref cause __attribute__((unused)), int key, char *chan_name, char *arg)
{
    CHANNEL *chp;
    BOOLEXP *boolp;
    dbref new_owner;
    int c_charge, negate, flag;
    chp = find_owned_channel(player, chan_name);

    if (!chp)
    {
        return;
    }

    if (!key || (key & CHANNEL_SET))
    {
        if (*arg == '!')
        {
            negate = 1;
            arg++;
        }
        else
        {
            negate = 0;
        }

        if (!strcasecmp(arg, (char *)"public"))
        {
            flag = CHAN_FLAG_PUBLIC;
        }
        else if (!strcasecmp(arg, (char *)"loud"))
        {
            flag = CHAN_FLAG_LOUD;
        }
        else if (!strcasecmp(arg, (char *)"spoof"))
        {
            flag = CHAN_FLAG_SPOOF;
        }
        else if (!strcasecmp(arg, (char *)"p_join"))
        {
            flag = CHAN_FLAG_P_JOIN;
        }
        else if (!strcasecmp(arg, (char *)"p_transmit"))
        {
            flag = CHAN_FLAG_P_TRANS;
        }
        else if (!strcasecmp(arg, (char *)"p_receive"))
        {
            flag = CHAN_FLAG_P_RECV;
        }
        else if (!strcasecmp(arg, (char *)"o_join"))
        {
            flag = CHAN_FLAG_O_JOIN;
        }
        else if (!strcasecmp(arg, (char *)"o_transmit"))
        {
            flag = CHAN_FLAG_O_TRANS;
        }
        else if (!strcasecmp(arg, (char *)"o_receive"))
        {
            flag = CHAN_FLAG_O_RECV;
        }
        else
        {
            notify(player, "That is not a valid channel flag name.");
            return;
        }

        if (negate)
            chp->flags &= ~flag;
        else
            chp->flags |= flag;

        notify(player, "Set.");
    }
    else if (key & CHANNEL_LOCK)
    {
        if (!(key & (CHANNEL_JOIN | CHANNEL_RECV | CHANNEL_TRANS)))
        {
            notify(player, "You must specify a valid lock type.");
            return;
        }

        if (arg && *arg)
        {
            boolp = boolexp_parse(player, arg, 0);

            if (boolp == TRUE_BOOLEXP)
            {
                notify(player, "I don't understand that key.");
                boolexp_free(boolp);
                return;
            }

            if (key & CHANNEL_JOIN)
            {
                if (chp->join_lock)
                    boolexp_free_later(chp->join_lock);

                chp->join_lock = boolp;
            }
            else if (key & CHANNEL_RECV)
            {
                if (chp->recv_lock)
                    boolexp_free_later(chp->recv_lock);

                chp->recv_lock = boolp;
            }
            else if (key & CHANNEL_TRANS)
            {
                if (chp->trans_lock)
                    boolexp_free_later(chp->trans_lock);

                chp->trans_lock = boolp;
            }
            else
            {
                notify(player, "You must specify a valid lock type.");
                boolexp_free(boolp);
                return;
            }

            notify(player, "Channel locked.");
        }
        else
        {
            if (key & CHANNEL_JOIN)
            {
                if (chp->join_lock)
                    boolexp_free_later(chp->join_lock);

                chp->join_lock = NULL;
            }
            else if (key & CHANNEL_RECV)
            {
                if (chp->recv_lock)
                    boolexp_free_later(chp->recv_lock);

                chp->recv_lock = NULL;
            }
            else if (key & CHANNEL_TRANS)
            {
                if (chp->trans_lock)
                    boolexp_free_later(chp->trans_lock);

                chp->trans_lock = NULL;
            }

            notify(player, "Channel unlocked.");
        }
    }
    else if (key & CHANNEL_OWNER)
    {
        new_owner = lookup_player(player, arg, 1);

        if (Good_obj(new_owner))
        {
            chp->owner = Owner(new_owner); /* no robots */
            notify(player, "Owner set.");
        }
        else
        {
            notify(player, "No such player.");
        }
    }
    else if (key & CHANNEL_CHARGE)
    {
        char *endptr;
        long val;

        errno = 0;
        val = strtol(arg, &endptr, 10);

        if (errno != 0 || *endptr != '\0' || val < 0 || val > 32767)
        {
            notify(player, "That is not a reasonable cost.");
            return;
        }

        c_charge = (int)val;
        chp->charge = c_charge;
        notify(player, "Set.");
    }
    else if (key & CHANNEL_HISTORY)
    {
        char *endptr = NULL, *text = NULL;
        long val = 0;
        int before = history_size(chp);

        errno = 0;
        val = strtol(arg, &endptr, 10);

        if (errno != 0 || *endptr != '\0' || val < 0)
        {
            notify(player, "That is not a reasonable number of messages.");
            return;
        }

        if (val > mod_comsys_config.history_limit)
        {
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "A channel can keep %d messages at most.", (mod_comsys_config.history_limit > 0) ? mod_comsys_config.history_limit : 0);
            return;
        }

        chp->history_size = (int)val;
        trim_history(chp, history_size(chp));
        notify(player, "Set.");

        /* The members must know that their words are kept */
        if ((before > 0) != (val > 0))
        {
            text = XASPRINTF("text", "%s %s", chp->header, val ? "This channel now keeps its last messages for its members." : "This channel no longer keeps its messages. The old ones are erased.");
            com_message(chp, text, player);
            XFREE(text);
        }
    }
    else if (key & CHANNEL_DESC)
    {
        if (arg && *arg && !ok_channel_string(arg, MAX_CHAN_DESC_LEN, 1, 1))
        {
            notify(player, "That is not a reasonable channel description.");
            return;
        }

        if (chp->descrip)
            XFREE_LATER(chp->descrip);

        if (arg && *arg)
        {
            chp->descrip = XSTRDUP(arg, "do_channel.chp->descrip");
            if (!chp->descrip)
            {
                notify(player, "Out of memory.");
                return;
            }
        }
        else
            chp->descrip = NULL;

        notify(player, "Set.");
    }
    else if (key & CHANNEL_HEADER)
    {
        if (arg && *arg && !ok_channel_string(arg, MAX_CHAN_HEAD_LEN, 1, 1))
        {
            notify(player, "That is not a reasonable channel header.");
            return;
        }

        XFREE_LATER(chp->header);

        if (!arg)
            chp->header = XSTRDUP("", "do_channel.chp->header");
        else
            chp->header = XSTRDUP(arg, "do_channel.chp->header");

        if (!chp->header)
        {
            notify(player, "Out of memory.");
            return;
        }

        notify(player, "Set.");
    }
    else
    {
        notify(player, "Invalid channel command.");
    }
}

/**
 * @brief The command \@cboot: remove a member from a channel
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    CBOOT_QUIET or 0
 * @param name   Channel
 * @param objstr Member
 */
static void do_cboot(dbref player, dbref cause __attribute__((unused)), int key, char *name, char *objstr)
{
    CHANNEL *chp;
    dbref thing;
    COMLIST *chead, *clist, *cl_ptr, *next, *prev;
    char *t, *s;
    char tbuf[SBUF_SIZE];
    chp = find_owned_channel(player, name);

    if (!chp)
    {
        return;
    }
    thing = match_thing(player, objstr);

    if (thing == NOTHING)
        return;

    if (!is_onchannel(thing, chp))
    {
        notify(player, "Your target is not on that channel.");
        return;
    }

    /* Clear out all of the player's aliases for this channel. */
    chead = clist = lookup_clist(thing);

    if (clist)
    {
        prev = NULL;

        for (cl_ptr = clist; cl_ptr != NULL; cl_ptr = next)
        {
            next = cl_ptr->next;

            if (cl_ptr->alias_ptr->channel == chp)
            {
                if (prev)
                    prev->next = cl_ptr->next;
                else
                    clist = cl_ptr->next;

                XSNPRINTF(tbuf, SBUF_SIZE, "%d.%s", thing, cl_ptr->alias_ptr->alias);
                clear_chan_alias(tbuf, cl_ptr->alias_ptr);
                XFREE_LATER(cl_ptr);
            }
            else
            {
                prev = cl_ptr;
            }
        }

        if (!clist)
            nhashdelete((int)thing, &mod_comsys_comlist_htab);
        else if (chead != clist)
            nhashrepl((int)thing, (int *)clist, &mod_comsys_comlist_htab);
    }

    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "You boot %s off channel %s.", Name(thing), chp->name);
    notify_check(thing, thing, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%s boots you off channel %s.", Name(player), chp->name);

    if (key & CBOOT_QUIET)
    {
        remove_from_channel(thing, chp, 0);
    }
    else
    {
        remove_from_channel(thing, chp, 1);
        t = tbuf;
        XSAFESBSTR(Name(player), tbuf, &t);
        s = XMALLOC(LBUF_SIZE, "do_cboot.s");
        if (s)
        {
            XSNPRINTF(s, LBUF_SIZE, "%s %s boots %s off the channel.", chp->header, tbuf, Name(thing));
            com_message(chp, s, player);
            XFREE(s);
        }
    }
}

/**
 * @brief The command \@cemit: send a text on a channel, without the name of who types it
 *
 * @param player    Who types it
 * @param cause     Object that started everything
 * @param key       CEMIT_NOHEADER or 0
 * @param chan_name Channel
 * @param str       Text
 */
static void do_cemit(dbref player, dbref cause __attribute__((unused)), int key, char *chan_name, char *str)
{
    CHANNEL *chp;
    char *s;
    chp = find_owned_channel(player, chan_name);

    if (!chp)
    {
        return;
    }

    const COMTEXT said = {"|", str, "", ""};

    if (key & CEMIT_NOHEADER)
        say_on_channel(chp, str, player, &said);
    else
    {
        s = XMALLOC(LBUF_SIZE, "do_cemit.s");
        if (s)
        {
            XSNPRINTF(s, LBUF_SIZE, "%s %s", chp->header, str);
            say_on_channel(chp, s, player, &said);
            XFREE(s);
        }
    }
}

/**
 * @brief The command \@cwho: show the members of a channel
 *
 * @param player    Who types it
 * @param cause     Object that started everything
 * @param key       CWHO_ALL for those who are not connected too
 * @param chan_name Channel
 */
static void do_cwho(dbref player, dbref cause __attribute__((unused)), int key, char *chan_name)
{
    CHANNEL *chp;
    CHANWHO *wp;
    int i;
    int p_count, o_count;
    chp = find_owned_channel(player, chan_name);

    if (!chp)
    {
        return;
    }
    p_count = o_count = 0;
    notify(player, "      Name                      Player?");

    if (key & CWHO_ALL)
    {
        for (wp = chp->who; wp != NULL; wp = wp->next)
        {
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%s  %-*s %7s", (wp->is_listening) ? "[on]" : "    ", FIELD(Name(wp->player), 25), isPlayer(wp->player) ? "Yes" : "No");

            if (isPlayer(wp->player))
                p_count++;
            else
                o_count++;
        }
    }
    else
    {
        if (chp->connect_who)
        {
            for (i = 0; i < chp->num_connected; i++)
            {
                wp = chp->connect_who[i];
                if (!wp)
                    continue;

                if (!Hidden(wp->player) || See_Hidden(player))
                {
                    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%s  %-*s %7s", (wp->is_listening) ? "[on]" : "    ", FIELD(Name(wp->player), 25), isPlayer(wp->player) ? "Yes" : "No");

                    if (isPlayer(wp->player))
                        p_count++;
                    else
                        o_count++;
                }
            }
        }
    }

    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Counted %d %s and %d %s on channel %s.", p_count, (p_count == 1) ? "player" : "players", o_count, (o_count == 1) ? "object" : "objects", chp->name);
}

/**
 * @brief The command `addcom`: join a channel
 *
 * @param player    Who types it
 * @param cause     Object that started everything
 * @param key       Not used
 * @param alias_str Alias
 * @param args      Channel, and title
 * @param nargs     How many
 */
static void do_addcom(dbref player, dbref cause __attribute__((unused)), int key __attribute__((unused)), char *alias_str, char *args[], int nargs)
{
    char *chan_name, *title_str;

    if (nargs < 1)
    {
        notify(player, "You need to specify a channel.");
        return;
    }

    chan_name = args[0];

    if (nargs < 2)
    {
        title_str = NULL;
    }
    else
    {
        title_str = args[1];
    }

    join_channel(player, chan_name, alias_str, title_str);
}

/**
 * @brief The command `delcom`: remove an alias, and leave the channel if it was the last one
 *
 * @param player    Who types it
 * @param cause     Object that started everything
 * @param key       Not used
 * @param alias_str Alias
 */
static void do_delcom(dbref player, dbref cause __attribute__((unused)), int key __attribute__((unused)), char *alias_str)
{
    COMALIAS *cap;
    CHANNEL *chp;
    COMLIST *clist, *cl_ptr;
    int has_mult;
    char *s;
    s = XMALLOC(LBUF_SIZE, "do_delcom.s");
    if (!s)
    {
        notify(player, "Out of memory.");
        return;
    }
    XSNPRINTF(s, LBUF_SIZE, "%d.%s", player, alias_str);
    cap = (COMALIAS *)hashfind(s, &mod_comsys_calias_htab);

    if (!cap)
    {
        notify(player, "No such channel alias.");
        XFREE(s);
        return;
    }

    XFREE(s);
    chp = cap->channel; /* save this for later */
    zorch_alias_from_list(cap);
    s = XMALLOC(LBUF_SIZE, "do_delcom.s");
    if (s)
    {
        XSNPRINTF(s, LBUF_SIZE, "%d.%s", player, alias_str);
        clear_chan_alias(s, cap);
        XFREE(s);
    }
    /* Check if we have any aliases left pointing to that channel. */
    clist = lookup_clist(player);
    has_mult = 0;

    for (cl_ptr = clist; cl_ptr != NULL; cl_ptr = cl_ptr->next)
    {
        if (cl_ptr->alias_ptr->channel == chp)
        {
            has_mult = 1;
            break;
        }
    }

    if (has_mult)
    {
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "You remove the alias '%s' for channel %s.", alias_str, chp->name);
    }
    else
    {
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "You leave channel %s.", chp->name);
        remove_from_channel(player, chp, 0);
    }
}

/** @brief The command `clearcom`: leave all the channels */
static void do_clearcom(dbref player, dbref cause __attribute__((unused)), int key __attribute__((unused)))
{
    notify(player, "You remove yourself from all channels.");
    channel_clr(player);
}

/**
 * @brief The command `comtitle`: change the title on a channel
 *
 * @param player    Who types it
 * @param cause     Object that started everything
 * @param key       Not used
 * @param alias_str Alias
 * @param title     Title
 */
static void do_comtitle(dbref player, dbref cause __attribute__((unused)), int key __attribute__((unused)), char *alias_str, char *title)
{
    COMALIAS *cap;
    char *s;
    s = XMALLOC(LBUF_SIZE, "do_comtitle.s");
    if (!s)
        return;
    XSNPRINTF(s, LBUF_SIZE, "%d.%s", player, alias_str);
    cap = (COMALIAS *)hashfind(s, &mod_comsys_calias_htab);
    XFREE(s);

    if (!cap)
    {
        notify(player, "No such channel alias.");
        return;
    }

    if (cap->title)
        XFREE_LATER(cap->title);
    cap->title = NULL; /* avoid dangling pointer after free */

    if (!title || !*title)
    {
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Title cleared on channel %s.", cap->channel->name);
        return;
    }

    cap->title = XSTRDUP(munge_comtitle(title), "do_comtitle.cap->title");

    if (!cap->title)
    {
        notify(player, "Out of memory.");
        return;
    }

    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Title set to '%s' on channel %s.", cap->title, cap->channel->name);
}

/**
 * @brief The command \@clist: show the channels, or the settings of one
 *
 * @param player    Who types it
 * @param cause     Object that started everything
 * @param key       CLIST_FULL or 0
 * @param chan_name Channel, or nothing for all
 */
static void do_clist(dbref player, dbref cause __attribute__((unused)), int key, char *chan_name)
{
    CHANNEL *chp;
    char *buff, tbuf[LBUF_SIZE], *tp;
    int count = 0;

    if (chan_name && *chan_name)
    {
        chp = find_owned_channel(player, chan_name);

        if (!chp)
        {
            return;
        }
        notify(player, chp->name);
        tp = tbuf;
        XSAFELBSTR("Flags:", tbuf, &tp);

        if (chp->flags & CHAN_FLAG_PUBLIC)
            XSAFELBSTR(" Public", tbuf, &tp);

        if (chp->flags & CHAN_FLAG_LOUD)
            XSAFELBSTR(" Loud", tbuf, &tp);

        if (chp->flags & CHAN_FLAG_SPOOF)
            XSAFELBSTR(" Spoof", tbuf, &tp);

        if (chp->flags & CHAN_FLAG_P_JOIN)
            XSAFELBSTR(" P_Join", tbuf, &tp);

        if (chp->flags & CHAN_FLAG_P_RECV)
            XSAFELBSTR(" P_Receive", tbuf, &tp);

        if (chp->flags & CHAN_FLAG_P_TRANS)
            XSAFELBSTR(" P_Transmit", tbuf, &tp);

        if (chp->flags & CHAN_FLAG_O_JOIN)
            XSAFELBSTR(" O_Join", tbuf, &tp);

        if (chp->flags & CHAN_FLAG_O_RECV)
            XSAFELBSTR(" O_Receive", tbuf, &tp);

        if (chp->flags & CHAN_FLAG_O_TRANS)
            XSAFELBSTR(" O_Transmit", tbuf, &tp);

        *tp = '\0';
        notify(player, tbuf);

        if (chp->join_lock)
            buff = unparse_boolexp(player, chp->join_lock);
        else
            buff = XSTRDUP("*UNLOCKED*", "buff");

        if (buff)
        {
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Join Lock: %s", buff);
            XFREE(buff);
        }

        if (chp->trans_lock)
            buff = unparse_boolexp(player, chp->trans_lock);
        else
            buff = XSTRDUP("*UNLOCKED*", "buff");

        if (buff)
        {
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Transmit Lock: %s", buff);
            XFREE(buff);
        }

        if (chp->recv_lock)
            buff = unparse_boolexp(player, chp->recv_lock);
        else
            buff = XSTRDUP("*UNLOCKED*", "buff");

        if (buff)
        {
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Receive Lock: %s", buff);
            XFREE(buff);
        }

        if (chp->descrip)
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Description: %s", chp->descrip);

        if (history_size(chp) > 0)
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "History: the last %d messages", history_size(chp));

        return;
    }

    if (key & CLIST_FULL)
    {
        notify(player, "Channel              Flags      Locks  Charge  Balance  Users  Messages  Owner");
    }
    else if (key & CLIST_HEADER)
    {
        notify(player, "Channel              Owner              Header");
    }
    else
    {
        notify(player, "Channel              Owner              Description");
    }

    for (chp = (CHANNEL *)hash_firstentry(&mod_comsys_comsys_htab);
         chp != NULL;
         chp = (CHANNEL *)hash_nextentry(&mod_comsys_comsys_htab))
    {
        if ((chp->flags & CHAN_FLAG_PUBLIC) ||
            Comm_All(player) || (chp->owner == player))
        {
            if (key & CLIST_FULL)
            {
                notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%-*s %c%c%c%c%c%c%c%c%c%c %c%c%c    %6d  %7d  %5d  %8d  #%d", FIELD(chp->name, 20), (chp->flags & CHAN_FLAG_PUBLIC) ? 'P' : '-', (chp->flags & CHAN_FLAG_LOUD) ? 'L' : '-', (chp->flags & CHAN_FLAG_SPOOF) ? 'S' : '-', (chp->flags & CHAN_FLAG_P_JOIN) ? 'J' : '-', (chp->flags & CHAN_FLAG_P_TRANS) ? 'X' : '-', (chp->flags & CHAN_FLAG_P_RECV) ? 'R' : '-', (chp->flags & CHAN_FLAG_O_JOIN) ? 'j' : '-', (chp->flags & CHAN_FLAG_O_TRANS) ? 'x' : '-', (chp->flags & CHAN_FLAG_O_RECV) ? 'r' : '-', (history_size(chp) > 0) ? 'H' : ' ', (chp->join_lock) ? 'J' : '-', (chp->trans_lock) ? 'X' : '-', (chp->recv_lock) ? 'R' : '-', chp->charge, chp->charge_collected, chp->num_who, chp->num_sent, chp->owner);
            }
            else
            {
                const char *text = (key & CLIST_HEADER) ? chp->header : (chp->descrip ? chp->descrip : " ");

                notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%-*s %-*s %-*.*s", FIELD(chp->name, 20), FIELD(Name(chp->owner), 18), CUT_FIELD(text, 38));
            }

            count++;
        }
    }

    if (Comm_All(player))
    {
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "There %s %d %s.", (count == 1) ? "is" : "are", count, (count == 1) ? "channel" : "channels");
    }
    else
    {
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "There %s %d %s visible to you.", (count == 1) ? "is" : "are", count, (count == 1) ? "channel" : "channels");
    }
}

/** @brief The command `comlist`: show the aliases of the player */
static void do_comlist(dbref player, dbref cause __attribute__((unused)), int key __attribute__((unused)))
{
    COMLIST *clist, *cl_ptr;
    int count = 0;
    clist = lookup_clist(player);

    if (!clist)
    {
        notify(player, "You are not on any channels.");
        return;
    }

    notify(player, "Alias      Channel              Title");

    for (cl_ptr = clist; cl_ptr != NULL; cl_ptr = cl_ptr->next)
    {
        /* We are guaranteed alias and channel lengths that are not truncated.
         * We need to truncate title.
         */
        if (!cl_ptr->alias_ptr || !cl_ptr->alias_ptr->channel)
            continue;

        const char *title = cl_ptr->alias_ptr->title ? cl_ptr->alias_ptr->title : "";

        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%-*s %-*s %-*.*s  %s", FIELD(cl_ptr->alias_ptr->alias, 10), FIELD(cl_ptr->alias_ptr->channel->name, 20), CUT_FIELD(title, 40), (is_listenchannel(player, cl_ptr->alias_ptr->channel)) ? "[on]" : " ");
        count++;
    }

    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "You have %d channel %s.", count, (count == 1) ? "alias" : "aliases");
}

/**
 * @brief The command `allcom`: do the same thing on all the channels of the player
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    Not used
 * @param cmd    What would follow an alias
 */
static void do_allcom(dbref player, dbref cause __attribute__((unused)), int key __attribute__((unused)), char *cmd)
{
    COMLIST *clist, *cl_ptr;
    clist = lookup_clist(player);

    if (!clist)
    {
        notify(player, "You are not on any channels.");
        return;
    }

    for (cl_ptr = clist; cl_ptr != NULL; cl_ptr = cl_ptr->next)
    {
        if (cl_ptr->alias_ptr)
            process_comsys(player, cmd, cl_ptr->alias_ptr);
    }
}

/**
 * @brief Look for an alias in a line that a player typed. Called by the server before the commands
 *
 * @param player      Who types it
 * @param cause       Object that started everything
 * @param interactive Not used
 * @param in_cmd      Line
 * @param args        Not used
 * @param nargs       Not used
 * @return 1 if it was an alias, 0 if not
 */
int mod_comsys_process_command(dbref player, dbref cause __attribute__((unused)), int interactive __attribute__((unused)), char *in_cmd, char *args[] __attribute__((unused)), int nargs __attribute__((unused)))
{
    /* Return 1 if we got something, 0 if we didn't. */
    char *arg;
    COMALIAS *cap;
    char cmd[LBUF_SIZE]; /* temp -- can't nibble our input */

    if (!in_cmd || !*in_cmd || Slave(player))
        return 0;

    if (strlen(in_cmd) >= LBUF_SIZE)
    {
        return 0; /* Input too long, cannot process */
    }

    strcpy(cmd, in_cmd);
    arg = cmd;

    while (*arg && !isspace(*arg))
        arg++;

    if (*arg)
        *arg++ = '\0';

    cap = lookup_calias(player, cmd);

    if (!cap)
        return 0;

    while (*arg && isspace(*arg))
        arg++;

    if (!*arg)
    {
        notify(player, "No message.");
        return 1;
    }

    process_comsys(player, arg, cap);
    return 1;
}

/* --------------------------------------------------------------------------
 * Command tables.
 */

NAMETAB cboot_sw[] = {
    {(char *)"quiet", 1, CA_PUBLIC, CBOOT_QUIET},
    {NULL, 0, 0, 0}};

NAMETAB cemit_sw[] = {
    {(char *)"noheader", 1, CA_PUBLIC, CEMIT_NOHEADER},
    {NULL, 0, 0, 0}};

NAMETAB channel_sw[] = {
    {(char *)"charge", 1, CA_PUBLIC, CHANNEL_CHARGE},
    {(char *)"desc", 1, CA_PUBLIC, CHANNEL_DESC},
    {(char *)"header", 1, CA_PUBLIC, CHANNEL_HEADER},
    {(char *)"history", 2, CA_PUBLIC, CHANNEL_HISTORY},
    {(char *)"lock", 1, CA_PUBLIC, CHANNEL_LOCK},
    {(char *)"owner", 1, CA_PUBLIC, CHANNEL_OWNER},
    {(char *)"set", 1, CA_PUBLIC, CHANNEL_SET},
    {(char *)"join", 1, CA_PUBLIC, CHANNEL_JOIN | SW_MULTIPLE},
    {(char *)"transmit", 1, CA_PUBLIC, CHANNEL_TRANS | SW_MULTIPLE},
    {(char *)"receive", 1, CA_PUBLIC, CHANNEL_RECV | SW_MULTIPLE},
    {NULL, 0, 0, 0}};

NAMETAB clist_sw[] = {
    {(char *)"full", 1, CA_PUBLIC, CLIST_FULL},
    {(char *)"header", 1, CA_PUBLIC, CLIST_HEADER},
    {NULL, 0, 0, 0}};

NAMETAB cwho_sw[] = {
    {(char *)"all", 1, CA_PUBLIC, CWHO_ALL},
    {NULL, 0, 0, 0}};

CMDENT mod_comsys_cmdtable[] = {
    {(char *)"@cboot", cboot_sw, CA_NO_SLAVE | CA_NO_GUEST, 0, CS_TWO_ARG, NULL, NULL, NULL, {.two_args = do_cboot}},
    {(char *)"@chatformat", NULL, CA_NO_GUEST | CA_NO_SLAVE, FORMAT_CHAT, CS_TWO_ARG, NULL, NULL, NULL, {.two_args = do_message_format}},
    {(char *)"@ccreate", NULL, CA_NO_SLAVE | CA_NO_GUEST, 0, CS_ONE_ARG, NULL, NULL, NULL, {.one_arg = do_ccreate}},
    {(char *)"@cdestroy", NULL, CA_NO_SLAVE | CA_NO_GUEST, 0, CS_ONE_ARG, NULL, NULL, NULL, {.one_arg = do_cdestroy}},
    {(char *)"@cemit", cemit_sw, CA_NO_SLAVE | CA_NO_GUEST, 0, CS_TWO_ARG, NULL, NULL, NULL, {.two_args = do_cemit}},
    {(char *)"@channel", channel_sw, CA_NO_SLAVE | CA_NO_GUEST, 0, CS_TWO_ARG | CS_INTERP, NULL, NULL, NULL, {.two_args = do_channel}},
    {(char *)"@clist", clist_sw, CA_NO_SLAVE, 0, CS_ONE_ARG, NULL, NULL, NULL, {.one_arg = do_clist}},
    {(char *)"@cwho", cwho_sw, CA_NO_SLAVE, 0, CS_ONE_ARG, NULL, NULL, NULL, {.one_arg = do_cwho}},
    {(char *)"addcom", NULL, CA_NO_SLAVE, 0, CS_TWO_ARG | CS_ARGV, NULL, NULL, NULL, {.two_args_argv = do_addcom}},
    {(char *)"allcom", NULL, CA_NO_SLAVE, 0, CS_ONE_ARG, NULL, NULL, NULL, {.one_arg = do_allcom}},
    {(char *)"comlist", NULL, CA_NO_SLAVE, 0, CS_NO_ARGS, NULL, NULL, NULL, {.no_args = do_comlist}},
    {(char *)"comtitle", NULL, CA_NO_SLAVE, 0, CS_TWO_ARG, NULL, NULL, NULL, {.two_args = do_comtitle}},
    {(char *)"clearcom", NULL, CA_NO_SLAVE, 0, CS_NO_ARGS, NULL, NULL, NULL, {.no_args = do_clearcom}},
    {(char *)"delcom", NULL, CA_NO_SLAVE, 0, CS_ONE_ARG, NULL, NULL, NULL, {.one_arg = do_delcom}},
    {(char *)NULL, NULL, 0, 0, 0, NULL, NULL, NULL, {NULL}}};

/** @brief Write the file of the channels: called by the server at each dump */
void mod_comsys_dump_database(FILE *fp)
{
    CHANNEL *chp;
    COMALIAS *cap;
    bool has_history = false;

    for (chp = (CHANNEL *)hash_firstentry(&mod_comsys_comsys_htab); chp != NULL; chp = (CHANNEL *)hash_nextentry(&mod_comsys_comsys_htab))
    {
        has_history |= chp->history_size > 0;
    }

    /* An older server can still read the file of a game that does not use the history */
    fprintf(fp, has_history ? "+V5\n" : "+V4\n");

    for (chp = (CHANNEL *)hash_firstentry(&mod_comsys_comsys_htab);
         chp != NULL;
         chp = (CHANNEL *)hash_nextentry(&mod_comsys_comsys_htab))
    {
        putstring(fp, chp->name);
        putref(fp, chp->owner);
        putref(fp, chp->flags);
        putref(fp, chp->charge);
        putref(fp, chp->charge_collected);
        putref(fp, chp->num_sent);
        putstring(fp, chp->descrip);
        putstring(fp, chp->header);
        putboolexp(fp, chp->join_lock);
        fprintf(fp, "-\n");
        putboolexp(fp, chp->trans_lock);
        fprintf(fp, "-\n");
        putboolexp(fp, chp->recv_lock);
        fprintf(fp, "-\n");

        if (has_history)
        {
            putref(fp, chp->history_size);

            for (const CHANMSG *message = chp->history; message; message = message->next)
            {
                putlong(fp, (long)message->sent);
                putref(fp, message->sender);
                putstring(fp, message->text);
            }
        }

        fprintf(fp, "<\n");
    }

    fprintf(fp, "+V1\n");

    for (cap = (COMALIAS *)hash_firstentry(&mod_comsys_calias_htab);
         cap != NULL;
         cap = (COMALIAS *)hash_nextentry(&mod_comsys_calias_htab))
    {
        putref(fp, cap->player);
        putstring(fp, cap->channel->name);
        putstring(fp, cap->alias);
        putstring(fp, cap->title);
        putref(fp, is_listening_disconn(cap->player, cap->channel));
        fprintf(fp, "<\n");
    }

    fprintf(fp, "*** END OF DUMP ***\n");
}

/** @brief Convert the flags of a channel of TinyMUX */
static void comsys_flag_convert(CHANNEL *chp)
{
    /* Convert MUX-style comsys flags to the new style. */
    int old_flags, new_flags;
    old_flags = chp->flags;
    new_flags = 0;

    if (old_flags & 0x200)
        new_flags |= CHAN_FLAG_PUBLIC;

    if (old_flags & 0x100)
        new_flags |= CHAN_FLAG_LOUD;

    if (old_flags & 0x1)
        new_flags |= CHAN_FLAG_P_JOIN;

    if (old_flags & 0x2)
        new_flags |= CHAN_FLAG_P_TRANS;

    if (old_flags & 0x4)
        new_flags |= CHAN_FLAG_P_RECV;

    if (old_flags & (0x10 * 0x1))
        new_flags |= CHAN_FLAG_O_JOIN;

    if (old_flags & (0x10 * 0x2))
        new_flags |= CHAN_FLAG_O_TRANS;

    if (old_flags & (0x10 * 0x4))
        new_flags |= CHAN_FLAG_O_RECV;

    chp->flags = new_flags;
}

/**
 * @brief Copy the locks and the description of a channel of TinyMUX from its object
 *
 * @param chp Channel
 * @param obj Object
 */
static void comsys_data_update(CHANNEL *chp, dbref obj)
{
    /* Copy data from a MUX channel object to a new-style channel. */
    char *key;
    dbref aowner;
    int aflags, alen;

    chp->join_lock = chp->trans_lock = chp->recv_lock = NULL;
    chp->descrip = NULL;

    /* A channel can have no object, or one that is not in the database any more */
    if (!Good_obj(obj))
    {
        return;
    }

    key = atr_get(obj, A_LOCK, &aowner, &aflags, &alen);
    chp->join_lock = boolexp_parse(obj, key, 1);
    XFREE(key);
    key = atr_get(obj, A_LUSE, &aowner, &aflags, &alen);
    chp->trans_lock = boolexp_parse(obj, key, 1);
    XFREE(key);
    key = atr_get(obj, A_LENTER, &aowner, &aflags, &alen);
    chp->recv_lock = boolexp_parse(obj, key, 1);
    XFREE(key);
    key = atr_pget(obj, A_DESC, &aowner, &aflags, &alen);

    if (*key)
        chp->descrip = XSTRDUP(key, "comsys_data_update.chp->descrip");

    XFREE(key);
}

/**
 * @brief Read a lock, and the end of its line
 *
 * Since version 3, a line with only '-' follows.
 *
 * @param fp      File
 * @param lock    Gets the lock
 * @param com_ver Version of the file
 */
static bool read_channel_lock(FILE *fp, BOOLEXP **lock, int com_ver)
{
    bool good;

    if (com_ver == 2)
        good = getboolexp1(fp, lock) && getc(fp) == '\n';
    else
        good = getboolexp(fp, lock) && getc(fp) == '-' && getc(fp) == '\n';

    return good;
}

/**
 * @brief Read the three locks of a channel
 *
 * If one is damaged or missing, they may all be shifted: none is kept, which gives no permission, and the file is read
 * up to the line '<' that ends the channel.
 *
 * @param fp      File
 * @param chp     Channel
 * @param com_ver Version of the file
 */
static bool read_channel_locks(FILE *fp, CHANNEL *chp, int com_ver)
{
    char line[SBUF_SIZE];
    bool line_start = true;
    long start = ftell(fp);

    chp->join_lock = chp->trans_lock = chp->recv_lock = NULL;

    if (read_channel_lock(fp, &chp->join_lock, com_ver) &&
        read_channel_lock(fp, &chp->trans_lock, com_ver) &&
        read_channel_lock(fp, &chp->recv_lock, com_ver))
    {
        return true;
    }

    boolexp_free(chp->join_lock);
    boolexp_free(chp->trans_lock);
    boolexp_free(chp->recv_lock);
    chp->join_lock = chp->trans_lock = chp->recv_lock = NULL;
    log_write(LOG_ALWAYS, "INI", "COM", "The locks of channel %s are damaged, and were removed. Set them again with @channel/lock.", chp->name);
    fseek(fp, start, SEEK_SET);

    while (start = ftell(fp), fgets(line, sizeof(line), fp))
    {
        if (line_start && !strcmp(line, "<\n"))
        {
            fseek(fp, start, SEEK_SET);
            break;
        }

        line_start = strchr(line, '\n') != NULL;
    }

    return false;
}

/**
 * @brief Read the messages that a channel keeps, up to the line '<' that ends it
 *
 * Returns false if they are damaged.
 */
static bool read_history(FILE *fp, CHANNEL *chp)
{
    bool good = true;
    int c;

    chp->history_size = getref(fp);

    if (chp->history_size < 0)
    {
        chp->history_size = 0;
        good = false;
    }

    while ((c = getc(fp)) != '<' && c != EOF)
    {
        time_t sent = 0;
        dbref sender = NOTHING;

        ungetc(c, fp);

        if (isdigit(c))
        {
            sent = (time_t)getlong(fp);
            c = getc(fp);
            ungetc(c, fp);

            if (isdigit(c) || c == '-')
            {
                sender = getref(fp);
                c = getc(fp);
                ungetc(c, fp);
            }
        }

        if (c != '"')
        {
            /* Not a message. If this line ends the channel, the loop must see it */
            if (c != '<')
            {
                XFREE(getstring(fp, 0));
            }

            good = false;
            continue;
        }

        add_history(chp, sent, Good_obj(sender) ? sender : NOTHING, getstring(fp, 1));
        trim_history(chp, chp->history_size);
    }

    ungetc(c, fp);

    if (!good)
    {
        log_write(LOG_ALWAYS, "INI", "COM", "The history of channel %s is damaged. The messages that are left were kept.", chp->name);
    }

    return good;
}

/**
 * @brief Returns false if a part of the file is damaged
 *
 * @param fp      File
 * @param com_ver Version of the file
 */
static bool read_comsys(FILE *fp, int com_ver)
{
    bool damaged = false;
    CHANNEL *chp;
    COMALIAS *cap;
    COMLIST *clist;
    CHANWHO *wp;
    char *s, *s1, buf[LBUF_SIZE];
    int c, done;
    done = 0;
    c = getc(fp);

    if (c == '+' || c == EOF) /* do we have any channels? */
        done = 1;

    ungetc(c, fp);

    /* Load up the channels */

    while (!done)
    {
        chp = (CHANNEL *)XMALLOC(sizeof(CHANNEL), "chp");
        if (!chp)
        {
            log_write(LOG_ALWAYS, "MEM", "COM", "Failed to allocate channel during database load");
            return false;
        }
        chp->name = getstring(fp, 1);
        if (!chp->name)
        {
            log_write(LOG_ALWAYS, "DB", "COM", "Failed to read channel name from database");
            XFREE(chp);
            return false;
        }
        chp->owner = getref(fp);

        if (!Good_obj(chp->owner) || !isPlayer(chp->owner))
            chp->owner = GOD; /* sanitize */

        chp->flags = getref(fp);

        if (com_ver == 1)
            comsys_flag_convert(chp);

        chp->charge = getref(fp);
        chp->charge_collected = getref(fp);
        chp->num_sent = getref(fp);
        chp->header = NULL;
        chp->history_size = chp->history_count = 0;
        chp->history = chp->history_last = NULL;

        if (com_ver == 1)
        {
            comsys_data_update(chp, getref(fp));
        }
        else
        {
            s = getstring(fp, 1);

            if (s && *s)
                chp->descrip = s;
            else
            {
                XFREE(s);
                chp->descrip = NULL;
            }

            if (com_ver > 3)
            {
                s = (char *)getstring(fp, 1);

                chp->header = s; /* may be empty */
            }

            /* Without the locks, the file is already at the end of the channel */
            if (!read_channel_locks(fp, chp, com_ver))
            {
                damaged = true;
            }
            else if (com_ver > 4)
            {
                damaged |= !read_history(fp, chp);
            }
        }
        if (!chp->header)
        {
            XSNPRINTF(buf, MBUF_SIZE, "[%s]", chp->name);
            chp->header = XSTRDUP(buf, "chp->header");
            if (!chp->header)
            {
                log_write(LOG_ALWAYS, "MEM", "COM", "Failed to allocate header for channel %s", chp->name);
                /* Clean up and skip this channel */
                trim_history(chp, 0);
                XFREE(chp->name);
                if (chp->descrip)
                    XFREE(chp->descrip);
                if (chp->join_lock)
                    boolexp_free(chp->join_lock);
                if (chp->trans_lock)
                    boolexp_free(chp->trans_lock);
                if (chp->recv_lock)
                    boolexp_free(chp->recv_lock);
                XFREE(chp);
                XFREE(getstring(fp, 0));
                c = getc(fp);
                if (c == '+' || c == EOF)
                    done = 1;
                ungetc(c, fp);
                continue;
            }
        }

        chp->who = NULL;
        chp->num_who = 0;
        chp->connect_who = NULL;
        chp->num_connected = 0;
        hashadd(chp->name, (int *)chp, &mod_comsys_comsys_htab, 0);
        XFREE(getstring(fp, 0)); /* discard the < */
        c = getc(fp);

        if (c == '+' || c == EOF) /* look ahead for the end of the channels */
            done = 1;

        ungetc(c, fp);
    }

    XFREE(getstring(fp, 0)); /* discard the version string */
    done = 0;
    c = getc(fp);

    if (c == '*' || c == EOF) /* do we have any aliases? */
        done = 1;

    ungetc(c, fp);

    /* Load up the aliases */

    while (!done)
    {
        cap = (COMALIAS *)XMALLOC(sizeof(COMALIAS), "cap");
        if (!cap)
        {
            log_write(LOG_ALWAYS, "MEM", "COM", "Failed to allocate channel alias during database load");
            return false;
        }
        cap->player = getref(fp);
        s = getstring(fp, 1);
        if (!s)
        {
            log_write(LOG_ALWAYS, "DB", "COM", "Failed to read channel name for alias");
            XFREE(cap);
            return false;
        }
        cap->channel = lookup_channel(s);
        XFREE(s);
        if (!cap->channel)
        {
            log_write(LOG_ALWAYS, "DB", "COM", "Channel not found for alias, skipping");
            /* Skip this alias - read rest of data and continue */
            XFREE(getstring(fp, 1)); /* alias */
            XFREE(getstring(fp, 1)); /* title */
            getref(fp);              /* is_listening */
            XFREE(getstring(fp, 0)); /* < marker */
            XFREE(cap);
            c = getc(fp);
            if (c == '*' || c == EOF)
                done = 1;
            ungetc(c, fp);
            continue;
        }
        cap->alias = getstring(fp, 1);
        if (!cap->alias)
        {
            log_write(LOG_ALWAYS, "DB", "COM", "Failed to read alias string");
            XFREE(cap);
            return false;
        }
        s = getstring(fp, 1);

        if (s && *s)
            cap->title = s;
        else
        {
            XFREE(s);
            cap->title = NULL;
        }

        s1 = XMALLOC(LBUF_SIZE, "s1");
        if (!s1)
        {
            log_write(LOG_ALWAYS, "MEM", "COM", "Failed to allocate hash key string during database load");
            if (cap->title)
                XFREE(cap->title);
            XFREE(cap->alias);
            XFREE(cap);
            return false;
        }
        XSNPRINTF(s1, LBUF_SIZE, "%d.%s", cap->player, cap->alias);
        hashadd(s1, (int *)cap, &mod_comsys_calias_htab, 0);
        XFREE(s1);

        clist = (COMLIST *)XMALLOC(sizeof(COMLIST), "clist");
        if (!clist)
        {
            log_write(LOG_ALWAYS, "MEM", "COM", "Failed to allocate comlist during database load");
            /* Must remove from hash table before freeing */
            s1 = XMALLOC(LBUF_SIZE, "s1");
            if (s1)
            {
                XSNPRINTF(s1, LBUF_SIZE, "%d.%s", cap->player, cap->alias);
                hashdelete(s1, &mod_comsys_calias_htab);
                XFREE(s1);
            }
            if (cap->title)
                XFREE(cap->title);
            XFREE(cap->alias);
            XFREE(cap);
            return false;
        }
        clist->alias_ptr = cap;
        clist->next = lookup_clist(cap->player);

        if (clist->next == NULL)
            nhashadd((int)cap->player, (int *)clist, &mod_comsys_comlist_htab);
        else
            nhashrepl((int)cap->player, (int *)clist,
                      &mod_comsys_comlist_htab);

        if (!is_onchannel(cap->player, cap->channel))
        {
            wp = (CHANWHO *)XMALLOC(sizeof(CHANWHO), "wp");
            if (!wp)
            {
                log_write(LOG_ALWAYS, "MEM", "COM", "Failed to allocate CHANWHO during database load");
                /* Note: We've already added to hash tables, accept the leak */
                getref(fp); /* consume is_listening */
                XFREE(getstring(fp, 0));
                c = getc(fp);
                if (c == '*' || c == EOF)
                    done = 1;
                ungetc(c, fp);
                continue;
            }
            wp->player = cap->player;
            wp->is_listening = getref(fp);

            if ((cap->channel->num_who == 0) || (cap->channel->who == NULL))
            {
                wp->next = NULL;
            }
            else
            {
                wp->next = cap->channel->who;
            }

            cap->channel->who = wp;
            if (cap->channel->num_who < INT_MAX)
                cap->channel->num_who++;
        }
        else
        {
            getref(fp); /* toss the value */
        }

        XFREE(getstring(fp, 0)); /* discard the < */
        c = getc(fp);

        if (c == '*' || c == EOF) /* look ahead for the end of the aliases */
            done = 1;

        ungetc(c, fp);
    }

    s = (char *)getstring(fp, 0);

    if (strcmp(s, (char *)"*** END OF DUMP ***"))
    {
        log_write(LOG_STARTUP, "INI", "COM", "Aborted load on unexpected line: %s", s);
    }
    XFREE(s);

    return !damaged;
}

/** @brief Remove from the channels the objects that do not exist: the file and the database can have different dates */
static void sanitize_comsys(void)
{
    /* Because we can run into situations where the comsys db and
     * regular database are not in sync (ex: restore from backup),
     * we need to sanitize the comsys data structures at load time.
     * The comlists we have represent the dbrefs of objects on channels.
     * Thus we can just look at what objects are there, and work
     * accordingly.
     */
    int i, count;
    HASHTAB *htab;
    HASHENT *hptr;
    int *ptab;
    count = 0;
    htab = &mod_comsys_comlist_htab;
    ptab = (int *)XCALLOC(htab->entries, sizeof(int), "ptab");
    if (!ptab)
    {
        return;
    }

    for (i = 0; i < htab->hashsize; i++)
    {
        for (hptr = htab->entry[i]; hptr != NULL; hptr = hptr->next)
        {
            if (!Good_obj(hptr->target.i))
            {
                if (count >= htab->entries)
                {
                    log_write(LOG_BUGS, "BUG", "CHR", "ptab overflow in sanitize_comsys");
                    break;
                }

                ptab[count] = hptr->target.i;
                count++;
            }
        }
    }

    /* Have to do this separately, so we don't mess up the hashtable
     * linking while we're trying to traverse it.
     */

    for (i = 0; i < count; i++)
        channel_clr(ptab[i]);

    XFREE(ptab);
}

/** @brief Create the public channel of a new game */
void mod_comsys_make_minimal(void)
{
    CHANNEL *chp;
    do_ccreate(GOD, GOD, 0, mod_comsys_config.public_channel);
    chp = lookup_channel(mod_comsys_config.public_channel);

    if (chp)
    { /* should always be true, but be safe */
        chp->flags |= CHAN_FLAG_PUBLIC;
    }

    do_ccreate(GOD, GOD, 0, mod_comsys_config.guests_channel);
    chp = lookup_channel(mod_comsys_config.guests_channel);

    if (chp)
    { /* should always be true, but be safe */
        chp->flags |= CHAN_FLAG_PUBLIC;
    }
}

/**
 * @brief Reads the whole file, up to its last complete record
 *
 * Each channel and each alias ends with a line containing only '<'. What is missing at the end is added, so that a
 * truncated file gives everything that can be saved.
 *
 * @param fp      File
 * @param damaged Becomes true if a part is damaged
 */
static char *comsys_file_text(FILE *fp, bool *damaged)
{
    static const char dump_end[] = "*** END OF DUMP ***\n";
    size_t size = 0, used = 0, got;
    char *text = NULL, *bigger, *end, *p;

    do
    {
        if (size - used < LBUF_SIZE)
        {
            size += 8 * LBUF_SIZE;
            bigger = XREALLOC(text, size, "text");
            text = bigger;
        }

        got = fread(text + used, 1, size - used - LBUF_SIZE / 2, fp);
        used += got;
    } while (got > 0);

    text[used] = '\0';
    *damaged = false;

    if (strlen(text) == used && used >= sizeof(dump_end) - 1 && !strcmp(text + used - (sizeof(dump_end) - 1), dump_end))
    {
        return text;
    }

    *damaged = true;

    /* Keep the version, then the complete records */
    end = strchr(text, '\n');

    if (strncmp(text, "+V", 2) || !end)
    {
        return text;
    }

    end++;

    for (p = end; (p = strstr(p, "\n<\n")) != NULL; p += 2)
    {
        end = p + 3;
    }

    p = strstr(text, "\n+V");

    if (p && p + 1 < end) /* the version of the aliases is kept */
    {
        strcpy(end, dump_end);
    }
    else
    {
        strcpy(end, "+V1\n");
        strcat(end, dump_end);
    }

    return text;
}

/** @brief Read the file of the channels: called by the server when it starts */
void mod_comsys_load_database(FILE *fp)
{
    char *text, *endptr;
    long version;
    bool damaged;
    FILE *tfp;

    text = comsys_file_text(fp, &damaged);

    if (damaged)
    {
        log_write(LOG_ALWAYS, "INI", "COM", "The channel file is damaged or incomplete.");
        db_module_keep_damaged("comsys");
    }

    errno = 0;
    version = strncmp(text, "+V", 2) ? -1 : strtol(text + 2, &endptr, 10);

    if (errno == 0 && version >= 0 && version <= INT_MAX && strchr(text, '\n') && (tfp = fmemopen(text, strlen(text), "r")) != NULL)
    {
        XFREE(getstring(tfp, 0)); /* discard the version */

        if (!read_comsys(tfp, (int)version) && !damaged)
        {
            db_module_keep_damaged("comsys");
        }

        fclose(tfp);
        sanitize_comsys();
    }
    else
    {
        log_write(LOG_ALWAYS, "INI", "COM", "Unrecognized comsys format.");
    }

    XFREE(text);

    if (damaged && mod_comsys_comsys_htab.entries == 0)
    {
        mod_comsys_make_minimal();
    }
}

/* --------------------------------------------------------------------------
 * User functions.
 */

/**
 * @brief Channel of a softcode function, that the player can read
 *
 * @return NULL after an error, which is in the output buffer
 */
static CHANNEL *function_channel(dbref player, char *name, char *buff, char **bufc)
{
    CHANNEL *chp = lookup_channel(name);

    if (!chp)
    {
        XSAFELBSTR("#-1 CHANNEL NOT FOUND", buff, bufc);
        return NULL;
    }

    if (!Comm_All(player) && player != chp->owner)
    {
        XSAFELBSTR("#-1 NO PERMISSION TO USE", buff, bufc);
        return NULL;
    }

    return chp;
}

/**
 * @brief Player of a softcode function, whose aliases can be read
 *
 * @return NOTHING after an error, which is in the output buffer
 */
static dbref function_user(dbref player, char *name, char *buff, char **bufc)
{
    const dbref target = lookup_player(player, name, 1);

    if (!Good_obj(target) || (!Controls(player, target) && !Comm_All(player)))
    {
        XSAFELBSTR("#-1 NO PERMISSION TO USE", buff, bufc);
        return NOTHING;
    }

    return target;
}

/**
 * @brief Alias of a softcode function
 *
 * @return NULL after an error, which is in the output buffer
 */
static COMALIAS *function_alias(dbref target, char *name, char *buff, char **bufc)
{
    COMALIAS *cap = lookup_calias(target, name);

    if (!cap)
    {
        XSAFELBSTR("#-1 NO SUCH ALIAS", buff, bufc);
    }

    return cap;
}

/** @brief comlist([\<separator>]): names of the public channels, and of those that the player owns */
static void fun_comlist(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    CHANNEL *chp;
    char *bb_p;
    Delim osep;

    if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 1 - 1, 1, buff, bufc))
    {
        return;
    }

    if (!delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 1, &osep, DELIM_STRING | DELIM_NULL | DELIM_CRLF))
    {
        return;
    }

    bb_p = *bufc;

    for (chp = (CHANNEL *)hash_firstentry(&mod_comsys_comsys_htab);
         chp != NULL;
         chp = (CHANNEL *)hash_nextentry(&mod_comsys_comsys_htab))
    {
        if ((chp->flags & CHAN_FLAG_PUBLIC) ||
            Comm_All(player) || (chp->owner == player))
        {
            if (*bufc != bb_p)
            {
                print_separator(&osep, buff, bufc);
            }

            XSAFELBSTR(chp->name, buff, bufc);
        }
    }
}

/** @brief cwho(\<channel>): members who are connected */
static void fun_cwho(char *buff, char **bufc, dbref player, dbref caller __attribute__((unused)), dbref cause __attribute__((unused)), char *fargs[], int nfargs __attribute__((unused)), char *cargs[] __attribute__((unused)), int ncargs __attribute__((unused)))
{
    CHANNEL *chp;
    char *bb_p;
    int i;
    chp = function_channel(player, fargs[0], buff, bufc);

    if (!chp)
    {
        return;
    }
    bb_p = *bufc;

    if (!chp->connect_who)
        return;

    for (i = 0; i < chp->num_connected; i++)
    {
        if (!chp->connect_who[i])
            continue;

        if (chp->connect_who[i]->is_listening &&
            (!isPlayer(chp->connect_who[i]->player) ||
             (Connected(chp->connect_who[i]->player) &&
              (!Hidden(chp->connect_who[i]->player) || See_Hidden(player)))))
        {
            if (*bufc != bb_p)
                XSAFELBCHR(' ', buff, bufc);

            XSAFELBCHR('#', buff, bufc);
            XSAFELTOS(buff, bufc, chp->connect_who[i]->player, LBUF_SIZE);
        }
    }
}

/** @brief cwhoall(\<channel>): all the members */
static void fun_cwhoall(char *buff, char **bufc, dbref player, dbref caller __attribute__((unused)), dbref cause __attribute__((unused)), char *fargs[], int nfargs __attribute__((unused)), char *cargs[] __attribute__((unused)), int ncargs __attribute__((unused)))
{
    CHANNEL *chp;
    CHANWHO *wp;
    char *bb_p;
    chp = function_channel(player, fargs[0], buff, bufc);

    if (!chp)
    {
        return;
    }
    bb_p = *bufc;

    for (wp = chp->who; wp != NULL; wp = wp->next)
    {
        if (*bufc != bb_p)
            XSAFELBCHR(' ', buff, bufc);

        XSAFELBCHR('#', buff, bufc);
        XSAFELTOS(buff, bufc, wp->player, LBUF_SIZE);
    }
}

/** @brief comowner(\<channel>): owner of a channel */
static void fun_comowner(char *buff, char **bufc, dbref player, dbref caller __attribute__((unused)), dbref cause __attribute__((unused)), char *fargs[], int nfargs __attribute__((unused)), char *cargs[] __attribute__((unused)), int ncargs __attribute__((unused)))
{
    CHANNEL *chp;
    chp = function_channel(player, fargs[0], buff, bufc);

    if (!chp)
    {
        return;
    }
    XSAFELBCHR('#', buff, bufc);
    XSAFELTOS(buff, bufc, chp->owner, LBUF_SIZE);
}

/** @brief comdesc(\<channel>): description of a channel */
static void fun_comdesc(char *buff, char **bufc, dbref player, dbref caller __attribute__((unused)), dbref cause __attribute__((unused)), char *fargs[], int nfargs __attribute__((unused)), char *cargs[] __attribute__((unused)), int ncargs __attribute__((unused)))
{
    CHANNEL *chp;
    chp = function_channel(player, fargs[0], buff, bufc);

    if (!chp)
    {
        return;
    }

    if (chp->descrip)
        XSAFELBSTR(chp->descrip, buff, bufc);
}

/** @brief comheader(\<channel>): header of the messages of a channel */
static void fun_comheader(char *buff, char **bufc, dbref player, dbref caller __attribute__((unused)), dbref cause __attribute__((unused)), char *fargs[], int nfargs __attribute__((unused)), char *cargs[] __attribute__((unused)), int ncargs __attribute__((unused)))
{
    CHANNEL *chp;
    chp = function_channel(player, fargs[0], buff, bufc);

    if (!chp)
    {
        return;
    }

    if (chp->header)
        XSAFELBSTR(chp->header, buff, bufc);
}

/** @brief comalias(\<player>): aliases of a player */
static void fun_comalias(char *buff, char **bufc, dbref player, dbref caller __attribute__((unused)), dbref cause __attribute__((unused)), char *fargs[], int nfargs __attribute__((unused)), char *cargs[] __attribute__((unused)), int ncargs __attribute__((unused)))
{
    dbref target;
    COMLIST *clist, *cl_ptr;
    char *bb_p;
    target = function_user(player, fargs[0], buff, bufc);

    if (target == NOTHING)
    {
        return;
    }
    clist = lookup_clist(target);

    if (!clist)
        return;

    bb_p = *bufc;

    for (cl_ptr = clist; cl_ptr != NULL; cl_ptr = cl_ptr->next)
    {
        /* Bug #75: Check for NULL alias_ptr to handle database corruption */
        if (!cl_ptr->alias_ptr)
            continue;

        if (*bufc != bb_p)
            XSAFELBCHR(' ', buff, bufc);

        XSAFELBSTR(cl_ptr->alias_ptr->alias, buff, bufc);
    }
}

/** @brief cominfo(\<player>,\<alias>): channel of an alias */
static void fun_cominfo(char *buff, char **bufc, dbref player, dbref caller __attribute__((unused)), dbref cause __attribute__((unused)), char *fargs[], int nfargs __attribute__((unused)), char *cargs[] __attribute__((unused)), int ncargs __attribute__((unused)))
{
    dbref target;
    COMALIAS *cap;
    target = function_user(player, fargs[0], buff, bufc);

    if (target == NOTHING)
    {
        return;
    }

    cap = function_alias(target, fargs[1], buff, bufc);

    if (!cap)
    {
        return;
    }
    if (cap->channel)
        XSAFELBSTR(cap->channel->name, buff, bufc);
    else
        XSAFELBSTR((char *)"#-1 INVALID CHANNEL", buff, bufc);
}

/** @brief comtitle(\<player>,\<alias>): title of a player for an alias */
static void fun_comtitle(char *buff, char **bufc, dbref player, dbref caller __attribute__((unused)), dbref cause __attribute__((unused)), char *fargs[], int nfargs __attribute__((unused)), char *cargs[] __attribute__((unused)), int ncargs __attribute__((unused)))
{
    dbref target;
    COMALIAS *cap;
    target = function_user(player, fargs[0], buff, bufc);

    if (target == NOTHING)
    {
        return;
    }

    cap = function_alias(target, fargs[1], buff, bufc);

    if (!cap)
    {
        return;
    }

    if (cap->title)
        XSAFELBSTR(cap->title, buff, bufc);
}

/** @brief cemit(\<channel>,\<text>): send a text on a channel */
static void fun_cemit(char *buff, char **bufc, dbref player, dbref caller __attribute__((unused)), dbref cause __attribute__((unused)), char *fargs[], int nfargs __attribute__((unused)), char *cargs[] __attribute__((unused)), int ncargs __attribute__((unused)))
{
    CHANNEL *chp;
    chp = function_channel(player, fargs[0], buff, bufc);

    if (!chp)
    {
        return;
    }
    const COMTEXT said = {"|", fargs[1], "", ""};

    say_on_channel(chp, fargs[1], player, &said);
}

/** @brief crecall(\<channel>[,\<count>[,\<separator>[,\<with times>]]]): last messages of a channel */
static void fun_crecall(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    CHANNEL *chp = NULL;
    const CHANMSG *message = NULL;
    Delim osep;
    int count = 1;
    bool first = true;

    if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 1, 4, buff, bufc) ||
        !delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 3, &osep, DELIM_STRING | DELIM_NULL | DELIM_CRLF))
    {
        return;
    }

    if (nfargs < 3)
    {
        osep.str[0] = '\r'; /* print_separator() writes a new line */
    }

    if ((chp = lookup_channel(fargs[0])) == NULL)
    {
        XSAFELBSTR("#-1 CHANNEL NOT FOUND", buff, bufc);
        return;
    }

    if (!can_recall(player, chp))
    {
        XSAFELBSTR("#-1 NOT ON CHANNEL", buff, bufc);
        return;
    }

    if (nfargs > 1 && *fargs[1])
    {
        count = (int)strtol(fargs[1], NULL, 10);
    }

    for (message = last_messages(chp, count); message; message = message->next, first = false)
    {
        if (!first)
        {
            print_separator(&osep, buff, bufc);
        }

        if (nfargs > 3 && xlate(fargs[3]))
        {
            XSAFELTOS(buff, bufc, (long)message->sent, LBUF_SIZE);
            XSAFELBCHR(' ', buff, bufc);
        }

        XSAFELBSTR(message->text, buff, bufc);
    }
}

/** @brief cbuffer(\<channel>): how many messages a channel keeps */
static void fun_cbuffer(char *buff, char **bufc, dbref player, dbref caller __attribute__((unused)), dbref cause __attribute__((unused)), char *fargs[], int nfargs __attribute__((unused)), char *cargs[] __attribute__((unused)), int ncargs __attribute__((unused)))
{
    CHANNEL *chp = lookup_channel(fargs[0]);

    if (!chp)
    {
        XSAFELBSTR("#-1 CHANNEL NOT FOUND", buff, bufc);
    }
    else if (!(chp->flags & CHAN_FLAG_PUBLIC) && !is_onchannel(player, chp) && !Comm_All(player) && player != chp->owner)
    {
        XSAFELBSTR("#-1 NO PERMISSION TO USE", buff, bufc);
    }
    else
    {
        XSAFELTOS(buff, bufc, history_size(chp), LBUF_SIZE);
    }
}

/** @brief Does this player or object know that the channel exists? Those who are on it do, and those who see it in \@clist */
static bool sees_channel(dbref player, CHANNEL *chp)
{
    return (chp->flags & CHAN_FLAG_PUBLIC) || Comm_All(player) || chp->owner == player || is_onchannel(player, chp);
}

/** @brief Channel of this name. The answer has the error if there is none: a hidden channel is not told apart */
static CHANNEL *visible_channel(dbref player, char *name, char *buff, char **bufc)
{
    CHANNEL *chp = lookup_channel(name);

    if (!chp || !sees_channel(player, chp))
    {
        XSAFELBSTR("#-1 CHANNEL NOT FOUND", buff, bufc);
        return NULL;
    }

    return chp;
}

/**
 * @brief Does this player or object see that somebody is on a channel?
 *
 * Its owner sees everybody, as with cwhoall(). The others see what "\<alias> who" shows them.
 *
 * @param on_channel Is the one who looks on the channel?
 * @param player Who asks
 * @param chp    Channel
 * @param wp     Member
 */
static bool sees_member(dbref player, CHANNEL *chp, const CHANWHO *wp, bool on_channel)
{
    return Comm_All(player) || chp->owner == player || wp->player == player ||
           (on_channel && wp->is_listening && (!isPlayer(wp->player) || (Connected(wp->player) && (!Hidden(wp->player) || See_Hidden(player)))));
}

/** What chanuser() and chanusers() tell about somebody */
typedef enum
{
    MEMBER_DBREF,
    MEMBER_NAME,
    MEMBER_TITLE,
    MEMBER_STATUS,
    MEMBER_ALIAS,
    MEMBER_UNKNOWN
} MEMBER_FIELD;

/**
 * @brief Read the name of what is asked about a member
 *
 * @return The field, or MEMBER_UNKNOWN
 */
static MEMBER_FIELD member_field(const char *name)
{
    static const char *const names[] = {"dbref", "name", "title", "status", "alias"};
    int field = 0;

    while (field < MEMBER_UNKNOWN && strcasecmp(name, names[field]))
    {
        field++;
    }

    return (MEMBER_FIELD)field;
}

/**
 * @brief Write something about a member
 *
 * @param chp   Channel
 * @param wp    Member
 * @param field What to write
 * @param buff  Buffer of the result
 * @param bufc  Where to write next in it
 */
static void safe_member(const CHANNEL *chp, const CHANWHO *wp, MEMBER_FIELD field, char *buff, char **bufc)
{
    if (field == MEMBER_DBREF)
    {
        XSAFELBCHR('#', buff, bufc);
        XSAFELTOS(buff, bufc, wp->player, LBUF_SIZE);
    }
    else if (field == MEMBER_NAME)
    {
        safe_name(wp->player, buff, bufc);
    }
    else if (field == MEMBER_STATUS)
    {
        XSAFELBSTR(wp->is_listening ? "On" : "Off", buff, bufc);
    }
    else
    {
        /* Several aliases can lead to the same channel: the first one that is found */
        for (const COMLIST *entry = lookup_clist(wp->player); entry; entry = entry->next)
        {
            if (entry->alias_ptr && entry->alias_ptr->channel == chp)
            {
                const char *text = (field == MEMBER_ALIAS) ? entry->alias_ptr->alias : entry->alias_ptr->title;

                if (text)
                {
                    XSAFELBSTR(text, buff, bufc);
                }

                return;
            }
        }
    }
}

/**
 * @brief Read an offset and a limit, from 0: a limit of 0 is no limit
 *
 * @param fargs  Arguments
 * @param nfargs How many
 * @param first  Argument of the offset, from 0
 * @param offset Gets the offset
 * @param limit  Gets the limit
 */
static void read_range(char *fargs[], int nfargs, int first, long *offset, long *limit)
{
    *offset = (nfargs > first) ? strtol(fargs[first], NULL, 10) : 0;
    *limit = (nfargs > first + 1) ? strtol(fargs[first + 1], NULL, 10) : 0;
    *offset = (*offset < 0) ? 0 : *offset;
    *limit = (*limit <= 0) ? LONG_MAX : *limit;
}

/** @brief channels([\<owner>][, \<delimiter>[, \<offset>[, \<limit>]]]): names of the channels */
static void fun_channels(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    Delim osep;
    dbref owner = NOTHING;
    long offset = 0, limit = 0;
    bool first = true;

    if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 0, 4, buff, bufc) ||
        !delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 2, &osep, DELIM_STRING | DELIM_NULL | DELIM_CRLF))
    {
        return;
    }

    if (nfargs && *fargs[0] && strcasecmp(fargs[0], "all") && (owner = lookup_player(player, fargs[0], 1)) == NOTHING)
    {
        XSAFELBSTR("#-1 NO SUCH PLAYER", buff, bufc);
        return;
    }

    read_range(fargs, nfargs, 2, &offset, &limit);

    for (CHANNEL *chp = (CHANNEL *)hash_firstentry(&mod_comsys_comsys_htab); chp != NULL && limit > 0; chp = (CHANNEL *)hash_nextentry(&mod_comsys_comsys_htab))
    {
        if ((owner != NOTHING && chp->owner != owner) || !sees_channel(player, chp) || offset-- > 0)
        {
            continue;
        }

        if (!first)
        {
            print_separator(&osep, buff, bufc);
        }

        XSAFELBSTR(chp->name, buff, bufc);
        first = false;
        limit--;
    }
}

/** @brief chaninfo(\<channel>, \<field>): one information about a channel */
static void fun_chaninfo(char *buff, char **bufc, dbref player, dbref caller __attribute__((unused)), dbref cause __attribute__((unused)), char *fargs[], int nfargs __attribute__((unused)), char *cargs[] __attribute__((unused)), int ncargs __attribute__((unused)))
{
    CHANNEL *chp = visible_channel(player, fargs[0], buff, bufc);
    const char *field = fargs[1];

    if (!chp)
    {
        return;
    }

    const struct
    {
        const char *name;
        long value;
    } numbers[] = {{"charge", chp->charge}, {"users", chp->num_who}, {"msgs", chp->num_sent}, {"buffer", history_size(chp)}};

    for (size_t i = 0; i < sizeof(numbers) / sizeof(numbers[0]); i++)
    {
        if (!strcasecmp(field, numbers[i].name))
        {
            XSAFELTOS(buff, bufc, numbers[i].value, LBUF_SIZE);
            return;
        }
    }

    if (!strcasecmp(field, "name"))
    {
        XSAFELBSTR(chp->name, buff, bufc);
    }
    else if (!strcasecmp(field, "header"))
    {
        XSAFELBSTR(chp->header ? chp->header : "", buff, bufc);
    }
    else if (!strcasecmp(field, "desc"))
    {
        XSAFELBSTR(chp->descrip ? chp->descrip : "", buff, bufc);
    }
    else if (!strcasecmp(field, "owner"))
    {
        XSAFELBCHR('#', buff, bufc);
        XSAFELTOS(buff, bufc, chp->owner, LBUF_SIZE);
    }
    else if (!strcasecmp(field, "flags"))
    {
        /* The letters of @clist/full */
        const struct
        {
            unsigned int flag;
            char letter;
        } letters[] = {{CHAN_FLAG_PUBLIC, 'P'}, {CHAN_FLAG_LOUD, 'L'}, {CHAN_FLAG_SPOOF, 'S'}, {CHAN_FLAG_P_JOIN, 'J'}, {CHAN_FLAG_P_TRANS, 'X'}, {CHAN_FLAG_P_RECV, 'R'}, {CHAN_FLAG_O_JOIN, 'j'}, {CHAN_FLAG_O_TRANS, 'x'}, {CHAN_FLAG_O_RECV, 'r'}};

        for (size_t i = 0; i < sizeof(letters) / sizeof(letters[0]); i++)
        {
            if (chp->flags & letters[i].flag)
            {
                XSAFELBCHR(letters[i].letter, buff, bufc);
            }
        }
    }
    /* A lock can have softcode, which can destroy the channel: nothing of it is read after */
    else if (!strcasecmp(field, "canjoin"))
    {
        XSAFELTOS(buff, bufc, ok_joinchannel(player, chp) ? 1 : 0, LBUF_SIZE);
    }
    else if (!strcasecmp(field, "cantransmit"))
    {
        XSAFELTOS(buff, bufc, ok_sendchannel(player, chp) ? 1 : 0, LBUF_SIZE);
    }
    else if (!strcasecmp(field, "canreceive"))
    {
        XSAFELTOS(buff, bufc, ok_recvchannel(player, chp) ? 1 : 0, LBUF_SIZE);
    }
    else
    {
        XSAFELBSTR("#-1 UNKNOWN FIELD", buff, bufc);
    }
}

/** @brief chanusers(\<channel>[, \<delimiter>[, \<field>[, \<offset>[, \<limit>]]]]): who is on a channel */
static void fun_chanusers(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    CHANNEL *chp = NULL;
    MEMBER_FIELD field = MEMBER_DBREF;
    Delim osep;
    long offset = 0, limit = 0;
    bool first = true;

    if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 1, 5, buff, bufc) ||
        !delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 2, &osep, DELIM_STRING | DELIM_NULL | DELIM_CRLF) ||
        (chp = visible_channel(player, fargs[0], buff, bufc)) == NULL)
    {
        return;
    }

    const bool on_channel = is_onchannel(player, chp);

    if (nfargs > 2 && *fargs[2] && (field = member_field(fargs[2])) == MEMBER_UNKNOWN)
    {
        XSAFELBSTR("#-1 UNKNOWN FIELD", buff, bufc);
        return;
    }

    if ((!on_channel && !Comm_All(player) && chp->owner != player) || (field == MEMBER_ALIAS && !Comm_All(player)))
    {
        XSAFELBSTR("#-1 NO PERMISSION TO USE", buff, bufc);
        return;
    }

    read_range(fargs, nfargs, 3, &offset, &limit);

    for (const CHANWHO *wp = chp->who; wp && limit > 0; wp = wp->next)
    {
        if (!sees_member(player, chp, wp, on_channel) || offset-- > 0)
        {
            continue;
        }

        if (!first)
        {
            print_separator(&osep, buff, bufc);
        }

        safe_member(chp, wp, field, buff, bufc);
        first = false;
        limit--;
    }
}

/** @brief chanuser(\<channel>, \<player>, \<field>): one information about somebody on a channel */
static void fun_chanuser(char *buff, char **bufc, dbref player, dbref caller __attribute__((unused)), dbref cause __attribute__((unused)), char *fargs[], int nfargs __attribute__((unused)), char *cargs[] __attribute__((unused)), int ncargs __attribute__((unused)))
{
    CHANNEL *chp = visible_channel(player, fargs[0], buff, bufc);

    if (!chp)
    {
        return;
    }

    const MEMBER_FIELD field = member_field(fargs[2]);
    const bool on_channel = is_onchannel(player, chp);
    dbref who = lookup_player(player, fargs[1], 1);
    const CHANWHO *wp = chp->who;

    if (who == NOTHING && *fargs[1] == NUMBER_TOKEN)
    {
        who = parse_dbref(fargs[1] + 1); /* An object */
    }

    while (wp && (wp->player != who || !(Controls(player, who) || sees_member(player, chp, wp, on_channel))))
    {
        wp = wp->next;
    }

    if (field == MEMBER_UNKNOWN)
    {
        XSAFELBSTR("#-1 UNKNOWN FIELD", buff, bufc);
    }
    else if (!wp)
    {
        XSAFELBSTR("#-1 NOT ON CHANNEL", buff, bufc);
    }
    else if (field == MEMBER_ALIAS && who != player && !Controls(player, who) && !Comm_All(player))
    {
        XSAFELBSTR("#-1 NO PERMISSION TO USE", buff, bufc);
    }
    else
    {
        safe_member(chp, wp, field, buff, bufc);
    }
}

FUN mod_comsys_functable[] = {
    {"CBUFFER", fun_cbuffer, 1, 0, CA_PUBLIC, NULL},
    {"CEMIT", fun_cemit, 2, FN_OUTFX, CA_PUBLIC, NULL},
    {"CHANINFO", fun_chaninfo, 2, 0, CA_PUBLIC, NULL},
    {"CHANNELS", fun_channels, 0, FN_VARARGS, CA_PUBLIC, NULL},
    {"CHANUSER", fun_chanuser, 3, 0, CA_PUBLIC, NULL},
    {"CHANUSERS", fun_chanusers, 0, FN_VARARGS, CA_PUBLIC, NULL},
    {"COMALIAS", fun_comalias, 1, 0, CA_PUBLIC, NULL},
    {"COMDESC", fun_comdesc, 1, 0, CA_PUBLIC, NULL},
    {"COMHEADER", fun_comheader, 1, 0, CA_PUBLIC, NULL},
    {"COMINFO", fun_cominfo, 2, 0, CA_PUBLIC, NULL},
    {"COMLIST", fun_comlist, 0, FN_VARARGS, CA_PUBLIC, NULL},
    {"COMOWNER", fun_comowner, 1, 0, CA_PUBLIC, NULL},
    {"COMTITLE", fun_comtitle, 2, 0, CA_PUBLIC, NULL},
    {"CRECALL", fun_crecall, 0, FN_VARARGS, CA_PUBLIC, NULL},
    {"CWHO", fun_cwho, 1, 0, CA_PUBLIC, NULL},
    {"CWHOALL", fun_cwhoall, 1, 0, CA_PUBLIC, NULL},
    {NULL, NULL, 0, 0, 0, NULL}};

/** @brief The server started. The functions from here to the end are called by it */
void mod_comsys_cleanup_startup(void)
{
    update_comwho_all();
}

/**
 * @brief A player is created: make them join the public channel, or the one of the guests
 *
 * @param creator Who creates them
 * @param player  New player
 * @param isrobot Not used
 * @param isguest Are they a guest?
 */
void mod_comsys_create_player(dbref creator __attribute__((unused)), dbref player, int isrobot __attribute__((unused)), int isguest)
{
    if (isguest && (player != 1))
    {
        if (*mod_comsys_config.guests_channel)
            join_channel(player, mod_comsys_config.guests_channel,
                         mod_comsys_config.guests_calias, NULL);
    }
    else if (player != 1)
    { /* avoid problems with minimal db */
        if (*mod_comsys_config.public_channel)
            join_channel(player, mod_comsys_config.public_channel,
                         mod_comsys_config.public_calias, NULL);
    }
}

/** @brief An object is destroyed: remove it from the channels, and from the authors of the messages */
void mod_comsys_destroy_obj(dbref player __attribute__((unused)), dbref obj)
{
    channel_clr(obj);
    forget_sender(obj);
}

/** @brief A player is destroyed: give their channels to who destroys them */
void mod_comsys_destroy_player(dbref player, dbref victim)
{
    if (Good_obj(player))
        comsys_chown(victim, Owner(player));
}

/** @brief Start of the module: settings, commands, functions and operations of the API */
void mod_comsys_init(void)
{
    mod_comsys_config.history_limit = 200;

    mod_comsys_config.public_channel = XSTRDUP("Public", "mod_comsys_init.mod_comsys_config.public_channel");
    if (!mod_comsys_config.public_channel)
        mod_comsys_config.public_channel = (char *)"Public";

    mod_comsys_config.guests_channel = XSTRDUP("Guests", "mod_comsys_init.mod_comsys_config.guests_channel");
    if (!mod_comsys_config.guests_channel)
        mod_comsys_config.guests_channel = (char *)"Guests";

    mod_comsys_config.public_calias = XSTRDUP("pub", "mod_comsys_init.mod_comsys_config.public_calias");
    if (!mod_comsys_config.public_calias)
        mod_comsys_config.public_calias = (char *)"pub";

    mod_comsys_config.guests_calias = XSTRDUP("g", "mod_comsys_init.mod_comsys_config.guests_calias");
    if (!mod_comsys_config.guests_calias)
        mod_comsys_config.guests_calias = (char *)"g";

    use_server_version(&mod_comsys_version, "Communication system for TinyMUSH");
    register_hashtables(mod_comsys_hashtable, mod_comsys_nhashtable);
    register_powers("comsys", mod_comsys_powers);
    register_commands(mod_comsys_cmdtable);
    register_functions(mod_comsys_functable);
}

/**
 * @file bbs.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Module for a bulletin board: groups of messages that the players read, write and subscribe to
 * @ingroup modules
 * @version 4.0
 *
 * The commands are those of Myrddin's BBS, a bulletin board in softcode. This is another program, that only shares
 * its commands.
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#include "module.h"

#include "net_api_requests.h"

#include <ctype.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

MODULE_FUNCTIONS(bbs);

#define BBS_MAX_DAYS 36500  /*!< Longest timeout of a message */
#define BBS_MAX_GROUPS 1000 /*!< Groups that can exist */
#define BBS_NAME_SIZE 40    /*!< Bytes of the name of a group, and of the one of an anonymous author */
#define BBS_TITLE_SIZE 120  /*!< Bytes of the title of a message */
#define BBS_DAY 86400
#define BBS_SIG_CLEAR 1 /*!< \@bbsig/clear */
#define BBS_FILE_END "*** END OF DUMP ***"

MODVER mod_bbs_version;

static struct
{
    int connect_scan; /*!< Tell a player who connects how many messages they did not read */
    int max_messages; /*!< In a group */
} mod_bbs_config;

CONF mod_bbs_conftable[] = {
    {(char *)"bbs_connect_scan", cf_bool, CA_GOD, CA_PUBLIC, &mod_bbs_config.connect_scan, (long)"Unread messages of the bulletin board are announced at the connection"},
    {(char *)"bbs_max_messages", cf_int, CA_GOD, CA_PUBLIC, &mod_bbs_config.max_messages, 100000},
    {NULL, NULL, 0, 0, NULL, 0}};

static MODULE_POWER mod_bbs_powers[] = {{"bbs_admin", CA_WIZARD, CA_PUBLIC, 0}, {NULL, 0, 0, 0}};

#define Bbs_Admin(p) (Wizard(p) || Has_module_power(p, mod_bbs_powers[0]))

/** @brief Who can read or write a group: a flag, or a lock. Everybody if there is none */
typedef struct
{
    char *flag;
    BOOLEXP *key;
} BBS_LOCK;

typedef struct
{
    unsigned int id; /*!< Never used again in its group. The players see a position instead */
    dbref author;    /*!< NOTHING if the player does not exist any more */
    char *name;      /*!< Name of the author when it was posted */
    char *alias;     /*!< Name that the players see instead, in an anonymous group. NULL if there is none */
    char *title;
    char *text;
    time_t posted;
    int days; /*!< Days before the message goes away, 0 for never */
} BBS_MESSAGE;

typedef struct
{
    unsigned int first;
    unsigned int last;
} BBS_RANGE;

/** @brief What a group knows of a player. Without it, the player is in the group and read nothing */
typedef struct bbs_member
{
    dbref player;
    bool left;         /*!< They do not follow this group */
    bool quiet;        /*!< They are not told of new messages */
    BBS_RANGE *ranges; /*!< Messages that they read, or that do not exist any more, in order */
    int count;
    int size;
    struct bbs_member *next;
} BBS_MEMBER;

typedef struct bbs_group
{
    int number;
    char *name;
    dbref owner;     /*!< Who made it: the locks are evaluated for them */
    char *anonymous; /*!< Name of all the authors, or NULL */
    int days;        /*!< Timeout of a new message */
    BBS_LOCK read;
    BBS_LOCK write;
    unsigned int next_id;
    BBS_MESSAGE **messages;
    int count;
    int size;
    BBS_MEMBER *members;
    struct bbs_group *next; /*!< By number */
} BBS_GROUP;

/** @brief Message that a player writes with several commands */
typedef struct bbs_draft
{
    dbref player;
    int group;
    char *title;
    char *text;
    struct bbs_draft *next;
} BBS_DRAFT;

/** @brief Softcode of a player, whose result is added to their messages */
typedef struct bbs_signature
{
    dbref player;
    char *text;
    struct bbs_signature *next;
} BBS_SIGNATURE;

static BBS_GROUP *groups = NULL;
static BBS_DRAFT *drafts = NULL;
static BBS_SIGNATURE *signatures = NULL;
static int default_days = 0;
static int auto_timeout = 1;
static bool command_running = false; /*!< See UNTIL_THE_END */

/** @brief Remove a permission: everybody has it then */
static void free_lock(BBS_LOCK *lock)
{
    XFREE_LATER(lock->flag);
    boolexp_free_later(lock->key);
    lock->flag = NULL;
    lock->key = NULL;
}

/** @brief Free a message, once no command uses it */
static void free_message(BBS_MESSAGE *message)
{
    XFREE_LATER(message->name);
    XFREE_LATER(message->alias);
    XFREE_LATER(message->title);
    XFREE_LATER(message->text);
    XFREE_LATER(message);
}

/** @brief Free what the group knows of a player */
static void free_member(BBS_MEMBER *member)
{
    XFREE_LATER(member->ranges);
    XFREE_LATER(member);
}

/** @brief Free a group, its messages and its members */
static void free_group(BBS_GROUP *group)
{
    for (int i = 0; i < group->count; i++)
    {
        free_message(group->messages[i]);
    }

    for (BBS_MEMBER *member = group->members, *next; member; member = next)
    {
        next = member->next;
        free_member(member);
    }

    free_lock(&group->read);
    free_lock(&group->write);
    XFREE_LATER(group->messages);
    XFREE_LATER(group->name);
    XFREE_LATER(group->anonymous);
    XFREE_LATER(group);
}

/** @brief Free a message being written */
static void free_draft(BBS_DRAFT *draft)
{
    XFREE_LATER(draft->title);
    XFREE_LATER(draft->text);
    XFREE_LATER(draft);
}

/**
 * @brief Find the message that a player is writing
 *
 * @return The message, or NULL
 */
static BBS_DRAFT *find_draft(dbref player)
{
    BBS_DRAFT *draft = drafts;

    while (draft && draft->player != player)
    {
        draft = draft->next;
    }

    return draft;
}

/** @brief Forget a message being written */
static void remove_draft(BBS_DRAFT *draft)
{
    for (BBS_DRAFT **link = &drafts; *link; link = &(*link)->next)
    {
        if (*link == draft)
        {
            *link = draft->next;
            free_draft(draft);
            return;
        }
    }
}

/**
 * @brief Find the signature of a player
 *
 * @return The signature, or NULL
 */
static BBS_SIGNATURE *find_signature(dbref player)
{
    BBS_SIGNATURE *signature = signatures;

    while (signature && signature->player != player)
    {
        signature = signature->next;
    }

    return signature;
}

/** @brief New signature of a player, without a text. The last of the list, so that the order in the file does not change */
static BBS_SIGNATURE *add_signature(dbref player)
{
    BBS_SIGNATURE *signature = (BBS_SIGNATURE *)XCALLOC(1, sizeof(BBS_SIGNATURE), "signature"), **link = &signatures;

    while (*link)
    {
        link = &(*link)->next;
    }

    signature->player = player;
    *link = signature;
    return signature;
}

/** @brief Forget a signature */
static void remove_signature(BBS_SIGNATURE *signature)
{
    for (BBS_SIGNATURE **link = &signatures; *link; link = &(*link)->next)
    {
        if (*link == signature)
        {
            *link = signature->next;
            XFREE_LATER(signature->text);
            XFREE_LATER(signature);
            return;
        }
    }
}

/**
 * @brief Find a group by its number
 *
 * @return The group, or NULL
 */
static BBS_GROUP *group_by_number(long number)
{
    BBS_GROUP *group = groups;

    while (group && group->number != number)
    {
        group = group->next;
    }

    return group;
}

/** @brief Add a group to the list, in the order of the numbers */
static void add_group(BBS_GROUP *group)
{
    BBS_GROUP **link = &groups;

    while (*link && (*link)->number < group->number)
    {
        link = &(*link)->next;
    }

    group->next = *link;
    *link = group;
}

/**
 * @brief Add a message at the end of a group
 *
 * @param group   Group
 * @param message Message
 */
static void add_message(BBS_GROUP *group, BBS_MESSAGE *message)
{
    if (group->count == group->size)
    {
        group->size += 50;
        group->messages = (BBS_MESSAGE **)XREALLOC(group->messages, group->size * sizeof(BBS_MESSAGE *), "group->messages");
    }

    group->messages[group->count++] = message;
}

/**
 * @brief Position of a message, from 0, or -1
 *
 * @param group Group
 * @param id    Number of the message, which never changes
 */
static int message_position(const BBS_GROUP *group, unsigned int id)
{
    int low = 0, high = group->count - 1;

    while (low <= high)
    {
        int middle = low + (high - low) / 2;

        if (group->messages[middle]->id == id)
        {
            return middle;
        }

        if (group->messages[middle]->id < id)
        {
            low = middle + 1;
        }
        else
        {
            high = middle - 1;
        }
    }

    return -1;
}

/**
 * @brief Find what a group knows of a player: the messages that they read, and if they left it
 *
 * @param group  Group
 * @param player Player
 * @return What it knows, or NULL
 */
static BBS_MEMBER *find_member(const BBS_GROUP *group, dbref player)
{
    BBS_MEMBER *member = group->members;

    while (member && member->player != player)
    {
        member = member->next;
    }

    return member;
}

/**
 * @brief Position of the first range that ends at this message or after it
 *
 * @param member Reader
 * @param id     Number of the message, which never changes
 */
static int range_position(const BBS_MEMBER *member, unsigned int id)
{
    int low = 0, high = member->count;

    while (low < high)
    {
        int middle = low + (high - low) / 2;

        if (member->ranges[middle].last < id)
        {
            low = middle + 1;
        }
        else
        {
            high = middle;
        }
    }

    return low;
}

/**
 * @brief Did this member read a message?
 *
 * @param member What the group knows of the player, or NULL
 * @param id     Number of the message in the file: it never changes
 */
static bool has_read(const BBS_MEMBER *member, unsigned int id)
{
    if (!member)
    {
        return false;
    }

    int i = range_position(member, id);

    return i < member->count && member->ranges[i].first <= id;
}

/**
 * @brief Add a range to the messages that a member read
 *
 * @param member Member
 * @param i      Place of the range in the list
 * @param first  First message
 * @param last   Last message
 */
static void insert_range(BBS_MEMBER *member, int i, unsigned int first, unsigned int last)
{
    if (member->count == member->size)
    {
        member->size += 8;
        member->ranges = (BBS_RANGE *)XREALLOC(member->ranges, member->size * sizeof(BBS_RANGE), "member->ranges");
    }

    for (int j = member->count; j > i; j--)
    {
        member->ranges[j] = member->ranges[j - 1];
    }

    member->ranges[i] = (BBS_RANGE){first, last};
    member->count++;
}

/**
 * @brief A message is read, or gone: the ranges that touch become one
 *
 * @param member Reader
 * @param id     Number of the message, which never changes
 */
static void mark_read(BBS_MEMBER *member, unsigned int id)
{
    int i = range_position(member, id);

    if (i < member->count && member->ranges[i].first <= id)
    {
        return;
    }

    bool before = i > 0 && member->ranges[i - 1].last + 1 == id;
    bool after = i < member->count && member->ranges[i].first == id + 1;

    if (before && after)
    {
        member->ranges[i - 1].last = member->ranges[i].last;

        for (int j = i + 1; j < member->count; j++)
        {
            member->ranges[j - 1] = member->ranges[j];
        }

        member->count--;
    }
    else if (before)
    {
        member->ranges[i - 1].last = id;
    }
    else if (after)
    {
        member->ranges[i].first = id;
    }
    else
    {
        insert_range(member, i, id, id);
    }
}

/** @brief Find what a group knows of a player, or start it: the messages that are gone count as read */
static BBS_MEMBER *get_member(BBS_GROUP *group, dbref player)
{
    BBS_MEMBER *member = find_member(group, player);
    unsigned int next = 1;

    if (member)
    {
        return member;
    }

    member = (BBS_MEMBER *)XCALLOC(1, sizeof(BBS_MEMBER), "member");
    member->player = player;

    for (int i = 0; i < group->count; i++)
    {
        unsigned int id = group->messages[i]->id;

        if (id > next)
        {
            insert_range(member, member->count, next, id - 1);
        }

        next = id + 1;
    }

    if (group->next_id > next)
    {
        insert_range(member, member->count, next, group->next_id - 1);
    }

    member->next = group->members;
    group->members = member;
    return member;
}

/** @brief Count the messages of a group that a player did not read */
static int count_unread(const BBS_GROUP *group, dbref player)
{
    const BBS_MEMBER *member = find_member(group, player);
    int count = 0;

    for (int i = 0; i < group->count; i++)
    {
        count += !has_read(member, group->messages[i]->id);
    }

    return count;
}

/** @brief Is the player subscribed to the group? They are, until they leave it */
static bool follows(const BBS_GROUP *group, dbref player)
{
    const BBS_MEMBER *member = find_member(group, player);

    return !member || !member->left;
}

/**
 * @brief Take a message out of its group. It still exists
 *
 * @param group    Group
 * @param position Its place, from 0
 */
static BBS_MESSAGE *take_message(BBS_GROUP *group, int position)
{
    BBS_MESSAGE *message = group->messages[position];

    for (BBS_MEMBER *member = group->members; member; member = member->next)
    {
        mark_read(member, message->id);
    }

    for (int i = position + 1; i < group->count; i++)
    {
        group->messages[i - 1] = group->messages[i];
    }

    group->count--;
    return message;
}

/** @brief Take out the messages that are too old. All at once, because there can be many */
static void remove_old_messages(void)
{
    for (BBS_GROUP *group = groups; group; group = group->next)
    {
        int kept = 0;

        for (int i = 0; i < group->count; i++)
        {
            BBS_MESSAGE *message = group->messages[i];

            if (message->days > 0 && mushstate.now >= message->posted && (mushstate.now - message->posted) / BBS_DAY >= message->days)
            {
                for (BBS_MEMBER *member = group->members; member; member = member->next)
                {
                    mark_read(member, message->id);
                }

                free_message(message);
            }
            else
            {
                group->messages[kept++] = message;
            }
        }

        group->count = kept;
    }
}

/**
 * @brief Does the player have a permission of the group?
 *
 * @param player Player
 * @param group  Group
 * @param lock   Permission to read or to write
 */
static bool passes(dbref player, const BBS_GROUP *group, const BBS_LOCK *lock)
{
    dbref thing = Good_obj(group->owner) ? group->owner : GOD;

    if (Bbs_Admin(player))
    {
        return true;
    }

    if (lock->flag)
    {
        return has_flag(GOD, player, lock->flag);
    }

    return !lock->key || boolexp_eval(player, thing, thing, lock->key);
}

/** @brief Can the player read the group? */
static bool can_read(dbref player, const BBS_GROUP *group)
{
    return passes(player, group, &group->read);
}

/** @brief Who cannot read a group cannot write there: it does not exist for them */
static bool can_write(dbref player, const BBS_GROUP *group)
{
    return !Guest(player) && can_read(player, group) && passes(player, group, &group->write);
}

/**
 * @brief Read a whole number. Returns -1 if the text is something else
 *
 * @param text Text
 * @param max  Largest number accepted
 */
static long read_number(const char *text, long max)
{
    long value = 0;

    if (!*text)
    {
        return -1;
    }

    for (; *text; text++)
    {
        if (!isdigit((unsigned char)*text))
        {
            return -1;
        }

        value = value * 10 + (*text - '0');

        if (value > max)
        {
            return -1;
        }
    }

    return value;
}

/** @brief Remove the spaces around a text, in place */
static char *trimmed(char *text)
{
    while (isspace((unsigned char)*text))
    {
        text++;
    }

    for (size_t len = strlen(text); len > 0 && isspace((unsigned char)text[len - 1]); len--)
    {
        text[len - 1] = '\0';
    }

    return text;
}

/**
 * @brief Cut a text in two at a character. The second part is NULL if there is none
 *
 * @param text      Text
 * @param separator Character
 */
static char *cut_at(char *text, char separator)
{
    char *found = strchr(text, separator);

    if (found)
    {
        *found++ = '\0';
    }

    return found;
}

/** @brief A command starts: false if another one is in progress */
static bool begin_command(dbref player)
{
    if (command_running)
    {
        raw_notify(player, "BBS: Another command is in progress."); /* notify() could evaluate the same lock again */
        return false;
    }

    command_running = true;
    return true;
}

/**
 * @brief A command ends: another one can run
 *
 * @param started Did this command really start?
 */
static void end_command(const bool *started)
{
    if (*started)
    {
        command_running = false;
    }
}

/**
 * @brief First words of the variable that keeps the result of begin_command(): end_command() runs when the function ends
 *
 * A command evaluates softcode: the locks of the groups, and those of the players who receive a text.
 * This softcode can use force(), but not to change the board under the command that evaluates it.
 */
#define UNTIL_THE_END __attribute__((cleanup(end_command))) const bool

#define BUSY_MESSAGE "Another command of the bulletin board is in progress." /*!< Answer of an operation that cannot start */

/** @brief Only the players use the board: an object has no messages of its own */
static bool is_reader(dbref player)
{
    if (!isPlayer(player))
    {
        notify_quiet(player, "BBS: Only players can use the bulletin board.");
        return false;
    }

    return true;
}

/** @brief Is this a player who manages the board? If not, tell them */
static bool is_admin(dbref player)
{
    if (!is_reader(player))
    {
        return false;
    }

    if (!Bbs_Admin(player))
    {
        notify_quiet(player, NOPERM_MESSAGE);
        return false;
    }

    return true;
}

/**
 * @brief Find a group by its number, its name or the start of its name
 *
 * A group that the player cannot read does not exist for them.
 *
 * @param several Set to true if the name is the start of several names
 * @param player Who reads
 * @param name   Name, its start, or a number
 */
static BBS_GROUP *search_group(dbref player, char *name, bool *several)
{
    BBS_GROUP *found = NULL;
    long number = 0;

    *several = false;
    name = trimmed(name);
    number = read_number(name, INT_MAX);

    for (BBS_GROUP *group = groups; group && *name; group = group->next)
    {
        bool same = number >= 0 ? group->number == number : !utf8_strcasecmp(group->name, name);

        if ((!same && (number >= 0 || !string_prefix(group->name, name))) || !can_read(player, group))
        {
            continue;
        }

        if (same)
        {
            return group;
        }

        *several = found != NULL;
        found = found ? found : group;

        if (*several)
        {
            /* An exact name can still come */
            for (group = group->next; group; group = group->next)
            {
                if (!utf8_strcasecmp(group->name, name) && can_read(player, group))
                {
                    *several = false;
                    return group;
                }
            }

            return NULL;
        }
    }

    return found;
}

/** @brief search_group(), for a command: tells the player if there is none */
static BBS_GROUP *find_group(dbref player, char *name)
{
    bool several = false;
    BBS_GROUP *group = search_group(player, name, &several);

    if (several)
    {
        notify_quiet(player, "BBS: Several groups start with this name.");
    }
    else if (!group)
    {
        notify_quiet(player, *trimmed(name) ? "BBS: There is no such group. See @bblist." : "BBS: Which group? See @bblist.");
    }

    return group;
}

/**
 * @brief Read a list of messages: 3, 1-5, u for those not read, or several of them
 *
 * The positions change when a message goes away: the identifiers do not.
 *
 * @param count Number of messages
 * @param player Who reads
 * @param group  Group
 * @param list   Numbers and ranges
 * @return Identifiers, in the order of the group, for XFREE(). NULL if there is an error, which the player knows
 */
static unsigned int *read_list(dbref player, const BBS_GROUP *group, char *list, int *count)
{
    bool *wanted = (bool *)XCALLOC(group->count + 1, sizeof(bool), "wanted"), good = true, any = false;
    unsigned int *ids = NULL;
    char *rest = NULL;

    for (char *word = strtok_r(list, " ,", &rest); word && good; word = strtok_r(NULL, " ,", &rest))
    {
        any = true;

        if (!strcasecmp(word, "u"))
        {
            const BBS_MEMBER *member = find_member(group, player);

            for (int i = 0; i < group->count; i++)
            {
                wanted[i] |= !has_read(member, group->messages[i]->id);
            }

            continue;
        }

        char *end = cut_at(word, '-');
        long first = read_number(word, INT_MAX), last = end ? read_number(end, INT_MAX) : first;

        if (first < 1 || last < first)
        {
            notify_quiet(player, "BBS: A list of messages is made of numbers and ranges, such as 1 3 5-8.");
            good = false;
        }
        else if (last > group->count)
        {
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "BBS: There is no message %d/%ld.", group->number, first > group->count ? first : last);
            good = false;
        }

        for (long i = first; good && i <= last; i++)
        {
            wanted[i - 1] = true;
        }
    }

    if (good && !any)
    {
        notify_quiet(player, "BBS: Which message?");
        good = false;
    }

    if (good)
    {
        ids = (unsigned int *)XCALLOC(group->count + 1, sizeof(unsigned int), "ids");
        *count = 0;

        for (int i = 0; i < group->count; i++)
        {
            if (wanted[i])
            {
                ids[(*count)++] = group->messages[i]->id;
            }
        }
    }

    XFREE(wanted);
    return ids;
}

/** @brief Read a timeout. Tells the player and returns -1 if it is not a number of days */
static int read_days(dbref player, char *text)
{
    long days = read_number(trimmed(text), BBS_MAX_DAYS);

    if (days < 0)
    {
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "BBS: A timeout is a number of days from 0 (never) to %d.", BBS_MAX_DAYS);
    }

    return (int)days;
}

/**
 * @brief Text of one line, without colors, for a title or a name. For XFREE()
 *
 * @param text Text
 * @param max  Largest number of characters
 */
static char *one_line(const char *text, size_t max)
{
    char *plain = ansi_strip_ansi(text), *line = NULL;

    for (char *p = plain; *p; p++)
    {
        if (iscntrl((unsigned char)*p))
        {
            *p = ' ';
        }
    }

    line = XSTRDUP(trimmed(plain), "line");
    XFREE(plain);

    if (strlen(line) > max)
    {
        line[utf8_cut(line, max)] = '\0';
    }

    return line;
}

/** @brief Name that a player sees as the author of a message, for XFREE() */
static char *author_name(dbref player, const BBS_MESSAGE *message)
{
    const char *name = isPlayer(message->author) ? Name(message->author) : message->name;

    if (!message->alias)
    {
        return XSTRDUP(name, "name");
    }

    return Bbs_Admin(player) ? XASPRINTF("name", "%s (%s)", message->alias, name) : XSTRDUP(message->alias, "name");
}

/** @brief Can the player change this message: is it theirs, or do they manage the board? */
static bool owns_message(dbref player, const BBS_MESSAGE *message)
{
    return message->author == player || Bbs_Admin(player);
}

/**
 * @brief Write the date of a message
 *
 * @param when Date
 * @param text Result
 * @param size Size of the result
 */
static void message_date(time_t when, char *text, size_t size)
{
    struct tm parts;

    localtime_r(&when, &parts);
    strftime(text, size, "%a %b %d %Y", &parts);
}

/**
 * @brief Show a horizontal line
 *
 * @param player    Who looks
 * @param character Character to repeat
 */
static void show_rule(dbref player, char character)
{
    char line[79];

    memset(line, character, sizeof(line) - 1);
    line[sizeof(line) - 1] = '\0';
    notify_quiet(player, line);
}

/* ---------------------------------------------------------------------------
 * Reading
 */

/** @brief Tell the clients of a player that the messages of a group changed for them */
static void board_changed(dbref player, const BBS_GROUP *group)
{
    char data[64];

    XSNPRINTF(data, sizeof(data), "Board.Changed {\"group\":%d}", group->number);
    send_client_data(player, data);
}

/** @brief Mark all the messages of a group as read by a player */
static void mark_all_read(BBS_GROUP *group, dbref player)
{
    BBS_MEMBER *member = get_member(group, player);

    for (int i = 0; i < group->count; i++)
    {
        mark_read(member, group->messages[i]->id);
    }

    board_changed(player, group);
}

/** @brief Show the groups that the player follows, with the number of messages */
static void show_groups(dbref player)
{
    bool any = false;

    for (const BBS_GROUP *group = groups; group; group = group->next)
    {
        if (!can_read(player, group) || !follows(group, player))
        {
            continue;
        }

        if (!any)
        {
            show_rule(player, '=');
            notify_quiet(player, "  #    Group                               Last message      Messages  Unread");
            show_rule(player, '-');
            any = true;
        }

        char date[32] = "none";

        if (group->count > 0)
        {
            message_date(group->messages[group->count - 1]->posted, date, sizeof(date));
        }

        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "%4d %c %-*.*s %-17s %8d  %6d", group->number, can_write(player, group) ? ' ' : '-', CUT_FIELD(group->name, 35), date, group->count, count_unread(group, player));
    }

    if (!any)
    {
        notify_quiet(player, "BBS: You are in no group. See @bblist.");
        return;
    }

    show_rule(player, '-');
    notify_quiet(player, "  '-' marks the groups where you cannot write.");
    show_rule(player, '=');
}

/**
 * @brief Show the titles of a group: all, or those of one author
 *
 * @param player Who does it
 * @param group  Group
 * @param author Name of the author, or NULL for all
 */
static void show_titles(dbref player, const BBS_GROUP *group, const char *author)
{
    const BBS_MEMBER *member = find_member(group, player);
    char *title = XASPRINTF("title", "  %s%s%s", group->name, author ? ": messages of " : "", author ? author : "");
    int shown = 0;

    show_rule(player, '=');
    notify_quiet(player, title);
    show_rule(player, '-');
    XFREE(title);

    for (int i = 0; i < group->count; i++)
    {
        const BBS_MESSAGE *message = group->messages[i];
        char *name = author_name(player, message), date[32], number[32];
        /* The real name of an anonymous author is only for those who see it, and for the author */
        bool known = !message->alias || Bbs_Admin(player) || message->author == player;

        if (!author || string_prefix(message->alias ? message->alias : name, author) || (known && string_prefix(isPlayer(message->author) ? Name(message->author) : message->name, author)))
        {
            message_date(message->posted, date, sizeof(date));
            XSNPRINTF(number, sizeof(number), "%d/%d", group->number, i + 1);
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "%8s %c %-*.*s %-15s  %-*.*s", number, has_read(member, message->id) ? ' ' : 'U', CUT_FIELD(message->title, 33), date, CUT_FIELD(name, 16));
            shown++;
        }

        XFREE(name);
    }

    if (!shown)
    {
        notify_quiet(player, "  No message.");
    }

    show_rule(player, '=');
}

/**
 * @brief Show a message
 *
 * @param player   Who reads
 * @param group    Group
 * @param position Place of the message in the group, from 0
 */
static void show_message(dbref player, const BBS_GROUP *group, int position)
{
    const BBS_MESSAGE *message = group->messages[position];
    char *name = author_name(player, message), date[32], left[48] = "";

    if (message->days > 0)
    {
        XSNPRINTF(left, sizeof(left), "  Timeout: %d day%s", message->days, message->days == 1 ? "" : "s");
    }

    message_date(message->posted, date, sizeof(date));
    show_rule(player, '=');
    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "Message: %d/%d (%s)", group->number, position + 1, group->name);
    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "Title:   %s", message->title);
    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "Author:  %s", name);
    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "Posted:  %s%s", date, left);
    show_rule(player, '-');
    notify_quiet(player, message->text);
    show_rule(player, '=');
    XFREE(name);
}

/**
 * @brief The command \@bbread: show the groups, the messages of one, or some messages
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    Not used
 * @param arg    `<group>/<messages>`, `<group>` or nothing
 */
static void do_bbread(dbref player, dbref cause __attribute__((unused)), int key __attribute__((unused)), char *arg)
{
    UNTIL_THE_END started = begin_command(player);

    if (!started)
    {
        return;
    }

    char *list = NULL;
    BBS_GROUP *group = NULL;
    unsigned int *ids = NULL;
    int count = 0;

    if (!is_reader(player))
    {
        return;
    }

    if (!*trimmed(arg))
    {
        show_groups(player);
        return;
    }

    list = cut_at(arg, '/');

    if ((group = find_group(player, arg)) == NULL)
    {
        return;
    }

    if (!follows(group, player))
    {
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "BBS: You left this group. @bbjoin %d brings you back.", group->number);
        return;
    }

    if (!list)
    {
        show_titles(player, group, NULL);
        return;
    }

    if ((ids = read_list(player, group, list, &count)) == NULL)
    {
        return;
    }

    if (count == 0)
    {
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "BBS: You read all the messages of %s.", group->name);
    }

    for (int i = 0; i < count; i++)
    {
        show_message(player, group, message_position(group, ids[i]));
        mark_read(get_member(group, player), ids[i]);
    }

    if (count > 0)
    {
        board_changed(player, group);
    }

    XFREE(ids);
}

/**
 * @brief The command \@bbcatchup: mark all the messages of some groups as read
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    Not used
 * @param arg    Groups, or `all`
 */
static void do_bbcatchup(dbref player, dbref cause __attribute__((unused)), int key __attribute__((unused)), char *arg)
{
    UNTIL_THE_END started = begin_command(player);

    if (!started)
    {
        return;
    }

    char *rest = NULL;
    bool all = false;

    if (!is_reader(player))
    {
        return;
    }

    arg = trimmed(arg);
    all = !strcasecmp(arg, "all");

    /* Several numbers, or one name, which can have spaces */
    bool numbers = arg[strspn(arg, "0123456789 ,")] == '\0' && *arg;

    for (char *word = all ? arg : numbers ? strtok_r(arg, " ,", &rest) : arg; word; word = numbers ? strtok_r(NULL, " ,", &rest) : NULL)
    {
        BBS_GROUP *group = all ? groups : find_group(player, word);

        for (; group; group = all ? group->next : NULL)
        {
            if (all && (!can_read(player, group) || !follows(group, player)))
            {
                continue;
            }

            mark_all_read(group, player);

            if (!all)
            {
                notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "BBS: All the messages of %s are marked as read.", group->name);
            }
        }
    }

    if (all)
    {
        notify_quiet(player, "BBS: All the messages are marked as read.");
    }
}

/** @brief The command \@bbscan: show where there are messages to read */
static void do_bbscan(dbref player, dbref cause __attribute__((unused)), int key __attribute__((unused)))
{
    UNTIL_THE_END started = begin_command(player);

    if (!started)
    {
        return;
    }

    bool any = false;

    if (!is_reader(player))
    {
        return;
    }

    for (const BBS_GROUP *group = groups; group; group = group->next)
    {
        int unread = (can_read(player, group) && follows(group, player)) ? count_unread(group, player) : 0;

        if (unread == 0)
        {
            continue;
        }

        if (!any)
        {
            notify_quiet(player, "BBS: Unread messages:");
            any = true;
        }

        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "%6d in %d, %s", unread, group->number, group->name);
    }

    if (!any)
    {
        notify_quiet(player, "BBS: No unread message.");
    }
}

/** @brief The command \@bblist: show the groups, even those that the player left */
static void do_bblist(dbref player, dbref cause __attribute__((unused)), int key __attribute__((unused)))
{
    UNTIL_THE_END started = begin_command(player);

    if (!started)
    {
        return;
    }

    if (!is_reader(player))
    {
        return;
    }

    show_rule(player, '=');
    notify_quiet(player, "  #  Group                                    Joined  Notify  Timeout");
    show_rule(player, '-');

    for (const BBS_GROUP *group = groups; group; group = group->next)
    {
        const BBS_MEMBER *member = find_member(group, player);
        char days[32] = "none";

        if (!can_read(player, group))
        {
            continue;
        }

        if (group->days > 0)
        {
            XSNPRINTF(days, sizeof(days), "%d day%s", group->days, group->days == 1 ? "" : "s");
        }

        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "%4d %-*.*s %-6s  %-6s  %s", group->number, CUT_FIELD(group->name, 40), (member && member->left) ? "no" : "yes", (member && (member->quiet || member->left)) ? "no" : "yes", days);
    }

    show_rule(player, '=');
}

/**
 * @brief The command \@bbsearch: show the messages of an author
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    Not used
 * @param arg    `<group>/<author>`
 */
static void do_bbsearch(dbref player, dbref cause __attribute__((unused)), int key __attribute__((unused)), char *arg)
{
    UNTIL_THE_END started = begin_command(player);

    if (!started)
    {
        return;
    }

    char *author = cut_at(arg, '/');
    BBS_GROUP *group = NULL;

    if (!is_reader(player))
    {
        return;
    }

    if (!author || !*trimmed(author))
    {
        notify_quiet(player, "Usage: @bbsearch <group>/<name>");
        return;
    }

    if ((group = find_group(player, arg)) != NULL)
    {
        show_titles(player, group, trimmed(author));
    }
}

/**
 * @brief Leave a group, or join it again
 *
 * @param player Player
 * @param arg    Group
 * @param left   true to leave it
 */
static void set_left(dbref player, char *arg, bool left)
{
    BBS_GROUP *group = is_reader(player) ? find_group(player, arg) : NULL;

    if (!group)
    {
        return;
    }

    if (follows(group, player) != left)
    {
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, left ? "BBS: You already left %s." : "BBS: You are already in %s.", group->name);
        return;
    }

    get_member(group, player)->left = left;
    board_changed(player, group);
    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, left ? "BBS: You left %s." : "BBS: You joined %s.", group->name);
}

/** @brief The command \@bbleave */
static void do_bbleave(dbref player, dbref cause __attribute__((unused)), int key __attribute__((unused)), char *arg)
{
    UNTIL_THE_END started = begin_command(player);

    if (!started)
    {
        return;
    }

    set_left(player, arg, true);
}

/** @brief The command \@bbjoin */
static void do_bbjoin(dbref player, dbref cause __attribute__((unused)), int key __attribute__((unused)), char *arg)
{
    UNTIL_THE_END started = begin_command(player);

    if (!started)
    {
        return;
    }

    set_left(player, arg, false);
}

/**
 * @brief The command \@bbnotify: hear of the new messages of a group, or not
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    Not used
 * @param arg    Group
 * @param value  `on` or `off`
 */
static void do_bbnotify(dbref player, dbref cause __attribute__((unused)), int key __attribute__((unused)), char *arg, char *value)
{
    UNTIL_THE_END started = begin_command(player);

    if (!started)
    {
        return;
    }

    BBS_GROUP *group = NULL;
    bool on = false;

    if (!is_reader(player))
    {
        return;
    }

    value = trimmed(value);
    on = !strcasecmp(value, "on");

    if (!on && strcasecmp(value, "off"))
    {
        notify_quiet(player, "Usage: @bbnotify <group>=<on|off>");
        return;
    }

    if ((group = find_group(player, arg)) != NULL)
    {
        get_member(group, player)->quiet = !on;
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "BBS: You are %s of new messages in %s.", on ? "told" : "not told any more", group->name);
    }
}

/* ---------------------------------------------------------------------------
 * Writing
 */

/** @brief Tell everybody about the last message of a group, but not its author */
static void announce_message(const BBS_GROUP *group, dbref author)
{
    const BBS_MESSAGE *message = group->messages[group->count - 1];

    for (DESC *d = descriptor_list; d; d = d->next)
    {
        dbref player = d->player;
        const BBS_MEMBER *member = NULL;
        bool told = !(d->flags & DS_CONNECTED) || player == author;

        /* A player can have several connections: notify_check() writes on all of them */
        for (const DESC *before = descriptor_list; before != d && !told; before = before->next)
        {
            told = (before->flags & DS_CONNECTED) && before->player == player;
        }

        if (told || ((member = find_member(group, player)) != NULL && member->left) || !can_read(player, group))
        {
            continue;
        }

        board_changed(player, group);

        if (member && member->quiet)
        {
            continue;
        }

        char *name = author_name(player, message);

        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "BBS: New message %d/%d in %s, by %s: %s", group->number, group->count, group->name, name, message->title);
        XFREE(name);
    }
}

/** @brief Is there no room for another message in the group? */
static bool is_full(const BBS_GROUP *group)
{
    return group->count >= mod_bbs_config.max_messages || group->next_id == UINT_MAX;
}

/** @brief Can this player add a message to this group now? Tells why not */
static bool can_post(dbref player, const BBS_GROUP *group)
{
    if (!can_write(player, group))
    {
        notify_quiet(player, "BBS: You cannot write in this group.");
        return false;
    }

    if (is_full(group))
    {
        notify_quiet(player, "BBS: This group is full.");
        return false;
    }

    return true;
}

/**
 * @brief What the softcode of a signature gives, for XFREE()
 *
 * It is evaluated for its author, but it only makes a text: the functions with side effects are refused, and it has its
 * own registers.
 */
static char *evaluate_signature(dbref player, const char *signature)
{
    char *text = XSTRDUP(signature, "text"), *rest = text, *result = XMALLOC(LBUF_SIZE, "result"), *end = result;
    GDATA *registers = mushstate.rdata;
    const int limits = mushstate.f_limitmask;

    mushstate.rdata = NULL;
    mushstate.f_limitmask |= FN_DBFX | FN_QFX | FN_OUTFX | FN_VARFX | FN_STACKFX;
    eval_expression_string(result, &end, player, player, player, EV_STRIP | EV_FCHECK | EV_EVAL, &rest, NULL, 0);
    *end = '\0';
    mushstate.f_limitmask = limits;
    free_gdata(mushstate.rdata);
    mushstate.rdata = registers;
    remove_link_codes(result);
    XFREE(text);
    return result;
}

/**
 * @brief The command \@bbsig: text added after the messages of the player
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    BBS_SIG_CLEAR to remove it, or 0
 * @param text   Signature, or nothing to see it
 */
static void do_bbsig(dbref player, dbref cause __attribute__((unused)), int key, char *text)
{
    UNTIL_THE_END started = begin_command(player);

    if (!started)
    {
        return;
    }

    BBS_SIGNATURE *signature = NULL;
    char *result = NULL;

    if (!is_reader(player))
    {
        return;
    }

    signature = find_signature(player);

    if (key & BBS_SIG_CLEAR)
    {
        remove_signature(signature);
        notify_quiet(player, signature ? "BBS: Your signature is gone." : "BBS: You have no signature.");
        return;
    }

    if (*text)
    {
        if (!signature)
        {
            signature = add_signature(player);
        }

        XFREE(signature->text);
        signature->text = XSTRDUP(text, "signature->text");
    }
    else if (!signature)
    {
        notify_quiet(player, "BBS: You have no signature. Write one with @bbsig <text>.");
        return;
    }

    result = evaluate_signature(player, signature->text);
    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, *text ? "BBS: Signature saved: %s" : "BBS: Your signature: %s", signature->text);
    notify_quiet(player, "BBS: Under your messages, it gives:");
    notify_quiet(player, *result ? result : "(nothing)");
    XFREE(result);
}

/**
 * @brief Post a message: it is new for everybody but its author
 *
 * @param player Who does it
 * @param group  Group
 * @param title  Title
 * @param text   Text
 */
static void post_message(dbref player, BBS_GROUP *group, const char *title, const char *text)
{
    BBS_MESSAGE *message = (BBS_MESSAGE *)XCALLOC(1, sizeof(BBS_MESSAGE), "message");
    char *body = XMALLOC(LBUF_SIZE, "body"), *end = body;

    XSAFELBSTR(text, body, &end);

    const BBS_SIGNATURE *signature = group->anonymous ? NULL : find_signature(player);

    if (signature)
    {
        char *added = evaluate_signature(player, signature->text);

        if (*added)
        {
            XSAFELBSTR("\r\n", body, &end);
            XSAFELBSTR(added, body, &end);
        }

        XFREE(added);
    }

    remove_link_codes(body);
    message->id = group->next_id++;
    message->author = player;
    message->name = XSTRDUP(Name(player), "message->name");
    message->alias = group->anonymous ? XSTRDUP(group->anonymous, "message->alias") : NULL;
    message->title = XSTRDUP(title, "message->title");
    message->text = XSTRDUP(body, "message->text");
    message->posted = mushstate.now;
    message->days = group->days;
    XFREE(body);
    add_message(group, message);
    mark_read(get_member(group, player), message->id);
    board_changed(player, group);
}

/** @brief Tell the author and the others about the message that post_message() added */
static void tell_message(dbref player, const BBS_GROUP *group)
{
    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "BBS: Message %d/%d posted in %s.", group->number, group->count, group->name);
    announce_message(group, player);
}

/**
 * @brief The command \@bbpost: post a message, start one, or post the one being written
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    Not used
 * @param arg    `<group>/<title>`, or nothing to end a message
 * @param text   Text, or nothing to start a message
 */
static void do_bbpost(dbref player, dbref cause __attribute__((unused)), int key __attribute__((unused)), char *arg, char *text)
{
    UNTIL_THE_END started = begin_command(player);

    if (!started)
    {
        return;
    }

    BBS_DRAFT *draft = NULL;
    BBS_GROUP *group = NULL;
    char *title = NULL;

    if (!is_reader(player))
    {
        return;
    }

    draft = find_draft(player);

    /* The end of the message in progress */
    if (!*trimmed(arg))
    {
        if (!draft)
        {
            notify_quiet(player, "BBS: You are not writing a message. Start one with @bbpost <group>/<title>.");
        }
        else if (!*draft->text)
        {
            notify_quiet(player, "BBS: Your message is empty. Add a text with @bbwrite, or forget it with @bbtoss.");
        }
        else if ((group = group_by_number(draft->group)) != NULL && can_post(player, group))
        {
            post_message(player, group, draft->title, draft->text);
            tell_message(player, group);
            /* The softcode of a lock can destroy the player */
            if ((draft = find_draft(player)) != NULL)
            {
                remove_draft(draft);
            }
        }

        return;
    }

    if ((title = cut_at(arg, '/')) == NULL)
    {
        notify_quiet(player, "Usage: @bbpost <group>/<title>[=<text>]");
        return;
    }

    if ((group = find_group(player, arg)) == NULL || !can_post(player, group))
    {
        return;
    }

    title = one_line(title, BBS_TITLE_SIZE);

    if (!*title)
    {
        notify_quiet(player, "BBS: A message needs a title.");
    }
    else if (*text)
    {
        post_message(player, group, title, text);
        tell_message(player, group);
    }
    else if (draft)
    {
        notify_quiet(player, "BBS: You are already writing a message. Look at it with @bbproof, then use @bbpost or @bbtoss.");
    }
    else
    {
        draft = (BBS_DRAFT *)XCALLOC(1, sizeof(BBS_DRAFT), "draft");
        draft->player = player;
        draft->group = group->number;
        draft->title = XSTRDUP(title, "draft->title");
        draft->text = XSTRDUP("", "draft->text");
        draft->next = drafts;
        drafts = draft;
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "BBS: You start a message for %s. Write it with @bbwrite <text>, then use @bbpost.", group->name);
    }

    XFREE(title);
}

/** @brief Message in progress of a player. Tells them if there is none */
static BBS_DRAFT *own_draft(dbref player)
{
    BBS_DRAFT *draft = is_reader(player) ? find_draft(player) : NULL;

    if (!draft && isPlayer(player))
    {
        notify_quiet(player, "BBS: You are not writing a message. Start one with @bbpost <group>/<title>.");
    }

    return draft;
}

/** @brief The command \@bbwrite: add text to the message being written */
static void do_bbwrite(dbref player, dbref cause __attribute__((unused)), int key __attribute__((unused)), char *text)
{
    UNTIL_THE_END started = begin_command(player);

    if (!started)
    {
        return;
    }

    BBS_DRAFT *draft = own_draft(player);

    if (!draft)
    {
        return;
    }

    if (!*text)
    {
        notify_quiet(player, "Usage: @bbwrite <text>");
        return;
    }

    if (strlen(draft->text) + strlen(text) + 2 > LBUF_SIZE)
    {
        notify_quiet(player, "BBS: Your message would be too long. Nothing was added.");
        return;
    }

    char *longer = *draft->text ? XASPRINTF("draft->text", "%s %s", draft->text, text) : XSTRDUP(text, "draft->text");

    XFREE(draft->text);
    draft->text = longer;
    notify_quiet(player, "BBS: Text added.");
}

/** @brief The command \@bbproof: show the message being written */
static void do_bbproof(dbref player, dbref cause __attribute__((unused)), int key __attribute__((unused)))
{
    UNTIL_THE_END started = begin_command(player);

    if (!started)
    {
        return;
    }

    const BBS_DRAFT *draft = own_draft(player);
    const BBS_GROUP *group = draft ? group_by_number(draft->group) : NULL;

    if (!group)
    {
        return;
    }

    show_rule(player, '=');
    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "Message in progress for %d (%s)", group->number, group->name);
    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "Title:   %s", draft->title);
    show_rule(player, '-');
    notify_quiet(player, *draft->text ? draft->text : "(no text yet)");
    show_rule(player, '=');
}

/** @brief The command \@bbtoss: forget the message being written */
static void do_bbtoss(dbref player, dbref cause __attribute__((unused)), int key __attribute__((unused)))
{
    UNTIL_THE_END started = begin_command(player);

    if (!started)
    {
        return;
    }

    BBS_DRAFT *draft = own_draft(player);

    if (draft)
    {
        remove_draft(draft);
        notify_quiet(player, "BBS: Your message in progress is gone.");
    }
}

/**
 * @brief Replace a text by another one in a text. Tells the player if it is not there
 *
 * @param player Who does it
 * @param target Text, which is replaced
 * @param from   What to search
 * @param to     What to put instead
 * @param title  It is a title: one line
 */
static bool replace_text(dbref player, char **target, char *from, char *to, bool title)
{
    char *result = NULL, *line = NULL;
    bool changed = false;

    edit_string(*target, &result, from, to, player, player);
    remove_link_codes(result);

    if (title)
    {
        line = one_line(result, BBS_TITLE_SIZE);
        XFREE(result);
        result = line;
    }

    changed = strcmp(result, *target) != 0 && *result;

    if (changed)
    {
        XFREE(*target);
        *target = XSTRDUP(result, "target");
    }

    XFREE(result);
    notify_quiet(player, changed ? "BBS: Text changed." : "BBS: Nothing changed.");
    return changed;
}

/**
 * @brief The command \@bbedit: replace a text in a message, or in the one being written
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    Not used
 * @param arg    `<group>/<message>`, or nothing
 * @param change `<old>/<new>`
 */
static void do_bbedit(dbref player, dbref cause __attribute__((unused)), int key __attribute__((unused)), char *arg, char *change)
{
    UNTIL_THE_END started = begin_command(player);

    if (!started)
    {
        return;
    }

    char *to = cut_at(change, '/'), *list = NULL;
    BBS_DRAFT *draft = NULL;
    BBS_GROUP *group = NULL;

    if (!is_reader(player))
    {
        return;
    }

    arg = trimmed(arg);

    if (!*arg || !*change || !to)
    {
        notify_quiet(player, "Usage: @bbedit <text|title>=<old>/<new>, or @bbedit <group>/<message>=<old>/<new>");
        return;
    }

    if ((list = cut_at(arg, '/')) == NULL)
    {
        bool title = !strcasecmp(arg, "title");

        if (!title && strcasecmp(arg, "text"))
        {
            notify_quiet(player, "BBS: You can edit the text or the title of your message in progress.");
        }
        else if ((draft = own_draft(player)) != NULL)
        {
            replace_text(player, title ? &draft->title : &draft->text, change, to, title);
        }

        return;
    }

    if ((group = find_group(player, arg)) == NULL)
    {
        return;
    }

    long number = read_number(trimmed(list), INT_MAX);

    if (number < 1 || number > group->count)
    {
        notify_quiet(player, "BBS: There is no such message.");
    }
    else if (!owns_message(player, group->messages[number - 1]))
    {
        notify_quiet(player, "BBS: You can only edit your own messages.");
    }
    else
    {
        replace_text(player, &group->messages[number - 1]->text, change, to, false);
    }
}

/**
 * @brief The command \@bbremove: remove messages
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    Not used
 * @param arg    `<group>/<messages>`
 */
static void do_bbremove(dbref player, dbref cause __attribute__((unused)), int key __attribute__((unused)), char *arg)
{
    UNTIL_THE_END started = begin_command(player);

    if (!started)
    {
        return;
    }

    char *list = cut_at(arg, '/');
    BBS_GROUP *group = NULL;
    unsigned int *ids = NULL;
    int count = 0, removed = 0;

    if (!is_reader(player))
    {
        return;
    }

    if (!list)
    {
        notify_quiet(player, "Usage: @bbremove <group>/<messages>");
        return;
    }

    if ((group = find_group(player, arg)) == NULL || (ids = read_list(player, group, list, &count)) == NULL)
    {
        return;
    }

    for (int i = 0; i < count; i++)
    {
        int position = message_position(group, ids[i]);

        if (owns_message(player, group->messages[position]))
        {
            free_message(take_message(group, position));
            removed++;
        }
    }

    if (removed < count)
    {
        notify_quiet(player, "BBS: You can only remove your own messages.");
    }

    if (removed > 0)
    {
        board_changed(player, group);
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "BBS: %d message%s removed from %s.", removed, removed == 1 ? "" : "s", group->name);
    }

    XFREE(ids);
}

/**
 * @brief The command \@bbmove: move a message to another group
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    Not used
 * @param arg    `<group>/<message> to <group>`
 */
static void do_bbmove(dbref player, dbref cause __attribute__((unused)), int key __attribute__((unused)), char *arg)
{
    UNTIL_THE_END started = begin_command(player);

    if (!started)
    {
        return;
    }

    char *number = cut_at(arg, '/'), *target = NULL;
    BBS_GROUP *from = NULL, *to = NULL;

    if (!is_reader(player))
    {
        return;
    }

    if (number)
    {
        number = trimmed(number);
        target = number + strcspn(number, " ");
    }

    if (!target || strncasecmp(target, " to ", 4))
    {
        notify_quiet(player, "Usage: @bbmove <group>/<message> to <group>");
        return;
    }

    *target = '\0';
    target += 4;

    if ((from = find_group(player, arg)) == NULL)
    {
        return;
    }

    long position = read_number(number, INT_MAX);

    if (position < 1 || position > from->count)
    {
        notify_quiet(player, "BBS: There is no such message.");
        return;
    }

    if (!owns_message(player, from->messages[position - 1]))
    {
        notify_quiet(player, "BBS: You can only move your own messages.");
        return;
    }

    if ((to = find_group(player, target)) == NULL || !can_post(player, to))
    {
        return;
    }

    if (to == from)
    {
        notify_quiet(player, "BBS: The message is already in this group.");
        return;
    }

    BBS_MESSAGE *message = take_message(from, (int)position - 1);

    message->id = to->next_id++;

    /* An anonymous message stays anonymous */
    if (to->anonymous)
    {
        XFREE(message->alias);
        message->alias = XSTRDUP(to->anonymous, "message->alias");
    }

    if (to->days > 0 && (message->days == 0 || message->days > to->days))
    {
        message->days = to->days;
    }

    add_message(to, message);
    mark_read(get_member(to, player), message->id);
    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "BBS: The message is now %d/%d, in %s.", to->number, to->count, to->name);
}

/**
 * @brief The command \@bbtimeout: choose when messages expire
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    Not used
 * @param arg    `<group>/<messages>`
 * @param value  Days
 */
static void do_bbtimeout(dbref player, dbref cause __attribute__((unused)), int key __attribute__((unused)), char *arg, char *value)
{
    UNTIL_THE_END started = begin_command(player);

    if (!started)
    {
        return;
    }

    char *list = cut_at(arg, '/');
    BBS_GROUP *group = NULL;
    unsigned int *ids = NULL;
    int count = 0, changed = 0, days = 0;

    if (!is_reader(player))
    {
        return;
    }

    if (!list || !*trimmed(value))
    {
        notify_quiet(player, "Usage: @bbtimeout <group>/<messages>=<days>");
        return;
    }

    if ((days = read_days(player, value)) < 0 || (group = find_group(player, arg)) == NULL)
    {
        return;
    }

    if (!Bbs_Admin(player) && group->days > 0 && (days == 0 || days > group->days))
    {
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "BBS: The longest timeout of this group is %d day%s.", group->days, group->days == 1 ? "" : "s");
        return;
    }

    if ((ids = read_list(player, group, list, &count)) == NULL)
    {
        return;
    }

    for (int i = 0; i < count; i++)
    {
        BBS_MESSAGE *message = group->messages[message_position(group, ids[i])];

        if (owns_message(player, message))
        {
            message->days = days;
            changed++;
        }
    }

    if (changed < count)
    {
        notify_quiet(player, "BBS: You can only change your own messages.");
    }

    if (changed > 0)
    {
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "BBS: Timeout of %d message%s changed.", changed, changed == 1 ? "" : "s");
    }

    XFREE(ids);
}

/* ---------------------------------------------------------------------------
 * Commands of the wizards
 */

/**
 * @brief Name of a group, for XFREE(). Tells the player and returns NULL if it is not good
 *
 * @param player  Who does it
 * @param text    Text
 * @param renamed Group that changes its name, or NULL for a new one
 */
static char *group_name(dbref player, const char *text, const BBS_GROUP *renamed)
{
    char *name = one_line(text, BBS_NAME_SIZE);
    const char *problem = NULL;

    if (!*name || strpbrk(name, "/=") || name[strspn(name, "0123456789 ,")] == '\0' || !strcasecmp(name, "all"))
    {
        problem = "BBS: The name of a group is not a number, nor 'all', and has no '/' nor '='.";
    }

    for (const BBS_GROUP *group = groups; group && !problem; group = group->next)
    {
        if (group != renamed && !utf8_strcasecmp(group->name, name))
        {
            problem = "BBS: There is already a group with this name.";
        }
    }

    if (problem)
    {
        notify_quiet(player, problem);
        XFREE(name);
        return NULL;
    }

    return name;
}

/** @brief The command \@bbnewgroup: create a group */
static void do_bbnewgroup(dbref player, dbref cause __attribute__((unused)), int key __attribute__((unused)), char *arg)
{
    UNTIL_THE_END started = begin_command(player);

    if (!started)
    {
        return;
    }

    char *name = NULL;
    int number = 1;

    if (!is_admin(player) || (name = group_name(player, arg, NULL)) == NULL)
    {
        return;
    }

    while (group_by_number(number))
    {
        number++;
    }

    if (number > BBS_MAX_GROUPS)
    {
        notify_quiet(player, "BBS: There are too many groups.");
        XFREE(name);
        return;
    }

    BBS_GROUP *group = (BBS_GROUP *)XCALLOC(1, sizeof(BBS_GROUP), "group");

    group->number = number;
    group->name = name;
    group->owner = player;
    group->days = default_days;
    group->next_id = 1;
    add_group(group);
    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "BBS: Group %d, %s, created.", number, name);
    log_write(LOG_ALWAYS, "BBS", "GROUP", "%s(#%d) created group %d, %s", Name(player), player, number, name);
}

/** @brief The command \@bbcleargroup: remove a group and its messages */
static void do_bbcleargroup(dbref player, dbref cause __attribute__((unused)), int key __attribute__((unused)), char *arg)
{
    UNTIL_THE_END started = begin_command(player);

    if (!started)
    {
        return;
    }

    BBS_GROUP *group = is_admin(player) ? find_group(player, arg) : NULL;

    if (!group)
    {
        return;
    }

    /* The start of a name is too easy to type by mistake */
    if (read_number(trimmed(arg), INT_MAX) < 0 && utf8_strcasecmp(trimmed(arg), group->name))
    {
        notify_quiet(player, "BBS: Type the number or the whole name of the group to destroy.");
        return;
    }

    for (BBS_DRAFT *draft = drafts, *next; draft; draft = next)
    {
        next = draft->next;

        if (draft->group == group->number)
        {
            remove_draft(draft);
        }
    }

    for (BBS_GROUP **link = &groups; *link; link = &(*link)->next)
    {
        if (*link == group)
        {
            *link = group->next;
            break;
        }
    }

    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "BBS: Group %d, %s, and its %d message%s are destroyed.", group->number, group->name, group->count, group->count == 1 ? "" : "s");
    log_write(LOG_ALWAYS, "BBS", "GROUP", "%s(#%d) destroyed group %d, %s, with %d messages", Name(player), player, group->number, group->name, group->count);
    free_group(group);
}

/** @brief Text of a lock, for XFREE() */
static char *lock_text(dbref player, const BBS_LOCK *lock)
{
    if (lock->flag)
    {
        return XASPRINTF("text", "flag/%s", lock->flag);
    }

    return lock->key ? unparse_boolexp(player, lock->key) : XSTRDUP("none", "text");
}

/**
 * @brief Change a lock: flag/\<flag>, \<attribute>/\<value>, any lock of \@lock, or nothing to remove it
 *
 * @param player Who does it
 * @param arg    Group
 * @param value  Lock
 * @param write  The lock to write, not the one to read
 */
static void change_lock(dbref player, char *arg, char *value, bool write)
{
    BBS_GROUP *group = is_admin(player) ? find_group(player, arg) : NULL;
    BBS_LOCK lock = {NULL, NULL};

    if (!group)
    {
        return;
    }

    value = trimmed(value);

    if (*value)
    {
        char *slash = strpbrk(value, ":()&|!=+$@#") ? NULL : strchr(value, '/');

        if (slash && slash - value == 4 && !strncasecmp(value, "flag", 4))
        {
            char *name = trimmed(slash + 1);

            for (char *p = name; *p; p++)
            {
                *p = (char)toupper((unsigned char)*p);
            }

            if (!hashfind(name, &mushstate.flags_htab))
            {
                notify_quiet(player, "BBS: There is no such flag.");
                return;
            }

            lock.flag = XSTRDUP(name, "lock.flag");
        }
        else
        {
            if (slash)
            {
                /* The lock is for the players who will have this attribute: it can be the first time that somebody names it */
                *slash = '\0';

                if (mkattr(value) <= 0)
                {
                    notify_quiet(player, "BBS: This is not the name of an attribute.");
                    return;
                }

                *slash = ':';
            }

            lock.key = boolexp_parse(player, value, false);

            if (lock.key == TRUE_BOOLEXP)
            {
                notify_quiet(player, "BBS: I don't understand this lock.");
                return;
            }
        }
    }

    free_lock(write ? &group->write : &group->read);
    *(write ? &group->write : &group->read) = lock;

    char *text = lock_text(player, &lock);

    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "BBS: %s lock of %s: %s", write ? "Write" : "Read", group->name, text);
    XFREE(text);
}

/** @brief The command \@bblock: choose who can read a group */
static void do_bblock(dbref player, dbref cause __attribute__((unused)), int key __attribute__((unused)), char *arg, char *value)
{
    UNTIL_THE_END started = begin_command(player);

    if (!started)
    {
        return;
    }

    change_lock(player, arg, value, false);
}

/** @brief The command \@bbwritelock: choose who can write in a group */
static void do_bbwritelock(dbref player, dbref cause __attribute__((unused)), int key __attribute__((unused)), char *arg, char *value)
{
    UNTIL_THE_END started = begin_command(player);

    if (!started)
    {
        return;
    }

    change_lock(player, arg, value, true);
}

/** @brief Show the settings of a group */
static void show_config(dbref player, const BBS_GROUP *group)
{
    char *read = lock_text(player, &group->read), *write = lock_text(player, &group->write);

    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "%d, %s: timeout=%d, anonymous=%s", group->number, group->name, group->days, group->anonymous ? group->anonymous : "no");
    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "    Read lock: %s", read);
    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "    Write lock: %s", write);
    XFREE(read);
    XFREE(write);
}

/**
 * @brief The command \@bbconfig: show or change a setting, of the board or of a group
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    Not used
 * @param arg    `<group>/<setting>`, a group or a setting
 * @param value  New value
 */
static void do_bbconfig(dbref player, dbref cause __attribute__((unused)), int key __attribute__((unused)), char *arg, char *value)
{
    UNTIL_THE_END started = begin_command(player);

    if (!started)
    {
        return;
    }

    char *parameter = NULL, *name = NULL;
    BBS_GROUP *group = NULL;
    int days = 0;

    if (!is_admin(player))
    {
        return;
    }

    arg = trimmed(arg);
    value = trimmed(value);

    if (!*arg)
    {
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "BBS: timeout=%d, autotimeout=%s", default_days, auto_timeout ? "on" : "off");

        for (group = groups; group; group = group->next)
        {
            show_config(player, group);
        }

        return;
    }

    if ((parameter = cut_at(arg, '/')) == NULL)
    {
        if (!strcasecmp(arg, "timeout") && *value)
        {
            if ((days = read_days(player, value)) >= 0)
            {
                default_days = days;
                notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "BBS: timeout=%d for the new groups.", days);
            }
        }
        else if (!strcasecmp(arg, "autotimeout") && (!strcasecmp(value, "on") || !strcasecmp(value, "off")))
        {
            auto_timeout = !strcasecmp(value, "on");
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "BBS: autotimeout=%s", auto_timeout ? "on" : "off");
        }
        else if (*value || !strcasecmp(arg, "timeout") || !strcasecmp(arg, "autotimeout"))
        {
            notify_quiet(player, "Usage: @bbconfig timeout=<days>, or @bbconfig autotimeout=<on|off>");
        }
        else if ((group = find_group(player, arg)) != NULL)
        {
            show_config(player, group);
        }

        return;
    }

    if ((group = find_group(player, arg)) == NULL)
    {
        return;
    }

    parameter = trimmed(parameter);

    if (!strcasecmp(parameter, "timeout"))
    {
        if ((days = read_days(player, value)) < 0)
        {
            return;
        }

        group->days = days;
    }
    else if (!strcasecmp(parameter, "anonymous"))
    {
        name = one_line(value, BBS_NAME_SIZE);
        XFREE(group->anonymous);
        group->anonymous = *name ? name : NULL;

        if (!*name)
        {
            XFREE(name);
        }
    }
    else if (!strcasecmp(parameter, "name"))
    {
        if ((name = group_name(player, value, group)) == NULL)
        {
            return;
        }

        XFREE(group->name);
        group->name = name;
    }
    else
    {
        notify_quiet(player, "BBS: The parameters of a group are timeout, anonymous and name.");
        return;
    }

    show_config(player, group);
}

/* ---------------------------------------------------------------------------
 * Functions
 */

/**
 * @brief First line of each function that reads the board
 *
 * The softcode of a lock can call it while a command runs: it only reads. This lock cannot change the board either.
 */
#define BBS_FUNCTION \
    const bool function_started __attribute__((cleanup(end_command))) = !command_running; \
    command_running = true

/**
 * @brief Player for whom a function reads or writes the board. Writes an error if there is none
 *
 * An object has no messages: it uses the board for its owner, if it has their rights.
 */
static dbref function_reader(dbref player, char *name, char *buff, char **bufc)
{
    dbref reader = isPlayer(player) ? player : Owner(player);

    if (name && *trimmed(name) && (reader = lookup_player(player, trimmed(name), 1)) == NOTHING)
    {
        XSAFELBSTR("#-1 NO SUCH PLAYER", buff, bufc);
        return NOTHING;
    }

    if (reader != player && !Controls(player, reader))
    {
        XSAFENOPERM(buff, bufc);
        return NOTHING;
    }

    return reader;
}

/**
 * @brief search_group(), for a function: writes an error if there is none
 *
 * @param reader Who reads
 * @param name   Name
 * @param buff   Buffer of the result
 * @param bufc   Where to write next in it
 */
static BBS_GROUP *function_group(dbref reader, char *name, char *buff, char **bufc)
{
    bool several = false;
    BBS_GROUP *group = search_group(reader, name, &several);

    if (!group)
    {
        XSAFELBSTR(several ? "#-1 SEVERAL GROUPS" : "#-1 NO SUCH GROUP", buff, bufc);
    }

    return group;
}

/**
 * @brief Add a number to a list of the softcode
 *
 * @param number Number
 * @param first  Is it the first one? It becomes false
 * @param buff   Buffer of the result
 * @param bufc   Where to write next in it
 */
static void add_number(long number, bool *first, char *buff, char **bufc)
{
    if (!*first)
    {
        XSAFELBCHR(' ', buff, bufc);
    }

    *first = false;
    XSAFELTOS(buff, bufc, number, LBUF_SIZE);
}

/** @brief bbgroups([\<player>]): numbers of the groups that a player can read */
static void fun_bbgroups(char *buff, char **bufc, dbref player, dbref caller __attribute__((unused)), dbref cause __attribute__((unused)), char *fargs[], int nfargs, char *cargs[] __attribute__((unused)), int ncargs __attribute__((unused)))
{
    BBS_FUNCTION;

    dbref reader = NOTHING;
    bool first = true;

    if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 0, 1, buff, bufc) || (reader = function_reader(player, nfargs > 0 ? fargs[0] : NULL, buff, bufc)) == NOTHING)
    {
        return;
    }

    for (const BBS_GROUP *group = groups; group; group = group->next)
    {
        if (can_read(reader, group))
        {
            add_number(group->number, &first, buff, bufc);
        }
    }
}

/** @brief bbgroup(\<group>, \<what>[, \<player>]): something about a group */
static void fun_bbgroup(char *buff, char **bufc, dbref player, dbref caller __attribute__((unused)), dbref cause __attribute__((unused)), char *fargs[], int nfargs, char *cargs[] __attribute__((unused)), int ncargs __attribute__((unused)))
{
    BBS_FUNCTION;

    const BBS_GROUP *group = NULL;
    const BBS_MEMBER *member = NULL;
    const char *what = NULL;
    dbref reader = NOTHING;
    long number = 0;

    if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 2, 3, buff, bufc) || (reader = function_reader(player, nfargs > 2 ? fargs[2] : NULL, buff, bufc)) == NOTHING || (group = function_group(reader, fargs[0], buff, bufc)) == NULL)
    {
        return;
    }

    member = find_member(group, reader);
    what = trimmed(fargs[1]);

    if (!strcasecmp(what, "name"))
    {
        XSAFELBSTR(group->name, buff, bufc);
        return;
    }

    if (!strcasecmp(what, "anonymous"))
    {
        XSAFELBSTR(group->anonymous ? group->anonymous : "", buff, bufc);
        return;
    }

    if (!strcasecmp(what, "number"))
    {
        number = group->number;
    }
    else if (!strcasecmp(what, "messages"))
    {
        number = group->count;
    }
    else if (!strcasecmp(what, "unread"))
    {
        number = count_unread(group, reader);
    }
    else if (!strcasecmp(what, "last"))
    {
        number = group->count > 0 ? (long)group->messages[group->count - 1]->posted : 0;
    }
    else if (!strcasecmp(what, "timeout"))
    {
        number = group->days;
    }
    else if (!strcasecmp(what, "write"))
    {
        number = can_write(reader, group);
    }
    else if (!strcasecmp(what, "joined"))
    {
        number = !member || !member->left;
    }
    else if (!strcasecmp(what, "notify"))
    {
        number = !member || (!member->left && !member->quiet);
    }
    else
    {
        XSAFELBSTR("#-1 UNKNOWN FIELD", buff, bufc);
        return;
    }

    XSAFELTOS(buff, bufc, number, LBUF_SIZE);
}

/** @brief bbmessages(\<group>[, \<all|unread>[, \<player>]]): numbers of the messages of a group */
static void fun_bbmessages(char *buff, char **bufc, dbref player, dbref caller __attribute__((unused)), dbref cause __attribute__((unused)), char *fargs[], int nfargs, char *cargs[] __attribute__((unused)), int ncargs __attribute__((unused)))
{
    BBS_FUNCTION;

    const BBS_GROUP *group = NULL;
    const BBS_MEMBER *member = NULL;
    const char *which = "all";
    dbref reader = NOTHING;
    bool first = true, unread = false;

    if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 1, 3, buff, bufc) || (reader = function_reader(player, nfargs > 2 ? fargs[2] : NULL, buff, bufc)) == NOTHING || (group = function_group(reader, fargs[0], buff, bufc)) == NULL)
    {
        return;
    }

    if (nfargs > 1 && *trimmed(fargs[1]))
    {
        which = trimmed(fargs[1]);
    }

    unread = !strcasecmp(which, "unread");

    if (!unread && strcasecmp(which, "all"))
    {
        XSAFELBSTR("#-1 USE ALL OR UNREAD", buff, bufc);
        return;
    }

    member = find_member(group, reader);

    for (int i = 0; i < group->count; i++)
    {
        if (!unread || !has_read(member, group->messages[i]->id))
        {
            add_number(i + 1, &first, buff, bufc);
        }
    }
}

/** @brief bbmessage(\<group>/\<number>, \<what>[, \<player>]): something about a message. It stays unread */
static void fun_bbmessage(char *buff, char **bufc, dbref player, dbref caller __attribute__((unused)), dbref cause __attribute__((unused)), char *fargs[], int nfargs, char *cargs[] __attribute__((unused)), int ncargs __attribute__((unused)))
{
    BBS_FUNCTION;

    const BBS_GROUP *group = NULL;
    const BBS_MESSAGE *message = NULL;
    const char *what = NULL;
    char *position = NULL, *name = NULL;
    dbref reader = NOTHING;
    long number = 0;

    if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 2, 3, buff, bufc) || (reader = function_reader(player, nfargs > 2 ? fargs[2] : NULL, buff, bufc)) == NOTHING)
    {
        return;
    }

    position = cut_at(fargs[0], '/');

    if ((group = function_group(reader, fargs[0], buff, bufc)) == NULL)
    {
        return;
    }

    number = position ? read_number(trimmed(position), INT_MAX) : 0;

    if (number < 1 || number > group->count)
    {
        XSAFELBSTR("#-1 NO SUCH MESSAGE", buff, bufc);
        return;
    }

    message = group->messages[number - 1];
    what = trimmed(fargs[1]);

    if (!strcasecmp(what, "title"))
    {
        XSAFELBSTR(message->title, buff, bufc);
    }
    else if (!strcasecmp(what, "text"))
    {
        XSAFELBSTR(message->text, buff, bufc);
    }
    else if (!strcasecmp(what, "name"))
    {
        name = author_name(reader, message);
        XSAFELBSTR(name, buff, bufc);
        XFREE(name);
    }
    else if (!strcasecmp(what, "author"))
    {
        /* Who wrote in an anonymous group is a secret */
        XSAFELBCHR('#', buff, bufc);
        XSAFELTOS(buff, bufc, (!message->alias || owns_message(reader, message)) ? message->author : NOTHING, LBUF_SIZE);
    }
    else if (!strcasecmp(what, "posted"))
    {
        XSAFELTOS(buff, bufc, (long)message->posted, LBUF_SIZE);
    }
    else if (!strcasecmp(what, "timeout"))
    {
        XSAFELTOS(buff, bufc, message->days, LBUF_SIZE);
    }
    else if (!strcasecmp(what, "unread"))
    {
        XSAFELTOS(buff, bufc, !has_read(find_member(group, reader), message->id), LBUF_SIZE);
    }
    else
    {
        XSAFELBSTR("#-1 UNKNOWN FIELD", buff, bufc);
    }
}

/** @brief bbpost(\<group>/\<title>, \<text>[, \<player>]): post a message, and return its number */
static void fun_bbpost(char *buff, char **bufc, dbref player, dbref caller __attribute__((unused)), dbref cause __attribute__((unused)), char *fargs[], int nfargs, char *cargs[] __attribute__((unused)), int ncargs __attribute__((unused)))
{
    if (command_running)
    {
        XSAFELBSTR("#-1 ANOTHER COMMAND IS IN PROGRESS", buff, bufc);
        return;
    }

    BBS_FUNCTION;

    BBS_GROUP *group = NULL;
    char *title = NULL;
    dbref reader = NOTHING;

    if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 2, 3, buff, bufc) || (reader = function_reader(player, nfargs > 2 ? fargs[2] : NULL, buff, bufc)) == NOTHING)
    {
        return;
    }

    title = cut_at(fargs[0], '/');

    if ((group = function_group(reader, fargs[0], buff, bufc)) == NULL)
    {
        return;
    }

    title = one_line(title ? title : "", BBS_TITLE_SIZE);

    if (!*title || !*fargs[1])
    {
        XSAFELBSTR("#-1 A MESSAGE NEEDS A TITLE AND A TEXT", buff, bufc);
    }
    else if (!can_write(reader, group))
    {
        XSAFENOPERM(buff, bufc);
    }
    else if (is_full(group))
    {
        XSAFELBSTR("#-1 GROUP FULL", buff, bufc);
    }
    else
    {
        post_message(reader, group, title, fargs[1]);
        XSAFELTOS(buff, bufc, group->number, LBUF_SIZE);
        XSAFELBCHR('/', buff, bufc);
        XSAFELTOS(buff, bufc, group->count, LBUF_SIZE);
        announce_message(group, reader);
    }

    XFREE(title);
}

/* ---------------------------------------------------------------------------
 * Operations of the API: the board panel of the web client uses them
 */

#define BBS_PAGE 100 /*!< Messages in one answer of board_list */

/** @brief Group of a request, NULL with an error in the reply if this player cannot read it */
static BBS_GROUP *requested_group(dbref player, const JSON_OBJECT *request, TEXT *reply)
{
    long number = api_read_number(request, "group", INT_MAX);
    BBS_GROUP *group = number > 0 ? group_by_number((int)number) : NULL;

    if (!group || !can_read(player, group))
    {
        api_fail(reply, "not_found", "There is no such group.");
        return NULL;
    }

    return group;
}

/** @brief Position of the message of a request, -1 with an error in the reply if there is none */
static int requested_message(const BBS_GROUP *group, const JSON_OBJECT *request, TEXT *reply)
{
    long id = api_read_number(request, "post", UINT_MAX);
    int position = id >= 0 ? message_position(group, (unsigned int)id) : -1;

    if (position < 0)
    {
        api_fail(reply, "not_found", "There is no such message.");
    }

    return position;
}

/** @brief board_groups: those that the player can read */
static bool run_board_groups(dbref player, const JSON_OBJECT *request __attribute__((unused)), TEXT *reply)
{
    UNTIL_THE_END started = begin_command(player);

    if (!started)
    {
        return api_fail(reply, "busy", BUSY_MESSAGE);
    }

    bool writes = api_can_use(player, "@bbpost"), first = true;

    api_add_name(reply, "groups");
    text_puts(reply, "[");

    for (const BBS_GROUP *group = groups; group; group = group->next)
    {
        char start[64];

        if (!can_read(player, group))
        {
            continue;
        }

        XSNPRINTF(start, sizeof(start), "%s{\"group\":%d", first ? "" : ",", group->number);
        text_puts(reply, start);
        first = false;
        api_add_text(reply, "name", group->name);
        api_add_number(reply, "count", group->count);
        api_add_number(reply, "unread", count_unread(group, player));
        api_add_bool(reply, "joined", follows(group, player));
        api_add_bool(reply, "writable", writes && can_write(player, group));
        text_puts(reply, "}");
    }

    text_puts(reply, "]");
    return true;
}

/**
 * @brief What a list and a message both have
 *
 * @param reply   Answer to complete
 * @param player  Who does it
 * @param message Message
 * @param member  Reader
 */
static void describe_message(TEXT *reply, dbref player, const BBS_MESSAGE *message, const BBS_MEMBER *member)
{
    char *name = author_name(player, message);

    api_add_text(reply, "title", message->title);
    api_add_text(reply, "name", name);
    api_add_number(reply, "posted", (long long)message->posted);
    api_add_bool(reply, "read", has_read(member, message->id));
    XFREE(name);
}

/** @brief board_list: the messages of a group, the last ones first */
static bool run_board_list(dbref player, const JSON_OBJECT *request, TEXT *reply)
{
    UNTIL_THE_END started = begin_command(player);

    if (!started)
    {
        return api_fail(reply, "busy", BUSY_MESSAGE);
    }

    long before = json_find(request, "before") ? api_read_number(request, "before", UINT_MAX) : UINT_MAX;
    const BBS_GROUP *group = requested_group(player, request, reply);
    int written = 0;

    if (!group)
    {
        return false;
    }

    if (before < 0)
    {
        return api_fail(reply, "invalid_field", "'before' is the number 'post' of a message.");
    }

    const BBS_MEMBER *member = find_member(group, player);

    api_add_text(reply, "name", group->name);
    api_add_number(reply, "count", group->count);
    api_add_bool(reply, "writable", api_can_use(player, "@bbpost") && can_write(player, group));
    api_add_name(reply, "messages");
    text_puts(reply, "[");

    for (int i = group->count - 1; i >= 0 && written <= BBS_PAGE; i--)
    {
        if (group->messages[i]->id < (unsigned long)before && written++ < BBS_PAGE)
        {
            char start[64];

            XSNPRINTF(start, sizeof(start), "%s{\"post\":%u", written > 1 ? "," : "", group->messages[i]->id);
            text_puts(reply, start);
            api_add_number(reply, "number", i + 1);
            describe_message(reply, player, group->messages[i], member);
            text_puts(reply, "}");
        }
    }

    text_puts(reply, "]");
    api_add_bool(reply, "more", written > BBS_PAGE);
    return true;
}

/** @brief board_read: a message, which is then read */
static bool run_board_read(dbref player, const JSON_OBJECT *request, TEXT *reply)
{
    UNTIL_THE_END started = begin_command(player);

    if (!started)
    {
        return api_fail(reply, "busy", BUSY_MESSAGE);
    }

    BBS_GROUP *group = requested_group(player, request, reply);
    int position = group ? requested_message(group, request, reply) : -1;

    if (position < 0)
    {
        return false;
    }

    const BBS_MESSAGE *message = group->messages[position];
    BBS_MEMBER *member = get_member(group, player);
    bool unread = !has_read(member, message->id);

    mark_read(member, message->id);
    api_add_number(reply, "number", position + 1);
    describe_message(reply, player, message, member);
    api_add_number(reply, "days", message->days);
    api_add_bool(reply, "own", owns_message(player, message) && api_can_use(player, "@bbremove"));
    api_add_colored_text(reply, "text", player, message->text);

    if (unread)
    {
        board_changed(player, group);
    }

    return true;
}

/** @brief board_catchup: all the messages of a group are read */
static bool run_board_catchup(dbref player, const JSON_OBJECT *request, TEXT *reply)
{
    UNTIL_THE_END started = begin_command(player);

    if (!started)
    {
        return api_fail(reply, "busy", BUSY_MESSAGE);
    }

    BBS_GROUP *group = requested_group(player, request, reply);

    if (!group)
    {
        return false;
    }

    mark_all_read(group, player);
    return true;
}

/** @brief board_post: the text is not evaluated */
static bool run_board_post(dbref player, const JSON_OBJECT *request, TEXT *reply)
{
    UNTIL_THE_END started = begin_command(player);

    if (!started)
    {
        return api_fail(reply, "busy", BUSY_MESSAGE);
    }

    const JSON_FIELD *title = json_find(request, "title"), *lines = json_find(request, "text");
    BBS_GROUP *group = requested_group(player, request, reply);
    TEXT text = {0};
    char *line = NULL;

    if (!group)
    {
        return false;
    }

    if (!api_is_plain(title, "") || !api_is_plain(lines, "\t\r\n"))
    {
        return api_fail(reply, "invalid_text", "A text has a character that the game does not accept.");
    }

    if (!title->value[strspn(title->value, " ")] || !lines->value[strspn(lines->value, " \t\r\n")])
    {
        return api_fail(reply, "invalid_field", "A message needs a title and a text.");
    }

    if (!can_write(player, group))
    {
        return api_fail(reply, "no_permission", "You cannot write in this group.");
    }

    if (is_full(group))
    {
        return api_fail(reply, "full", "This group is full.");
    }

    if (title->len > BBS_TITLE_SIZE || !api_read_lines(lines, &text))
    {
        return api_fail(reply, "too_long", "The message is too long.");
    }

    line = one_line(title->value, BBS_TITLE_SIZE);
    post_message(player, group, line, text.data);
    api_add_number(reply, "post", group->messages[group->count - 1]->id);
    api_add_number(reply, "number", group->count);
    announce_message(group, player);
    XFREE(line);
    text_free(&text);
    return true;
}

/** @brief board_remove: a message of this player, or any one for who administers the board */
static bool run_board_remove(dbref player, const JSON_OBJECT *request, TEXT *reply)
{
    UNTIL_THE_END started = begin_command(player);

    if (!started)
    {
        return api_fail(reply, "busy", BUSY_MESSAGE);
    }

    BBS_GROUP *group = requested_group(player, request, reply);
    int position = group ? requested_message(group, request, reply) : -1;

    if (position < 0)
    {
        return false;
    }

    if (!owns_message(player, group->messages[position]))
    {
        return api_fail(reply, "no_permission", "You can only remove your own messages.");
    }

    free_message(take_message(group, position));
    board_changed(player, group);
    return true;
}

static const API_OPERATION mod_bbs_operations[] = {
    {"board_groups", "@bbread", run_board_groups, {NULL}, true, true},
    {"board_list", "@bbread", run_board_list, {NULL}, true, true},
    {"board_read", "@bbread", run_board_read, {NULL}, true, true},
    {"board_catchup", "@bbcatchup", run_board_catchup, {NULL}, true, true},
    {"board_post", "@bbpost", run_board_post, {"title", "text"}, true, true},
    {"board_remove", "@bbremove", run_board_remove, {NULL}, true, true},
    {NULL, NULL, NULL, {NULL}, false, false}};

/**
 * @brief Write a permission in the file
 *
 * @param f    File
 * @param lock Permission
 */
static void put_lock(FILE *f, const BBS_LOCK *lock)
{
    putstring(f, lock->flag);
    putboolexp(f, lock->key);
    fprintf(f, "-\n");
}

/**
 * @brief Read a permission of the file
 *
 * @param f    File
 * @param lock Permission
 * @return false if it is damaged
 */
static bool get_lock(FILE *f, BBS_LOCK *lock)
{
    lock->flag = getstring(f, true);

    if (!*lock->flag)
    {
        XFREE(lock->flag);
        lock->flag = NULL;
    }

    return getboolexp(f, &lock->key) && getc(f) == '-' && getc(f) == '\n';
}

/** @brief Write the file of the board: called by the server at each dump */
void mod_bbs_dump_database(FILE *f)
{
    fprintf(f, "+V1\n");
    putref(f, default_days);
    putref(f, auto_timeout);

    for (const BBS_GROUP *group = groups; group; group = group->next)
    {
        fprintf(f, "G\n");
        putref(f, group->number);
        putstring(f, group->name);
        putref(f, group->owner);
        putstring(f, group->anonymous);
        putref(f, group->days);
        put_lock(f, &group->read);
        put_lock(f, &group->write);
        putlong(f, (long)group->next_id);

        for (int i = 0; i < group->count; i++)
        {
            const BBS_MESSAGE *message = group->messages[i];

            fprintf(f, "M\n");
            putlong(f, (long)message->id);
            putref(f, message->author);
            putstring(f, message->name);
            putstring(f, message->alias);
            putstring(f, message->title);
            putstring(f, message->text);
            putlong(f, (long)message->posted);
            putref(f, message->days);
        }

        for (const BBS_MEMBER *member = group->members; member; member = member->next)
        {
            fprintf(f, "P\n");
            putref(f, member->player);
            putref(f, member->left);
            putref(f, member->quiet);
            putref(f, member->count);

            for (int i = 0; i < member->count; i++)
            {
                putlong(f, (long)member->ranges[i].first);
                putlong(f, (long)member->ranges[i].last);
            }
        }
    }

    for (const BBS_DRAFT *draft = drafts; draft; draft = draft->next)
    {
        fprintf(f, "D\n");
        putref(f, draft->player);
        putref(f, draft->group);
        putstring(f, draft->title);
        putstring(f, draft->text);
    }

    for (const BBS_SIGNATURE *signature = signatures; signature; signature = signature->next)
    {
        fprintf(f, "S\n");
        putref(f, signature->player);
        putstring(f, signature->text);
    }

    fprintf(f, "%s\n", BBS_FILE_END);
}

/** @brief A text that is empty in the file does not exist */
static char *get_optional(FILE *f)
{
    char *text = getstring(f, true);

    if (!*text)
    {
        XFREE(text);
        return NULL;
    }

    return text;
}

/**
 * @brief Read a group of the file
 *
 * @return The group, or NULL if it is damaged
 */
static BBS_GROUP *read_group(FILE *f)
{
    BBS_GROUP *group = (BBS_GROUP *)XCALLOC(1, sizeof(BBS_GROUP), "group");
    long next = 0;

    group->number = getref(f);
    group->name = getstring(f, true);
    group->owner = getref(f);
    group->anonymous = get_optional(f);
    group->days = getref(f);

    bool good = get_lock(f, &group->read) && get_lock(f, &group->write);

    next = getlong(f);
    group->next_id = (unsigned int)next;

    if (!good || feof(f) || group->number < 1 || group->number > BBS_MAX_GROUPS || !*group->name || group->days < 0 || group->days > BBS_MAX_DAYS || next < 1 || next > UINT_MAX || group_by_number(group->number))
    {
        free_group(group);
        return NULL;
    }

    add_group(group);
    return group;
}

/** @brief Is a number of the file, which can be damaged, a player? */
static bool is_player(dbref number)
{
    return Good_obj(number) && isPlayer(number);
}

/**
 * @brief Read a message of the file
 *
 * @param f     File
 * @param group Its group
 * @return false if it is damaged
 */
static bool read_message(FILE *f, BBS_GROUP *group)
{
    BBS_MESSAGE *message = (BBS_MESSAGE *)XCALLOC(1, sizeof(BBS_MESSAGE), "message");
    long id = getlong(f);

    message->id = (unsigned int)id;
    message->author = getref(f);
    message->name = getstring(f, true);
    message->alias = get_optional(f);
    message->title = getstring(f, true);
    message->text = getstring(f, true);
    message->posted = (time_t)getlong(f);
    message->days = getref(f);

    if (feof(f) || id < 1 || id >= (long)group->next_id || (group->count > 0 && message->id <= group->messages[group->count - 1]->id) || message->days < 0 || message->days > BBS_MAX_DAYS)
    {
        free_message(message);
        return false;
    }

    if (!is_player(message->author))
    {
        message->author = NOTHING;
    }

    add_message(group, message);
    return true;
}

/**
 * @brief Read what a group knows of a player
 *
 * @param f     File
 * @param group Group
 * @return false if it is damaged
 */
static bool read_member(FILE *f, BBS_GROUP *group)
{
    BBS_MEMBER *member = (BBS_MEMBER *)XCALLOC(1, sizeof(BBS_MEMBER), "member");
    int count = 0;
    long before = 0;
    bool good = true;

    member->player = getref(f);
    member->left = getref(f) == 1;
    member->quiet = getref(f) == 1;
    count = getref(f);

    for (int i = 0; i < count && good; i++)
    {
        long first = getlong(f), last = getlong(f);

        good = !feof(f) && first > before && last >= first && last < (long)group->next_id;

        if (good)
        {
            insert_range(member, member->count, (unsigned int)first, (unsigned int)last);
            before = last + 1; /* Two ranges never touch */
        }
    }

    if (feof(f) || !good || count < 0)
    {
        free_member(member);
        return false;
    }

    if (!is_player(member->player) || find_member(group, member->player))
    {
        free_member(member);
        return true;
    }

    /* The same order as in the file, so that it does not change */
    BBS_MEMBER **link = &group->members;

    while (*link)
    {
        link = &(*link)->next;
    }

    *link = member;
    return true;
}

/**
 * @brief Read a message being written
 *
 * @return false if it is damaged
 */
static bool read_draft(FILE *f)
{
    BBS_DRAFT *draft = (BBS_DRAFT *)XCALLOC(1, sizeof(BBS_DRAFT), "draft"), **link = &drafts;

    draft->player = getref(f);
    draft->group = getref(f);
    draft->title = getstring(f, true);
    draft->text = getstring(f, true);

    if (feof(f))
    {
        free_draft(draft);
        return false;
    }

    if (!is_player(draft->player) || find_draft(draft->player) || !group_by_number(draft->group))
    {
        free_draft(draft);
        return true;
    }

    while (*link)
    {
        link = &(*link)->next;
    }

    *link = draft;
    return true;
}

/**
 * @brief Read a signature
 *
 * @return false if it is damaged
 */
static bool read_signature(FILE *f)
{
    dbref player = getref(f);
    char *text = getstring(f, true);
    const bool good = !feof(f);

    if (good && *text && is_player(player) && !find_signature(player))
    {
        add_signature(player)->text = text;
    }
    else
    {
        XFREE(text);
    }

    return good;
}

/** @brief Read the file of the board: called by the server when it starts */
void mod_bbs_load_database(FILE *f)
{
    char *line = getstring(f, false);
    bool good = !strcmp(line, "+V1"), done = false;
    BBS_GROUP *group = NULL;

    XFREE(line);

    if (good)
    {
        default_days = getref(f);
        auto_timeout = getref(f) != 0;
        default_days = (default_days < 0 || default_days > BBS_MAX_DAYS) ? 0 : default_days;
    }

    /* What comes before an error is good */
    while (good && !done)
    {
        line = getstring(f, false);

        if (!strcmp(line, "G"))
        {
            good = (group = read_group(f)) != NULL;
        }
        else if (!strcmp(line, "M") && group)
        {
            good = read_message(f, group);
        }
        else if (!strcmp(line, "P") && group)
        {
            good = read_member(f, group);
        }
        else if (!strcmp(line, "D"))
        {
            good = read_draft(f);
        }
        else if (!strcmp(line, "S"))
        {
            good = read_signature(f);
        }
        else
        {
            done = !strcmp(line, BBS_FILE_END);
            good = done;
        }

        XFREE(line);
    }

    if (!good)
    {
        log_write(LOG_ALWAYS, "INI", "BBS", "The file of the bulletin board is damaged or incomplete.");
        db_module_keep_damaged("bbs");
    }
}

/** @brief Remove the messages that expired, each minute. The functions from here to the end are called by the server */
void mod_bbs_do_second(void)
{
    static time_t next = 0;

    if (auto_timeout && (mushstate.now >= next || next - mushstate.now > 60))
    {
        next = mushstate.now + 60;
        remove_old_messages();
    }
}

/**
 * @brief A player connects: tell them how many messages they have not read
 *
 * @param player Who does it
 * @param reason Why
 * @param num    Number of connections of the player
 */
void mod_bbs_announce_connect(dbref player, const char *reason __attribute__((unused)), int num __attribute__((unused)))
{
    UNTIL_THE_END started = begin_command(player);

    if (!started)
    {
        return;
    }

    int unread = 0, count = 0;

    if (!mod_bbs_config.connect_scan)
    {
        return;
    }

    for (const BBS_GROUP *group = groups; group; group = group->next)
    {
        int found = (can_read(player, group) && follows(group, player)) ? count_unread(group, player) : 0;

        unread += found;
        count += found > 0;
    }

    if (unread > 0)
    {
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "BBS: You have %d unread message%s in %d group%s. See @bbscan.", unread, unread == 1 ? "" : "s", count, count == 1 ? "" : "s");
    }
}

/** @brief The number of a destroyed player can be given to a new one, who must not have their messages */
void mod_bbs_destroy_player(dbref player __attribute__((unused)), dbref victim)
{
    BBS_DRAFT *draft = find_draft(victim);

    if (draft)
    {
        remove_draft(draft);
    }

    remove_signature(find_signature(victim));

    for (BBS_GROUP *group = groups; group; group = group->next)
    {
        if (group->owner == victim)
        {
            group->owner = GOD;
        }

        for (int i = 0; i < group->count; i++)
        {
            if (group->messages[i]->author == victim)
            {
                group->messages[i]->author = NOTHING;
            }
        }

        for (BBS_MEMBER **link = &group->members; *link; link = &(*link)->next)
        {
            if ((*link)->player == victim)
            {
                BBS_MEMBER *member = *link;

                *link = member->next;
                free_member(member);
                break;
            }
        }
    }
}

#define BBS_READS CA_NO_SLAVE
#define BBS_WRITES (CA_NO_SLAVE | CA_NO_GUEST)

static NAMETAB bbsig_sw[] = {
    {(char *)"clear", 1, CA_PUBLIC, BBS_SIG_CLEAR},
    {NULL, 0, 0, 0}};

CMDENT mod_bbs_cmdtable[] = {
    {(char *)"@bbread", NULL, BBS_READS, 0, CS_ONE_ARG | CS_INTERP, NULL, NULL, NULL, {.one_arg = do_bbread}},
    {(char *)"@bbcatchup", NULL, BBS_READS, 0, CS_ONE_ARG | CS_INTERP, NULL, NULL, NULL, {.one_arg = do_bbcatchup}},
    {(char *)"@bbscan", NULL, BBS_READS, 0, CS_NO_ARGS, NULL, NULL, NULL, {.no_args = do_bbscan}},
    {(char *)"@bblist", NULL, BBS_READS, 0, CS_NO_ARGS, NULL, NULL, NULL, {.no_args = do_bblist}},
    {(char *)"@bbsearch", NULL, BBS_READS, 0, CS_ONE_ARG | CS_INTERP, NULL, NULL, NULL, {.one_arg = do_bbsearch}},
    {(char *)"@bbleave", NULL, BBS_READS, 0, CS_ONE_ARG | CS_INTERP, NULL, NULL, NULL, {.one_arg = do_bbleave}},
    {(char *)"@bbjoin", NULL, BBS_READS, 0, CS_ONE_ARG | CS_INTERP, NULL, NULL, NULL, {.one_arg = do_bbjoin}},
    {(char *)"@bbnotify", NULL, BBS_READS, 0, CS_TWO_ARG | CS_INTERP, NULL, NULL, NULL, {.two_args = do_bbnotify}},
    {(char *)"@bbpost", NULL, BBS_WRITES, 0, CS_TWO_ARG | CS_INTERP, NULL, NULL, NULL, {.two_args = do_bbpost}},
    {(char *)"@bbwrite", NULL, BBS_WRITES, 0, CS_ONE_ARG | CS_INTERP, NULL, NULL, NULL, {.one_arg = do_bbwrite}},
    {(char *)"@bb", NULL, BBS_WRITES, 0, CS_ONE_ARG | CS_INTERP, NULL, NULL, NULL, {.one_arg = do_bbwrite}},
    {(char *)"@bbedit", NULL, BBS_WRITES, 0, CS_TWO_ARG | CS_INTERP, NULL, NULL, NULL, {.two_args = do_bbedit}},
    {(char *)"@bbproof", NULL, BBS_WRITES, 0, CS_NO_ARGS, NULL, NULL, NULL, {.no_args = do_bbproof}},
    /* As for an attribute, what a player types is kept without evaluation */
    {(char *)"@bbsig", bbsig_sw, BBS_WRITES, 0, CS_ONE_ARG, NULL, NULL, NULL, {.one_arg = do_bbsig}},
    {(char *)"@bbtoss", NULL, BBS_WRITES, 0, CS_NO_ARGS, NULL, NULL, NULL, {.no_args = do_bbtoss}},
    {(char *)"@bbremove", NULL, BBS_WRITES, 0, CS_ONE_ARG | CS_INTERP, NULL, NULL, NULL, {.one_arg = do_bbremove}},
    {(char *)"@bbmove", NULL, BBS_WRITES, 0, CS_ONE_ARG | CS_INTERP, NULL, NULL, NULL, {.one_arg = do_bbmove}},
    {(char *)"@bbtimeout", NULL, BBS_WRITES, 0, CS_TWO_ARG | CS_INTERP, NULL, NULL, NULL, {.two_args = do_bbtimeout}},
    {(char *)"@bbnewgroup", NULL, BBS_WRITES, 0, CS_ONE_ARG | CS_INTERP, NULL, NULL, NULL, {.one_arg = do_bbnewgroup}},
    {(char *)"@bbcleargroup", NULL, BBS_WRITES, 0, CS_ONE_ARG | CS_INTERP, NULL, NULL, NULL, {.one_arg = do_bbcleargroup}},
    {(char *)"@bblock", NULL, BBS_WRITES, 0, CS_TWO_ARG | CS_INTERP, NULL, NULL, NULL, {.two_args = do_bblock}},
    {(char *)"@bbwritelock", NULL, BBS_WRITES, 0, CS_TWO_ARG | CS_INTERP, NULL, NULL, NULL, {.two_args = do_bbwritelock}},
    {(char *)"@bbconfig", NULL, BBS_WRITES, 0, CS_TWO_ARG | CS_INTERP, NULL, NULL, NULL, {.two_args = do_bbconfig}},
    {(char *)NULL, NULL, 0, 0, 0, NULL, NULL, NULL, {NULL}}};

FUN mod_bbs_functable[] = {
    {"BBGROUPS", fun_bbgroups, 0, FN_VARARGS, CA_PUBLIC, NULL},
    {"BBGROUP", fun_bbgroup, 0, FN_VARARGS, CA_PUBLIC, NULL},
    {"BBMESSAGES", fun_bbmessages, 0, FN_VARARGS, CA_PUBLIC, NULL},
    {"BBMESSAGE", fun_bbmessage, 0, FN_VARARGS, CA_PUBLIC, NULL},
    {"BBPOST", fun_bbpost, 0, FN_VARARGS | FN_DBFX | FN_OUTFX, CA_NO_SLAVE | CA_NO_GUEST, NULL},
    {NULL, NULL, 0, 0, 0, NULL}};

/** @brief Start of the module: settings, commands, functions, powers and operations of the API */
void mod_bbs_init(void)
{
    use_server_version(&mod_bbs_version, "Bulletin board");
    mod_bbs_config.connect_scan = 1;
    mod_bbs_config.max_messages = 1000;
    register_powers("bbs", mod_bbs_powers);
    register_commands(mod_bbs_cmdtable);
    register_functions(mod_bbs_functable);
    register_operations("bbs", mod_bbs_operations);
}

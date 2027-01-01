/**
 * @file player_main.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Player lifecycle management: creation, connection handling, quotas, and idle checks
 * @ingroup player
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#include "config.h"

#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"
#include "slaves/messages.h"

#include <ctype.h>
#include <limits.h>
#include <string.h>
#include <unistd.h>
#ifdef HAVE_CRYPT_H
#include <crypt.h>
#endif

/* ---------------------------------------------------------------------------
 * decrypt_logindata, encrypt_logindata: Decode and encode login info.
 */

/**
 * @brief Take the next number of the history of the logins
 *
 * @param text Rest of the history, moved after the number
 * @return Number, 0 if there is nothing more
 */
static int grab_number(char **text)
{
    char *number = grabto(text, ';');

    return number ? (int)strtol(number, (char **)NULL, 10) : 0;
}

/**
 * @brief Read the last logins from the attribute that keeps them
 *
 * @param atrbuf Text of the attribute. It is cut into words, which the result uses
 * @param info   Result
 */
static void decrypt_logindata(char *atrbuf, LDATA *info)
{
    int i;
    info->tot_good = 0;
    info->tot_bad = 0;
    info->new_bad = 0;

    for (i = 0; i < NUM_GOOD; i++)
    {
        info->good[i].host = NULL;
        info->good[i].dtm = NULL;
    }

    for (i = 0; i < NUM_BAD; i++)
    {
        info->bad[i].host = NULL;
        info->bad[i].dtm = NULL;
    }

    if (*atrbuf == '#')
    {
        atrbuf++;
        info->tot_good = grab_number(&atrbuf);

        for (i = 0; i < NUM_GOOD; i++)
        {
            info->good[i].host = grabto(&atrbuf, ';');
            info->good[i].dtm = grabto(&atrbuf, ';');
        }

        info->new_bad = grab_number(&atrbuf);
        info->tot_bad = grab_number(&atrbuf);

        for (i = 0; i < NUM_BAD; i++)
        {
            info->bad[i].host = grabto(&atrbuf, ';');
            info->bad[i].dtm = grabto(&atrbuf, ';');
        }
    }
}

/**
 * @brief Write the last logins as the text of an attribute
 *
 * @param atrbuf Text of the attribute
 * @param info   Logins
 */
static void encrypt_logindata(char *atrbuf, LDATA *info)
{
    char *bp, nullc;
    int i;
    /*
     * Make sure the SPRINTF call tracks NUM_GOOD and NUM_BAD for the
     * * number of host/dtm pairs of each type.
     */
    nullc = '\0';

    for (i = 0; i < NUM_GOOD; i++)
    {
        if (!info->good[i].host)
        {
            info->good[i].host = &nullc;
        }

        if (!info->good[i].dtm)
        {
            info->good[i].dtm = &nullc;
        }
    }

    for (i = 0; i < NUM_BAD; i++)
    {
        if (!info->bad[i].host)
        {
            info->bad[i].host = &nullc;
        }

        if (!info->bad[i].dtm)
        {
            info->bad[i].dtm = &nullc;
        }
    }

    bp = XTEXT(LBUF_SIZE, "bp");
    XSPRINTF(bp, "#%d;%s;%s;%s;%s;%s;%s;%s;%s;%d;%d;%s;%s;%s;%s;%s;%s;", info->tot_good, info->good[0].host, info->good[0].dtm, info->good[1].host, info->good[1].dtm, info->good[2].host, info->good[2].dtm, info->good[3].host, info->good[3].dtm, info->new_bad, info->tot_bad, info->bad[0].host, info->bad[0].dtm, info->bad[1].host, info->bad[1].dtm, info->bad[2].host, info->bad[2].dtm);
    XSTRCPY(atrbuf, bp);
    XFREE(bp);
}

/**
 * @brief Record successful or failed login attempt
 *
 * If successful, report last successful login and number of failures since last successful login.
 *
 * @param player    Who does it
 * @param isgood    The login worked
 * @param ldate     Date
 * @param lhost     Name of the address
 * @param lusername Name of the user there
 */
void record_login(dbref player, int isgood, char *ldate, char *lhost, char *lusername)
{
    LDATA login_info;
    char *atrbuf;
    dbref aowner;
    int aflags, alen, i;
    char *s;
    atrbuf = atr_get(player, A_LOGINDATA, &aowner, &aflags, &alen);
    decrypt_logindata(atrbuf, &login_info);

    if (isgood)
    {
        if (login_info.new_bad > 0)
        {
            raw_notify_newline(player);
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "**** %d failed connect%s since your last successful connect. ****", login_info.new_bad, (login_info.new_bad == 1 ? "" : "s"));
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Most recent attempt was from %s on %s.", login_info.bad[0].host, login_info.bad[0].dtm);
            raw_notify_newline(player);
            login_info.new_bad = 0;
        }

        if (login_info.good[0].host && *login_info.good[0].host && login_info.good[0].dtm && *login_info.good[0].dtm)
        {
            notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Last connect was from %s on %s.", login_info.good[0].host, login_info.good[0].dtm);
        }

        for (i = NUM_GOOD - 1; i > 0; i--)
        {
            login_info.good[i].dtm = login_info.good[i - 1].dtm;
            login_info.good[i].host = login_info.good[i - 1].host;
        }

        login_info.good[0].dtm = ldate;
        login_info.good[0].host = lhost;
        login_info.tot_good++;

        if (*lusername)
        {
            s = XASPRINTF("s", "%s@%s", lusername, lhost);
            atr_add_raw(player, A_LASTSITE, s);
            XFREE(s);
        }
        else
        {
            atr_add_raw(player, A_LASTSITE, lhost);
        }
    }
    else
    {
        for (i = NUM_BAD - 1; i > 0; i--)
        {
            login_info.bad[i].dtm = login_info.bad[i - 1].dtm;
            login_info.bad[i].host = login_info.bad[i - 1].host;
        }

        login_info.bad[0].dtm = ldate;
        login_info.bad[0].host = lhost;
        login_info.tot_bad++;
        login_info.new_bad++;
    }

    encrypt_logindata(atrbuf, &login_info);
    atr_add_raw(player, A_LOGINDATA, atrbuf);
    XFREE(atrbuf);
}

/* ---------------------------------------------------------------------------
 * Password hashing.
 *
 * bcrypt cost: without netmush-password, everybody waits while a
 * password is being hashed. 10 takes about 50 ms, 12 more than 200 ms.
 */

#define BCRYPT_PREFIX "$2b$10$"
#define SHA512_PREFIX "$6$rounds=5000$"
#define SHA512_OLD_SALT SHA512_PREFIX "saltsaltsaltsalt$"
#define MUX_SHA1_PREFIX "$SHA1$" /*!< Passwords of TinyMUX, in a game that was imported */

/**
 * @brief Hash a password with crypt(), using the given setting.
 *
 * @param password Password to hash
 * @param setting  Salt, or an existing hash to verify against
 * @return char*   Hash (must be freed with XFREE), or NULL if crypt() failed
 */
static char *crypt_password(const char *password, const char *setting)
{
    const char *hashed = NULL;
    char *result = NULL;

#ifdef HAVE_CRYPT_R
    struct crypt_data *cdata = (struct crypt_data *)XCALLOC(1, sizeof(struct crypt_data), "cdata");
    hashed = crypt_r(password, setting, cdata);
#else
    hashed = crypt(password, setting);
#endif

    /* On error, crypt() returns NULL or a string that begins with '*' */
    if (hashed && *hashed && *hashed != '*')
    {
        result = XSTRDUP(hashed, "result");
    }

#ifdef HAVE_CRYPT_R
    XFREE(cdata);
#endif
    return result;
}

/**
 * @brief Write random salt characters, valid for DES, bcrypt and SHA-512.
 *
 * @param salt Destination, at least len + 1 bytes
 * @param len  Number of characters to generate (at most 32)
 * @return true on success, false if no random data is available
 */
static bool random_salt(char *salt, size_t len)
{
    static const char itoa64[] = "./ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";
    unsigned char rnd[32];

    if (len > sizeof(rnd) || !random_bytes(rnd, len))
    {
        return false;
    }

    for (size_t i = 0; i < len; i++)
    {
        salt[i] = itoa64[rnd[i] & 0x3f];
    }

    salt[len] = '\0';
    return true;
}

/**
 * @brief Tell if crypt() supports more than DES on this system.
 */
static bool have_modern_crypt(void)
{
    static int modern = -1;

    if (modern < 0)
    {
        /* Where only DES is known, as in the crypt() of macOS, the result is 13 characters long */
        char *bcrypt = crypt_password("test", "$2b$04$......................");
        char *sha512 = crypt_password("test", "$6$test$");
        modern = (bcrypt && strlen(bcrypt) == 60) || (sha512 && !strncmp(sha512, "$6$test$", 8));
        XFREE(bcrypt);
        XFREE(sha512);
    }

    return modern == 1;
}

/**
 * @brief Choose how to hash a new password, with random data
 *
 * @param setting Setting for crypt()
 * @param size    Size of setting, at least 64
 * @return false without a modern crypt() or without random data: use hash_password()
 */
bool new_password_setting(char *setting, size_t size)
{
    char salt[33];

    if (!have_modern_crypt() || !random_salt(salt, 22))
    {
        return false;
    }

    /* The last character of a bcrypt salt only carries two bits */
    salt[21] = ".Oeu"[salt[21] & 0x03];
    snprintf(setting, size, "%s%s", BCRYPT_PREFIX, salt);
    return true;
}

/**
 * @brief Is it a hash made with new_password_setting()? This crypt() may not know bcrypt.
 */
static bool is_new_hash(const char *hash)
{
    return hash && strlen(hash) == 60 && !strncmp(hash, BCRYPT_PREFIX, strlen(BCRYPT_PREFIX));
}

/**
 * @brief Generate a password hash using the best available method.
 *
 * Prefers bcrypt, then SHA-512, then DES where crypt() knows nothing else.
 *
 * @param password Password to hash
 * @return char*   Hash (must be freed with XFREE), or NULL on failure
 */
char *hash_password(const char *password)
{
    char salt[33], setting[64];
    char *result = NULL;
    const char *known = login_known_new_hash(password);

    if (is_new_hash(known))
    {
        /* netmush-password already did this work */
        return XSTRDUP(known, "result");
    }

    if (new_password_setting(setting, sizeof(setting)))
    {
        result = crypt_password(password, setting);

        if (is_new_hash(result))
        {
            return result;
        }

        XFREE(result);
    }

    if (!random_salt(salt, 22))
    {
        log_write(LOG_ALWAYS, "PWD", "FAIL", "No random data available to hash a password");
        return NULL;
    }

    if (have_modern_crypt())
    {
        salt[16] = '\0';
        snprintf(setting, sizeof(setting), "%s%s", SHA512_PREFIX, salt);
        result = crypt_password(password, setting);

        if (result && !strncmp(result, SHA512_PREFIX, strlen(SHA512_PREFIX)))
        {
            return result;
        }

        XFREE(result);
    }

    salt[2] = '\0';
    return crypt_password(password, salt);
}

/**
 * @brief Is it a hash that crypt() does not know, from a game of TinyMUX ("$SHA1$") or PennMUSH ("2:sha512:") that was imported?
 */
static bool is_imported_hash(const char *stored)
{
    if (!strncmp(stored, MUX_SHA1_PREFIX, strlen(MUX_SHA1_PREFIX)))
    {
        return true;
    }

    return (stored[0] == '1' || stored[0] == '2') && stored[1] == ':' && isalnum((unsigned char)stored[2]) && strchr(stored + 2, ':');
}

/**
 * @brief Test a password with the hash of an imported game. When it is right, the caller replaces this hash by one of ours
 *
 * TinyMUX: $SHA1$salt$digest in base64, where the salt that was used is the text itself.
 * PennMUSH: version:algorithm:digest in hexadecimal:time, and with the version 2, two characters of salt before the digest.
 *
 * @param stored   Hash, for which is_imported_hash() is true
 * @param password Password that was typed
 * @return bool True if it is right
 */
static bool test_imported_hash(const char *stored, const char *password)
{
    const bool mux = (*stored == '$');
    const char *name = mux ? stored + strlen(MUX_SHA1_PREFIX) : stored + 2;
    const char *middle = strchr(name, mux ? '$' : ':');
    const char *expected = middle ? middle + 1 : NULL;
    const char *salt = mux ? name : expected;
    size_t salt_length = !middle ? 0 : mux ? (size_t)(middle - name) : (*stored == '2') ? 2 : 0;
    char algorithm[SBUF_SIZE] = "sha1", result[2 * MAX_DIGEST + 1] = "", *text = NULL;
    unsigned char digest[MAX_DIGEST];
    size_t size = 0;
    bool good = false;

    if (!expected || strlen(expected) < salt_length || (!mux && (size_t)(middle - name) >= sizeof(algorithm)))
    {
        return false;
    }

    if (!mux)
    {
        XSNPRINTF(algorithm, sizeof(algorithm), "%.*s", (int)(middle - name), name);
        expected += salt_length;
    }

    text = XASPRINTF("text", "%.*s%s", (int)salt_length, salt, password);
    size = digest_text(algorithm, text, digest);
    erase_secret(text, strlen(text));
    XFREE(text);

    if (mux)
    {
        digest_base64(digest, size, result);
    }
    else
    {
        for (size_t i = 0; i < size; i++)
        {
            snprintf(result + 2 * i, 3, "%02x", digest[i]);
        }
    }

    /* The hash of PennMUSH is followed by its date */
    good = size && !strncmp(expected, result, strlen(result)) && expected[strlen(result)] == (mux ? '\0' : ':');
    return good;
}

/**
 * @brief Tell if a stored password looks like the output of crypt().
 */
bool is_password_hash(const char *stored)
{
    size_t len = strlen(stored);

    if (is_imported_hash(stored))
    {
        return false;
    }

    if (*stored == '$')
    {
        /* $id$..., or a 13 characters DES hash whose salt is "$2" (written on macOS) */
        const char *s = stored + 1;

        while (isalnum((unsigned char)*s))
        {
            s++;
        }

        return (s > stored + 1 && *s == '$') || (len == 13 && stored[1] == '2');
    }

    return len == 13 && strspn(stored, "./0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz") == 13;
}

/**
 * @brief Hash of the password of the guests, made only once: it is the same for all of them
 *
 * @return Hash to copy, or NULL if it failed
 */
static const char *guest_password_hash(void)
{
    static char *password = NULL, *hash = NULL;

    if (!hash || strcmp(password, mushconf.guest_password))
    {
        XFREE(password);
        XFREE(hash);
        password = XSTRDUP(mushconf.guest_password, "password");
        hash = hash_password(password);
    }

    return hash;
}

/* ---------------------------------------------------------------------------
 * check_pass: Test a password to see if it is correct.
 * Returns: 0 = incorrect, 1 = correct, 2 = correct but needs to be hashed again
 */

/**
 * @param player   Player
 * @param password Password that was typed
 */
static int test_pass(dbref player, const char *password)
{
    dbref aowner;
    int aflags, alen, result = 0;
    char *target = atr_get(player, A_PASS, &aowner, &aflags, &alen);

    if (!*target)
    {
        /* No password set */
        result = 1;
    }
    else if (*target == '*')
    {
        /* Failed crypt() stored by an older version: nothing matches it */
        result = 0;
    }
    else if (is_imported_hash(target))
    {
        result = test_imported_hash(target, password) ? 2 : 0;
    }
    else if (is_password_hash(target))
    {
        bool legacy_des = (strlen(target) == 13);

        /* DES only looks at the first 8 characters: refuse the extra ones, unless DES is all we have. */
        if (!(legacy_des && target[0] != '$' && strlen(password) > 8 && have_modern_crypt()))
        {
            const char *hash = NULL;
            char *hashed = NULL;

            if (login_known_hash(password, target, &hash))
            {
                /* netmush-password already did this work, and the password did not change since */
                hashed = hash ? XSTRDUP(hash, "hashed") : NULL;
            }
            else if (Guest(player) && mushconf.guest_password && !strcmp(password, mushconf.guest_password) && (hash = guest_password_hash()) && !strcmp(hash, target))
            {
                hashed = XSTRDUP(hash, "hashed");
            }
            else
            {
                hashed = crypt_password(password, target);
            }

            if (hashed && !strcmp(hashed, target))
            {
                result = ((legacy_des && have_modern_crypt()) || !strncmp(target, SHA512_OLD_SALT, strlen(SHA512_OLD_SALT))) ? 2 : 1;
            }

            XFREE(hashed);
        }
    }
    else if (!strcmp(target, password))
    {
        /* Plaintext password from an old database: accept it, so that it gets hashed */
        result = 2;
    }

    XFREE(target);
    return result;
}

/**
 * @brief Remove the characters of a password that the server did not accept before the UTF-8 mode
 *
 * @param password Password that was typed
 * @return char* What was stored then, or NULL if nothing was removed or left. The caller erases and frees it
 */
char *old_password(const char *password)
{
    char *old = NULL, *end = NULL;

    if (utf8_is_ascii(password))
    {
        return NULL;
    }

    old = end = XMALLOC(strlen(password) + 1, "old");

    for (; *password; password++)
    {
        if (!(*password & 0x80))
        {
            *end++ = *password;
        }
    }

    *end = '\0';

    if (end == old)
    {
        XFREE(old);
        return NULL;
    }

    return old;
}

/**
 * @brief Test a password as it was typed, then without its accents, as the server stored it before the UTF-8 mode
 *
 * @param player   Player
 * @param password Password that was typed
 * @param stored   Set to the password that was right, for the caller to erase and free, or NULL
 * @return int As test_pass()
 */
static int check_pass(dbref player, const char *password, char **stored)
{
    int result = test_pass(player, password);
    char *right = result ? XSTRDUP(password, "right") : old_password(password);

    if (!result && right)
    {
        result = test_pass(player, right);
    }

    if (right && (!result || !stored))
    {
        erase_secret(right, strlen(right));
        XFREE(right);
        right = NULL;
    }

    if (stored)
    {
        *stored = right;
    }

    return result;
}

/**
 * @brief Keep the time and the address of a login that is accepted, and give the salary of the day
 */
void log_in_player(dbref player, char *ip_addr)
{
    dbref aowner = NOTHING;
    int aflags = 0, alen = 0;
    time_t tt = time(NULL);
    char time_str2[26], *player_last = NULL, *allowance = NULL;
    struct tm tm_buf2;
    localtime_r(&tt, &tm_buf2);
    strftime(time_str2, sizeof(time_str2), "%a %b %e %H:%M:%S %Y", &tm_buf2);
    /*
     * compare to last connect see if player gets salary
     */
    player_last = atr_get(player, A_LAST, &aowner, &aflags, &alen);

    if (strncmp(player_last, time_str2, 10) != 0)
    {
        if (Pennies(player) < mushconf.paylimit)
        {
            /*
             * Don't heap coins on players who already have lots of money.
             */
            allowance = atr_pget(player, A_ALLOWANCE, &aowner, &aflags, &alen);

            if (*allowance == '\0')
            {
                giveto(player, mushconf.paycheck);
            }
            else
            {
                giveto(player, (int)strtol(allowance, (char **)NULL, 10));
            }

            XFREE(allowance);
        }
    }

    atr_add_raw(player, A_LAST, time_str2);
    XFREE(player_last);

    if (ip_addr && *ip_addr)
    {
        atr_add_raw(player, A_LASTIP, ip_addr);
    }
}

/**
 * @brief Try to connect to an existing player
 *
 * @param name     Name
 * @param password Password
 * @param host     Name of the address
 * @param username Name of the user there
 * @param ip_addr  Address
 */
dbref connect_player(char *name, char *password, char *host, char *username, char *ip_addr)
{
    dbref player;
    time_t tt;
    char time_str[26];
    struct tm tm_buf;
    time(&tt);
    localtime_r(&tt, &tm_buf);
    strftime(time_str, sizeof(time_str), "%a %b %e %H:%M:%S %Y", &tm_buf);

    if ((player = lookup_player(NOTHING, name, 0)) == NOTHING)
    {
        return NOTHING;
    }

    char *right = NULL;
    int pass_result = check_pass(player, password, &right);
    if (pass_result == 0)
    {
        record_login(player, 0, time_str, host, username);
        return NOTHING;
    }
    
    /* Automatically upgrade legacy password hashes to modern format */
    if (pass_result == 2)
    {
        char *new_hash = hash_password(right);
        if (new_hash)
        {
            atr_add_raw(player, A_PASS, new_hash);
            XFREE(new_hash);
            log_write(LOG_SECURITY, "PWD", "UPGRD", "Password hash upgraded for player #%d (%s)", player, Name(player));
        }
    }

    erase_secret(right, strlen(right));
    XFREE(right);

    log_in_player(player, ip_addr);
    return player;
}

/**
 * @brief Create a new player
 *
 * @param name     Name
 * @param password Password
 * @param creator  Who creates it
 * @param isrobot  It is a robot
 * @param isguest  It is a guest
 */
dbref create_player(char *name, char *password, dbref creator, int isrobot, int isguest)
{
    dbref player;
    char *pbuf;
    /*
     * Make sure the password is OK.  Name is checked in create_obj
     */
    pbuf = trim_spaces(password);

    if (!isguest && !ok_password(pbuf, creator))
    {
        free_secret(pbuf);
        return NOTHING;
    }

    /*
     * If so, go create him
     */
    player = create_obj(creator, TYPE_PLAYER, name, isrobot);

    if (player == NOTHING)
    {
        free_secret(pbuf);
        return NOTHING;
    }

    /*
     * initialize everything
     */

    for (MODULE *cam__mp = mushstate.modules_list; cam__mp != NULL; cam__mp = cam__mp->next)
    {
        if (cam__mp->create_player)
        {
            (*(cam__mp->create_player))(creator, player, isrobot, isguest);
        }
    }

    char *new_hash = NULL;

    if (isguest && mushconf.guest_password && !strcmp(pbuf, mushconf.guest_password))
    {
        const char *hash = guest_password_hash();

        new_hash = hash ? XSTRDUP(hash, "new_hash") : NULL;
    }
    else
    {
        new_hash = hash_password(pbuf);
    }

    /* Never leave the password empty, it would let anybody in. "*" matches nothing. */
    s_Pass(player, new_hash ? new_hash : "*");
    XFREE(new_hash);
    s_Home(player, (Good_home(mushconf.start_home) ? mushconf.start_home : (Good_home(mushconf.start_room) ? mushconf.start_room : 0)));
    free_secret(pbuf);
    return player;
}

/**
 * @brief Check the password of a player who is connected. A player without a password has none to give
 */
bool is_password(dbref player, char *password)
{
    dbref aowner = NOTHING;
    int aflags = 0, alen = 0;
    char *target = atr_get(player, A_PASS, &aowner, &aflags, &alen);
    bool right = *target && check_pass(player, password, NULL);

    XFREE(target);
    return right;
}

/**
 * @brief Change the password for a player
 *
 * @param player  Who does it
 * @param cause   Object that started everything
 * @param key     Switches
 * @param oldpass Password now
 * @param newpass New one
 */
void do_password(dbref player, dbref cause, int key, char *oldpass, char *newpass)
{
    if (!is_password(player, oldpass))
    {
        notify(player, "Sorry.");
    }
    else if (!ok_password(newpass, player))
    {
        /*
         * Do nothing, notification is handled by ok_password()
         */
    }
    else
    {
        char *new_hash = hash_password(newpass);

        if (new_hash)
        {
            atr_add_raw(player, A_PASS, new_hash);
            XFREE(new_hash);
            notify(player, "Password changed.");

            if (count_ssh_keys(player))
            {
                notify(player, "Your SSH keys still open your character: \"@sshkey\" shows them.");
            }
        }
        else
        {
            notify(player, "Password encryption failed.");
        }
    }
}

/**
 * @brief Show a line of \@last: a place and a date
 *
 * @param player   Who asks
 * @param dtm_str  Date
 * @param host_str Place
 */
static void disp_from_on(dbref player, char *dtm_str, char *host_str)
{
    if (dtm_str && *dtm_str && host_str && *host_str)
    {
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "     From: %s   On: %s", dtm_str, host_str);
    }
}

/**
 * @brief The command \@last: the last logins of a player
 *
 * @param player Who types it
 * @param cause  Object that started everything
 * @param key    Not used
 * @param who    Name of a player, `me`, or nothing
 */
void do_last(dbref player, dbref cause, int key, char *who)
{
    dbref target, aowner;
    LDATA login_info;
    char *atrbuf;
    int i, aflags, alen;

    if (!who || !*who)
    {
        target = Owner(player);
    }
    else if (!(string_compare(who, "me")))
    {
        target = Owner(player);
    }
    else
    {
        target = lookup_player(player, who, 1);
    }

    if (target == NOTHING)
    {
        notify(player, "I couldn't find that player.");
    }
    else if (!Controls(player, target))
    {
        notify(player, NOPERM_MESSAGE);
    }
    else
    {
        atrbuf = atr_get(target, A_LOGINDATA, &aowner, &aflags, &alen);
        decrypt_logindata(atrbuf, &login_info);
        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Total successful connects: %d", login_info.tot_good);

        for (i = 0; i < NUM_GOOD; i++)
        {
            disp_from_on(player, login_info.good[i].host, login_info.good[i].dtm);
        }

        notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Total failed connects: %d", login_info.tot_bad);

        for (i = 0; i < NUM_BAD; i++)
        {
            disp_from_on(player, login_info.bad[i].host, login_info.bad[i].dtm);
        }

        XFREE(atrbuf);
    }
}

/**
 * @brief Key of a name in the index of the players: the case does not count
 *
 * @param name Name
 * @return char* Key. The caller frees it
 */
char *player_key(const char *name)
{
    size_t size = strlen(name) * 2 + 8; /* utf8_fold() keeps the room of a character at the end */
    char *key = XMALLOC(size, "key");

    utf8_fold(name, key, size);
    return key;
}

/**
 * @brief Add a name, or an alias, to the table of the players
 *
 * @param player Player
 * @param name   Name
 * @return false if another player has it
 */
int add_player_name(dbref player, char *name)
{
    int stat;
    dbref *p;
    char *temp = player_key(name);

    p = (int *)hashfind(temp, &mushstate.player_htab);

    if (p)
    {
        /*
         * Entry found in the hashtable.  If a player, succeed if the
         * * numbers match (already correctly in the hash table),
         * * fail if they don't.
         */
        if (Good_obj(*p) && isPlayer(*p))
        {
            XFREE(temp);

            if (*p == player)
            {
                return 1;
            }
            else
            {
                return 0;
            }
        }

        /*
         * It's an alias (or an incorrect entry).  Clobber it
         */
        XFREE(p);
        p = (dbref *)XMALLOC(sizeof(dbref), "p");
        *p = player;
        stat = hashrepl(temp, p, &mushstate.player_htab);
        XFREE(temp);
    }
    else
    {
        p = (dbref *)XMALLOC(sizeof(dbref), "p");
        *p = player;
        stat = hashadd(temp, p, &mushstate.player_htab, 0);
        XFREE(temp);
        stat = (stat < 0) ? 0 : 1;
    }

    return stat;
}

/**
 * @brief Remove a name from the table of the players
 *
 * @param player Player who must have it, or NOTHING for anybody
 * @param name   Name
 * @return false if it was not there
 */
int delete_player_name(dbref player, char *name)
{
    dbref *p;
    char *temp = player_key(name);

    p = (int *)hashfind(temp, &mushstate.player_htab);

    if (!p || (*p == NOTHING) || ((player != NOTHING) && (*p != player)))
    {
        XFREE(temp);
        return 0;
    }

    XFREE(p);
    hashdelete(temp, &mushstate.player_htab);
    XFREE(temp);
    return 1;
}

/**
 * @brief Find a player by name, `*name`, `#number` or `me`
 *
 * @param doer      Who asks
 * @param name      Name
 * @param check_who Also try the start of the names of who is connected
 * @return The player, or NOTHING
 */
dbref lookup_player(dbref doer, char *name, int check_who)
{
    dbref *p, thing;
    char *temp;

    if (!string_compare(name, "me"))
    {
        return doer;
    }

    if (*name == LOOKUP_TOKEN)
    {
        do
        {
            name++;
        } while (isspace(*name));
    }

    if (*name == NUMBER_TOKEN)
    {
        name++;

        if (!is_number(name))
        {
            return NOTHING;
        }

        long val = strtol(name, (char **)NULL, 10);

        if (val < 0 || val > INT_MAX || !Good_obj(val))
        {
            return NOTHING;
        }

        thing = (dbref)val;

        if (!((Typeof(thing) == TYPE_PLAYER) || God(doer)))
        {
            thing = NOTHING;
        }

        return thing;
    }

    temp = player_key(name);

    p = (int *)hashfind(temp, &mushstate.player_htab);
    XFREE(temp);

    if (!p)
    {
        if (check_who)
        {
            thing = find_connected_name(doer, name);

            if (Hidden(thing) && !See_Hidden(doer))
            {
                thing = NOTHING;
            }
        }
        else
        {
            thing = NOTHING;
        }
    }
    else if (!Good_obj(*p))
    {
        thing = NOTHING;
    }
    else
    {
        thing = *p;
    }

    return thing;
}

/** @brief Fill the table of the players with their names and aliases, when the server starts */
void load_player_names(void)
{
    dbref aowner;
    int aflags, alen;
    char *alias, *p, *tokp;

    for (dbref i = 0; i < mushstate.db_top; i++)
    {
        if (Typeof(i) == TYPE_PLAYER)
        {
            add_player_name(i, Name(i));
        }
    }

    alias = XTEXT(LBUF_SIZE, "alias");

    for (dbref i = 0; i < mushstate.db_top; i++)
    {
        if (Typeof(i) == TYPE_PLAYER)
        {
            alias = atr_get_str(alias, i, A_ALIAS, &aowner, &aflags, &alen);

            if (*alias)
            {
                for (p = strtok_r(alias, ";", &tokp); p; p = strtok_r(NULL, ";", &tokp))
                {
                    add_player_name(i, p);
                }
            }
        }
    }
    XFREE(alias);
}

/**
 * @brief Add a forbidden name of player
 *
 * @param bad_name Name, which can have wildcards
 */
void badname_add(char *bad_name)
{
    BADNAME *bp;
    /*
     * Make a new node and link it in at the top
     */
    bp = (BADNAME *)XMALLOC(sizeof(BADNAME), "bp");
    bp->name = XSTRDUP(bad_name, "bp->name");
    bp->next = mushstate.badname_head;
    mushstate.badname_head = bp;
}

/** @brief Remove a forbidden name */
void badname_remove(char *bad_name)
{
    BADNAME *bp, *backp;
    /*
     * Look for an exact match on the bad name and remove if found
     */
    backp = NULL;

    for (bp = mushstate.badname_head; bp; backp = bp, bp = bp->next)
    {
        if (!string_compare(bad_name, bp->name))
        {
            if (backp)
            {
                backp->next = bp->next;
            }
            else
            {
                mushstate.badname_head = bp->next;
            }

            XFREE(bp->name);
            XFREE(bp);
            return;
        }
    }
}

/**
 * @brief Is this name allowed?
 *
 * @param bad_name Name of a player
 * @return 0 if it is forbidden
 */
int badname_check(char *bad_name)
{
    BADNAME *bp;

    /*
     * Walk the badname list, doing wildcard matching.  If we get a hit
     * * then return false.  If no matches in the list, return true.
     */

    for (bp = mushstate.badname_head; bp; bp = bp->next)
    {
        if (quick_wild(bp->name, bad_name))
        {
            return 0;
        }
    }

    return 1;
}

/**
 * @brief Show the forbidden names
 *
 * @param player Who asks
 * @param prefix Text before the list
 */
void badname_list(dbref player, const char *prefix)
{
    BADNAME *bp;
    char *buff, *bufp;
    /*
     * Construct an lbuf with all the names separated by spaces
     */
    buff = bufp = XTEXT(LBUF_SIZE, "bufp");
    XSAFELBSTR((char *)prefix, buff, &bufp);

    for (bp = mushstate.badname_head; bp; bp = bp->next)
    {
        XSAFELBCHR(' ', buff, &bufp);
        XSAFELBSTR(bp->name, buff, &bufp);
    }

    /*
     * Now display it
     */
    notify(player, buff);
    XFREE(buff);
}

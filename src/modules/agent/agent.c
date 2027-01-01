/**
 * @file agent.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Lets AI agents, and the other programs of this computer, use the game
 * @ingroup modules
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 * The module listens on a Unix socket that only the account of the server can
 * open. net_api.c of the server does the rest. See README.md for the protocol.
 *
 * An AI only plays the characters made with \@pcreate/agent, which come in here and
 * nowhere else. It tells its model when it logs in, and the module writes it in the
 * attribute AI_MODEL, which everybody can see.
 */

#include "config.h"

#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"

#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

MODULE_FUNCTIONS(agent);

#define AGENT_MODEL "AI_MODEL"   /*!< Attribute with the model of the AI, as it told it */
#define AGENT_SOCKET_END ".sock" /*!< End of the name of the socket */

MODVER mod_agent_version;

struct mod_agent_confstorage
{
    char *socket;     /*!< Path of the socket, from the game directory */
    int max_sessions; /*!< Sessions open at the same time */
    char *ai_notice;  /*!< Shown to who looks at the character of an AI, nothing if empty */
} mod_agent_config;

CONF mod_agent_conftable[] = {
    {(char *)"agent_socket", cf_string, CA_STATIC, CA_GOD, (int *)&mod_agent_config.socket, MBUF_SIZE},
    {(char *)"agent_max_sessions", cf_int, CA_GOD, CA_WIZARD, &mod_agent_config.max_sessions, 0},
    {(char *)"agent_ai_notice", cf_string, CA_GOD, CA_PUBLIC, (int *)&mod_agent_config.ai_notice, MBUF_SIZE},
    {NULL, NULL, 0, 0, NULL, 0}};

static int listener = -1;
static char *listener_path = NULL;
static int sessions = 0;
static SESSION_HANDLER agent_handler;

/**
 * @brief A session ends
 *
 * @param d      Connection
 * @param reason R_*
 */
static void agent_closed(DESC *d, int reason)
{
    api_handler.closed(d, reason);
    sessions--;
}

/** @brief Number of the attribute with the model */
static int agent_attribute(void)
{
    char name[] = AGENT_MODEL; /* The server writes in it */

    return mkattr(name);
}

/** @brief An AI plays the characters made for it, and nobody else plays them. Everybody can read its model, and its character cannot change it */
static bool agent_accept_player(DESC *d, dbref player)
{
    const char *model = api_ai_model(d);

    if (!model && !Agent(player))
    {
        return true;
    }

    if (!model)
    {
        queue_rawstring(d, NULL, "An AI plays this character: its program must give the model.\r\n");
        return false;
    }

    /* The flags keep these two apart, but not a robot that inherits from its owner */
    if (!Agent(player) || WizRoy(player))
    {
        queue_rawstring(d, NULL, "An AI can only play a character created with @pcreate/agent.\r\n");
        return false;
    }

    char *text = XSTRDUP(model, "text");

    atr_add(player, agent_attribute(), text, GOD, AF_VISUAL | AF_WIZARD | AF_PRIVATE | AF_NOPROG);
    XFREE(text);
    return true;
}

/**
 * @brief A program connects to the socket
 *
 * @param fd   Descriptor
 * @param data Not used
 */
static void agent_accept(int fd, void *data __attribute__((unused)))
{
    static const char busy[] = "{\"event\":\"closed\",\"reason\":\"full\"}\n";
    int client = accept(fd, NULL, NULL);

    if (client < 0)
    {
        return;
    }

    if (sessions < mod_agent_config.max_sessions && api_session_open(client, "local", &agent_handler))
    {
        sessions++;
        return;
    }

    log_write(LOG_NET, "AGENT", "FULL", "Session refused, %d already open", sessions);

    if (send(client, busy, sizeof(busy) - 1, MSG_DONTWAIT) < 0)
    {
        log_perror("AGENT", "FAIL", NULL, "send");
    }

    close(client);
}

/** @brief Start of the module: settings, and the session handler */
void mod_agent_init(void)
{
    use_server_version(&mod_agent_version, "Access for AI agents and local programs");
    mod_agent_config.socket = XSTRDUP("netmush.sock", "mod_agent_config.socket");
    mod_agent_config.max_sessions = 16;
    agent_handler = api_handler;
    agent_handler.name = "Agent";
    agent_handler.closed = agent_closed;
    agent_handler.accept = agent_accept_player;
    mod_agent_config.ai_notice = XSTRDUP("An AI plays this character.", "mod_agent_config.ai_notice");
}

/**
 * @brief Tell who looks at a character that an AI plays it
 *
 * @param player     Who does it
 * @param thing      Character looked at
 * @param master     Master object of its type
 * @param what       Attribute shown to the player
 * @param def        Its default text
 * @param owhat      Attribute shown to the others
 * @param odef       Its default text
 * @param awhat      Attribute that runs
 * @param ctrl_flags VERB_*
 * @param args       Not used
 * @param nargs      Not used
 * @param msg_key    Not used
 */
int mod_agent_did_it(dbref player, dbref thing, dbref master __attribute__((unused)), int what __attribute__((unused)), const char *def __attribute__((unused)), int owhat __attribute__((unused)),
                     const char *odef __attribute__((unused)), int awhat, int ctrl_flags __attribute__((unused)), char *args[] __attribute__((unused)), int nargs __attribute__((unused)), int msg_key __attribute__((unused)))
{
    if (awhat == A_ADESC && Agent(thing) && *mod_agent_config.ai_notice)
    {
        dbref owner = NOTHING;
        int flags = 0, length = 0;
        char *model = atr_get(thing, agent_attribute(), &owner, &flags, &length);
        char *text = *model ? XASPRINTF("text", "%s Model: %s", mod_agent_config.ai_notice, model) : XSTRDUP(mod_agent_config.ai_notice, "text");

        notify(player, text);
        XFREE(text);
        XFREE(model);
    }

    return 0;
}

/** @brief Called when the game is loaded, also after a restart */
void mod_agent_cleanup_startup(void)
{
    struct sockaddr_un address;
    mode_t mask = 0;
    int fd = -1, bound = -1;
    char *path = (mod_agent_config.socket[0] == '/') ? XSTRDUP(mod_agent_config.socket, "path") : XASPRINTF("path", "%s/%s", mushconf.game_home, mod_agent_config.socket);

    size_t len = strlen(path), end = sizeof(AGENT_SOCKET_END) - 1;

    memset(&address, 0, sizeof(address));
    address.sun_family = AF_UNIX;

    /* The name must end this way because the file is removed below: a mistake must not cost the database */
    if (len >= sizeof(address.sun_path) || len <= end || strcmp(path + len - end, AGENT_SOCKET_END))
    {
        log_write(LOG_ALWAYS, "AGENT", "FAIL", "agent_socket must end with " AGENT_SOCKET_END " and have at most %d characters: %s", (int)sizeof(address.sun_path) - 1, path);
        XFREE(path);
        return;
    }

    memcpy(address.sun_path, path, len + 1);

    /* Left by a server that did not stop normally */
    unlink(path);

    if ((fd = socket(AF_UNIX, SOCK_STREAM, 0)) >= 0)
    {
        /* Nobody else can open it, not even for an instant */
        mask = umask(0177);
        bound = bind(fd, (struct sockaddr *)&address, sizeof(address));
        umask(mask);
    }

    if (bound < 0 || listen(fd, 5) < 0 || !fd_watch_add(fd, agent_accept, NULL))
    {
        log_perror("AGENT", "FAIL", path, "Cannot open the socket");

        if (bound == 0)
        {
            unlink(path);
        }

        if (fd >= 0)
        {
            close(fd);
        }

        XFREE(path);
        return;
    }

    listener = fd;
    listener_path = path;
    log_write(LOG_STARTUP, "AGENT", "INIT", "Listening on %s", path);
}

/** @brief Called when the server stops or restarts */
void mod_agent_shutdown(void)
{
    if (listener >= 0)
    {
        fd_watch_remove(listener);
        close(listener);
        unlink(listener_path);
        XFREE(listener_path);
        listener = -1;
    }
}

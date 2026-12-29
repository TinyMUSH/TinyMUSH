/**
 * @file api.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Lets local programs use the game without Telnet
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2025 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 * The module listens on a Unix socket that only the account of the server can
 * open. net_api.c of the server does the rest. See README.md for the protocol.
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

#define API_SOCKET_END ".sock" /*!< End of the name of the socket */

MODVER mod_api_version = {
    .version = "1.0.0.0",
    .author = "TinyMUSH development team",
    .email = "tinymush@googlegroups.com",
    .url = "https://github.com/TinyMUSH/",
    .description = "API for local programs",
    .copyright = "Copyright (C) 1989-2025 TinyMUSH development team",
};

struct mod_api_confstorage
{
    char *socket;     /*!< Path of the socket, from the game directory */
    int max_sessions; /*!< Sessions open at the same time */
} mod_api_config;

CONF mod_api_conftable[] = {
    {(char *)"api_socket", cf_string, CA_STATIC, CA_GOD, (int *)&mod_api_config.socket, MBUF_SIZE},
    {(char *)"api_max_sessions", cf_int, CA_GOD, CA_WIZARD, &mod_api_config.max_sessions, 0},
    {NULL, NULL, 0, 0, NULL, 0}};

static int listener = -1;
static char *listener_path = NULL;
static int sessions = 0;
static SESSION_HANDLER module_handler; /*!< The one of the API, with what this module adds */

static void module_closed(DESC *d, int reason)
{
    api_handler.closed(d, reason);
    sessions--;
}

/** @brief A program connects to the socket */
static void _api_accept(int fd, void *data __attribute__((unused)))
{
    static const char busy[] = "{\"event\":\"closed\",\"reason\":\"full\"}\n";
    int client = accept(fd, NULL, NULL);

    if (client < 0)
    {
        return;
    }

    if (sessions < mod_api_config.max_sessions && api_session_open(client, "api", &module_handler))
    {
        sessions++;
        return;
    }

    log_write(LOG_NET, "API", "FULL", "Session refused, %d already open", sessions);

    if (send(client, busy, sizeof(busy) - 1, MSG_DONTWAIT) < 0)
    {
        log_perror("API", "FAIL", NULL, "send");
    }

    close(client);
}

/* ---------------------------------------------------------------------------
 * Start and stop
 */

void mod_api_init(void)
{
    mod_api_config.socket = XSTRDUP("netmush.sock", "mod_api_config.socket");
    mod_api_config.max_sessions = 16;
    module_handler = api_handler;
    module_handler.closed = module_closed;
}

/** @brief Called when the game is loaded, also after a restart */
void mod_api_cleanup_startup(void)
{
    struct sockaddr_un address;
    mode_t mask = 0;
    int fd = -1, bound = -1;
    char *path = (mod_api_config.socket[0] == '/') ? XSTRDUP(mod_api_config.socket, "path") : XASPRINTF("path", "%s/%s", mushconf.game_home, mod_api_config.socket);

    size_t len = strlen(path), end = sizeof(API_SOCKET_END) - 1;

    memset(&address, 0, sizeof(address));
    address.sun_family = AF_UNIX;

    /* The name must end this way because the file is removed below: a mistake must not cost the database */
    if (len >= sizeof(address.sun_path) || len <= end || strcmp(path + len - end, API_SOCKET_END))
    {
        log_write(LOG_ALWAYS, "API", "FAIL", "api_socket must end with " API_SOCKET_END " and have at most %d characters: %s", (int)sizeof(address.sun_path) - 1, path);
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

    if (bound < 0 || listen(fd, 5) < 0 || !fd_watch_add(fd, _api_accept, NULL))
    {
        log_perror("API", "FAIL", path, "Cannot open the socket");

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
    log_write(LOG_STARTUP, "API", "INIT", "Listening on %s", path);
}

/** @brief Called when the server stops or restarts */
void mod_api_shutdown(void)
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

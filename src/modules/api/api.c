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
 * open. Requests, responses and events are JSON objects, one by line. See
 * README.md for the protocol.
 */

#include "config.h"

#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"

#include "api_json.h"
#include "api_requests.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

#define API_PROTOCOL 1                        /*!< Changes if old clients would fail */
#define API_SOCKET_END ".sock"                /*!< End of the name of the socket */
#define API_LINE_MAX (4 * LBUF_SIZE)          /*!< Longest request */
#define API_ID_MAX 64                         /*!< Longest id */
#define API_INPUT_MAX (1024 * 1024)           /*!< Requests that wait for the previous ones */
#define API_OUTPUT_MAX (1024 * 1024)          /*!< Longest output of a command */
#define API_EVENT_MAX (2 * LBUF_SIZE)         /*!< Longest line in an event */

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

typedef enum api_wait
{
    WAIT_NOTHING, /*!< Ready for the next request */
    WAIT_COMMAND, /*!< A command is queued or running */
    WAIT_LOGIN,   /*!< The same, for a login */
    WAIT_REQUEST  /*!< The same, for another operation */
} API_WAIT;

typedef struct api_session
{
    TEXT input;              /*!< Requests not handled yet */
    TEXT output;             /*!< Output of the command */
    TEXT event;              /*!< Line of an event, until its end */
    char id[API_ID_MAX + 1]; /*!< Id of the request, as received */
    JSON_OBJECT request;     /*!< Request that waits, with WAIT_REQUEST */
    const API_OPERATION *operation;
    TEXT reply;              /*!< Its result */
    bool failed;             /*!< The result is an error */
    API_WAIT wait;           /*!< What the current request waits for */
    bool running;            /*!< The output is the one of the command */
    bool truncated;          /*!< The command has too much output */
    bool logged_in;          /*!< To notice a logout */
} API_SESSION;

static int listener = -1;
static char *listener_path = NULL;
static int sessions = 0;

/* ---------------------------------------------------------------------------
 * Messages to the client
 */

/** @brief Send a message, without its braces and end of line */
static void _api_send(DESC *d, TEXT *message)
{
    TEXT line = {0};

    text_puts(&line, "{");
    text_add(&line, message->data, message->len);
    text_puts(&line, "}\n");
    session_write(d, line.data, line.len);
    text_free(&line);
    text_free(message);
}

static void _api_start_response(TEXT *message, const char *id, bool ok)
{
    text_puts(message, "\"id\":");
    text_puts(message, id);
    text_puts(message, ok ? ",\"ok\":true" : ",\"ok\":false");
}

static void _api_error(DESC *d, const char *id, const char *error, const char *detail)
{
    TEXT message = {0};

    _api_start_response(&message, id, false);
    api_add_error(&message, error, detail);
    _api_send(d, &message);
}

static void _api_add_player(TEXT *message, dbref player)
{
    char number[32];

    snprintf(number, sizeof(number), ",\"player\":\"#%d\"", player);
    text_puts(message, number);
    text_puts(message, ",\"name\":");
    json_add_string(message, Name(player), strlen(Name(player)));
}

/** @brief Add a line of the game, without what only concerns Telnet */
static void _api_add_line(TEXT *message, const char *line, size_t len)
{
    /* End of a prompt: IAC GA */
    if (len >= 2 && (unsigned char)line[len - 2] == 0xFF && (unsigned char)line[len - 1] == 0xF9)
    {
        len -= 2;
    }

    if (len > 0 && line[len - 1] == '\r')
    {
        len--;
    }

    json_add_string(message, line, len);
}

static void _api_add_output(TEXT *message, API_SESSION *s)
{
    const char *p = s->output.data, *end = p + s->output.len;
    bool first = true;

    text_puts(message, ",\"output\":[");

    while (p < end)
    {
        const char *eol = memchr(p, '\n', (size_t)(end - p));
        size_t len = (size_t)((eol ? eol : end) - p);

        if (!first)
        {
            text_puts(message, ",");
        }

        first = false;
        _api_add_line(message, p, len);
        p += len + (eol ? 1 : 0);
    }

    text_puts(message, "]");

    if (s->truncated)
    {
        text_puts(message, ",\"truncated\":true");
    }

    text_free(&s->output);
    s->truncated = false;
}

/** @brief Send a line that is not the output of a command of this session */
static void _api_text_event(DESC *d, API_SESSION *s)
{
    TEXT message = {0};

    text_puts(&message, "\"event\":\"text\",\"text\":");
    _api_add_line(&message, s->event.data, s->event.len);
    s->event.len = 0;
    _api_send(d, &message);
}

static void _api_simple_event(DESC *d, const char *event)
{
    TEXT message = {0};

    text_puts(&message, "\"event\":\"");
    text_puts(&message, event);
    text_puts(&message, "\"");
    _api_send(d, &message);
}

/* ---------------------------------------------------------------------------
 * Requests
 */

/** @brief Get a string of a request, or answer with an error */
static const JSON_FIELD *_api_get_string(DESC *d, const char *id, const JSON_OBJECT *request, const char *name)
{
    const JSON_FIELD *field = json_find(request, name);
    char detail[MBUF_SIZE];

    if (!field || field->type != JSON_STRING)
    {
        snprintf(detail, sizeof(detail), "The request needs a string named '%s'.", name);
        _api_error(d, id, "missing_field", detail);
        return NULL;
    }

    return field;
}

static void _api_command(DESC *d, API_SESSION *s, const JSON_OBJECT *request)
{
    const JSON_FIELD *text = _api_get_string(d, s->id, request, "text");

    if (!text)
    {
        return;
    }

    if (!(d->flags & DS_CONNECTED))
    {
        _api_error(d, s->id, "not_logged_in", "Use the 'login' operation first.");
    }
    else if (!api_is_plain(text, "\t\a\033"))
    {
        _api_error(d, s->id, "invalid_text", "A command is one line, and has a character that the game does not accept.");
    }
    else if (!session_command(d, text->value))
    {
        _api_error(d, s->id, "too_long", "The command is too long.");
    }
    else
    {
        s->wait = WAIT_COMMAND;
    }
}

static void _api_login(DESC *d, API_SESSION *s, const JSON_OBJECT *request)
{
    const JSON_FIELD *name = NULL, *password = NULL;
    char *command = NULL;

    if (d->flags & DS_CONNECTED)
    {
        _api_error(d, s->id, "already_logged_in", "This session already has a player.");
        return;
    }

    if ((name = _api_get_string(d, s->id, request, "name")) == NULL || (password = _api_get_string(d, s->id, request, "password")) == NULL)
    {
        return;
    }

    /*
     * This becomes a 'connect' command, like the one of a player. Refuse what
     * would change its meaning.
     */
    if (name->len == 0 || password->len == 0 || !api_is_plain(name, "") || !api_is_plain(password, "") || strchr(name->value, '"') || strchr(password->value, ' ') ||
        password->value[0] == '"' || (!mushconf.name_spaces && strchr(name->value, ' ')) || name->len + password->len + 16 > MBUF_SIZE)
    {
        _api_error(d, s->id, "login_failed", "This name or password is not valid.");
        return;
    }

    command = XASPRINTF("command", mushconf.name_spaces ? "connect \"%s\" %s" : "connect %s %s", name->value, password->value);
    session_command(d, command);
    XFREE(command);
    s->wait = WAIT_LOGIN;
}

/** @brief Queue an operation like a command, for the same quota and order. Takes the request. */
static void _api_operation(DESC *d, API_SESSION *s, const API_OPERATION *operation, JSON_OBJECT *request)
{
    const char *missing = api_missing_field(operation, request);
    char *command = NULL;

    if (missing)
    {
        _api_get_string(d, s->id, request, missing);
    }
    else if (!(d->flags & DS_CONNECTED))
    {
        _api_error(d, s->id, "not_logged_in", "Use the 'login' operation first.");
    }
    else
    {
        command = api_describe(operation, request);
        session_command(d, command);
        XFREE(command);
        s->operation = operation;
        s->request = *request;
        memset(request, 0, sizeof(*request));
        s->wait = WAIT_REQUEST;
    }
}

static void _api_request(DESC *d, API_SESSION *s, const char *line, size_t len)
{
    const API_OPERATION *operation = NULL;
    JSON_OBJECT request;
    const JSON_FIELD *id = NULL, *op = NULL;
    TEXT message = {0};

    if (!json_parse(&request, line, len))
    {
        _api_error(d, "null", "invalid_json", "A request is one JSON object by line, without objects or arrays inside.");
        json_free(&request);
        return;
    }

    api_clean(&request);
    id = json_find(&request, "id");
    memcpy(s->id, "null", sizeof("null")); /* XSTRCPY would clear the next fields */

    if (id && (id->raw_len > API_ID_MAX || id->type == JSON_LITERAL))
    {
        _api_error(d, "null", "invalid_id", "The id must be a short number or string.");
    }
    else
    {
        if (id)
        {
            memcpy(s->id, id->raw, id->raw_len);
            s->id[id->raw_len] = '\0';
        }

        op = _api_get_string(d, s->id, &request, "op");

        if (!op)
        {
            /* Already answered */
        }
        else if (!strcmp(op->value, "command"))
        {
            _api_command(d, s, &request);
        }
        else if (!strcmp(op->value, "login"))
        {
            _api_login(d, s, &request);
        }
        else if (!strcmp(op->value, "ping"))
        {
            _api_start_response(&message, s->id, true);
            _api_send(d, &message);
        }
        else if (!strcmp(op->value, "quit"))
        {
            _api_start_response(&message, s->id, true);
            _api_send(d, &message);
            session_close(d, R_QUIT);
        }
        else if ((operation = api_find_operation(op->value)) != NULL)
        {
            _api_operation(d, s, operation, &request);
        }
        else
        {
            _api_error(d, s->id, "unknown_op", "The operations are: login, command, eval, get, set, examine, who, ping, quit.");
        }
    }

    json_free(&request);
}

/** @brief Handle the requests received, until one has to wait for a command */
static void _api_handle_input(DESC *d, API_SESSION *s)
{
    size_t start = 0;

    while (s->wait == WAIT_NOTHING && !d->close_reason && start < s->input.len)
    {
        const char *line = s->input.data + start;
        const char *eol = memchr(line, '\n', s->input.len - start);
        size_t len = 0;

        if (!eol)
        {
            break;
        }

        len = (size_t)(eol - line);
        start += len + 1;

        if (len > 0 && line[len - 1] == '\r')
        {
            len--;
        }

        if (len > 0)
        {
            _api_request(d, s, line, len);
        }
    }

    if (start > 0)
    {
        s->input.len -= start;
        memmove(s->input.data, s->input.data + start, s->input.len);
    }
}

/** @brief Answer a login, a command or another operation */
static void _api_respond(DESC *d, API_SESSION *s)
{
    TEXT message = {0};
    bool logged_in = (d->flags & DS_CONNECTED) != 0;
    bool ok = (s->wait == WAIT_COMMAND) || (s->wait == WAIT_REQUEST && !s->failed) || (s->wait == WAIT_LOGIN && logged_in);

    _api_start_response(&message, s->id, ok);

    if (s->wait == WAIT_REQUEST)
    {
        text_add(&message, s->reply.data, s->reply.len);
        text_free(&s->reply);
    }
    else if (!ok)
    {
        api_add_error(&message, "login_failed", "The game refused this login.");
    }
    else if (s->wait == WAIT_LOGIN)
    {
        _api_add_player(&message, d->player);
    }

    _api_add_output(&message, s);
    s->wait = WAIT_NOTHING;
    s->running = false;
    _api_send(d, &message);
}

/* ---------------------------------------------------------------------------
 * Functions called by the server
 */

static bool _api_input(DESC *d)
{
    API_SESSION *s = (API_SESSION *)d->session_data;
    char buffer[8192];
    ssize_t got = read(d->descriptor, buffer, sizeof(buffer));

    if (got < 0)
    {
        return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR;
    }

    if (got == 0)
    {
        return false;
    }

    text_add(&s->input, buffer, (size_t)got);
    _api_handle_input(d, s);

    if (s->input.len > ((s->wait == WAIT_NOTHING) ? API_LINE_MAX : API_INPUT_MAX))
    {
        _api_error(d, "null", "too_long", "The request is too long.");
        session_close(d, R_QUIT);
    }

    return true;
}

static void _api_output(DESC *d, const char *data, size_t len)
{
    API_SESSION *s = (API_SESSION *)d->session_data;

    if (!s)
    {
        return;
    }

    if (s->running)
    {
        if (s->output.len + len > API_OUTPUT_MAX)
        {
            len = API_OUTPUT_MAX - s->output.len;
            s->truncated = true;
        }

        text_add(&s->output, data, len);
        return;
    }

    while (len > 0)
    {
        const char *eol = memchr(data, '\n', len);
        size_t part = eol ? (size_t)(eol - data) : len;

        text_add(&s->event, data, part);

        if (eol || s->event.len > API_EVENT_MAX)
        {
            _api_text_event(d, s);
        }

        part += eol ? 1 : 0;
        data += part;
        len -= part;
    }
}

/** @brief Send a text that has no end of line, such as a prompt */
static void _api_flush(DESC *d)
{
    API_SESSION *s = (API_SESSION *)d->session_data;

    if (s->event.len > 0)
    {
        _api_text_event(d, s);
    }
}

static void _api_command_begin(DESC *d)
{
    API_SESSION *s = (API_SESSION *)d->session_data;

    _api_flush(d);
    s->running = true;
}

/** @brief Run the operation of this session, if it waits for one */
static bool _api_run(DESC *d, const char *command)
{
    API_SESSION *s = (API_SESSION *)d->session_data;
    JSON_OBJECT request;
    TEXT reply = {0};
    bool ok = false;

    if (s->wait != WAIT_REQUEST)
    {
        return false;
    }

    /* The softcode that runs can close this session, and free s */
    request = s->request;
    memset(&s->request, 0, sizeof(s->request));
    s->failed = true;
    text_puts(&s->reply, ",\"error\":\"closed\",\"message\":\"The session was closed by this request.\"");
    ok = api_run_operation(s->operation, d->player, &request, &reply);
    json_free(&request);

    if (desc_is_active(d))
    {
        text_free(&s->reply);
        s->reply = reply;
        s->failed = !ok;
    }
    else
    {
        text_free(&reply);
    }

    return true;
}

static void _api_command_end(DESC *d)
{
    API_SESSION *s = (API_SESSION *)d->session_data;
    bool logged_in = (d->flags & DS_CONNECTED) != 0;

    _api_respond(d, s);

    if (s->logged_in && !logged_in)
    {
        _api_simple_event(d, "logout");
    }

    s->logged_in = logged_in;
    _api_handle_input(d, s);
}

static void _api_closed(DESC *d, int reason)
{
    API_SESSION *s = (API_SESSION *)d->session_data;
    TEXT message = {0};
    const char *name = bsd_conn_message_string(reason);

    if (s->running)
    {
        /* A command closed its own session, such as QUIT */
        _api_respond(d, s);
    }
    else if (s->wait != WAIT_NOTHING)
    {
        _api_error(d, s->id, "closed", "The session was closed before this request.");
    }

    _api_flush(d);
    text_puts(&message, "\"event\":\"closed\",\"reason\":");
    name = name ? name : "full";
    json_add_string(&message, name, strlen(name));
    _api_send(d, &message);

    text_free(&s->input);
    text_free(&s->output);
    text_free(&s->event);
    text_free(&s->reply);
    json_free(&s->request);
    XFREE(s);
    d->session_data = NULL;
    sessions--;
}

static const SESSION_HANDLER api_handler = {
    .name = "API",
    .input = _api_input,
    .output = _api_output,
    .command_begin = _api_command_begin,
    .command = _api_run,
    .command_end = _api_command_end,
    .flush = _api_flush,
    .closed = _api_closed,
};

/** @brief A program connects to the socket */
static void _api_accept(int fd, void *data)
{
    static const char busy[] = "{\"event\":\"closed\",\"reason\":\"full\"}\n";
    int client = accept(fd, NULL, NULL);
    API_SESSION *s = NULL;
    DESC *d = NULL;
    TEXT message = {0};
    char protocol[32];

    if (client < 0)
    {
        return;
    }

    s = XMALLOC(sizeof(API_SESSION), "s");

    if (sessions >= mod_api_config.max_sessions || (d = session_open(client, "api", &api_handler, s)) == NULL)
    {
        log_write(LOG_NET, "API", "FULL", "Session refused, %d already open", sessions);
        XFREE(s);

        if (send(client, busy, sizeof(busy) - 1, MSG_DONTWAIT) < 0)
        {
            log_perror("API", "FAIL", NULL, "send");
        }

        close(client);
        return;
    }

    sessions++;
    snprintf(protocol, sizeof(protocol), "%d", API_PROTOCOL);
    text_puts(&message, "\"event\":\"hello\",\"protocol\":");
    text_puts(&message, protocol);
    text_puts(&message, ",\"game\":");
    json_add_string(&message, mushconf.mush_name, strlen(mushconf.mush_name));
    _api_send(d, &message);
}

/* ---------------------------------------------------------------------------
 * Start and stop
 */

void mod_api_init(void)
{
    mod_api_config.socket = XSTRDUP("netmush.sock", "mod_api_config.socket");
    mod_api_config.max_sessions = 16;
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

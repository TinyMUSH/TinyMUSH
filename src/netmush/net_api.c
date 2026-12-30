/**
 * @file net_api.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Sessions of the programs that use the game without Telnet
 * @ingroup net
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 * Requests, responses and events are JSON objects, one by line. The module agent opens these sessions for the
 * programs of this computer. See its README.md for the protocol.
 */

#include "config.h"

#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"

#include "net_api_json.h"
#include "net_api_requests.h"
#include "slaves/messages.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define API_PROTOCOL 1                        /*!< Changes if old clients would fail */
#define API_LINE_MAX (4 * LBUF_SIZE)          /*!< Longest request */
#define API_ID_MAX 64                         /*!< Longest id */
#define API_MODEL_MAX 200                     /*!< Longest model of an AI, in bytes */
#define API_INPUT_MAX (1024 * 1024)           /*!< Requests that wait for the previous ones */
#define API_OUTPUT_MAX (1024 * 1024)          /*!< Longest output of a command */
#define API_EVENT_MAX (2 * LBUF_SIZE)         /*!< Longest line in an event */

/** @brief What a session waits for */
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
    const char *refusal;     /*!< Error of the login that waits, if the game refuses it */
    bool prompted;           /*!< The last line waits for an answer */
    API_WAIT wait;           /*!< What the current request waits for */
    bool running;            /*!< The output is the one of the command */
    bool truncated;          /*!< The command has too much output */
    bool logged_in;          /*!< To notice a logout */
    char *ai;                /*!< Model of the AI that plays, told by the last login. NULL if it is not an AI */
} API_SESSION;

/* ---------------------------------------------------------------------------
 * Messages to the client
 */

/**
 * @brief Send a message, without its braces and end of line
 *
 * @param d       Connection
 * @param message Message
 */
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

/**
 * @brief Start the answer to a request
 *
 * @param message Answer
 * @param id      What the request gave to know its answer, in JSON
 * @param ok      Did it work?
 */
static void _api_start_response(TEXT *message, const char *id, bool ok)
{
    text_puts(message, "\"id\":");
    text_puts(message, id);
    text_puts(message, ok ? ",\"ok\":true" : ",\"ok\":false");
}

/**
 * @brief Answer to a request with an error
 *
 * @param d      Connection
 * @param id     What the request gave to know its answer
 * @param error  Short name of the error
 * @param detail Explanation
 */
static void _api_error(DESC *d, const char *id, const char *error, const char *detail)
{
    TEXT message = {0};

    _api_start_response(&message, id, false);
    api_add_error(&message, error, detail);
    _api_send(d, &message);
}

/** @brief Add the number and the name of a player */
static void _api_add_player(TEXT *message, dbref player)
{
    char number[32];

    snprintf(number, sizeof(number), ",\"player\":\"#%d\"", player);
    text_puts(message, number);
    text_puts(message, ",\"name\":");
    json_add_string(message, Name(player), strlen(Name(player)));
}

/**
 * @brief Add a line of the game, without what only concerns Telnet
 *
 * @param message Message
 * @param line    Line
 * @param len     Its length
 */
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

/**
 * @brief Add the text that the command showed, as a list of lines
 *
 * @param message Message
 * @param s       Session
 */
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

    if (s->prompted)
    {
        text_puts(message, ",\"prompt\":true");
    }

    s->prompted = false;

    text_free(&s->output);
    s->truncated = false;
}

/**
 * @brief Send a line that is not the output of a command of this session
 *
 * @param d      Connection
 * @param s      Session
 * @param prompt It waits for an answer on the same line
 */
static void _api_text_event(DESC *d, API_SESSION *s, bool prompt)
{
    TEXT message = {0};

    text_puts(&message, "\"event\":\"text\",\"text\":");
    _api_add_line(&message, s->event.data, s->event.len);

    if (prompt)
    {
        text_puts(&message, ",\"prompt\":true");
    }

    s->event.len = 0;
    _api_send(d, &message);
}

/** @brief Send a text that has no end of line */
static void _api_flush(DESC *d)
{
    API_SESSION *s = (API_SESSION *)d->session_data;

    if (s->event.len > 0)
    {
        _api_text_event(d, s, false);
    }
}

/**
 * @brief Send an event that has only a name
 *
 * @param d     Connection
 * @param event Name of the event
 */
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

/**
 * @brief Get a string of a request, or answer with an error
 *
 * @param d       Connection
 * @param id      Number of the request
 * @param request Request
 * @param name    Name of the field
 */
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

/**
 * @brief Run the command of a request
 *
 * @param d       Connection
 * @param s       Session
 * @param request Request, with the field `text`
 */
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

/**
 * @brief Log in, or create a player
 *
 * @param d       Connection
 * @param s       Session
 * @param request Request
 * @param create  Create a player
 */
static void _api_login(DESC *d, API_SESSION *s, const JSON_OBJECT *request, bool create)
{
    const char *refusal = create ? "create_failed" : "login_failed";
    const JSON_FIELD *name = NULL, *password = NULL, *ai = json_find(request, "ai");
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
     * This becomes a 'connect' or 'create' command, like the one of a player. Refuse what
     * would change its meaning.
     */
    if (name->len == 0 || password->len == 0 || !api_is_plain(name, "") || !api_is_plain(password, "") || strchr(name->value, '"') || strchr(password->value, ' ') ||
        password->value[0] == '"' || (!mushconf.name_spaces && strchr(name->value, ' ')) || name->len + password->len + 16 > MBUF_SIZE)
    {
        _api_error(d, s->id, refusal, "This name or password is not valid.");
        return;
    }

    if (ai && create)
    {
        _api_error(d, s->id, refusal, "Only a wizard can create the character of an AI, with @pcreate/agent.");
        return;
    }

    if (ai && (ai->type != JSON_STRING || strspn(ai->value, " ") == ai->len || ai->len > API_MODEL_MAX || !api_is_plain(ai, "")))
    {
        _api_error(d, s->id, "invalid_field", "The field 'ai' must be the name of a model, such as \"Claude Opus 5.6\", in one line of 200 bytes at most.");
        return;
    }

    command = XASPRINTF("command", mushconf.name_spaces ? "%s \"%s\" %s" : "%s %s %s", create ? "create" : "connect", name->value, password->value);
    session_command(d, command);
    XFREE(command);
    XFREE(s->ai);
    s->ai = ai ? XSTRDUP(ai->value, "ai") : NULL;
    s->refusal = refusal;
    s->wait = WAIT_LOGIN;
}

/** @brief Tell if the game has guests */
static bool _api_has_guests(void)
{
    return Good_obj(mushconf.guest_char) && (mushconf.control_flags & CF_LOGIN);
}

/** @brief Log in as a guest */
static void _api_guest(DESC *d, API_SESSION *s)
{
    if (d->flags & DS_CONNECTED)
    {
        _api_error(d, s->id, "already_logged_in", "This session already has a player.");
    }
    else if (!_api_has_guests())
    {
        _api_error(d, s->id, "login_failed", "This game has no guests now.");
    }
    else
    {
        char *command = XASPRINTF("command", "connect %s guest", mushconf.guest_basename);

        session_command(d, command);
        XFREE(command);
        s->refusal = "login_failed";
        s->wait = WAIT_LOGIN;
    }
}

/** @brief Give the login screen, and what a client can propose there */
static void _api_welcome(DESC *d, API_SESSION *s)
{
    TEXT message = {0};

    if (d->flags & DS_CONNECTED)
    {
        _api_error(d, s->id, "already_logged_in", "This session already has a player.");
        return;
    }

    _api_flush(d);
    s->running = true;
    welcome_user(d);
    s->running = false;
    _api_start_response(&message, s->id, true);
    text_puts(&message, _api_has_guests() ? ",\"guests\":true" : ",\"guests\":false");
    text_puts(&message, (mushconf.control_flags & CF_LOGIN) && !(d->host_info & H_REGISTRATION) ? ",\"create\":true" : ",\"create\":false");
    _api_add_output(&message, s);
    _api_send(d, &message);
}

/**
 * @brief Read a size of the screen. Returns false if it is not one
 *
 * @param request Request
 * @param name    Name of the field
 * @param size    Gets the size
 */
static bool _api_get_size(const JSON_OBJECT *request, const char *name, int *size)
{
    const JSON_FIELD *field = json_find(request, name);

    if (!field)
    {
        return true;
    }

    if (field->type != JSON_NUMBER || field->len > 4 || strspn(field->value, "0123456789") != field->len)
    {
        return false;
    }

    *size = (int)strtol(field->value, NULL, 10);
    return true;
}

/**
 * @brief Read true or false. Returns false if it is something else
 *
 * @param request Request
 * @param name    Name of the field
 * @param choice  Gets the answer
 */
static bool _api_get_choice(const JSON_OBJECT *request, const char *name, bool *choice)
{
    const JSON_FIELD *field = json_find(request, name);

    if (!field)
    {
        return true;
    }

    *choice = !strcmp(field->value, "true");
    return field->type == JSON_LITERAL && (*choice || !strcmp(field->value, "false"));
}

/** @brief The client describes itself: what it does not name stays as it was */
static void _api_client(DESC *d, API_SESSION *s, const JSON_OBJECT *request)
{
    static const struct
    {
        const char *name;
        int value;
    } colors[] = {{"none", 0}, {"ansi", TERMINAL_ANSI}, {"256", TERMINAL_ANSI | TERMINAL_256}, {"truecolor", TERMINAL_ANSI | TERMINAL_256 | TERMINAL_TRUECOLOR}};
    const JSON_FIELD *name = json_find(request, "name"), *color = json_find(request, "colors");
    int width = d->width, height = d->height, kept = d->terminal_colors & ~(TERMINAL_SCREEN_READER | TERMINAL_LINKS);
    bool reader = (d->terminal_colors & TERMINAL_SCREEN_READER) != 0, data = (d->flags & DS_DATA) != 0, links = (d->terminal_colors & TERMINAL_LINKS) != 0;
    bool valid = _api_get_size(request, "width", &width) && _api_get_size(request, "height", &height) && _api_get_choice(request, "screen_reader", &reader) &&
                 _api_get_choice(request, "data", &data) && _api_get_choice(request, "links", &links);
    TEXT message = {0};

    if (name)
    {
        valid = valid && name->type == JSON_STRING && name->len < TERMINAL_NAME_SIZE && strspn(name->value, TERMINAL_NAME_CHARACTERS) == name->len;
    }

    if (color)
    {
        size_t i = 0;

        while (i < sizeof(colors) / sizeof(colors[0]) && strcmp(color->value, colors[i].name))
        {
            i++;
        }

        valid = valid && color->type == JSON_STRING && i < sizeof(colors) / sizeof(colors[0]);
        kept = valid ? colors[i].value : 0;
    }

    if (!valid)
    {
        _api_error(d, s->id, "invalid_field", "A field of this request does not have a value that is accepted.");
        return;
    }

    char *terminal = XSTRDUP(name ? name->value : d->terminal_name ? d->terminal_name : "", "terminal");

    set_terminal(d, kept | (reader ? TERMINAL_SCREEN_READER : 0) | (links ? TERMINAL_LINKS : 0), terminal);
    XFREE(terminal);
    d->width = width;
    d->height = height;
    d->flags = (d->flags & ~DS_DATA) | (data ? DS_DATA : 0);
    _api_start_response(&message, s->id, true);
    _api_send(d, &message);
}

/** @brief Data of the client for the softcode, as GMCP */
static void _api_data(DESC *d, API_SESSION *s, const JSON_OBJECT *request)
{
    const JSON_FIELD *name = _api_get_string(d, s->id, request, "name"), *value = json_find(request, "value");
    TEXT message = {0};

    if (!name)
    {
        return;
    }

    if (strlen(name->value) != name->len || strspn(name->value, DATA_NAME_CHARACTERS) != name->len)
    {
        _api_error(d, s->id, "invalid_field", "This name of data is not valid.");
        return;
    }

    if ((d->flags & DS_CONNECTED) && d->quota <= 0)
    {
        _api_error(d, s->id, "too_many", "Too many requests: wait a moment.");
        return;
    }

    char *data = XASPRINTF("data", "%s%s%.*s", name->value, value ? " " : "", value ? (int)value->raw_len : 0, value ? value->raw : "");
    bool used = read_client_data(d, data);

    XFREE(data);

    if (!used)
    {
        _api_error(d, s->id, "invalid_field", "These data are not valid, or too long.");
        return;
    }

    _api_start_response(&message, s->id, true);
    _api_send(d, &message);
}

/** @brief Tell if a request has an object or an array: only the value of the data can be one */
static bool _api_is_nested(const JSON_OBJECT *request)
{
    const JSON_FIELD *op = json_find(request, "op"), *value = json_find(request, "value");
    bool is_data = op && op->type == JSON_STRING && !strcmp(op->value, "data");

    for (int i = 0; i < request->count; i++)
    {
        if (request->fields[i].type == JSON_NESTED && !(is_data && &request->fields[i] == value))
        {
            return true;
        }
    }

    return false;
}

/**
 * @brief Queue an operation like a command, for the same quota and order. Takes the request.
 *
 * @param d         Connection
 * @param s         Session
 * @param operation Operation
 * @param request   Request
 */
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

/**
 * @brief Read a line and run the request that it contains
 *
 * @param d    Connection
 * @param s    Session
 * @param line Line, in JSON
 * @param len  Its length
 */
static void _api_request(DESC *d, API_SESSION *s, const char *line, size_t len)
{
    const API_OPERATION *operation = NULL;
    JSON_OBJECT request;
    const JSON_FIELD *id = NULL, *op = NULL;
    TEXT message = {0};

    if (!json_parse(&request, line, len) || _api_is_nested(&request))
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
            _api_login(d, s, &request, false);
        }
        else if (!strcmp(op->value, "create"))
        {
            _api_login(d, s, &request, true);
        }
        else if (!strcmp(op->value, "guest"))
        {
            _api_guest(d, s);
        }
        else if (!strcmp(op->value, "welcome"))
        {
            _api_welcome(d, s);
        }
        else if (!strcmp(op->value, "client"))
        {
            _api_client(d, s, &request);
        }
        else if (!strcmp(op->value, "data"))
        {
            _api_data(d, s, &request);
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
            if (d->handler == &api_network_handler && !mushconf.api_operations && !operation->open)
            {
                _api_error(d, s->id, "not_allowed", "This game only accepts it from its own computer.");
            }
            else
            {
                _api_operation(d, s, operation, &request);
            }
        }
        else
        {
            _api_error(d, s->id, "unknown_op", "The operations are: welcome, login, create, guest, client, data, command, eval, get, set, examine, who, ping, quit, and those of the modules.");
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
        api_add_error(&message, s->refusal, "The game refused it: see the output.");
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

/**
 * @brief Read what a program sent. The functions from here to the end are those of the SESSION_HANDLER
 *
 * @param d Connection
 * @return false if the connection is closed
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

/**
 * @brief Keep the text of the running command for its answer. The other texts become events
 *
 * @param d    Connection
 * @param data Data
 * @param len  Its length
 */
static void _api_output(DESC *d, const char *data, size_t len)
{
    API_SESSION *s = (API_SESSION *)d->session_data;

    if (!s)
    {
        return;
    }

    s->prompted = false;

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
            _api_text_event(d, s, false);
        }

        part += eol ? 1 : 0;
        data += part;
        len -= part;
    }
}

/**
 * @brief Send a text that waits for an answer on the same line
 *
 * @param d    Connection
 * @param text Text
 */
static void _api_prompt(DESC *d, const char *text)
{
    API_SESSION *s = (API_SESSION *)d->session_data;

    _api_output(d, text, strlen(text));

    if (s->running)
    {
        s->prompted = true;
    }
    else if (s->event.len > 0)
    {
        _api_text_event(d, s, true);
    }
}

/**
 * @brief Data of the softcode for the client: a name, then a space and a JSON text, or nothing
 *
 * @param d    Connection
 * @param data Data
 */
static void _api_data_event(DESC *d, const char *data)
{
    TEXT message = {0};
    size_t size = strcspn(data, " ");

    text_puts(&message, "\"event\":\"data\",\"name\":");
    json_add_string(&message, data, size);

    if (data[size])
    {
        text_puts(&message, ",\"value\":");
        text_puts(&message, data + size + 1);
    }

    _api_send(d, &message);
}

/**
 * @brief Send data to the programs of a player that ask for them: GMCP
 *
 * @param player Player
 * @param data   `<package> <JSON>`
 * @return Number of connections that received them
 */
int send_client_data(dbref player, const char *data)
{
    int count = 0;

    for (DESC *d = descriptor_list; d; d = d->next)
    {
        if ((d->flags & DS_CONNECTED) && (d->flags & DS_DATA) && d->handler->data && d->player == player)
        {
            d->handler->data(d, data);
            count++;
        }
    }

    return count;
}

/** @brief A command starts: keep what it shows for its answer */
static void _api_command_begin(DESC *d)
{
    API_SESSION *s = (API_SESSION *)d->session_data;

    _api_flush(d);
    s->running = true;
}

/**
 * @brief Run the operation of this session, if it waits for one
 *
 * @param d       Connection
 * @param command The line that _api_operation() queued
 */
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

/** @brief A command ends: send its answer, then read the next request */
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

/**
 * @brief The session ends: tell why to the program, and free what it used
 *
 * @param d      Connection
 * @param reason R_*
 */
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

    XFREE(s->ai);
    text_free(&s->input);
    text_free(&s->output);
    text_free(&s->event);
    text_free(&s->reply);
    json_free(&s->request);
    XFREE(s);
    d->session_data = NULL;
}

const SESSION_HANDLER api_handler = {
    .name = "API",
    .input = _api_input,
    .output = _api_output,
    .command_begin = _api_command_begin,
    .command = _api_run,
    .command_end = _api_command_end,
    .flush = _api_flush,
    .prompt = _api_prompt,
    .data = _api_data_event,
    .closed = _api_closed,
    .login_page = LOGIN_PAGE_AGENT,
};

/** @brief Model of the AI that plays, or NULL if the program of this session did not tell that it is one. Only for the sessions of the API */
const char *api_ai_model(const DESC *d)
{
    return d->session_data ? ((const API_SESSION *)d->session_data)->ai : NULL;
}

/* The slave netmush-api carries them: it gives the messages of its clients as lines */
SESSION_HANDLER api_network_handler = {
    .name = "API",
    .input = _api_input,
    .output = _api_output,
    .command_begin = _api_command_begin,
    .command = _api_run,
    .command_end = _api_command_end,
    .flush = _api_flush,
    .prompt = _api_prompt,
    .data = _api_data_event,
    .closed = _api_closed,
    .login_page = LOGIN_PAGE_WEB,
};

/** @brief First message of a session */
static void _api_greet(DESC *d)
{
    TEXT message = {0};
    char protocol[32];

    snprintf(protocol, sizeof(protocol), "%d", API_PROTOCOL);
    text_puts(&message, "\"event\":\"hello\",\"protocol\":");
    text_puts(&message, protocol);
    text_puts(&message, ",\"game\":");
    json_add_string(&message, mushconf.mush_name, strlen(mushconf.mush_name));
    _api_send(d, &message);
}

/**
 * @brief Open a session for a program, and greet it
 *
 * @param fd      Its connection: one JSON object by line, both ways
 * @param addr    Address to show in WHO
 * @param handler api_handler, or a copy with another name or with more to do when the session closes
 * @return false if the game is full. The connection stays open
 */
bool api_session_open(int fd, const char *addr, const SESSION_HANDLER *handler)
{
    API_SESSION *s = XMALLOC(sizeof(API_SESSION), "s");
    DESC *d = session_open(fd, addr, handler, s);

    if (!d)
    {
        XFREE(s);
        return false;
    }

    _api_greet(d);
    return true;
}

/**
 * @brief Open a session for a client of the network: the rules on the sites apply to it
 *
 * @param fd      Its connection to netmush-api
 * @param address Its address
 * @param port    Its port, for the log
 * @return false if the client is refused. The connection stays open
 */
bool api_session_open_from(int fd, const struct in6_addr *address, unsigned int port)
{
    static const char refused[] = "{\"event\":\"closed\",\"reason\":\"refused\"}\n";
    API_SESSION *s = XMALLOC(sizeof(API_SESSION), "s");
    DESC *d = session_open_from(fd, address, port, &api_network_handler, s);

    if (!d)
    {
        XFREE(s);

        if (write(fd, refused, sizeof(refused) - 1) < 0)
        {
            log_perror("NET", "FAIL", NULL, "write");
        }

        return false;
    }

    _api_greet(d);
    return true;
}

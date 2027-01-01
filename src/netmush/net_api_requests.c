/**
 * @file net_api_requests.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Requests of the API that read or change the game directly
 * @ingroup net
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 * They never give more than the commands of the game do: each one needs the
 * access to a command, then uses the same permission checks.
 */

#include "config.h"

#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"

#include "net_api_requests.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/**
 * @brief Add an error to a reply
 *
 * @param message Reply
 * @param error   Short name of the error, for the program
 * @param detail  Explanation, for a person
 */
void api_add_error(TEXT *message, const char *error, const char *detail)
{
    text_puts(message, ",\"error\":\"");
    text_puts(message, error);
    text_puts(message, "\",\"message\":");
    json_add_string(message, detail, strlen(detail));
}

/**
 * @brief Add an error to a reply, and give the result of an operation that failed
 *
 * @param reply  Reply
 * @param error  Short name of the error
 * @param detail Explanation
 * @return Always false
 */
bool api_fail(TEXT *reply, const char *error, const char *detail)
{
    api_add_error(reply, error, detail);
    return false;
}

/**
 * @brief Add the name of a field to a reply. Its value must follow
 *
 * @param reply Reply
 * @param name  Name, without a character that JSON must escape
 */
void api_add_name(TEXT *reply, const char *name)
{
    text_puts(reply, ",\"");
    text_puts(reply, name);
    text_puts(reply, "\":");
}

/** @brief Add a text of the game: its lines end with \\n instead of \\r\\n */
void api_add_text(TEXT *reply, const char *name, const char *value)
{
    TEXT text = {0};

    for (const char *p = value; *p; p++)
    {
        if (p[0] != '\r' || p[1] != '\n')
        {
            text_add(&text, p, 1);
        }
    }

    api_add_name(reply, name);
    json_add_string(reply, text.data ? text.data : "", text.len);
    text_free(&text);
}

/** @brief Add a field with a number to a reply */
void api_add_number(TEXT *reply, const char *name, long long value)
{
    char number[32];

    snprintf(number, sizeof(number), "%lld", value);
    api_add_name(reply, name);
    text_puts(reply, number);
}

/** @brief Add a field with true or false to a reply */
void api_add_bool(TEXT *reply, const char *name, bool value)
{
    api_add_name(reply, name);
    text_puts(reply, value ? "true" : "false");
}

/** @brief Add the number of an object, `"#123"`, or null for NOTHING */
void api_add_dbref_value(TEXT *reply, dbref object)
{
    char number[32];

    snprintf(number, sizeof(number), "\"#%d\"", object);
    text_puts(reply, (object == NOTHING) ? "null" : number);
}

/**
 * @brief Add a field with the number of an object to a reply
 *
 * @param reply  Answer
 * @param name   Name of the field
 * @param object Object
 */
void api_add_dbref(TEXT *reply, const char *name, dbref object)
{
    api_add_name(reply, name);
    api_add_dbref_value(reply, object);
}

/**
 * @brief Add the seconds since then. The clock of the server only moves between commands.
 *
 * @param reply Answer
 * @param name  Name of the field
 * @param since Date
 */
static void _add_elapsed(TEXT *reply, const char *name, time_t since)
{
    api_add_number(reply, name, (mushstate.now > since) ? (long long)(mushstate.now - since) : 0);
}

/**
 * @brief Add a list of objects, such as the contents of a room
 *
 * @param reply Answer
 * @param name  Name of the field
 * @param first First object
 */
static void _add_dbref_list(TEXT *reply, const char *name, dbref first)
{
    dbref object = first;

    api_add_name(reply, name);
    text_puts(reply, "[");

    /* A damaged list can be endless */
    for (int count = 0; Good_obj(object) && count < mushstate.db_top; count++)
    {
        text_puts(reply, count ? "," : "");
        api_add_dbref_value(reply, object);

        if (Next(object) == object)
        {
            break;
        }

        object = Next(object);
    }

    text_puts(reply, "]");
}

/** @brief Add a text with the colors that this player sees */
void api_add_colored_text(TEXT *reply, const char *name, dbref player, const char *value)
{
    char *text = convert_mush_to_ansi(value, resolve_color_type(player, player));
    char *escape = text ? strchr(text, '\033') : NULL;

    /* It always ends with a return to normal, useless if there was no color before */
    if (escape && !strncmp(escape, "\033[0", 3) && escape[strcspn(escape, "m")] == 'm' && escape[strcspn(escape, "m") + 1] == '\0')
    {
        *escape = '\0';
    }

    api_add_text(reply, name, text ? text : "");
    XFREE(text);
}

/* ---------------------------------------------------------------------------
 * Parts of the request
 */

/** @brief Write the texts of a request as the game keeps them, as for a line of Telnet */
void api_clean(JSON_OBJECT *request)
{
    for (int i = 0; mushconf.charset == CHARSET_UTF8 && i < request->count; i++)
    {
        JSON_FIELD *field = &request->fields[i];

        /* A text with a NUL is refused later */
        if (field->type == JSON_STRING && strlen(field->value) == field->len && !utf8_is_clean(field->value))
        {
            field->len = utf8_clean(field->value, field->len + 1, false);
        }
    }
}

/**
 * @brief Tell if a text has only the characters that Telnet accepts, and these
 *
 * @param field    Field of the request
 * @param controls Other characters accepted
 */
bool api_is_plain(const JSON_FIELD *field, const char *controls)
{
    for (size_t i = 0; i < field->len; i++)
    {
        char c = field->value[i];

        if (!(c & 0x80) && (c < 0x20 || c > 0x7E) && (c == '\0' || !strchr(controls, c)))
        {
            return false;
        }
    }

    return utf8_is_ascii(field->value) || (mushconf.charset == CHARSET_UTF8 && utf8_is_clean(field->value));
}

/**
 * @brief Read a number of a request
 *
 * @param request Request
 * @param name    Field
 * @param max     Largest number accepted
 * @return The number, or -1 if it is missing, negative, not whole or too large
 */
long api_read_number(const JSON_OBJECT *request, const char *name, long max)
{
    const JSON_FIELD *field = json_find(request, name);
    long value = 0;

    if (!field || field->type != JSON_NUMBER || strspn(field->value, "0123456789") != field->len || field->len > 18)
    {
        return -1;
    }

    value = strtol(field->value, NULL, 10);
    return value <= max ? value : -1;
}

/**
 * @brief Text of several lines, as the game keeps it: they end with \\r\\n. False if it is too long
 *
 * @param field Field of the request
 * @param text  Text to complete
 */
bool api_read_lines(const JSON_FIELD *field, TEXT *text)
{
    for (const char *p = field->value; *p; p++)
    {
        if (*p == '\n')
        {
            text_add(text, "\r\n", 2);
        }
        else if (*p != '\r')
        {
            text_add(text, p, 1);
        }
    }

    text_add(text, "", 1);

    if (text->len > LBUF_SIZE - 1)
    {
        text_free(text);
        return false;
    }

    return true;
}

/** @brief Find the object of a request, like the commands do */
static dbref _find_object(dbref player, const JSON_OBJECT *request)
{
    const JSON_FIELD *object = json_find(request, "object");
    dbref thing = NOTHING;

    if (object->len == 0 || object->len >= MBUF_SIZE || !api_is_plain(object, ""))
    {
        return NOTHING;
    }

    init_match(player, object->value, NOTYPE);
    match_everything(MAT_EXIT_PARENTS);
    thing = match_result();
    return (Good_obj(thing) && Typeof(thing) != TYPE_GARBAGE) ? thing : NOTHING;
}

/**
 * @brief Add to a reply the error for an object that was not found
 *
 * @param reply Reply
 * @return Always false
 */
static bool _object_not_found(TEXT *reply)
{
    return api_fail(reply, "not_found", "There is no such object here, or several.");
}

/** @brief Can this text be the name of an attribute? */
static bool _is_attribute_name(const JSON_FIELD *field)
{
    return field->len > 0 && field->len < VNAME_SIZE && api_is_plain(field, "") && !strpbrk(field->value, " /");
}

/* ---------------------------------------------------------------------------
 * Operations
 */

/** @brief Evaluate a text, like 'think' */
static bool _run_eval(dbref player, const JSON_OBJECT *request, TEXT *reply)
{
    const JSON_FIELD *text = json_find(request, "text");
    char *source = NULL, *str = NULL, *buff = NULL, *bufc = NULL;

    if (!api_is_plain(text, "\t\a\033"))
    {
        return api_fail(reply, "invalid_text", "The text is one line, and has a character that the game does not accept.");
    }

    if (text->len >= LBUF_SIZE)
    {
        return api_fail(reply, "too_long", "The text is too long.");
    }

    source = str = XSTRDUP(text->value, "source");
    buff = bufc = XMALLOC(LBUF_SIZE, "buff");
    eval_expression_string(buff, &bufc, player, player, player, EV_FCHECK | EV_EVAL | EV_TOP, &str, (char **)NULL, 0);
    remove_link_codes(buff);
    api_add_colored_text(reply, "value", player, buff);
    XFREE(buff);
    XFREE(source);
    return true;
}

/** @brief Read an attribute as it is stored, like get() */
static bool _run_get(dbref player, const JSON_OBJECT *request, TEXT *reply)
{
    const JSON_FIELD *name = json_find(request, "attribute");
    dbref thing = _find_object(player, request), aowner = NOTHING;
    int aflags = 0, alen = 0;
    ATTR *attr = NULL;
    char *attribute = NULL, *value = NULL;

    if (thing == NOTHING)
    {
        return _object_not_found(reply);
    }

    if (!_is_attribute_name(name))
    {
        return api_fail(reply, "invalid_attribute", "This is not the name of an attribute.");
    }

    attribute = XSTRDUP(name->value, "attribute");
    attr = atr_str(attribute);
    XFREE(attribute);
    api_add_dbref(reply, "object", thing);

    if (attr)
    {
        value = atr_pget(thing, attr->number, &aowner, &aflags, &alen);
    }

    /* Do not tell a hidden attribute from a missing one */
    if (value && *value && See_attr(player, thing, attr, aowner, aflags))
    {
        api_add_text(reply, "value", value);
    }
    else
    {
        api_add_name(reply, "value");
        text_puts(reply, "null");
    }

    XFREE(value);
    return true;
}

/** @brief Change an attribute without evaluating its value, like '&' */
static bool _run_set(dbref player, const JSON_OBJECT *request, TEXT *reply)
{
    const JSON_FIELD *name = json_find(request, "attribute"), *value = json_find(request, "value");
    dbref thing = NOTHING, aowner = NOTHING;
    int number = 0, aflags = 0;
    char *attribute = NULL, *errors = NULL, *errorsc = NULL;
    TEXT text = {0};
    bool done = false;

    if (!api_is_plain(value, "\t\a\033\r\n"))
    {
        return api_fail(reply, "invalid_text", "The value has a character that the game does not accept.");
    }

    if ((thing = _find_object(player, request)) == NOTHING)
    {
        return _object_not_found(reply);
    }

    if (_is_attribute_name(name))
    {
        attribute = XSTRDUP(name->value, "attribute");
        number = mkattr(attribute);
        XFREE(attribute);
    }

    if (number <= 0)
    {
        return api_fail(reply, "invalid_attribute", "This is not a good name for an attribute.");
    }

    if (!api_read_lines(value, &text))
    {
        return api_fail(reply, "too_long", "The value is too long.");
    }

    atr_pget_info(thing, number, &aowner, &aflags);

    if (Set_attr(player, thing, atr_num(number), aflags))
    {
        errors = errorsc = XMALLOC(LBUF_SIZE, "errors");
        set_attr_internal(player, thing, number, text.data, SET_QUIET, errors, &errorsc);
        done = (errors[0] == '\0');
        XFREE(errors);
    }

    text_free(&text);

    if (!done)
    {
        return api_fail(reply, "no_permission", "You cannot give this value to this attribute.");
    }

    api_add_dbref(reply, "object", thing);
    return true;
}

/** @brief Add the names of the attributes that this player can read on this object */
static void _add_attributes(TEXT *reply, dbref player, dbref thing)
{
    char *list = NULL;
    bool first = true;

    api_add_name(reply, "attributes");
    text_puts(reply, "[");
    atr_push();

    for (int number = atr_head(thing, &list); number; number = atr_next(&list))
    {
        ATTR *attr = atr_num(number);
        dbref aowner = NOTHING;
        int aflags = 0;

        if (!attr || !atr_get_info(thing, number, &aowner, &aflags) || !See_attr(player, thing, attr, aowner, aflags))
        {
            continue;
        }

        text_puts(reply, first ? "" : ",");
        json_add_string(reply, attr->name, strlen(attr->name));
        first = false;
    }

    atr_pop();
    text_puts(reply, "]");
}

/** @brief Describe an object, like 'examine' */
static bool _run_examine(dbref player, const JSON_OBJECT *request, TEXT *reply)
{
    static const char *const types[] = {"room", "thing", "exit", "player"};
    dbref thing = _find_object(player, request);
    bool all = false;
    char *flags = NULL;

    if (thing == NOTHING)
    {
        return _object_not_found(reply);
    }

    all = Examinable(player, thing);
    api_add_dbref(reply, "object", thing);
    api_add_text(reply, "type", (Typeof(thing) <= TYPE_PLAYER) ? types[Typeof(thing)] : "other");
    api_add_dbref(reply, "owner", Owner(thing));
    api_add_bool(reply, "examinable", all);

    if (all || mushconf.read_rem_name || nearby_or_control(player, thing) || isPlayer(thing))
    {
        api_add_colored_text(reply, "name", player, Name(thing));
    }

    if (!all)
    {
        if (Has_location(thing) && locatable(player, thing, player))
        {
            api_add_dbref(reply, "location", Location(thing));
        }

        _add_attributes(reply, player, thing);
        return true;
    }

    flags = unparse_flags(player, thing);
    api_add_text(reply, "flags", flags);
    XFREE(flags);

    if (isRoom(thing))
    {
        api_add_dbref(reply, "dropto", Dropto(thing));
    }
    else if (isExit(thing))
    {
        api_add_dbref(reply, "source", Exits(thing));
        api_add_dbref(reply, "destination", Location(thing));
    }
    else
    {
        api_add_dbref(reply, "location", Location(thing));
        api_add_dbref(reply, "home", Home(thing));
    }

    api_add_dbref(reply, "parent", Parent(thing));
    api_add_dbref(reply, "zone", Zone(thing));
    api_add_number(reply, "money", Pennies(thing));
    api_add_number(reply, "created", (long long)CreateTime(thing));
    api_add_number(reply, "modified", (long long)ModTime(thing));

    if (!isExit(thing))
    {
        _add_dbref_list(reply, "contents", Contents(thing));
        _add_dbref_list(reply, "exits", Exits(thing));
    }

    _add_attributes(reply, player, thing);
    return true;
}

/** @brief List the players online, like 'WHO' */
static bool _run_who(dbref player, const JSON_OBJECT *request, TEXT *reply)
{
    bool first = true;

    api_add_name(reply, "players");
    text_puts(reply, "[");

    for (DESC *d = descriptor_list; d; d = d->next)
    {
        if (!(d->flags & DS_CONNECTED) || (Hidden(d->player) && !See_Hidden(player)))
        {
            continue;
        }

        text_puts(reply, first ? "{\"player\":" : ",{\"player\":");
        first = false;
        api_add_dbref_value(reply, d->player);
        api_add_text(reply, "name", Name(d->player));
        _add_elapsed(reply, "connected", d->connected_at);
        _add_elapsed(reply, "idle", d->last_time);
        api_add_colored_text(reply, "doing", player, d->doing ? d->doing : "");

        if (See_Hidden(player))
        {
            api_add_bool(reply, "hidden", Hidden(d->player));
        }

        if (Wizard_Who(player))
        {
            api_add_dbref(reply, "location", Location(d->player));
            api_add_number(reply, "commands", d->command_count);
            api_add_text(reply, "host", d->addr);
            api_add_text(reply, "via", d->handler->name);
        }

        text_puts(reply, "}");
    }

    text_puts(reply, "]");
    return true;
}

static const API_OPERATION operations[] = {
    {"eval", "think", _run_eval, {"text"}, false, false},
    {"get", "examine", _run_get, {"object", "attribute"}, false, false},
    {"set", "&", _run_set, {"object", "attribute", "value"}, false, false},
    {"examine", "examine", _run_examine, {"object"}, false, false},
    {"who", "who", _run_who, {NULL}, true, false},
    {NULL, NULL, NULL, {NULL}, false, false},
};

/** Those of the modules */
static const API_OPERATION **tables = NULL;
static int table_count = 0;

/**
 * @brief Add the operations of a module to the API
 *
 * @param module Name of the module
 * @param table  Its operations. The last one has no name
 * @return false if a name is already used: nothing is added
 */
bool register_operations(const char *module, const API_OPERATION *table)
{
    for (const API_OPERATION *operation = table; operation->name; operation++)
    {
        if (api_find_operation(operation->name))
        {
            log_write(LOG_ALWAYS, "MOD", "API", "Module %s: the operation %s is already used", module, operation->name);
            return false;
        }
    }

    tables = (const API_OPERATION **)XREALLOC(tables, (table_count + 1) * sizeof(*tables), "tables");
    tables[table_count++] = table;
    return true;
}

/**
 * @brief Find an operation of the server or of a module
 *
 * @param name Its name
 * @return The operation, or NULL
 */
const API_OPERATION *api_find_operation(const char *name)
{
    for (int i = -1; i < table_count; i++)
    {
        for (const API_OPERATION *operation = i < 0 ? operations : tables[i]; operation->name; operation++)
        {
            if (!strcmp(operation->name, name))
            {
                return operation;
            }
        }
    }

    return NULL;
}

/**
 * @brief Find a text that an operation needs and that the request does not have
 *
 * @param operation Operation
 * @param request   Request
 * @return Name of the first missing field, or NULL if there is none
 */
const char *api_missing_field(const API_OPERATION *operation, const JSON_OBJECT *request)
{
    for (const char *const *name = operation->fields; *name; name++)
    {
        const JSON_FIELD *field = json_find(request, *name);

        if (!field || field->type != JSON_STRING)
        {
            return *name;
        }
    }

    return NULL;
}

/**
 * @brief Write a request as a line for the log
 *
 * @param operation Operation. Some are quiet: only their name is written
 * @param request   Request
 * @return Line to free with XFREE()
 */
char *api_describe(const API_OPERATION *operation, const JSON_OBJECT *request)
{
    TEXT text = {0};
    char *line = NULL;

    text_puts(&text, "api ");
    text_puts(&text, operation->name);

    for (const char *const *name = operation->fields; *name && !operation->quiet; name++)
    {
        const JSON_FIELD *field = json_find(request, *name);

        text_puts(&text, " ");
        text_add(&text, field->value, field->len);
    }

    /* It must fit in a command, and in one line of the log */
    text.len = (text.len > LBUF_SIZE / 2) ? LBUF_SIZE / 2 : text.len;

    for (size_t i = 0; i < text.len; i++)
    {
        if (!(text.data[i] & 0x80) && (text.data[i] < 0x20 || text.data[i] > 0x7E))
        {
            text.data[i] = '?';
        }
    }

    text_add(&text, "", 1);
    text.data[text.len - 1 - utf8_unfinished(text.data, text.data + text.len - 1)] = '\0';
    line = XSTRDUP(text.data, "line");
    text_free(&text);
    return line;
}

/**
 * @brief Can the player use this command? The operations of the API ask for the permission of a command
 *
 * @param player  Player
 * @param command Name of the command
 */
bool api_can_use(dbref player, const char *command)
{
    char *name = XSTRDUP(command, "name");
    CMDENT *entry = (CMDENT *)hashfind(name, &mushstate.command_htab);

    XFREE(name);
    return entry && check_cmd_access(player, entry, NULL, 0);
}

/**
 * @brief Run an operation, if the player can use its command
 *
 * @param operation Operation
 * @param player    Player
 * @param request   Request
 * @param reply     Reply, where the operation adds its fields
 * @return false if there is an error in the reply
 */
bool api_run_operation(const API_OPERATION *operation, dbref player, const JSON_OBJECT *request, TEXT *reply)
{
    if (!api_can_use(player, operation->command))
    {
        return api_fail(reply, "no_permission", "This player cannot use the matching command.");
    }

    return operation->run(player, request, reply);
}

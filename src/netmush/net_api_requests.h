/**
 * @file net_api_requests.h
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Requests of the API that read or change the game directly
 * @ingroup net
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 */

#pragma once

#include "net_api_json.h"

#define API_FIELDS_MAX 3 /*!< Strings that an operation needs */

/** @brief Operation of the API */
typedef struct api_operation
{
    const char *name;    /*!< What the client writes in "op" */
    const char *command; /*!< The player needs access to this command */
    bool (*run)(dbref player, const JSON_OBJECT *request, TEXT *reply); /*!< Adds fields to the reply. False after api_fail() */
    const char *fields[API_FIELDS_MAX + 1]; /*!< Strings that the request must have */
    bool open;    /*!< Allowed from the outside even without the parameter api_operations */
    bool quiet;   /*!< The logs only have its name: the request has a private text */
} API_OPERATION;

/** @brief Add the operations of a module, which end with a NULL name. The table must stay in memory */
extern bool register_operations(const char *module, const API_OPERATION *table);

/** @brief Tell if a player has access to a command */
extern bool api_can_use(dbref player, const char *command);

/** @brief Find an operation such as "eval", NULL if there is none */
extern const API_OPERATION *api_find_operation(const char *name);

/** @brief Name of a string that the request needs and does not have, or NULL */
extern const char *api_missing_field(const API_OPERATION *operation, const JSON_OBJECT *request);

/** @brief Describe the request for the logs, in one line. To free with XFREE. */
extern char *api_describe(const API_OPERATION *operation, const JSON_OBJECT *request);

/** @brief Run the operation as this player: adds fields to the reply, or an error */
extern bool api_run_operation(const API_OPERATION *operation, dbref player, const JSON_OBJECT *request, TEXT *reply);

/* The parts of a reply. Each one starts with a comma, except api_add_dbref_value() */
extern void api_add_error(TEXT *message, const char *error, const char *detail);
extern bool api_fail(TEXT *reply, const char *error, const char *detail); /*!< api_add_error(), then false */
extern void api_add_name(TEXT *reply, const char *name);
extern void api_add_text(TEXT *reply, const char *name, const char *value);
extern void api_add_number(TEXT *reply, const char *name, long long value);
extern void api_add_bool(TEXT *reply, const char *name, bool value);
extern void api_add_dbref_value(TEXT *reply, dbref object);
extern void api_add_dbref(TEXT *reply, const char *name, dbref object);
extern void api_add_colored_text(TEXT *reply, const char *name, dbref player, const char *value);

extern void api_clean(JSON_OBJECT *request);
extern bool api_is_plain(const JSON_FIELD *field, const char *controls);
extern long api_read_number(const JSON_OBJECT *request, const char *name, long max); /*!< -1 if it is not a number from 0 to max */
extern bool api_read_lines(const JSON_FIELD *field, TEXT *text);

/**
 * @file net_api_requests.h
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Requests of the API that read or change the game directly
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2025 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 */

#pragma once

#include "net_api_json.h"

typedef struct api_operation API_OPERATION;

/** @brief Find an operation such as "eval", NULL if there is none */
extern const API_OPERATION *api_find_operation(const char *name);

/** @brief Name of a string that the request needs and does not have, or NULL */
extern const char *api_missing_field(const API_OPERATION *operation, const JSON_OBJECT *request);

/** @brief Describe the request for the logs, in one line. To free with XFREE. */
extern char *api_describe(const API_OPERATION *operation, const JSON_OBJECT *request);

/** @brief Run the operation as this player: adds fields to the reply, or an error */
extern bool api_run_operation(const API_OPERATION *operation, dbref player, const JSON_OBJECT *request, TEXT *reply);

extern void api_add_error(TEXT *message, const char *error, const char *detail);
extern void api_clean(JSON_OBJECT *request);
extern bool api_is_plain(const JSON_FIELD *field, const char *controls);

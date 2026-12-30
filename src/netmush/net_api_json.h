/**
 * @file net_api_json.h
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief The part of JSON that the API needs
 * @ingroup net
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2025 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>

#define JSON_FIELDS_MAX 16 /*!< Fields in one request */

typedef enum json_type
{
    JSON_STRING,
    JSON_NUMBER,
    JSON_LITERAL, /*!< true, false or null */
    JSON_NESTED   /*!< An object or an array: only its end was looked for, so json_is_valid() must check it */
} JSON_TYPE;

typedef struct json_field
{
    char *name;      /*!< Decoded name */
    char *value;     /*!< Decoded string, or text of the number or literal */
    size_t len;      /*!< Length of value: a string can contain a NUL */
    const char *raw; /*!< Value as it was received, in the line */
    size_t raw_len;
    JSON_TYPE type;
} JSON_FIELD;

typedef struct json_object
{
    char *storage; /*!< Decoded texts */
    int count;
    JSON_FIELD fields[JSON_FIELDS_MAX];
} JSON_OBJECT;

/** @brief Text that grows as needed */
typedef struct text
{
    char *data;
    size_t len;
    size_t size;
} TEXT;

extern bool json_parse(JSON_OBJECT *object, const char *line, size_t len);
extern void json_free(JSON_OBJECT *object);
extern const JSON_FIELD *json_find(const JSON_OBJECT *object, const char *name);

extern void text_add(TEXT *text, const char *data, size_t len);
extern void text_puts(TEXT *text, const char *data);
extern void text_free(TEXT *text);
extern void json_add_string(TEXT *text, const char *data, size_t len);

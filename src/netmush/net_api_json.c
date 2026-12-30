/**
 * @file net_api_json.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief The part of JSON that the API needs
 * @ingroup net
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 * A request is one flat object: its values are strings, numbers, true, false
 * or null. Objects and arrays inside of it are refused.
 */

#include "config.h"

#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"

#include "net_api_json.h"

#include <stdio.h>
#include <string.h>

/** @brief What remains to read, and where to write what is decoded */
typedef struct json_reader
{
    const char *p;
    const char *end;
    char *out;
} JSON_READER;

/**
 * @brief Length of the valid UTF-8 character at p, 0 if it is not one
 *
 * @param p   Text
 * @param end Its end
 */
static int _utf8_length(const char *p, const char *end)
{
    const unsigned char *s = (const unsigned char *)p;
    int len = 0;

    if (s[0] < 0x80)
    {
        return 1;
    }

    len = (s[0] >= 0xC2 && s[0] <= 0xDF) ? 2 : (s[0] >= 0xE0 && s[0] <= 0xEF) ? 3
                                           : (s[0] >= 0xF0 && s[0] <= 0xF4)   ? 4
                                                                              : 0;

    if (len == 0 || end - p < len)
    {
        return 0;
    }

    for (int i = 1; i < len; i++)
    {
        if ((s[i] & 0xC0) != 0x80)
        {
            return 0;
        }
    }

    /* Too long forms, surrogates, and beyond U+10FFFF */
    if ((s[0] == 0xE0 && s[1] < 0xA0) || (s[0] == 0xED && s[1] > 0x9F) || (s[0] == 0xF0 && s[1] < 0x90) || (s[0] == 0xF4 && s[1] > 0x8F))
    {
        return 0;
    }

    return len;
}

/** @brief Go to the next character that is not a space */
static void _skip_spaces(JSON_READER *r)
{
    while (r->p < r->end && (*r->p == ' ' || *r->p == '\t' || *r->p == '\r' || *r->p == '\n'))
    {
        r->p++;
    }
}

/**
 * @brief Read this character, if it is the next one
 *
 * @param r Reader
 * @param c Character
 * @return false if it is another one: nothing is read
 */
static bool _take(JSON_READER *r, char c)
{
    if (r->p < r->end && *r->p == c)
    {
        r->p++;
        return true;
    }

    return false;
}

/**
 * @brief Read the four digits of a \\u escape
 *
 * @param r    Reader
 * @param code Gets the number
 */
static bool _read_hex4(JSON_READER *r, unsigned int *code)
{
    *code = 0;

    if (r->end - r->p < 4)
    {
        return false;
    }

    for (int i = 0; i < 4; i++)
    {
        char c = *r->p++;
        int digit = (c >= '0' && c <= '9') ? c - '0' : (c >= 'a' && c <= 'f') ? c - 'a' + 10
                                                   : (c >= 'A' && c <= 'F')   ? c - 'A' + 10
                                                                              : -1;

        if (digit < 0)
        {
            return false;
        }

        *code = *code * 16 + (unsigned int)digit;
    }

    return true;
}

/** @brief Decode what follows \\u. It never becomes longer than the escape. */
static bool _read_unicode(JSON_READER *r)
{
    unsigned int code = 0, low = 0;

    if (!_read_hex4(r, &code) || (code >= 0xDC00 && code <= 0xDFFF))
    {
        return false;
    }

    if (code >= 0xD800 && code <= 0xDBFF)
    {
        if (!_take(r, '\\') || !_take(r, 'u') || !_read_hex4(r, &low) || low < 0xDC00 || low > 0xDFFF)
        {
            return false;
        }

        code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
    }

    if (code < 0x80)
    {
        *r->out++ = (char)code;
    }
    else if (code < 0x800)
    {
        *r->out++ = (char)(0xC0 | (code >> 6));
        *r->out++ = (char)(0x80 | (code & 0x3F));
    }
    else if (code < 0x10000)
    {
        *r->out++ = (char)(0xE0 | (code >> 12));
        *r->out++ = (char)(0x80 | ((code >> 6) & 0x3F));
        *r->out++ = (char)(0x80 | (code & 0x3F));
    }
    else
    {
        *r->out++ = (char)(0xF0 | (code >> 18));
        *r->out++ = (char)(0x80 | ((code >> 12) & 0x3F));
        *r->out++ = (char)(0x80 | ((code >> 6) & 0x3F));
        *r->out++ = (char)(0x80 | (code & 0x3F));
    }

    return true;
}

/**
 * @brief Read a text between quotes, and decode it
 *
 * @param r     Text being read
 * @param value Text, without quotes and with an end
 * @param len   Its length
 * @return false if it is not valid
 */
static bool _read_string(JSON_READER *r, char **value, size_t *len)
{
    static const char escapes[] = "\"\\/bfnrt", decoded[] = "\"\\/\b\f\n\r\t";

    if (!_take(r, '"'))
    {
        return false;
    }

    *value = r->out;

    while (r->p < r->end && *r->p != '"')
    {
        if ((unsigned char)*r->p < 0x20)
        {
            return false;
        }

        if (*r->p == '\\')
        {
            const char *found = NULL;

            if (++r->p >= r->end)
            {
                return false;
            }

            if (*r->p == 'u')
            {
                r->p++;

                if (!_read_unicode(r))
                {
                    return false;
                }
            }
            else if (*r->p && (found = strchr(escapes, *r->p)) != NULL)
            {
                *r->out++ = decoded[found - escapes];
                r->p++;
            }
            else
            {
                return false;
            }
        }
        else
        {
            int size = _utf8_length(r->p, r->end);

            if (size == 0)
            {
                return false;
            }

            while (size-- > 0)
            {
                *r->out++ = *r->p++;
            }
        }
    }

    *len = (size_t)(r->out - *value);
    *r->out++ = '\0';
    return _take(r, '"');
}

/** @brief Is the next character a digit? */
static bool _is_digit(const JSON_READER *r)
{
    return r->p < r->end && *r->p >= '0' && *r->p <= '9';
}

/**
 * @brief Read all the digits that follow
 *
 * @return false if there is none
 */
static bool _read_digits(JSON_READER *r)
{
    if (!_is_digit(r))
    {
        return false;
    }

    while (_is_digit(r))
    {
        r->p++;
    }

    return true;
}

/**
 * @brief Read a number, as JSON defines it
 *
 * @return false if it is not valid
 */
static bool _read_number(JSON_READER *r)
{
    _take(r, '-');

    if (!_take(r, '0') && !_read_digits(r))
    {
        return false;
    }

    if (_take(r, '.') && !_read_digits(r))
    {
        return false;
    }

    if (_take(r, 'e') || _take(r, 'E'))
    {
        if (!_take(r, '+'))
        {
            _take(r, '-');
        }

        return _read_digits(r);
    }

    return true;
}

/**
 * @brief Read true, false or null
 *
 * @return false if it is something else
 */
static bool _read_literal(JSON_READER *r)
{
    static const char *literals[] = {"true", "false", "null"};

    for (int i = 0; i < 3; i++)
    {
        size_t len = strlen(literals[i]);

        if ((size_t)(r->end - r->p) >= len && !memcmp(r->p, literals[i], len))
        {
            r->p += len;
            return true;
        }
    }

    return false;
}

/** @brief Find the end of an object or an array */
static bool _read_nested(JSON_READER *r)
{
    int depth = 0;
    bool in_string = false;

    for (; r->p < r->end; r->p++)
    {
        if (in_string)
        {
            if (*r->p == '\\' && r->end - r->p > 1)
            {
                r->p++;
            }
            else if (*r->p == '"')
            {
                in_string = false;
            }
        }
        else if (*r->p == '"')
        {
            in_string = true;
        }
        else if (*r->p == '{' || *r->p == '[')
        {
            depth++;
        }
        else if ((*r->p == '}' || *r->p == ']') && --depth == 0)
        {
            r->p++;
            return true;
        }
    }

    return false;
}

/**
 * @brief Read the value of a field, of any type
 *
 * @param r     Text being read
 * @param field Where to put it
 * @return false if it is not valid
 */
static bool _read_value(JSON_READER *r, JSON_FIELD *field)
{
    field->raw = r->p;

    if (r->p < r->end && *r->p == '"')
    {
        field->type = JSON_STRING;

        if (!_read_string(r, &field->value, &field->len))
        {
            return false;
        }
    }
    else
    {
        bool number = _is_digit(r) || (r->p < r->end && *r->p == '-');
        bool nested = r->p < r->end && (*r->p == '{' || *r->p == '[');

        field->type = number ? JSON_NUMBER : nested ? JSON_NESTED : JSON_LITERAL;

        if (!(number ? _read_number(r) : nested ? _read_nested(r) : _read_literal(r)))
        {
            return false;
        }

        field->value = r->out;
        field->len = (size_t)(r->p - field->raw);
        memcpy(r->out, field->raw, field->len);
        r->out += field->len;
        *r->out++ = '\0';
    }

    field->raw_len = (size_t)(r->p - field->raw);
    return true;
}

/**
 * @brief Read a whole object
 *
 * @param r      Text being read
 * @param object Where to put its fields
 * @return false if it is not valid, or has too many fields
 */
static bool _read_object(JSON_READER *r, JSON_OBJECT *object)
{
    _skip_spaces(r);

    if (!_take(r, '{'))
    {
        return false;
    }

    _skip_spaces(r);

    if (!_take(r, '}'))
    {
        do
        {
            JSON_FIELD *field = &object->fields[object->count];
            size_t len = 0;

            if (object->count >= JSON_FIELDS_MAX)
            {
                return false;
            }

            _skip_spaces(r);

            if (!_read_string(r, &field->name, &len) || strlen(field->name) != len || json_find(object, field->name))
            {
                return false;
            }

            _skip_spaces(r);

            if (!_take(r, ':'))
            {
                return false;
            }

            _skip_spaces(r);

            if (!_read_value(r, field))
            {
                return false;
            }

            object->count++;
            _skip_spaces(r);
        } while (_take(r, ','));

        if (!_take(r, '}'))
        {
            return false;
        }
    }

    _skip_spaces(r);
    return r->p == r->end;
}

/**
 * @brief Read a request.
 *
 * @param object Result, to free with json_free() even after an error
 * @param line   Must stay valid as long as the raw values are used
 * @param len    Length
 * @return false if it is not a flat JSON object
 */
bool json_parse(JSON_OBJECT *object, const char *line, size_t len)
{
    JSON_READER reader = {line, line + len, NULL};

    memset(object, 0, sizeof(*object));

    /* What is decoded is never longer, but each value can add a final NUL */
    object->storage = XMALLOC(len + 2 * JSON_FIELDS_MAX + 2, "object->storage");
    reader.out = object->storage;
    return _read_object(&reader, object);
}

/** @brief Free an object read by json_parse() */
void json_free(JSON_OBJECT *object)
{
    XFREE(object->storage);
    object->storage = NULL;
    object->count = 0;
}

/**
 * @brief Find a field of an object
 *
 * @param object Object
 * @param name   Name of the field
 * @return The field, or NULL
 */
const JSON_FIELD *json_find(const JSON_OBJECT *object, const char *name)
{
    for (int i = 0; i < object->count; i++)
    {
        if (!strcmp(object->fields[i].name, name))
        {
            return &object->fields[i];
        }
    }

    return NULL;
}

/**
 * @brief Add bytes to a text, which grows as needed
 *
 * @param text Text. A TEXT full of zeros is an empty one
 * @param data Bytes
 * @param len  How many
 */
void text_add(TEXT *text, const char *data, size_t len)
{
    if (len == 0)
    {
        return;
    }

    if (text->len + len > text->size)
    {
        size_t size = text->size ? text->size : 256;
        char *grown = NULL;

        while (size < text->len + len)
        {
            size *= 2;
        }

        grown = XMALLOC(size, "text->data");

        if (text->data)
        {
            memcpy(grown, text->data, text->len);
            XFREE(text->data);
        }

        text->data = grown;
        text->size = size;
    }

    memcpy(text->data + text->len, data, len);
    text->len += len;
}

/**
 * @brief Add a C string to a text
 *
 * @param text Text to complete
 * @param data Data
 */
void text_puts(TEXT *text, const char *data)
{
    text_add(text, data, strlen(data));
}

/** @brief Free a text. It is then empty, and can be used again */
void text_free(TEXT *text)
{
    if (text->data)
    {
        XFREE(text->data);
    }

    memset(text, 0, sizeof(*text));
}

/**
 * @brief Add a string to a message, with its quotes.
 *
 * The game does not check its texts: bytes that are not UTF-8 are taken as
 * Latin-1, so the message is always valid.
 *
 * @param text Text to complete
 * @param data Text of the game
 * @param len  Its length
 */
void json_add_string(TEXT *text, const char *data, size_t len)
{
    const char *end = data + len;
    char escape[8];

    text_add(text, "\"", 1);

    while (data < end)
    {
        unsigned char c = (unsigned char)*data;
        int size = _utf8_length(data, end);

        if (c == '"' || c == '\\')
        {
            escape[0] = '\\';
            escape[1] = (char)c;
            text_add(text, escape, 2);
            data++;
        }
        else if (c < 0x20 || c == 0x7F || size == 0)
        {
            snprintf(escape, sizeof(escape), "\\u%04x", c);
            text_puts(text, escape);
            data++;
        }
        else
        {
            text_add(text, data, (size_t)size);
            data += size;
        }
    }

    text_add(text, "\"", 1);
}

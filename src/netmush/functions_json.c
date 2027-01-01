/**
 * @file functions_json.c
 * @ingroup functions
 * @brief JSON for the softcode: json(), json_query(), json_mod(), isjson(), and the texts of GMCP
 *
 * A JSON text is only checked and read in place, never stored in another form: the server only carries it.
 */

#include "config.h"

#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"

#include <ctype.h>
#include <stdbool.h>
#include <string.h>
#include <strings.h>

#define JSON_DEPTH 32 /*!< Arrays and objects inside each other: more is not valid here */
#define FIRST_HIGH 0xD800 /*!< A code over 0xFFFF is written as two: the first one starts here */
#define FIRST_LOW 0xDC00  /*!< And the second one here */
#define LAST_LOW 0xDFFF

/** @brief Skip the spaces between two parts */
static const char *skip_spaces(const char *text)
{
	return text + strspn(text, " \t\r\n");
}

/** @brief Read the 4 digits of \\u, or return -1 */
static int read_code(const char *text)
{
	int code = 0;

	for (int i = 0; i < 4; i++)
	{
		const char *digits = "0123456789abcdef", *found = text[i] ? strchr(digits, tolower((unsigned char)text[i])) : NULL;

		if (!found)
		{
			return -1;
		}

		code = code * 16 + (int)(found - digits);
	}

	return code;
}

/** @brief Find the end of a string, or return NULL if it is not valid */
static const char *skip_string(const char *text)
{
	if (*text != '"')
	{
		return NULL;
	}

	for (text++; *text != '"'; text++)
	{
		if ((unsigned char)*text < ' ')
		{
			return NULL; /* Also the end of the text */
		}

		if (*text == '\\')
		{
			text++;

			if (*text == 'u')
			{
				if (read_code(text + 1) < 0)
				{
					return NULL;
				}

				text += 4;
			}
			else if (!*text || !strchr("\"\\/bfnrt", *text))
			{
				return NULL;
			}
		}
	}

	return text + 1;
}

/** @brief Find the end of a number, or return NULL if it is not valid */
static const char *skip_number(const char *text)
{
	static const char digits[] = "0123456789";
	size_t size = 0;

	text += *text == '-';
	size = strspn(text, digits);

	if (!size || (*text == '0' && size > 1))
	{
		return NULL;
	}

	text += size;

	if (*text == '.')
	{
		size = strspn(++text, digits);
		text = size ? text + size : NULL;
	}

	if (text && (*text == 'e' || *text == 'E'))
	{
		text++;
		text += *text == '-' || *text == '+';
		size = strspn(text, digits);
		text = size ? text + size : NULL;
	}

	return text;
}

/**
 * @brief Find the end of a value, or return NULL if it is not valid. There is no space before it
 *
 * @param text  Text
 * @param depth How many values it is inside of
 */
static const char *skip_value(const char *text, int depth)
{
	static const char *const words[] = {"true", "false", "null"};
	const char close = (*text == '{') ? '}' : ']';

	if (*text == '"')
	{
		return skip_string(text);
	}

	for (size_t i = 0; i < sizeof(words) / sizeof(words[0]); i++)
	{
		if (!strncmp(text, words[i], strlen(words[i])))
		{
			return text + strlen(words[i]);
		}
	}

	if (*text != '{' && *text != '[')
	{
		return skip_number(text);
	}

	if (depth >= JSON_DEPTH)
	{
		return NULL;
	}

	text = skip_spaces(text + 1);

	if (*text == close)
	{
		return text + 1;
	}

	while (true)
	{
		if (close == '}')
		{
			text = skip_string(text);

			if (!text || *(text = skip_spaces(text)) != ':')
			{
				return NULL;
			}

			text = skip_spaces(text + 1);
		}

		text = skip_value(text, depth + 1);

		if (!text)
		{
			return NULL;
		}

		text = skip_spaces(text);

		if (*text == close)
		{
			return text + 1;
		}

		if (*text != ',')
		{
			return NULL;
		}

		text = skip_spaces(text + 1);
	}
}

/** @brief Tell if a text is one JSON value */
bool json_is_valid(const char *text)
{
	const char *end = skip_value(skip_spaces(text), 0);

	return end && !*skip_spaces(end);
}

/**
 * @brief Give the next key and value of an object, or the next value of an array. Start with the text of the container. Returns false at the end
 *
 * @param at    Where we are
 * @param key   Gets the key
 * @param value Gets the value
 * @param end   Gets the end of the value
 */
static bool next_item(const char **at, const char **key, const char **value, const char **end)
{
	const char *text = *at;

	/* The bracket that opens it, or the comma after the previous value */
	text = skip_spaces(text + 1);

	if (*text == '}' || *text == ']')
	{
		return false;
	}

	*key = NULL;

	if (*text == '"')
	{
		const char *after = skip_spaces(skip_string(text));

		if (*after == ':')
		{
			*key = text;
			text = skip_spaces(after + 1);
		}
	}

	*value = text;
	*end = skip_value(text, 0);
	*at = skip_spaces(*end);
	return true;
}

/** @brief Tell if the text at this place ends its container: next_item() must not be called */
static bool is_last(const char *at)
{
	return *at == '}' || *at == ']';
}

/** @brief Write a character of a string, if the game can have it */
static void write_code(int code, char *buff, char **bufc)
{
	char bytes[5] = "";

	if (code == '\n')
	{
		XSAFECRLF(buff, bufc);
		return;
	}

	if (code < ' ' ? code != '\t' : code == 0x7F)
	{
		return;
	}

	if (code < 0x80)
	{
		bytes[0] = (char)code;
	}
	else if (mushconf.charset != CHARSET_UTF8 || (code >= FIRST_HIGH && code <= LAST_LOW))
	{
		bytes[0] = '?';
	}
	else if (code < 0x800)
	{
		bytes[0] = (char)(0xC0 | code >> 6);
		bytes[1] = (char)(0x80 | (code & 0x3F));
	}
	else if (code < 0x10000)
	{
		bytes[0] = (char)(0xE0 | code >> 12);
		bytes[1] = (char)(0x80 | (code >> 6 & 0x3F));
		bytes[2] = (char)(0x80 | (code & 0x3F));
	}
	else
	{
		bytes[0] = (char)(0xF0 | code >> 18);
		bytes[1] = (char)(0x80 | (code >> 12 & 0x3F));
		bytes[2] = (char)(0x80 | (code >> 6 & 0x3F));
		bytes[3] = (char)(0x80 | (code & 0x3F));
	}

	/* All of its bytes, or none */
	if ((size_t)(*bufc - buff) + strlen(bytes) < LBUF_SIZE)
	{
		XSAFELBSTR(bytes, buff, bufc);
	}
}

/** @brief Write the text of a valid string */
static void write_string(const char *text, char *buff, char **bufc)
{
	static const char letters[] = "bfnrt", codes[] = "\b\f\n\r\t";
	char *start = *bufc;

	for (text++; *text != '"'; text++)
	{
		if (*text != '\\')
		{
			XSAFELBCHR(*text, buff, bufc);
			continue;
		}

		text++;

		if (*text == 'u')
		{
			int code = read_code(text + 1), low = 0;

			text += 4;

			if (code >= FIRST_HIGH && code < FIRST_LOW && text[1] == '\\' && text[2] == 'u' && (low = read_code(text + 3)) >= FIRST_LOW && low <= LAST_LOW)
			{
				code = 0x10000 + ((code - FIRST_HIGH) << 10) + (low - FIRST_LOW);
				text += 6;
			}

			write_code(code, buff, bufc);
		}
		else
		{
			const char *letter = strchr(letters, *text);

			write_code(letter ? codes[letter - letters] : *text, buff, bufc);
		}
	}

	**bufc = '\0';

	/* The same rules as for what a player types: some characters are refused, the others have one form */
	*bufc = start + utf8_clean(start, LBUF_SIZE - (size_t)(start - buff), false);
}

/** @brief Write a text as a JSON string. Without its colors */
static void quote_text(const char *text, char *buff, char **bufc)
{
	char *plain = ansi_strip_ansi(text);

	XSAFELBCHR('"', buff, bufc);

	for (const char *at = plain; *at; at++)
	{
		if (*at == '"' || *at == '\\')
		{
			XSAFELBCHR('\\', buff, bufc);
			XSAFELBCHR(*at, buff, bufc);
		}
		else if (*at == '\n')
		{
			XSAFELBSTR("\\n", buff, bufc);
		}
		else if (*at == '\t')
		{
			XSAFELBSTR("\\t", buff, bufc);
		}
		else if ((unsigned char)*at >= ' ' && *at != 0x7F)
		{
			XSAFELBCHR(*at, buff, bufc);
		}
	}

	XSAFELBCHR('"', buff, bufc);
	XFREE(plain);
}

/** @brief Write each character that is not ASCII as \\u: a game in the legacy mode can then have this text. For XFREE() */
char *json_to_ascii(const char *text)
{
	char *result = XMALLOC(strlen(text) * 6 + 1, "result"), *end = result;

	while (*text)
	{
		unsigned char first = (unsigned char)*text++;
		int code = first, more = (first >= 0xF0) ? 3 : (first >= 0xE0) ? 2 : (first >= 0xC0) ? 1 : 0;

		if (first < 0x80)
		{
			*end++ = (char)first;
			continue;
		}

		code &= 0x3F >> more;

		for (; more && *text; more--)
		{
			code = code << 6 | (*text++ & 0x3F);
		}

		if (code >= 0x10000)
		{
			end += XSPRINTF(end, "\\u%04x", (unsigned int)(FIRST_HIGH + ((code - 0x10000) >> 10 & 0x3FF)));
			code = FIRST_LOW + ((code - 0x10000) & 0x3FF);
		}

		end += XSPRINTF(end, "\\u%04x", (unsigned int)(code & 0xFFFF));
	}

	*end = '\0';
	return result;
}

/** @brief json(\<type>[, \<value>...]): write a JSON value */
void fun_json(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 1, MAX_NFARGS, buff, bufc))
	{
		return;
	}

	const char *type = fargs[0], *error = NULL;
	char *text = XMALLOC(LBUF_SIZE, "text"), *end = text;
	bool object = !strcasecmp(type, "object");

	(void)player;
	(void)caller;
	(void)cause;
	(void)cargs;
	(void)ncargs;

	if (!strcasecmp(type, "null") && nfargs == 1)
	{
		XSAFELBSTR("null", text, &end);
	}
	else if (!strcasecmp(type, "string") && nfargs == 2)
	{
		quote_text(fargs[1], text, &end);
	}
	else if (!strcasecmp(type, "boolean") && nfargs == 2)
	{
		XSAFELBSTR((strcasecmp(fargs[1], "false") && xlate(fargs[1])) ? "true" : "false", text, &end);
	}
	else if (!strcasecmp(type, "number") && nfargs == 2)
	{
		char *number = trim_spaces(fargs[1]);
		const char *stop = skip_number(number);

		XSAFELBSTR(number, text, &end);
		error = (stop && !*stop) ? NULL : "#-1 ARGUMENT MUST BE NUMBER";
		XFREE(number);
	}
	else if (object || !strcasecmp(type, "array"))
	{
		int step = object ? 2 : 1;

		XSAFELBCHR(object ? '{' : '[', text, &end);

		if ((nfargs - 1) % step)
		{
			error = "#-1 A VALUE IS MISSING";
		}

		/* json(array,) has an empty value, but is an empty array */
		for (int i = 1; i + step <= nfargs && !error && !(i == 1 && nfargs == 2 && !*fargs[1]); i += step)
		{
			if (i > 1)
			{
				XSAFELBCHR(',', text, &end);
			}

			if (object)
			{
				quote_text(fargs[i], text, &end);
				XSAFELBCHR(':', text, &end);
			}

			error = json_is_valid(fargs[i + step - 1]) ? NULL : "#-1 INVALID JSON";
			XSAFELBSTR(fargs[i + step - 1], text, &end);
		}

		XSAFELBCHR(object ? '}' : ']', text, &end);
	}
	else
	{
		error = "#-1 INVALID TYPE OR NUMBER OF ARGUMENTS";
	}

	*end = '\0';

	/* A text that was cut is no longer valid */
	if (!error && !json_is_valid(text))
	{
		error = "#-1 INVALID JSON";
	}

	XSAFELBSTR(error ? error : text, buff, bufc);
	XFREE(text);
}

/**
 * @brief Find a value inside of another one, with its key or its number. Returns NULL if there is none
 *
 * @param text   Text
 * @param wanted Key, or number from 0
 */
static const char *find_item(const char *text, char *wanted)
{
	const char *key = NULL, *value = NULL, *end = NULL, *found = NULL;
	int number = is_integer(wanted) ? (int)strtol(wanted, NULL, 10) : -1;

	if (*text != '{' && *text != '[')
	{
		return NULL;
	}

	for (bool more = true, object = *text == '{'; more && !found && next_item(&text, &key, &value, &end); more = !is_last(text))
	{
		if (object)
		{
			char *name = XMALLOC(LBUF_SIZE, "name"), *stop = name;

			write_string(key, name, &stop);
			*stop = '\0';
			found = strcmp(name, wanted) ? NULL : value;
			XFREE(name);
		}
		else if (number-- == 0)
		{
			found = value;
		}
	}

	return found;
}

/** @brief Name of the type of a valid value */
static const char *type_name(const char *value)
{
	switch (*value)
	{
	case '{':
		return "object";
	case '[':
		return "array";
	case '"':
		return "string";
	case 'n':
		return "null";
	case 't':
	case 'f':
		return "boolean";
	default:
		return "number";
	}
}

/** @brief json_query(\<json>, \<what>[, \<key>...]): read a JSON value, or one that is inside of it */
void fun_json_query(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	const char *value = NULL, *what = NULL, *key = NULL, *item = NULL, *end = NULL;

	(void)player;
	(void)caller;
	(void)cause;
	(void)cargs;
	(void)ncargs;

	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 2, MAX_NFARGS, buff, bufc))
	{
		return;
	}

	value = skip_spaces(fargs[0]);
	what = fargs[1];

	if (!json_is_valid(value))
	{
		XSAFELBSTR("#-1 INVALID JSON", buff, bufc);
		return;
	}

	for (int i = 2; i < nfargs && value; i++)
	{
		value = find_item(value, fargs[i]);
	}

	if (!strcasecmp(what, "exists"))
	{
		XSAFEBOOL(buff, bufc, value != NULL);
	}
	else if (!strcasecmp(what, "type"))
	{
		XSAFELBSTR(value ? type_name(value) : "", buff, bufc);
	}
	else if (!strcasecmp(what, "size") || !strcasecmp(what, "keys"))
	{
		bool keys = tolower((unsigned char)*what) == 'k', container = value && (*value == '{' || *value == '[');
		int count = 0;

		if (keys)
		{
			XSAFELBCHR('[', buff, bufc);
		}

		for (bool more = container; more && next_item(&value, &key, &item, &end); more = !is_last(value))
		{
			if (keys && key)
			{
				if (count)
				{
					XSAFELBCHR(',', buff, bufc);
				}

				XSAFESTRNCAT(buff, bufc, key, (size_t)(skip_string(key) - key), LBUF_SIZE - 1);
			}

			count++;
		}

		if (keys)
		{
			XSAFELBCHR(']', buff, bufc);
		}
		else
		{
			XSAFELTOS(buff, bufc, container ? count : (value && *value != 'n'), LBUF_SIZE);
		}
	}
	else if (!strcasecmp(what, "get") || !strcasecmp(what, "unescape"))
	{
		if (value && *value == '"' && tolower((unsigned char)*what) == 'u')
		{
			write_string(value, buff, bufc);
		}
		else if (value)
		{
			XSAFESTRNCAT(buff, bufc, value, (size_t)(skip_value(value, 0) - value), LBUF_SIZE - 1);
		}
	}
	else
	{
		XSAFELBSTR("#-1 INVALID ACTION", buff, bufc);
	}
}

/** @brief isjson(\<text>[, \<type>]): tell if a text is valid JSON, and has this type */
void fun_isjson(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	static const char *const types[] = {"string", "number", "object", "array", "null", "boolean", "true", "false"};
	const char *value = NULL, *type = NULL;

	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 1, 2, buff, bufc))
	{
		return;
	}

	for (size_t i = 0; nfargs == 2 && !type && i < sizeof(types) / sizeof(types[0]); i++)
	{
		type = strcasecmp(fargs[1], types[i]) ? NULL : types[i];
	}

	if (nfargs == 2 && !type)
	{
		XSAFELBSTR("#-1 INVALID TYPE", buff, bufc);
		return;
	}

	value = skip_spaces(fargs[0]);
	XSAFEBOOL(buff, bufc, json_is_valid(value) && (!type || !strcmp(type, type_name(value)) || ((*type == 't' || *type == 'f') && *type == *value)));
}

/** @brief Read the next character of the text of a valid string, or -1 at its end. The code of an escape is read */
static int next_code(const char **at)
{
	static const char letters[] = "bfnrt", codes[] = "\b\f\n\r\t";
	const char *text = *at;
	size_t size = 1;
	int code = 0;

	if (*text == '"')
	{
		return -1;
	}

	if (*text != '\\')
	{
		code = (unsigned char)*text < 0x80 ? *text : (int)utf8_read_code(text, &size);
		*at = text + (size ? size : 1);
		return code;
	}

	if (text[1] != 'u')
	{
		const char *letter = strchr(letters, text[1]);

		*at = text + 2;
		return letter ? codes[letter - letters] : text[1];
	}

	code = read_code(text + 2);
	text += 6;

	if (code >= FIRST_HIGH && code < FIRST_LOW && text[0] == '\\' && text[1] == 'u')
	{
		const int low = read_code(text + 2);

		if (low >= FIRST_LOW && low <= LAST_LOW)
		{
			code = 0x10000 + ((code - FIRST_HIGH) << 10) + (low - FIRST_LOW);
			text += 6;
		}
	}

	*at = text;
	return code;
}

/**
 * @brief Tell if two valid strings have the same text, however it is written
 *
 * @param first  Text, with its quotes
 * @param second The other one
 */
static bool same_string(const char *first, const char *second)
{
	int code = 0;

	first++;
	second++;

	do
	{
		code = next_code(&first);

		if (code != next_code(&second))
		{
			return false;
		}
	} while (code >= 0);

	return true;
}

/** @brief Write a valid value without the spaces between its parts */
static void write_compact(const char *text, char *buff, char **bufc)
{
	for (const char *end = skip_value(text, 0); text < end;)
	{
		const char *stop = (*text == '"') ? skip_string(text) : text + 1;

		if (!strchr(" \t\r\n", *text))
		{
			XSAFESTRNCAT(buff, bufc, text, (size_t)(stop - text), LBUF_SIZE - 1);
		}

		text = stop;
	}
}

/** @brief A step of a path: a key, or a number in an array */
typedef struct
{
	char *key;		/*!< Key, written in JSON, or NULL for a number */
	long number;	/*!< Number in the array */
	bool from_end;	/*!< Counted from the end: the last one is 1, and 0 is after it */
} JSON_STEP;

/** @brief What json_mod() has to do */
typedef struct
{
	JSON_STEP steps[JSON_DEPTH];
	int count;
	bool adds;		   /*!< Can create the value */
	bool changes;	   /*!< Can change the value that is there */
	const char *value; /*!< New value, or NULL to remove it */
} JSON_EDIT;

/**
 * @brief Read a path, such as $.name.list[2], $."a key", or $[#] for what comes after the end of an array
 *
 * @param path File
 * @param edit Gets the path
 * @return false if the path is not valid. The keys must be freed in all cases
 */
static bool read_path(const char *path, JSON_EDIT *edit)
{
	path = skip_spaces(path);

	if (*path++ != '$')
	{
		return false;
	}

	while (*path && *skip_spaces(path))
	{
		JSON_STEP *step = &edit->steps[edit->count];

		if (edit->count == JSON_DEPTH)
		{
			return false;
		}

		if (*path == '.' && path[1] == '"')
		{
			const char *end = skip_string(++path);

			if (!end)
			{
				return false;
			}

			step->key = XASPRINTF("step->key", "%.*s", (int)(end - path), path);
			path = end;
			edit->count++;
		}
		else if (*path == '.')
		{
			const size_t size = strcspn(++path, ".[");
			char *key = XASPRINTF("key", "%.*s", (int)size, path), *end = NULL;

			if (!size)
			{
				XFREE(key);
				return false;
			}

			step->key = end = XMALLOC(LBUF_SIZE, "step->key");
			quote_text(key, step->key, &end);
			*end = '\0';
			XFREE(key);
			path += size;
			edit->count++;
		}
		else if (*path == '[')
		{
			step->from_end = *++path == '#';

			if (step->from_end)
			{
				path++;

				if (*path == '-' && isdigit((unsigned char)path[1]))
				{
					path++;
				}
				else if (*path != ']')
				{
					return false;
				}
			}
			else if (!isdigit((unsigned char)*path))
			{
				return false;
			}

			for (; isdigit((unsigned char)*path); path++)
			{
				step->number = (step->number < LBUF_SIZE) ? step->number * 10 + (*path - '0') : LBUF_SIZE;
			}

			if (*path++ != ']')
			{
				return false;
			}

			edit->count++;
		}
		else
		{
			return false;
		}
	}

	return true;
}

/**
 * @brief Tell if the rest of a path can be created where there is nothing: in an array, only the first value
 *
 * @param edit  Change, with its path
 * @param depth Place in the path
 */
static bool can_create(const JSON_EDIT *edit, int depth)
{
	for (int i = depth; i < edit->count; i++)
	{
		if (!edit->steps[i].key && edit->steps[i].number)
		{
			return false;
		}
	}

	return edit->adds;
}

/**
 * @brief Write a value that did not exist, inside of what the rest of the path asks for
 *
 * @param edit  Change, with its path
 * @param depth Place in the path
 * @param buff  Buffer of the result
 * @param bufc  Where to write next in it
 */
static void write_created(const JSON_EDIT *edit, int depth, char *buff, char **bufc)
{
	for (int i = depth; i < edit->count; i++)
	{
		XSAFELBCHR(edit->steps[i].key ? '{' : '[', buff, bufc);

		if (edit->steps[i].key)
		{
			XSAFELBSTR(edit->steps[i].key, buff, bufc);
			XSAFELBCHR(':', buff, bufc);
		}
	}

	write_compact(edit->value, buff, bufc);

	for (int i = edit->count - 1; i >= depth; i--)
	{
		XSAFELBCHR(edit->steps[i].key ? '}' : ']', buff, bufc);
	}
}

/** @brief Count the values of an array */
static long count_items(const char *text)
{
	const char *key = NULL, *value = NULL, *end = NULL;
	long count = 0;

	for (bool more = true; more && next_item(&text, &key, &value, &end); more = !is_last(text))
	{
		count++;
	}

	return count;
}

/**
 * @brief Write a value with the change that the rest of the path asks for
 *
 * @param text  Value
 * @param edit  Change, with its path
 * @param depth Place in the path
 * @param buff  Buffer of the result
 * @param bufc  Where to write next in it
 */
static void write_edited(const char *text, const JSON_EDIT *edit, int depth, char *buff, char **bufc)
{
	const JSON_STEP *step = &edit->steps[depth];

	if (depth == edit->count)
	{
		write_compact(edit->changes ? edit->value : text, buff, bufc);
		return;
	}

	if (*text != (step->key ? '{' : '['))
	{
		write_compact(text, buff, bufc);
		return;
	}

	const char *key = NULL, *value = NULL, *end = NULL;
	const long total = step->key ? 0 : count_items(text), wanted = step->from_end ? total - step->number : step->number;
	long number = 0;
	bool found = false, first = true;

	XSAFELBCHR(*text, buff, bufc);

	for (bool more = true; more && next_item(&text, &key, &value, &end); more = !is_last(text), number++)
	{
		const bool here = !found && (step->key ? same_string(key, step->key) : number == wanted);

		found = found || here;

		if (here && !edit->value && depth + 1 == edit->count)
		{
			continue;
		}

		if (!first)
		{
			XSAFELBCHR(',', buff, bufc);
		}

		first = false;

		if (key && step->key)
		{
			XSAFESTRNCAT(buff, bufc, key, (size_t)(skip_string(key) - key), LBUF_SIZE - 1);
			XSAFELBCHR(':', buff, bufc);
		}

		if (here)
		{
			write_edited(value, edit, depth + 1, buff, bufc);
		}
		else
		{
			write_compact(value, buff, bufc);
		}
	}

	if (!found && (step->key || wanted == total) && can_create(edit, depth + 1))
	{
		if (!first)
		{
			XSAFELBCHR(',', buff, bufc);
		}

		if (step->key)
		{
			XSAFELBSTR(step->key, buff, bufc);
			XSAFELBCHR(':', buff, bufc);
		}

		write_created(edit, depth + 1, buff, bufc);
	}

	XSAFELBCHR(step->key ? '}' : ']', buff, bufc);
}

/**
 * @brief Find the value of a key, written in JSON, in an object. Returns NULL if there is none
 *
 * @param text   Text
 * @param wanted Key, with its quotes
 */
static const char *find_key(const char *text, const char *wanted)
{
	const char *key = NULL, *value = NULL, *end = NULL;

	for (bool more = true; more && next_item(&text, &key, &value, &end); more = !is_last(text))
	{
		if (same_string(key, wanted))
		{
			return value;
		}
	}

	return NULL;
}

/**
 * @brief Write a value changed by a patch (RFC 7396): the keys of the patch replace those of the object, and null removes them
 *
 * @param text Value to change, or NULL if there is none
 * @param patch Patch
 * @param buff Buffer of the result
 * @param bufc Where to write next in it
 */
static void write_patched(const char *text, const char *patch, char *buff, char **bufc)
{
	const char *key = NULL, *value = NULL, *end = NULL;
	const char *object = (text && *text == '{') ? text : NULL, *at = object;
	bool first = true;

	if (*patch != '{')
	{
		write_compact(patch, buff, bufc);
		return;
	}

	XSAFELBCHR('{', buff, bufc);

	/* The keys of the object, then the new ones */
	for (int pass = 0; pass < 2; pass++, at = patch)
	{
		for (bool more = at != NULL; more && next_item(&at, &key, &value, &end); more = !is_last(at))
		{
			const char *other = pass ? (object ? find_key(object, key) : NULL) : find_key(patch, key);

			if (pass ? (other || *value == 'n') : (other && *other == 'n'))
			{
				continue;
			}

			if (!first)
			{
				XSAFELBCHR(',', buff, bufc);
			}

			first = false;
			XSAFESTRNCAT(buff, bufc, key, (size_t)(skip_string(key) - key), LBUF_SIZE - 1);
			XSAFELBCHR(':', buff, bufc);

			if (pass || other)
			{
				write_patched(pass ? NULL : value, pass ? value : other, buff, bufc);
			}
			else
			{
				write_compact(value, buff, bufc);
			}
		}
	}

	XSAFELBCHR('}', buff, bufc);
}

/** @brief json_mod(\<json>, \<action>, \<path>[, \<value>]): change a JSON value */
void fun_json_mod(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	static const struct
	{
		const char *name;
		bool adds, changes, removes;
	} actions[] = {{"set", true, true, false}, {"insert", true, false, false}, {"replace", false, true, false}, {"remove", false, true, true}, {"patch", false, false, false}};
	const size_t patch = sizeof(actions) / sizeof(actions[0]) - 1;
	const char *json = NULL, *error = NULL;
	char *text = NULL, *end = NULL;
	JSON_EDIT edit = {0};
	size_t action = 0;

	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 3, 4, buff, bufc))
	{
		return;
	}

	json = skip_spaces(fargs[0]);
	edit.value = (nfargs > 3) ? skip_spaces(fargs[3]) : "null";

	while (action <= patch && strcasecmp(fargs[1], actions[action].name))
	{
		action++;
	}

	if (action > patch)
	{
		error = "#-1 UNKNOWN OPERATION";
	}
	else if (!json_is_valid(json) || (action == patch ? !json_is_valid(fargs[2]) : !actions[action].removes && !json_is_valid(edit.value)))
	{
		error = "#-1 INVALID JSON";
	}
	else if (action != patch && (!read_path(fargs[2], &edit) || (actions[action].removes && !edit.count)))
	{
		error = "#-1 INVALID PATH";
	}
	else
	{
		text = end = XMALLOC(LBUF_SIZE, "text");

		if (action == patch)
		{
			write_patched(json, skip_spaces(fargs[2]), text, &end);
		}
		else
		{
			edit.adds = actions[action].adds;
			edit.changes = actions[action].changes;
			edit.value = actions[action].removes ? NULL : edit.value;
			write_edited(json, &edit, 0, text, &end);
		}

		*end = '\0';

		/* A text that was cut is no longer valid, nor one with too many levels */
		error = json_is_valid(text) ? NULL : "#-1 INVALID JSON";
	}

	XSAFELBSTR(error ? error : text, buff, bufc);
	XFREE(text);

	for (int i = 0; i < JSON_DEPTH; i++)
	{
		XFREE(edit.steps[i].key);
	}
}

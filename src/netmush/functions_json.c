/**
 * @file functions_json.c
 * @brief JSON for the softcode: json(), json_query(), and the texts of GMCP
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

/** @brief Read the 4 digits of \u, or return -1 */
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

/** @brief Find the end of a value, or return NULL if it is not valid. There is no space before it */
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

/** @brief Give the next key and value of an object, or the next value of an array. Start with the text of the container. Returns false at the end */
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

/** @brief Write each character that is not ASCII as \u: a game in the legacy mode can then have this text. For XFREE() */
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
			end += XSPRINTF(end, "\\u%04x", FIRST_HIGH + ((code - 0x10000) >> 10 & 0x3FF));
			code = FIRST_LOW + ((code - 0x10000) & 0x3FF);
		}

		end += XSPRINTF(end, "\\u%04x", code & 0xFFFF);
	}

	*end = '\0';
	return result;
}

/** @brief json(<type>[, <value>...]): write a JSON value */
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

/** @brief Find a value inside of another one, with its key or its number. Returns NULL if there is none */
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

/** @brief json_query(<json>, <what>[, <key>...]): read a JSON value, or one that is inside of it */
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
		XSAFELBSTR(!value ? "" : (*value == '{') ? "object" : (*value == '[') ? "array" : (*value == '"') ? "string" : (*value == 'n') ? "null" : (*value == 't' || *value == 'f') ? "boolean" : "number", buff, bufc);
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

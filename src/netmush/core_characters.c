/**
 * @file core_characters.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Characters of UTF-8 texts: limits, width on the screen and case
 * @version 4.0
 *
 * A character is what the player sees. Unicode calls it a grapheme cluster: a letter with its
 * accents, a flag or an emoji can be made of several codes, and each code of several bytes.
 *
 * All these functions accept any text. A byte that is not valid UTF-8 is a character by itself.
 *
 * @copyright Copyright (C) 1989-2026 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#include "config.h"

#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"

#include <stdbool.h>
#include <string.h>
#include <utf8proc.h>

#define MAX_CHARACTER_CODES 32 /*!< A longer character is cut: a text of accents only has no other limit */
#define EMOJI_STYLE 0xFE0F	   /*!< Follows a symbol to show it as an emoji, on two columns */
#define FIRST_FLAG_LETTER 0x1F1E6
#define LAST_FLAG_LETTER 0x1F1FF
#define CAPITAL_DOTTED_I 0x130
#define SMALL_DOTLESS_I 0x131

/** @brief Tell if a byte is a character of ASCII, or the end of the text */
static inline bool is_ascii(char c)
{
	return (unsigned char)c < 0x80;
}

/** @brief Tell if a byte continues a code */
static inline bool is_continuation(char c)
{
	return ((unsigned char)c & 0xC0) == 0x80;
}

/**
 * @brief Read a code
 *
 * @param text Text, not at its end
 * @param code Code, or -1 for a byte that is not valid
 * @return size_t Number of bytes of the code, never 0
 */
static size_t read_code(const char *text, utf8proc_int32_t *code)
{
	if (is_ascii(*text))
	{
		*code = *text;
		return 1;
	}

	utf8proc_ssize_t size = utf8proc_iterate((const utf8proc_uint8_t *)text, -1, code);

	if (size <= 0)
	{
		*code = -1;
		return 1;
	}

	return (size_t)size;
}

/**
 * @brief Number of bytes of the character that starts here
 *
 * @param text Text
 * @return size_t Number of bytes, 0 at the end of the text
 */
size_t utf8_size(const char *text)
{
	if (!*text)
	{
		return 0;
	}

	/* Unicode makes one character of "\r\n". They stay two here, as they always were */
	if (is_ascii(text[0]) && is_ascii(text[1]))
	{
		return 1;
	}

	utf8proc_int32_t code, next, state = 0;
	size_t size = read_code(text, &code);

	for (int codes = 1; code >= 0 && text[size] && codes < MAX_CHARACTER_CODES; codes++)
	{
		size_t next_size = read_code(text + size, &next);

		if (next < 0 || utf8proc_grapheme_break_stateful(code, next, &state))
		{
			break;
		}

		size += next_size;
		code = next;
	}

	return size;
}

/**
 * @brief Number of characters of a text
 *
 * @param text Text, without colors
 * @return size_t Number of characters
 */
size_t utf8_count(const char *text)
{
	size_t count = 0;

	for (; *text; text += utf8_size(text))
	{
		count++;
	}

	return count;
}

/**
 * @brief Number of columns that a character takes on the screen
 *
 * @param text Text
 * @param size Number of bytes of its first character, from utf8_size()
 * @return int 0, 1 or 2. Always 1 for ASCII, also for the control characters
 */
int utf8_width(const char *text, size_t size)
{
	int width = 0, flag_letters = 0;

	if (size == 1)
	{
		return 1;
	}

	for (const char *end = text + size; text < end;)
	{
		utf8proc_int32_t code;

		text += read_code(text, &code);
		int columns = (code < 0) ? 1 : utf8proc_charwidth(code);

		if (code >= FIRST_FLAG_LETTER && code <= LAST_FLAG_LETTER)
		{
			flag_letters++;
		}

		if (code == EMOJI_STYLE || flag_letters == 2)
		{
			columns = 2;
		}

		width = (columns > width) ? columns : width;
	}

	return width;
}

/**
 * @brief Find where to cut a text, so that its last character stays whole
 *
 * @param text Text
 * @param size Number of bytes to keep at most. The text is not shorter
 * @return size_t Number of bytes to keep
 */
size_t utf8_cut(const char *text, size_t size)
{
	if (size == 0 || (is_ascii(text[size]) && is_ascii(text[size - 1])))
	{
		return size;
	}

	/* There is always a limit between two characters of ASCII: start from the last one */
	size_t start = size - 1;

	while (start > 0 && !(is_ascii(text[start]) && is_ascii(text[start - 1])))
	{
		start--;
	}

	for (size_t next = start; next <= size; next += utf8_size(text + next))
	{
		start = next;

		if (!text[next])
		{
			break;
		}
	}

	return start;
}

/**
 * @brief Number of bytes, at the end of a text, of a code that is not complete
 *
 * @param text Start of the text
 * @param end  End of the text
 * @return size_t Number of bytes, 0 if the last code is complete or not valid
 */
size_t utf8_unfinished(const char *text, const char *end)
{
	size_t size = 0;

	while (size < 3 && end - size > text && is_continuation(end[-1 - (ptrdiff_t)size]))
	{
		size++;
	}

	if (end - size == text)
	{
		return 0;
	}

	unsigned char first = (unsigned char)end[-1 - (ptrdiff_t)size];
	size_t whole = (first >= 0xF0 && first <= 0xF4) ? 4 : (first >= 0xE0 && first < 0xF0) ? 3 : (first >= 0xC2 && first < 0xE0) ? 2 : 0;

	size++;
	return (size < whole) ? size : 0;
}

/**
 * @brief Change the case of a code
 *
 * The answer can have more or fewer bytes than the code.
 *
 * @param text  Start of the code: moved after it
 * @param upper true for an upper case, false for a lower case
 * @param out   Buffer of at least 4 bytes. No zero is added
 * @return size_t Number of bytes written
 */
size_t utf8_change_case(const char **text, bool upper, char *out)
{
	utf8proc_int32_t code;
	const char *start = *text;

	*text += read_code(start, &code);

	if (code < 0)
	{
		*out = *start;
		return 1;
	}

	code = upper ? utf8proc_toupper(code) : utf8proc_tolower(code);
	return (size_t)utf8proc_encode_char(code, (utf8proc_uint8_t *)out);
}

/**
 * @brief Give the same code for all the cases of a letter
 *
 * @param code Code, or -1 for a byte that is not valid
 * @param byte First byte of the code
 * @return int32_t Code to compare. The bytes that are not valid come after all the codes
 */
static utf8proc_int32_t fold(utf8proc_int32_t code, char byte)
{
	if (code < 0)
	{
		return 0x110000 + (unsigned char)byte;
	}

	if (code < 0x80)
	{
		return (code >= 'A' && code <= 'Z') ? code + 'a' - 'A' : code;
	}

	/* The two letters i of Turkish are not the i of the other languages */
	if (code == CAPITAL_DOTTED_I || code == SMALL_DOTLESS_I)
	{
		return code;
	}

	/* Some letters have two lower cases, such as the sigma: only their upper case is the same */
	return utf8proc_tolower(utf8proc_toupper(code));
}

/**
 * @brief Compare two texts without their case, as strcasecmp()
 *
 * @param text1 First text
 * @param text2 Second text
 * @return int 0 if they are the same, else less or more than 0
 */
int utf8_strcasecmp(const char *text1, const char *text2)
{
	for (;;)
	{
		utf8proc_int32_t code1, code2;
		char first1 = *text1, first2 = *text2;

		text1 += read_code(text1, &code1);
		text2 += read_code(text2, &code2);
		code1 = fold(code1, first1);
		code2 = fold(code2, first2);

		if (code1 != code2 || code1 == 0)
		{
			return code1 - code2;
		}
	}
}

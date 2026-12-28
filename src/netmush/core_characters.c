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
#define INVALID_CODE 0x110000 /*!< After all the codes: a byte that is not valid is this number plus the byte */
#define CAPITAL_DOTTED_I 0x130
#define SMALL_DOTLESS_I 0x131

/** @brief Tell if a byte is a character of ASCII, or the end of the text */
static inline bool is_ascii(char c)
{
	return (unsigned char)c < 0x80;
}

/** @brief Lower case of an ASCII character */
static inline int lower_ascii(int c)
{
	return (c >= 'A' && c <= 'Z') ? c + 'a' - 'A' : c;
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

/** @brief Tell if a text only has ASCII characters */
bool utf8_is_ascii(const char *text)
{
	while (*text && is_ascii(*text))
	{
		text++;
	}

	return !*text;
}

/** @brief Tell if a text only has valid codes */
bool utf8_is_valid(const char *text)
{
	utf8proc_int32_t code = 0;

	while (*text && code >= 0)
	{
		text += read_code(text, &code);
	}

	return code >= 0;
}

/**
 * @brief Find a character by its number
 *
 * @param text  Text, without colors
 * @param count Number of characters to skip
 * @return size_t Number of bytes of these characters, or of the whole text if it has fewer
 */
size_t utf8_offset(const char *text, size_t count)
{
	size_t offset = 0;

	for (; count > 0 && text[offset]; count--)
	{
		offset += utf8_size(text + offset);
	}

	return offset;
}

/**
 * @brief Tell if a text starts with another one, without cutting its last character
 *
 * @param text   Text, at the start of a character
 * @param needle Text to find
 * @param size   Number of bytes of the text to find
 * @return true if it is there
 */
bool utf8_match(const char *text, const char *needle, size_t size)
{
	size_t found = 0;

	if (strncmp(text, needle, size))
	{
		return false;
	}

	if (size == 0 || (is_ascii(text[size]) && is_ascii(text[size - 1])))
	{
		return true;
	}

	while (found < size)
	{
		found += utf8_size(text + found);
	}

	return found == size;
}

/**
 * @brief Tell if a set of characters has this one
 *
 * @param set       Characters, one after the other
 * @param character Character to find
 * @param size      Number of bytes of the character
 * @return true if the set has it
 */
bool utf8_contains(const char *set, const char *character, size_t size)
{
	/* Most characters are not in the set */
	if (!strchr(set, *character))
	{
		return false;
	}

	for (size_t next; (next = utf8_size(set)) > 0; set += next)
	{
		if (next == size && !memcmp(set, character, size))
		{
			return true;
		}
	}

	return false;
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
 * @brief Number of columns of a character in a space of this width
 *
 * @param text  Character
 * @param size  Number of bytes of the character
 * @param space Width of the space
 * @return int Number of columns. A character wider than the whole space counts as wide as it: it must go somewhere
 */
int utf8_width_in(const char *text, size_t size, int space)
{
	int width = utf8_width(text, size);

	return (width > space) ? space : width;
}

/** @brief Number of columns of the characters at the start of a text */
static int columns_of(const char *text, size_t len)
{
	int width = 0;

	for (size_t start = 0, size; start < len; start += size)
	{
		size = utf8_size(text + start);
		width += utf8_width(text + start, size);
	}

	return width;
}

/** @brief Number of columns of a text without colors */
int utf8_columns(const char *text)
{
	return columns_of(text, strlen(text));
}

/**
 * @brief Find the characters that fit in a number of columns
 *
 * @param text    Text, without colors
 * @param columns Number of columns
 * @return size_t Number of bytes of these characters
 */
size_t utf8_fit(const char *text, int columns)
{
	size_t fit = 0;

	for (size_t size; (size = utf8_size(text + fit)) > 0; fit += size)
	{
		columns -= utf8_width(text + fit, size);

		if (columns < 0)
		{
			break;
		}
	}

	return fit;
}

/**
 * @brief Width to give to printf(), which counts bytes, for a text aligned on the left
 *
 * Use it with the macros FIELD() and CUT_FIELD().
 *
 * @param text    Text
 * @param columns Number of columns to fill
 * @param cut     true if the text is cut to this number of columns
 * @return int Minimum width for printf()
 */
int utf8_field(const char *text, int columns, bool cut)
{
	size_t fit = utf8_fit(text, columns);

	/* A text that is too long, and stays whole, needs no spaces */
	return (text[fit] && !cut) ? 0 : columns + (int)fit - columns_of(text, fit);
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
		return INVALID_CODE + (unsigned char)byte;
	}

	if (code < 0x80)
	{
		return lower_ascii(code);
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

/**
 * @brief Compare the first codes of two texts, without their case
 *
 * @param text1 First text
 * @param text2 Second text
 * @param size1 Number of bytes of the code of the first text
 * @param size2 Number of bytes of the code of the second text
 * @return true if they are the same letter. The ends of two texts are the same
 */
bool utf8_same_letter(const char *text1, const char *text2, size_t *size1, size_t *size2)
{
	*size1 = *size2 = 1;

	if (is_ascii(*text1) && is_ascii(*text2))
	{
		return lower_ascii(*text1) == lower_ascii(*text2);
	}

	utf8proc_int32_t code1, code2;

	*size1 = read_code(text1, &code1);
	*size2 = read_code(text2, &code2);
	return fold(code1, *text1) == fold(code2, *text2);
}

/**
 * @brief Copy a text without its case, to search in it
 *
 * @param text Text
 * @param out  Buffer
 * @param size Size of the buffer. Twice the size of the text is always enough
 * @return size_t Length of the copy
 */
size_t utf8_fold(const char *text, char *out, size_t size)
{
	size_t len = 0;

	while (*text && len + 4 < size)
	{
		if (is_ascii(*text))
		{
			out[len++] = (char)lower_ascii(*text++);
			continue;
		}

		utf8proc_int32_t code;
		const char *start = text;

		text += read_code(text, &code);

		if (code < 0)
		{
			out[len++] = *start;
		}
		else
		{
			len += (size_t)utf8proc_encode_char(fold(code, *start), (utf8proc_uint8_t *)out + len);
		}
	}

	out[len] = '\0';
	return len;
}

/**
 * @brief Put the first letter of a text in upper case. The text can become longer or shorter
 *
 * @param text Text, at the end of a buffer
 * @param end  End of the text: moved if its length changes
 * @param room Number of bytes that can still be added after the text
 */
void utf8_capitalize(char *text, char **end, size_t room)
{
	const char *next = text;
	char upper[4];

	if (text >= *end)
	{
		return;
	}

	size_t size = utf8_change_case(&next, true, upper), old_size = (size_t)(next - text);

	if (size > old_size + room)
	{
		return;
	}

	memmove(text + size, next, (size_t)(*end - next));
	memcpy(text, upper, size);
	*end = *end - old_size + size;
	**end = '\0';
}

/** @brief Tell if a text starts with a letter, or an accent that follows a letter */
bool utf8_is_alpha(const char *text)
{
	utf8proc_int32_t code;

	read_code(text, &code);

	if (code < 0x80)
	{
		code = lower_ascii(code);
		return code >= 'a' && code <= 'z';
	}

	utf8proc_category_t category = utf8proc_category(code);
	return category >= UTF8PROC_CATEGORY_LU && category <= UTF8PROC_CATEGORY_ME;
}

/** @brief Tell if a text starts with a letter or a digit */
bool utf8_is_alnum(const char *text)
{
	utf8proc_int32_t code;

	read_code(text, &code);

	if (code < 0x80)
	{
		return (code >= '0' && code <= '9') || utf8_is_alpha(text);
	}

	return utf8proc_category(code) == UTF8PROC_CATEGORY_ND || utf8_is_alpha(text);
}

/** @brief Number of bytes of the code that starts here, 0 at the end of the text */
size_t utf8_code_size(const char *text)
{
	utf8proc_int32_t code;

	return *text ? read_code(text, &code) : 0;
}

/** @brief Text read without its accents, to sort it */
typedef struct BASE_READER
{
	const char *text;			 /*!< What remains to read */
	utf8proc_int32_t letters[4]; /*!< Letters of the last code read: the French "oe" in one letter has two */
	int count;					 /*!< Number of these letters */
	int next;					 /*!< Next one to give */
} BASE_READER;

/**
 * @brief Read the next letter, without its accents
 *
 * @param reader Text
 * @return int32_t Letter, 0 at the end of the text
 */
static utf8proc_int32_t next_base(BASE_READER *reader)
{
	/* Unicode does not see them as two letters, nor as a letter with an accent */
	static const struct
	{
		utf8proc_int32_t code;
		const char *letters;
	} others[] = {{0x152, "OE"}, {0x153, "oe"}, {0xC6, "AE"}, {0xE6, "ae"}, {0xDF, "ss"}, {0xD8, "O"}, {0xF8, "o"}, {0x141, "L"}, {0x142, "l"}, {0x110, "D"}, {0x111, "d"}, {SMALL_DOTLESS_I, "i"}};

	while (reader->next >= reader->count)
	{
		utf8proc_int32_t code;
		char first = *reader->text;

		if (is_ascii(first))
		{
			reader->text += (first != '\0');
			return first;
		}

		reader->text += read_code(reader->text, &code);

		if (code < 0)
		{
			return INVALID_CODE + (unsigned char)first;
		}

		reader->next = reader->count = 0;

		for (size_t i = 0; i < sizeof(others) / sizeof(others[0]); i++)
		{
			if (others[i].code == code)
			{
				for (const char *letter = others[i].letters; *letter; letter++)
				{
					reader->letters[reader->count++] = *letter;
				}
			}
		}

		if (reader->count == 0)
		{
			reader->count = (int)utf8proc_decompose_char(code, reader->letters, 4, UTF8PROC_DECOMPOSE | UTF8PROC_STRIPMARK, NULL);

			if (reader->count > 4)
			{
				reader->letters[0] = code;
				reader->count = 1;
			}
		}
	}

	return reader->letters[reader->next++];
}

/**
 * @brief First letter of a text, without its accents
 *
 * @param text Text
 * @return int Letter in lower case if it is one of ASCII, else 0
 */
int utf8_base_letter(const char *text)
{
	BASE_READER reader = {.text = text};
	utf8proc_int32_t code = next_base(&reader);

	return (code < 0x80) ? lower_ascii(code) : 0;
}

/**
 * @brief Compare two texts to sort them: an accent only counts between two texts that are the same without it
 *
 * The order of ASCII texts is the one of strcmp() or strcasecmp().
 *
 * @param text1  First text
 * @param text2  Second text
 * @param nocase true to ignore the case
 * @return int 0 if they are the same, else less or more than 0
 */
int utf8_order(const char *text1, const char *text2, bool nocase)
{
	size_t same = 0;

	/* Most texts differ on a character of ASCII */
	while (text1[same] && (nocase ? lower_ascii(text1[same]) == lower_ascii(text2[same]) : text1[same] == text2[same]))
	{
		same++;
	}

	if (is_ascii(text1[same]) && is_ascii(text2[same]))
	{
		return nocase ? lower_ascii(text1[same]) - lower_ascii(text2[same]) : text1[same] - text2[same];
	}

	BASE_READER reader1 = {.text = text1}, reader2 = {.text = text2};

	for (;;)
	{
		utf8proc_int32_t code1 = next_base(&reader1), code2 = next_base(&reader2);

		if (nocase)
		{
			code1 = (code1 < INVALID_CODE) ? fold(code1, 0) : code1;
			code2 = (code2 < INVALID_CODE) ? fold(code2, 0) : code2;
		}

		if (code1 != code2)
		{
			return code1 - code2;
		}

		if (code1 == 0)
		{
			return nocase ? utf8_strcasecmp(text1, text2) : strcmp(text1, text2);
		}
	}
}

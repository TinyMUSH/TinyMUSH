/**
 * @file functions_string_change.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Texts made from other texts: other characters, a text inside another one, numbers in words
 * @ingroup functions
 * @version 4.0
 *
 * tr(), strinsert() and spellnum() come from PennMUSH. Where TinyMUX does something else, the results are its own.
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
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
#include "ansi.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#define MAX_TR_CHARACTERS 1000 /*!< Characters of a set of tr(). Its time grows with this */
#define MAX_SPELLED 15		   /*!< Digits of spellnum() before the point: up to hundreds of trillions */
#define MAX_SPELLED_AFTER 14   /*!< And after it: up to hundred-trillionths */

/** @brief A set of characters of tr() */
typedef struct
{
	char *text;
	const char *starts[MAX_TR_CHARACTERS + 1];
	int count;
} CHARACTER_SET;

/**
 * @brief Tell if two characters are the ends of a range: a-z, A-Z, 0-9, or a-Z for all the letters
 *
 * @param first First character
 * @param last  Last one
 */
static bool is_range(char first, char last)
{
	const bool digits = isdigit((unsigned char)first) && isdigit((unsigned char)last);
	const bool lower = first >= 'a' && first <= 'z', upper = first >= 'A' && first <= 'Z';

	return (digits && first < last) || (lower && last >= 'A' && last <= 'Z') || (((lower && last <= 'z') || (upper && last <= 'Z')) && first < last);
}

/**
 * @brief Read a set of characters, without its colors, with its ranges written in full
 *
 * @param text Text of the set
 * @param set Receives the characters
 * @return false if there are too many characters. The text of the set must be freed in all cases
 */
static bool read_set(const char *text, CHARACTER_SET *set)
{
	char *plain = ansi_strip_ansi(text), *end = NULL;

	/* A range takes 3 characters, and gives 52 at most */
	set->text = end = XMALLOC(strlen(plain) * 20 + 1, "set->text");
	set->count = 0;

	for (const char *at = plain; *at;)
	{
		const size_t size = utf8_size(at);

		if (size == 1 && at[1] == '-' && at[2] && utf8_size(at + 1) == 1 && utf8_size(at + 2) == 1 && is_range(at[0], at[2]))
		{
			for (char letter = at[0];; letter = (letter == 'z' && at[2] < 'a') ? 'A' : (char)(letter + 1))
			{
				*end++ = letter;

				if (letter == at[2])
				{
					break;
				}
			}

			at += 3;
		}
		else
		{
			XMEMCPY(end, at, size);
			end += size;
			at += size;
		}
	}

	*end = '\0';
	XFREE(plain);

	for (const char *at = set->text; *at && set->count < MAX_TR_CHARACTERS; at += utf8_size(at))
	{
		set->starts[set->count++] = at;
		end = (char *)(uintptr_t)(at + utf8_size(at));
	}

	set->starts[set->count] = end;
	return !*end;
}

/**
 * @brief tr(&lt;string&gt;, &lt;find&gt;, &lt;replace&gt;): put the characters of a set in the place of those of another one
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player DBref of player
 * @param caller DBref of caller
 * @param cause DBref of cause
 * @param fargs Function's arguments
 * @param nfargs Number of function's arguments
 * @param cargs Command's arguments
 * @param ncargs Number of command's arguments
 */
void fun_tr(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	CHARACTER_SET *from = XMALLOC(sizeof(CHARACTER_SET), "from"), *to = XMALLOC(sizeof(CHARACTER_SET), "to");
	const bool fits_from = read_set(fargs[1], from), fits_to = read_set(fargs[2], to);

	if (!fits_from || !fits_to)
	{
		XSAFELBSTR("#-1 TOO MANY CHARACTERS", buff, bufc);
	}
	else if (from->count != to->count)
	{
		XSAFELBSTR("#-1 STRING LENGTHS MUST BE EQUAL", buff, bufc);
	}
	else
	{
		ColorState *states = NULL, *new_states = XMALLOC(LBUF_SIZE * sizeof(ColorState), "new_states");
		char *text = NULL, *result = XMALLOC(LBUF_SIZE, "result");
		size_t length = 0;
		int ascii[128];

		ansi_map_states_colorstate(fargs[0], &states, &text);

		/* The last one counts, if a character is there more than once */
		for (size_t i = 0; i < sizeof(ascii) / sizeof(ascii[0]); i++)
		{
			ascii[i] = -1;
		}

		for (int i = 0; i < from->count; i++)
		{
			if (from->starts[i + 1] - from->starts[i] == 1)
			{
				ascii[(unsigned char)*from->starts[i] & 0x7F] = i;
			}
		}

		for (const char *at = text; at && *at;)
		{
			const size_t size = utf8_size(at);
			const char *new_text = at;
			size_t new_size = size;
			int found = (size == 1) ? ascii[(unsigned char)*at & 0x7F] : from->count - 1;

			while (size > 1 && found >= 0 && ((size_t)(from->starts[found + 1] - from->starts[found]) != size || memcmp(from->starts[found], at, size)))
			{
				found--;
			}

			if (found >= 0)
			{
				new_text = to->starts[found];
				new_size = (size_t)(to->starts[found + 1] - new_text);
			}

			if (length + new_size >= LBUF_SIZE)
			{
				break;
			}

			for (size_t i = 0; i < new_size; i++)
			{
				new_states[length] = states ? states[at - text] : color_normal;
				result[length++] = new_text[i];
			}

			at += size;
		}

		result[length] = '\0';
		emit_colored_range(result, new_states, 0, (int)length, color_normal, color_normal, ColorTypeTrueColor, buff, bufc);
		XFREE(states);
		XFREE(text);
		XFREE(new_states);
		XFREE(result);
	}

	XFREE(from->text);
	XFREE(to->text);
	XFREE(from);
	XFREE(to);
}

/**
 * @brief strinsert(&lt;string&gt;, &lt;position&gt;, &lt;text&gt;): put a text before a character of another one. The first is 0
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player DBref of player
 * @param caller DBref of caller
 * @param cause DBref of cause
 * @param fargs Function's arguments
 * @param nfargs Number of function's arguments
 * @param cargs Command's arguments
 * @param ncargs Number of command's arguments
 */
void fun_strinsert(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	const long wanted = strtol(fargs[1], NULL, 10);
	ColorState *states = NULL;
	char *text = NULL;
	const int length = ansi_map_states_colorstate(fargs[0], &states, &text);
	const int position = (int)utf8_offset(text, (wanted < 0) ? 0 : (size_t)wanted);

	emit_colored_range(text, states, 0, position, color_normal, color_normal, ColorTypeTrueColor, buff, bufc);
	XSAFELBSTR(fargs[2], buff, bufc);
	emit_colored_range(text, states, position, length, color_normal, color_normal, ColorTypeTrueColor, buff, bufc);
	XFREE(states);
	XFREE(text);
}

/**
 * @brief Write a word of a number, with a space before it if it is not the first one
 *
 * @param word  Word
 * @param first Is it the first one? It becomes false
 * @param buff  Buffer of the result
 * @param bufc  Where to write next in it
 */
static void spell_word(const char *word, bool *first, char *buff, char **bufc)
{
	if (!*first)
	{
		XSAFELBCHR(' ', buff, bufc);
	}

	*first = false;
	XSAFELBSTR(word, buff, bufc);
}

/**
 * @brief Write a number under 100, or nothing for 0
 *
 * @param number Number
 * @param first  Is it the first word? It becomes false
 * @param buff   Buffer of the result
 * @param bufc   Where to write next in it
 */
static void spell_tens(int number, bool *first, char *buff, char **bufc)
{
	static const char *const units[] = {"", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten", "eleven", "twelve", "thirteen", "fourteen", "fifteen", "sixteen", "seventeen", "eighteen", "nineteen"};
	static const char *const tens[] = {"", "", "twenty", "thirty", "forty", "fifty", "sixty", "seventy", "eighty", "ninety"};

	if (number >= 20)
	{
		spell_word(tens[number / 10], first, buff, bufc);

		if (number % 10)
		{
			XSAFELBCHR('-', buff, bufc);
			XSAFELBSTR(units[number % 10], buff, bufc);
		}
	}
	else if (number)
	{
		spell_word(units[number], first, buff, bufc);
	}
}

static const char *const thousands[] = {"", "thousand", "million", "billion", "trillion"};

/**
 * @brief Write an integer in words, or nothing for 0
 *
 * @param number Number
 * @param first  Is it the first word? It becomes false
 * @param buff   Buffer of the result
 * @param bufc   Where to write next in it
 */
static void spell_integer(long long number, bool *first, char *buff, char **bufc)
{
	long long unit = 1000000000000LL;

	for (int i = 4; i >= 0; i--, unit /= 1000)
	{
		const int part = (int)(number / unit % 1000);

		if (part >= 100)
		{
			spell_tens(part / 100, first, buff, bufc);
			spell_word("hundred", first, buff, bufc);
		}

		spell_tens(part % 100, first, buff, bufc);

		if (part && i)
		{
			spell_word(thousands[i], first, buff, bufc);
		}
	}
}

/**
 * @brief spellnum(&lt;number&gt;): a number in words
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player DBref of player
 * @param caller DBref of caller
 * @param cause DBref of cause
 * @param fargs Function's arguments
 * @param nfargs Number of function's arguments
 * @param cargs Command's arguments
 * @param ncargs Number of command's arguments
 */
void fun_spellnum(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	static const char digits[] = "0123456789";
	const char *at = fargs[0] + strspn(fargs[0], " "), *integer = NULL, *decimals = "";
	const bool negative = *at == '-', sign = negative || *at == '+';
	size_t before = 0, after = 0;
	bool first = true;

	at += sign;
	integer = at + strspn(at, "0");
	before = strspn(integer, digits);

	const char *end = integer + before;
	bool good = end > at;

	if (*end == '.')
	{
		decimals = end + 1;
		after = strspn(decimals, digits);
		end = decimals + after;
		good = good || after;
	}

	if (!good || end[strspn(end, " ")] || before > MAX_SPELLED || after > MAX_SPELLED_AFTER)
	{
		XSAFELBSTR("#-1 ARGUMENT MUST BE A NUMBER", buff, bufc);
		return;
	}

	const long long number = strtoll(integer, NULL, 10), fraction = after ? strtoll(decimals, NULL, 10) : 0;

	if (negative && (number || fraction))
	{
		spell_word("negative", &first, buff, bufc);
	}

	if (before == 4 && number % 1000 >= 100)
	{
		/* 1234 is twelve hundred thirty-four */
		spell_tens((int)(number / 100), &first, buff, bufc);
		spell_word("hundred", &first, buff, bufc);
		spell_tens((int)(number % 100), &first, buff, bufc);
	}
	else if (number)
	{
		spell_integer(number, &first, buff, bufc);
	}
	else if (!fraction)
	{
		spell_word("zero", &first, buff, bufc);
	}

	if (fraction)
	{
		static const char *const parts[] = {"", "ten", "hundred"};
		const size_t group = after / 3, part = after % 3;

		if (number)
		{
			spell_word("and", &first, buff, bufc);
		}

		spell_integer(fraction, &first, buff, bufc);
		XSAFESPRINTF(buff, bufc, " %s%s%sth%s", parts[part], (part && group) ? "-" : "", thousands[group], (fraction == 1) ? "" : "s");
	}
}

/** @brief ordinal(\<integer>): its place in English words, such as twenty-first */
void fun_ordinal(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	static const char *const irregular[][2] = {{"one", "first"}, {"two", "second"}, {"three", "third"}, {"five", "fifth"}, {"eight", "eighth"}, {"nine", "ninth"}, {"twelve", "twelfth"}};
	char *text = NULL, *end = NULL, *word = NULL;

	if (!is_integer(fargs[0]))
	{
		XSAFELBSTR("#-1 ARGUMENT MUST BE INTEGER", buff, bufc);
		return;
	}

	text = end = XTEXT(LBUF_SIZE, "text");
	fun_spellnum(text, &end, player, caller, cause, fargs, nfargs, cargs, ncargs);
	*end = '\0';

	/* Too many digits */
	if (*text == '#')
	{
		XSAFELBSTR(text, buff, bufc);
		XFREE(text);
		return;
	}

	/* Only the last word changes */
	word = end;

	while (word > text && isalpha((unsigned char)word[-1]))
	{
		word--;
	}

	XSAFESTRNCAT(buff, bufc, text, (size_t)(word - text), LBUF_SIZE);

	for (size_t i = 0; i < sizeof(irregular) / sizeof(irregular[0]); i++)
	{
		if (!strcmp(word, irregular[i][0]))
		{
			XSAFELBSTR((char *)irregular[i][1], buff, bufc);
			XFREE(text);
			return;
		}
	}

	if (end[-1] == 'y')
	{
		end[-1] = '\0';
		XSAFESPRINTF(buff, bufc, "%sieth", word);
	}
	else
	{
		XSAFESPRINTF(buff, bufc, "%sth", word);
	}

	XFREE(text);
}

/**
 * @file functions_string_letters.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Small functions on the characters of a text: sets of characters, sounds, accents and noise
 * @ingroup functions
 * @version 4.0
 *
 * These functions come from TinyMUX.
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

#define CHARACTER_SLOTS (LBUF_SIZE * 2) /*!< Twice the characters of a text: there is always a free slot */
#define SOUNDEX_SIZE 5

/**
 * @brief Slot of a character in a table of the characters already seen: its own, or a free one
 *
 * @param slots Table
 * @param at    Character
 * @param size  Its number of bytes
 */
static const char **find_character(const char **slots, const char *at, size_t size)
{
	uint32_t slot = 2166136261U;

	for (size_t i = 0; i < size; i++)
	{
		slot = (slot ^ (unsigned char)at[i]) * 16777619U;
	}

	for (slot %= CHARACTER_SLOTS; slots[slot] && (strncmp(slots[slot], at, size) || utf8_size(slots[slot]) != size);)
	{
		slot = (slot + 1) % CHARACTER_SLOTS;
	}

	return &slots[slot];
}

/**
 * @brief Write the characters of a text, each one only once, without the colors
 *
 * @param text Text
 * @param other Another text, or NULL
 * @param in_other Only write the characters that are in the other text, or only those that are not
 * @param buff Buffer of the result
 * @param bufc Where to write next in it
 */
static void write_characters(const char *text, const char *other, bool in_other, char *buff, char **bufc)
{
	char *plain = ansi_strip_ansi(text), *others = other ? ansi_strip_ansi(other) : NULL;
	const char **seen = XCALLOC(CHARACTER_SLOTS, sizeof(char *), "seen"), **wanted = XCALLOC(CHARACTER_SLOTS, sizeof(char *), "wanted");

	for (const char *at = others; at && *at; at += utf8_size(at))
	{
		*find_character(wanted, at, utf8_size(at)) = at;
	}

	for (const char *at = plain; *at; at += utf8_size(at))
	{
		const size_t size = utf8_size(at);
		const char **slot = find_character(seen, at, size);

		if (!*slot && (!other || (*find_character(wanted, at, size) != NULL) == in_other))
		{
			XSAFESTRNCAT(buff, bufc, at, size, LBUF_SIZE);
		}

		*slot = at;
	}

	XFREE(seen);
	XFREE(wanted);
	XFREE(plain);
	XFREE(others);
}

/** @brief strunique(&lt;string&gt;): the characters of a text, each one only once */
void fun_strunique(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	write_characters(fargs[0], NULL, false, buff, bufc);
}

/** @brief strdiff(&lt;string&gt;, &lt;other&gt;): the characters of a text that are not in another one */
void fun_strdiff(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	write_characters(fargs[0], fargs[1], false, buff, bufc);
}

/** @brief strinter(&lt;string&gt;, &lt;other&gt;): the characters of a text that are also in another one */
void fun_strinter(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	write_characters(fargs[0], fargs[1], true, buff, bufc);
}

/** @brief stripaccents(&lt;string&gt;): a text in ASCII, as a client that only reads ASCII receives it */
void fun_stripaccents(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	char *text = XMALLOC(strlen(fargs[0]) * 3 + 1, "text");

	utf8_to_client(fargs[0], CLIENT_ASCII, text);
	XSAFELBSTR(text, buff, bufc);
	XFREE(text);
}

/** @brief vwidth(&lt;string&gt;): the columns that a text takes on the screen */
void fun_vwidth(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	XSAFELTOS(buff, bufc, ansi_strip_ansi_columns(fargs[0]), LBUF_SIZE);
}

/** @brief strreplace(&lt;string&gt;, &lt;first&gt;, &lt;count&gt;, &lt;text&gt;): put a text in the place of some characters. The first is 0 */
void fun_strreplace(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	const long wanted = strtol(fargs[1], NULL, 10), count = strtol(fargs[2], NULL, 10);
	ColorState *states = NULL;
	char *text = NULL;
	const int length = ansi_map_states_colorstate(fargs[0], &states, &text);
	const int first = (int)utf8_offset(text, (wanted < 0) ? 0 : (size_t)wanted);
	const int last = first + (int)utf8_offset(text + first, (count < 0) ? 0 : (size_t)count);

	emit_colored_range(text, states, 0, first, color_normal, color_normal, ColorTypeTrueColor, buff, bufc);
	XSAFELBSTR(fargs[3], buff, bufc);
	emit_colored_range(text, states, last, length, color_normal, color_normal, ColorTypeTrueColor, buff, bufc);
	XFREE(states);
	XFREE(text);
}

/** @brief garble(&lt;string&gt;, &lt;percent&gt;): a text with some of its characters replaced at random */
void fun_garble(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	const long percent = strtol(fargs[1], NULL, 10);
	ColorState *states = NULL, *new_states = NULL;
	char *text = NULL, *result = NULL;
	int length = 0;

	ansi_map_states_colorstate(fargs[0], &states, &text);
	new_states = XMALLOC((strlen(text) + 1) * sizeof(ColorState), "new_states");
	result = XMALLOC(strlen(text) + 1, "result");

	/* A character is never replaced by a longer one */
	for (const char *at = text; *at;)
	{
		const size_t size = utf8_size(at);
		const bool replaced = !isspace((unsigned char)*at) && (long)random_range(0, 99) < percent;

		for (size_t i = 0; i < (replaced ? 1 : size); i++)
		{
			new_states[length] = states[at - text];
			result[length++] = replaced ? (char)random_range('!', '~') : at[i];
		}

		at += size;
	}

	result[length] = '\0';
	emit_colored_range(result, new_states, 0, length, color_normal, color_normal, ColorTypeTrueColor, buff, bufc);
	XFREE(new_states);
	XFREE(result);
	XFREE(states);
	XFREE(text);
}

/**
 * @brief Soundex code of a word: its first letter, then three digits for the sounds that follow
 *
 * An accent does not count.
 *
 * @param word Word
 * @param code Receives the code
 * @return false if it is not one word that starts with a letter
 */
static bool find_soundex(const char *word, char code[SOUNDEX_SIZE])
{
	static const char sounds[] = "01230120022455012623010202"; /* From A to Z. The letters with a 0 have no code */
	char *plain = ansi_strip_ansi(word), last = '\0';
	const int first = utf8_base_letter(plain);
	int length = 0;
	const bool good = first >= 'a' && first <= 'z' && !strchr(plain, ' ');

	strcpy(code, "0000");

	for (const char *at = plain; good && *at && length < SOUNDEX_SIZE - 1; at += utf8_size(at))
	{
		const int letter = utf8_base_letter(at);

		if (letter >= 'a' && letter <= 'z')
		{
			const char sound = sounds[letter - 'a'];

			if (!length)
			{
				code[length++] = (char)toupper(letter);
			}
			else if (sound != '0' && sound != last)
			{
				code[length++] = sound;
			}

			last = sound;
		}
	}

	XFREE(plain);
	return good;
}

/** @brief soundex(&lt;word&gt;): a code that is the same for the words that sound alike */
void fun_soundex(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	char code[SOUNDEX_SIZE];

	XSAFELBSTR(find_soundex(fargs[0], code) ? code : "#-1 FUNCTION (SOUNDEX) REQUIRES A SINGLE WORD ARGUMENT", buff, bufc);
}

/** @brief soundlike(&lt;word&gt;, &lt;word&gt;): tell if two words sound alike */
void fun_soundlike(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	char code1[SOUNDEX_SIZE], code2[SOUNDEX_SIZE];

	if (!find_soundex(fargs[0], code1) || !find_soundex(fargs[1], code2))
	{
		XSAFELBSTR("#-1 FUNCTION (SOUNDLIKE) REQUIRES SINGLE WORD ARGUMENTS", buff, bufc);
		return;
	}

	XSAFEBOOL(buff, bufc, !strcmp(code1, code2));
}

/**
 * @brief Write 1 if a text has characters, and if they are all of a kind
 *
 * @param text    Text
 * @param is_good Test of a character
 * @param buff    Buffer of the result
 * @param bufc    Where to write next in it
 */
static void check_characters(const char *text, bool (*is_good)(const char *), char *buff, char **bufc)
{
	bool good = *text != '\0';

	for (; good && *text; text += utf8_code_size(text))
	{
		good = is_good(text);
	}

	XSAFEBOOL(buff, bufc, good);
}

/** @brief Tell if a text starts with a digit */
static bool is_digit(const char *text)
{
	return utf8_is_alnum(text) && !utf8_is_alpha(text);
}

/** @brief isalpha(&lt;string&gt;): tell if a text only has letters */
void fun_isalpha(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	check_characters(fargs[0], utf8_is_alpha, buff, bufc);
}

/** @brief isdigit(&lt;string&gt;): tell if a text only has digits */
void fun_isdigit(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	check_characters(fargs[0], is_digit, buff, bufc);
}

/** @brief strip(&lt;string&gt;[, &lt;characters&gt;]): a text without its colors, and without some characters */
void fun_strip(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 1, 2, buff, bufc))
	{
		return;
	}

	char *text = ansi_strip_ansi(fargs[0]), *removed = ansi_strip_ansi((nfargs > 1) ? fargs[1] : "");

	for (const char *at = text; *at; at += utf8_size(at))
	{
		if (!utf8_contains(removed, at, utf8_size(at)))
		{
			XSAFESTRNCAT(buff, bufc, at, utf8_size(at), LBUF_SIZE);
		}
	}

	XFREE(text);
	XFREE(removed);
}

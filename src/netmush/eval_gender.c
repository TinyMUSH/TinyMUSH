/**
 * @file eval_gender.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Gender resolution and pronoun substitution for the expression evaluator
 * @ingroup eval
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 * Handles the pronoun %-substitutions (%S/%O/%P/%A and their upper-case
 * variants) that the expression evaluator expands. The two public entry
 * points are:
 *
 *  - get_gender()              – map a player's A_SEX attribute to a numeric
 *                                gender code used as an index into the pronoun
 *                                tables.
 *  - _eval_gender_emit_pronoun() – write the appropriate pronoun string for a
 *                                  given substitution code and cause dbref.
 *                                  Module-internal: called only from
 *                                  eval_expression_string() in eval_main.c.
 */

#include "config.h"

#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"

#include <ctype.h>
#include <string.h>

/**
 * @brief Lookup table for pronoun substitutions indexed by [pronoun_type][gender-1]
 *
 * Pronoun types: 0='o' (object), 1='p' (possessive), 2='s' (subject), 3='a' (absolute)
 * Gender values: 0=neuter/it, 1=feminine/she, 2=masculine/he, 3=plural/they
 */
static const char *pronoun_table[4][4] = {
	/* Object pronouns (o): it, her, him, them */
	{"it", "her", "him", "them"},
	/* Possessive adjectives (p): its, her, his, their */
	{"its", "her", "his", "their"},
	/* Subject pronouns (s): it, she, he, they */
	{"it", "she", "he", "they"},
	/* Absolute possessives (a): its, hers, his, theirs */
	{"its", "hers", "his", "theirs"}
};

/* The pronouns that the game adds: gender 5 is the first of them */
#define FIRST_ADDED 5
#define MAX_ADDED 100
#define PRONOUN_SIZE 32

typedef struct
{
	char name[PRONOUN_SIZE];	/*!< What the players write in their Sex attribute */
	char words[4][PRONOUN_SIZE]; /*!< In the order of pronoun_table */
} ADDED_PRONOUNS;

static ADDED_PRONOUNS *added = NULL;
static int nadded = 0;

/** @brief Place of these pronouns in the table of the game, -1 if they are not there. Only the first word counts */
static int find_added(const char *sex)
{
	const size_t size = strcspn(sex, " \t,;/(");

	for (int i = 0; i < nadded; i++)
	{
		if (strlen(added[i].name) == size && !strncasecmp(added[i].name, sex, size))
		{
			return i;
		}
	}

	return -1;
}

/**
 * @brief Add pronouns, change them, or remove them: \<name> [\<subject> \<object> \<possessive> \<absolute>]
 *
 * @param vp     Not used
 * @param str    Text of the parameter
 * @param extra  Not used
 * @param player Who changes it
 * @param cmd    Name of the parameter
 * @return CF_Result Success or failure
 */
CF_Result cf_pronouns(int *vp, char *str, long extra, dbref player, char *cmd)
{
	/* The players know them in the order he, him, his, his */
	static const int order[4] = {2, 0, 1, 3};
	char *words[6] = {NULL}, *next = NULL;
	int count = 0;

	for (char *word = strtok_r(str, " \t", &next); word && count < 6; word = strtok_r(NULL, " \t", &next))
	{
		if (strlen(word) >= PRONOUN_SIZE || strpbrk(word, ",;/(%[]{}\\\033"))
		{
			cf_log(player, "CNF", "SYNTX", cmd, "Wrong or too long word: %s", word);
			return CF_Failure;
		}

		words[count++] = word;
	}

	int place = count ? find_added(words[0]) : -1;

	if (count == 1 && place >= 0)
	{
		added[place] = added[--nadded];
		return CF_Success;
	}

	if (count != 5)
	{
		cf_log(player, "CNF", "SYNTX", cmd, (count == 1) ? "These pronouns do not exist: %s" : "Expected: <name> <subject> <object> <possessive> <absolute>%s", (count == 1) ? words[0] : "");
		return CF_Failure;
	}

	if (place < 0)
	{
		if (nadded == MAX_ADDED)
		{
			cf_log(player, "CNF", "LIMIT", cmd, "There are already %d pronouns", MAX_ADDED);
			return CF_Failure;
		}

		if (!added)
		{
			added = XCALLOC(MAX_ADDED, sizeof(ADDED_PRONOUNS), "added");
		}

		place = nadded++;
	}

	XSTRNCPY(added[place].name, words[0], PRONOUN_SIZE);

	for (int i = 0; i < 4; i++)
	{
		XSTRNCPY(added[place].words[order[i]], words[i + 1], PRONOUN_SIZE);
	}

	return CF_Success;
}

/** @brief One line of \@list pronouns */
static void show_pronouns(dbref player, const char *name, const char *subject, const char *object, const char *possessive, const char *absolute)
{
	char *line = XMALLOC(LBUF_SIZE, "line"), *end = line;
	const char *words[] = {name, subject, object, possessive, absolute};

	for (int i = 0; i < 5; i++)
	{
		XSAFELBSTR(words[i], line, &end);

		for (size_t width = utf8_count(words[i]); i < 4 && width < 15; width++)
		{
			XSAFELBCHR(' ', line, &end);
		}
	}

	raw_notify(player, NULL, line);
	XFREE(line);
}

/** @brief \@list pronouns */
void list_pronouns(dbref player)
{
	static const char *names[] = {"(other)", "female, woman", "male", "plural"};

	show_pronouns(player, "@sex", "Subject (%s)", "Object (%o)", "Possess. (%p)", "Absolute (%a)");

	for (int i = 0; i < 4; i++)
	{
		show_pronouns(player, names[i], pronoun_table[2][i], pronoun_table[0][i], pronoun_table[1][i], pronoun_table[3][i]);
	}

	for (int i = 0; i < nadded; i++)
	{
		show_pronouns(player, added[i].name, added[i].words[2], added[i].words[0], added[i].words[1], added[i].words[3]);
	}
}

/** @brief Does the verb of this gender take a plural, as in "they are"? */
bool is_plural_gender(int gender)
{
	return gender == 4 || (gender >= FIRST_ADDED && gender < FIRST_ADDED + nadded && !strcasecmp(added[gender - FIRST_ADDED].words[2], "they"));
}

/**
 * @brief Resolve a player's gender flag into the internal pronoun code.
 *
 * Looks up the A_SEX attribute and maps its first character to the pronoun
 * set used by %S/%O/%P/%A substitutions: 1=neuter/it, 2=feminine/she,
 * 3=masculine/he, 4=plural/they. Any unknown or missing value returns the
 * neutral form. The pronouns that the game adds are first.
 *
 * @param player	DBref of the player to inspect
 * @return int	Pronoun code 1-4 as described above, or more for the pronouns of the game
 */
int get_gender(dbref player)
{
	dbref aowner = NOTHING;
	int aflags = 0, alen = 0;
	char *atr_gotten = atr_pget(player, A_SEX, &aowner, &aflags, &alen);

	/* Handle NULL or empty attribute safely */
	if (!atr_gotten || !*atr_gotten)
	{
		if (atr_gotten)
		{
			XFREE(atr_gotten);
		}
		return 1; /* default neuter */
	}

	char first = tolower(*atr_gotten);
	const int place = find_added(atr_gotten);
	XFREE(atr_gotten);

	if (place >= 0)
	{
		return FIRST_ADDED + place;
	}

	switch (first)
	{
	case 'p': /* plural */
		return 4;

	case 'm': /* masculine */
		return 3;

	case 'f': /* feminine */
	case 'w':
		return 2;

	default: /* neuter/unknown */
		return 1;
	}
}

/**
 * @brief Emit pronoun substitution for %O/%P/%S/%A (and lowercase variants).
 *
 * Uses the pronoun_table lookup table instead of nested switches for O(1)
 * performance with better cache locality. Centralizes gender lookup and
 * output logic. Called only from eval_expression_string() in eval_main.c.
 *
 * @param code    Pronoun code ('o', 'p', 's', 'a' – case insensitive)
 * @param gender  Pointer to cached gender (lazy-loaded from cause if < 0)
 * @param cause   DBref to get name/gender from
 * @param buff    Output buffer start
 * @param bufc    Output buffer cursor
 */
void _eval_gender_emit_pronoun(char code, int *gender, dbref cause, char *buff, char **bufc)
{
	code = tolower(code);

	if (*gender < 0)
	{
		*gender = get_gender(cause);
	}

	if (!*gender) /* Non-player, use name as fallback */
	{
		safe_name(cause, buff, bufc);
		if (code == 'p' || code == 'a')
		{
			XSAFELBCHR('s', buff, bufc);
		}
		return;
	}

	/* Map pronoun code to table index */
	int pronoun_idx = -1;
	switch (code)
	{
	case 'o': pronoun_idx = 0; break;
	case 'p': pronoun_idx = 1; break;
	case 's': pronoun_idx = 2; break;
	case 'a': pronoun_idx = 3; break;
	default: return;
	}

	/* An evaluation keeps the gender: the game can have fewer pronouns since */
	if (*gender >= FIRST_ADDED && *gender < FIRST_ADDED + nadded)
	{
		XSAFELBSTR(added[*gender - FIRST_ADDED].words[pronoun_idx], buff, bufc);
		return;
	}

	/* Bounds check gender (should be 1-4) */
	if (*gender < 1 || *gender > 4)
	{
		return;
	}

	/* Lookup and output pronoun string */
	XSAFELBSTR(pronoun_table[pronoun_idx][*gender - 1], buff, bufc);
}

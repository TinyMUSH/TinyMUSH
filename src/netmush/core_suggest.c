/**
 * @file core_suggest.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Find the names that look like one with a typing error
 * @ingroup core
 * @version 4.0
 *
 * For the topics of the help, the functions and the commands. The idea comes from PennMUSH.
 *
 * A name is only given to somebody who can use it: whoever calls this checks it.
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
#include <string.h>

#define SHORTEST_NAME 3 /*!< Too many names look like a shorter one */
#define SMALL_NAME 6	/*!< Up to this length, only one error */

/** @brief Length of a name, without the parentheses that end the topics of the functions */
static size_t name_length(const char *name)
{
	const size_t length = strlen(name);

	return (length > 2 && !strcmp(name + length - 2, "()")) ? length - 2 : length;
}

/**
 * @brief Count the errors between two names: a letter more, less or changed, or two letters exchanged. The case does not count
 *
 * @param first Name
 * @param size1 Its length, MAX_SUGGESTED at most
 * @param second Name
 * @param size2 Its length, MAX_SUGGESTED at most
 * @return Number of errors
 */
static int count_errors(const char *first, size_t size1, const char *second, size_t size2)
{
	int rows[3][MAX_SUGGESTED + 1], *before = rows[0], *previous = rows[1], *row = rows[2];

	for (size_t j = 0; j <= size2; j++)
	{
		before[j] = previous[j] = (int)j;
	}

	for (size_t i = 1; i <= size1; i++)
	{
		const int letter = tolower((unsigned char)first[i - 1]);

		row[0] = (int)i;

		for (size_t j = 1; j <= size2; j++)
		{
			const int other = tolower((unsigned char)second[j - 1]);
			int best = previous[j - 1] + (letter != other);

			best = (previous[j] + 1 < best) ? previous[j] + 1 : best;
			best = (row[j - 1] + 1 < best) ? row[j - 1] + 1 : best;

			if (i > 1 && j > 1 && letter == tolower((unsigned char)second[j - 2]) && other == tolower((unsigned char)first[i - 2]) && before[j - 2] + 1 < best)
			{
				best = before[j - 2] + 1;
			}

			row[j] = best;
		}

		int *oldest = before;

		before = previous;
		previous = row;
		row = oldest;
	}

	return previous[size2];
}

/**
 * @brief Start to look for a name
 *
 * @param found Receives the names. Nothing to free
 * @param wanted Name that does not exist. It must stay there until the end
 */
void suggest_start(SUGGESTIONS *found, const char *wanted)
{
	const size_t length = name_length(wanted);

	found->wanted = wanted;
	found->count = 0;
	found->errors = (length < SHORTEST_NAME || length > MAX_SUGGESTED) ? -1 : (length <= SMALL_NAME) ? 1 : 2;
}

/**
 * @brief Could this name be the right one? Quick for those that cannot
 *
 * @param found Names found
 * @param name  Name
 */
bool suggest_is_close(const SUGGESTIONS *found, const char *name)
{
	const size_t size1 = name_length(found->wanted), size2 = name_length(name);
	const int limit = found->errors;

	if (limit < 0 || size2 > MAX_SUGGESTED || size2 < SHORTEST_NAME - 1 || size1 > size2 + (size_t)limit || size2 > size1 + (size_t)limit)
	{
		return false;
	}

	return count_errors(found->wanted, size1, name, size2) <= limit;
}

/**
 * @brief Keep a name if it is one of the nearest. In alphabetical order, whatever the order of the calls
 *
 * @param found Names found
 * @param name  Name
 */
void suggest_name(SUGGESTIONS *found, const char *name)
{
	if (!suggest_is_close(found, name))
	{
		return;
	}

	const int errors = count_errors(found->wanted, name_length(found->wanted), name, name_length(name));
	int place = 0;

	if (errors < found->errors)
	{
		/* Nearer than the others */
		found->errors = errors;
		found->count = 0;
	}

	while (place < found->count && strcasecmp(found->names[place], name) < 0)
	{
		place++;
	}

	if (place == MAX_SUGGESTIONS || (place < found->count && !strcasecmp(found->names[place], name)))
	{
		return;
	}

	found->count += found->count < MAX_SUGGESTIONS;
	memmove(found->names[place + 1], found->names[place], (size_t)(found->count - 1 - place) * sizeof(found->names[0]));
	XSTRNCPY(found->names[place], name, sizeof(found->names[0]) - 1);
	found->names[place][sizeof(found->names[0]) - 1] = '\0';
}

/** @brief Write " Did you mean 'a', 'b' or 'c'?", or nothing if no name was found */
void suggest_write(const SUGGESTIONS *found, char *buff, char **bufc)
{
	for (int i = 0; i < found->count; i++)
	{
		XSAFELBSTR(!i ? " Did you mean " : (i == found->count - 1) ? " or " : ", ", buff, bufc);
		XSAFESPRINTF(buff, bufc, "'%s'", found->names[i]);
	}

	if (found->count)
	{
		XSAFELBCHR('?', buff, bufc);
	}
}

/**
 * @brief Write " DID YOU MEAN 'a'" after the error of a function that does not exist, if one looks like it
 *
 * @param wanted Name of the function
 * @param player Who evaluates it: only what this player can use is named
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 */
void suggest_function(const char *wanted, dbref player, char *buff, char **bufc)
{
	HASHTAB *const tables[] = {&mushstate.func_htab, &mushstate.ufunc_htab};
	SUGGESTIONS found;

	suggest_start(&found, wanted);

	for (size_t i = 0; i < sizeof(tables) / sizeof(tables[0]); i++)
	{
		for (char *name = hash_firstkey(tables[i]); name; name = hash_nextkey(tables[i]))
		{
			if (!(hashfindflags(name, tables[i]) & HASH_ALIAS) && suggest_is_close(&found, name))
			{
				void *function = hashfind(name, tables[i]);

				if (function && check_access(player, i ? ((UFUN *)function)->perms : ((FUN *)function)->perms))
				{
					suggest_name(&found, name);
				}
			}
		}
	}

	if (found.count)
	{
		XSAFELBSTR(" DID YOU MEAN '", buff, bufc);

		for (const char *at = found.names[0]; *at; at++)
		{
			XSAFELBCHR((char)tolower((unsigned char)*at), buff, bufc);
		}

		XSAFELBCHR('\'', buff, bufc);
	}
}

/** @brief Look for a name in the exits that the player sees around */
static void suggest_exits(SUGGESTIONS *found, dbref player)
{
	const dbref place = Has_location(player) ? Location(player) : NOTHING;
	dbref room = place;

	for (int level = 0; Good_obj(room) && level < mushconf.parent_nest_lim; level++, room = Parent(room))
	{
		if (!Has_exits(room))
		{
			continue;
		}

		for (dbref exit = Exits(room); exit != NOTHING && Next(exit) != exit; exit = Next(exit))
		{
			if (Can_See_Exit(player, exit, Darkened(player, place)))
			{
				char *names = ansi_strip_ansi(Name(exit)), *rest = NULL;

				for (char *name = strtok_r(names, ";", &rest); name; name = strtok_r(NULL, ";", &rest))
				{
					suggest_name(found, name);
				}

				XFREE(names);
			}
		}
	}
}

/**
 * @brief Tell a player which commands or exits look like what was typed, if there are some
 *
 * The commands that have a permission in softcode are not named: it can only be known by running it.
 * Neither are the $-commands: their objects can be secret.
 *
 * @param player Player
 * @param command What was typed
 */
void suggest_command(dbref player, const char *command)
{
	const size_t length = strcspn(command, " /");
	SUGGESTIONS found;
	const CMDENT *go = (CMDENT *)hashfind("goto", &mushstate.command_htab);
	char *wanted = XASPRINTF("wanted", "%.*s", (int)length, command), *text = XMALLOC(LBUF_SIZE, "text"), *end = text;

	suggest_start(&found, wanted);

	for (char *name = hash_firstkey(&mushstate.command_htab); name; name = hash_nextkey(&mushstate.command_htab))
	{
		/* __name is the first command of a name that @addcommand took. The aliases are often abbreviations */
		if (*name != '_' && !(hashfindflags(name, &mushstate.command_htab) & HASH_ALIAS) && suggest_is_close(&found, name))
		{
			const CMDENT *cmdp = (CMDENT *)hashfind(name, &mushstate.command_htab);

			if (cmdp && !(cmdp->perms & CF_DARK) && !cmdp->userperms && check_access(player, cmdp->perms))
			{
				suggest_name(&found, name);
			}
		}
	}

	for (const NAMETAB *known = logout_cmdtable; isPlayer(player) && known->name; known++)
	{
		if (check_access(player, known->perm))
		{
			suggest_name(&found, known->name);
		}
	}

	if (go && !go->userperms && check_access(player, go->perms))
	{
		suggest_exits(&found, player);

		/* The name of an exit can have several words */
		if (command[length] && !found.count)
		{
			suggest_start(&found, command);
			suggest_exits(&found, player);
		}
	}

	suggest_write(&found, text, &end);
	*end = '\0';

	if (*text)
	{
		notify(player, text + 1);
	}

	XFREE(wanted);
	XFREE(text);
}

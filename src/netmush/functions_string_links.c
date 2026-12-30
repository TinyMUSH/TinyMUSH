/**
 * @file functions_string_links.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief clickable(): a text that types a command
 * @ingroup functions
 * @version 4.0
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

#include <string.h>

/** @brief Tell if a click can type this command: one line, not too long, that the player can read */
static bool is_link_command(const char *command)
{
	size_t length = strlen(command);

	if (!length || length > MAX_LINK_COMMAND || strspn(command, " ") == length)
	{
		return false;
	}

	for (const char *p = command; *p; p++)
	{
		if ((unsigned char)*p < ' ' || *p == 0x7F)
		{
			return false;
		}
	}

	return true;
}

/**
 * @brief Make a text that types a command when the player clicks on it. The others have the text alone.
 *
 * Only the objects that can already act for the players make a link that types the command at once. The links of the
 * others write it in the line of the player, who reads it first.
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player DBref of player
 * @param caller Not used
 * @param cause Not used
 * @param fargs Command, then text: the command if there is none
 * @param nfargs Number of function's arguments
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_clickable(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	char start[LINK_CODE_SIZE], end[LINK_CODE_SIZE];
	char *command = NULL, *text = NULL, *linked = NULL, *at = NULL;
	uint64_t link = 0;

	(void)caller;
	(void)cause;
	(void)cargs;
	(void)ncargs;

	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 1, 2, buff, bufc))
	{
		return;
	}

	command = ansi_strip_ansi(fargs[0]);

	if (!is_link_command(command))
	{
		XSAFESPRINTF(buff, bufc, "#-1 COMMAND MUST BE ONE LINE OF 1 TO %d CHARACTERS", MAX_LINK_COMMAND);
		XFREE(command);
		return;
	}

	text = fargs[nfargs - 1];
	link = ansi_strip_ansi_len(text) ? remember_link(command, !Wizard(player)) : 0;
	XFREE(command);

	if (!link)
	{
		XSAFELBSTR(text, buff, bufc);
		return;
	}

	link_code(start, link);
	link_code(end, 0);
	linked = at = XTEXT(LBUF_SIZE, "linked");
	XSAFELBSTR(start, linked, &at);

	/* The text keeps its colors. A reset ends a link: start it again. The links that it had are replaced */
	for (const char *p = text; *p;)
	{
		const char *next = p;
		ColorState state = {.link = link};

		if (*p != C_ANSI_ESC || !ansi_apply_sequence(&next, &state))
		{
			XSAFELBCHR(*p, linked, &at);
			p++;
			continue;
		}

		if (strncmp(p, LINK_CODE_START, strlen(LINK_CODE_START)))
		{
			XSAFESTRNCAT(linked, &at, p, next - p, LBUF_SIZE);

			if (!state.link)
			{
				XSAFELBSTR(start, linked, &at);
			}
		}

		p = next;
	}

	XSAFELBSTR(end, linked, &at);
	*at = '\0';

	/* Without the place for its end, there is no link */
	if (at - linked < LBUF_SIZE - 1 && (at - linked) + (*bufc - buff) < LBUF_SIZE)
	{
		XSAFELBSTR(linked, buff, bufc);
	}
	else
	{
		XSAFELBSTR(text, buff, bufc);
	}

	XFREE(linked);
}

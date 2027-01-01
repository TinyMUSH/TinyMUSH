/**
 * @file cmd_grep.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Look for a text in the attributes of an object: \@grep
 * @ingroup cmd
 * @version 4.0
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

#include <pcre2.h>
#include <stdbool.h>
#include <string.h>

/**
 * @brief Write a value with what the expression matches in bright. A value that has its own colors stays as it is
 *
 * @param code  Regular expression
 * @param match Its memory
 * @param value Value
 * @param buff  Buffer of the result
 * @param bufc  Where to write next in it
 */
static void grep_highlight(pcre2_code *code, pcre2_match_data *match, const char *value, char *buff, char **bufc)
{
	const size_t length = strlen(value);
	size_t copied = 0, start = 0;

	while (code && !strchr(value, C_ANSI_ESC) && start <= length && regex_search(code, value, length, start, 0, match, REGEX_LIMIT_EACH) >= 0)
	{
		const PCRE2_SIZE *found = pcre2_get_ovector_pointer(match);

		if (found[1] <= found[0] || found[0] < copied)
		{
			break; /* Nothing to show, and the search would not advance */
		}

		XSAFESTRNCAT(buff, bufc, value + copied, found[0] - copied, LBUF_SIZE);
		XSAFELBSTR(C_ANSI_BOLD_SEQ, buff, bufc);
		XSAFESTRNCAT(buff, bufc, value + found[0], found[1] - found[0], LBUF_SIZE);
		XSAFELBSTR(C_ANSI_NORMAL_SEQ, buff, bufc);
		copied = start = found[1];
	}

	XSAFELBSTR(value + copied, buff, bufc);
}

/**
 * @brief \@grep: names, or values, of the attributes that have a text
 *
 * @param player Who asks
 * @param cause Who started this
 * @param key Switches
 * @param what Object, and names of the attributes
 * @param pattern Text, which is not evaluated
 */
void do_grep(dbref player, dbref cause, int key, char *what, char *pattern)
{
	const bool wild = key & GREPCMD_WILD, regexp = key & GREPCMD_REGEXP, parents = key & GREPCMD_PARENT;
	pcre2_code *code = NULL;
	pcre2_match_data *match = NULL;
	dbref thing = NOTHING, aowner = NOTHING;
	int aflags = 0, alen = 0, count = 0;

	if (!*what || !*pattern)
	{
		notify(player, "Look for what, and where?");
		return;
	}

	if (wild && regexp)
	{
		notify(player, "Illegal combination of switches.");
		return;
	}

	char *place = XMALLOC(LBUF_SIZE, "place");
	XSNPRINTF(place, LBUF_SIZE, "%s%s", what, strchr(what, '/') ? "" : "/*");

	if (!wild)
	{
		int error = 0;
		PCRE2_SIZE offset = 0;
		const uint32_t text_options = regex_options(pattern, NULL);
		const uint32_t options = ((key & GREPCMD_NOCASE) ? PCRE2_CASELESS : 0) | (regexp ? text_options : (PCRE2_LITERAL | (text_options & (PCRE2_UTF | PCRE2_MATCH_INVALID_UTF)))); /* A plain text refuses the options about the syntax */

		if (!(code = pcre2_compile((PCRE2_SPTR)pattern, PCRE2_ZERO_TERMINATED, options, &error, &offset, NULL)))
		{
			PCRE2_UCHAR text[256];
			pcre2_get_error_message(error, text, sizeof(text));
			notify(player, (char *)text);
			XFREE(place);
			return;
		}

		pcre2_jit_compile(code, PCRE2_JIT_COMPLETE);
		match = pcre2_match_data_create_from_pattern(code, NULL);
	}

	char *names = XMALLOC(LBUF_SIZE, "names"), *end = names;
	olist_push();

	if (!parse_attrib_wild(player, place, &thing, parents, 0, 1, 1) || !Good_obj(thing))
	{
		notify(player, "I don't see that here.");
	}
	else if (!Examinable(player, thing))
	{
		notify(player, NOPERM_MESSAGE);
	}
	else
	{
		for (int number = olist_first(); number != NOTHING && !Too_Much_CPU(); number = olist_next())
		{
			ATTR *attr = atr_num(number);
			char *value = parents ? atr_pget(thing, number, &aowner, &aflags, &alen) : atr_get(thing, number, &aowner, &aflags, &alen);

			if (attr && (wild ? quick_wild(pattern, value) : (regex_search(code, value, strlen(value), 0, 0, match, REGEX_LIMIT_EACH) >= 0)))
			{
				if (key & GREPCMD_PRINT)
				{
					char *line = XMALLOC(LBUF_SIZE, "line"), *last = line;
					XSAFESPRINTF(line, &last, "%s%s%s: ", C_ANSI_BOLD_SEQ, attr->name, C_ANSI_NORMAL_SEQ);
					grep_highlight(code, match, value, line, &last);
					*last = '\0';
					notify(player, line);
					XFREE(line);
				}
				else
				{
					if (count)
					{
						XSAFELBCHR(' ', names, &end);
					}

					XSAFELBSTR(attr->name, names, &end);
				}

				count++;
			}

			XFREE(value);
		}

		*end = '\0';

		if (!count)
		{
			notify(player, "No matching attributes.");
		}
		else if (!(key & GREPCMD_PRINT))
		{
			notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Matches of '%s' on %s(#%d): %s", pattern, Name(thing), thing, names);
		}
	}

	olist_pop();
	XFREE(names);
	XFREE(place);

	if (code)
	{
		pcre2_match_data_free(match);
		pcre2_code_free(code);
	}
}

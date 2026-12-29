/**
 * @file net_links.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Commands in the text: a click types them. The clients that say so receive them as OSC 8 links
 * @version 4.0
 *
 * A command goes through the evaluation, with the rights of the player who clicks: link_command() writes the
 * name of an object only if it has nothing that the evaluation reads, otherwise its number.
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

#include <ctype.h>
#include <string.h>

#include "slaves/messages.h"

#define MAX_LINK_COMMAND 200 /*!< Longest command of a link, in bytes */

/* The message that notify_links() is sending */
static const TEXT_LINKS *current = NULL;
static const char *current_text = NULL;

/** @brief Tell if a client of this player shows links */
bool wants_links(dbref player)
{
	if (mushstate.inpipe && player == mushstate.poutobj)
	{
		return false;
	}

	for (DESC *d = (DESC *)nhashfind((int)player, &mushstate.desc_htab); d; d = d->hashnext)
	{
		if (d->terminal_colors & TERMINAL_LINKS)
		{
			return true;
		}
	}

	return false;
}

/** @brief Tell if a name can be a part of a command: nothing that the evaluation reads, such as [ % ( or a backslash */
static bool is_plain_name(const char *name)
{
	for (const char *p = name; *p; p++)
	{
		if (!isalnum((unsigned char)*p) && !(*p & 0x80) && !strchr(" -_.,'\"!?", *p))
		{
			return false;
		}
	}

	return isalnum((unsigned char)*name) || (*name & 0x80);
}

/**
 * @brief Write the command of a link about an object
 *
 * @param verb   Command, such as "look"
 * @param thing  Object
 * @param holder Name of who holds it, or NULL
 * @param name   Name of the object, without colors, or NULL to have its number
 * @return char* Command, for XFREE()
 */
char *link_command(const char *verb, dbref thing, const char *holder, const char *name)
{
	if (name && is_plain_name(name) && (!holder || is_plain_name(holder)))
	{
		char *command = holder ? XASPRINTF("command", "%s %s's %s", verb, holder, name) : XASPRINTF("command", "%s %s", verb, name);

		if (strlen(command) <= MAX_LINK_COMMAND)
		{
			return command;
		}

		XFREE(command);
	}

	return XASPRINTF("command", "%s #%d", verb, thing);
}

/** @brief Make a link of a part of a text. The links must be added in the order of the text */
void add_link(TEXT_LINKS *links, size_t start, size_t end, const char *command)
{
	if (links->count == links->room)
	{
		links->room = links->room ? links->room * 2 : 16;
		links->link = XREALLOC(links->link, links->room * sizeof(TEXT_LINK), "links->link");
	}

	links->link[links->count++] = (TEXT_LINK){start, end, XSTRDUP(command, "command")};
}

/** @brief Send a text to a player, as notify(). The clients that want links have them, the others and the puppets have the text. The links are released */
void notify_links(dbref player, const char *text, TEXT_LINKS *links)
{
	const TEXT_LINKS *before = current;
	const char *text_before = current_text;

	current = links->count ? links : NULL;
	current_text = text;
	notify(player, text);
	current = before;
	current_text = text_before;

	for (size_t i = 0; i < links->count; i++)
	{
		XFREE(links->link[i].command);
	}

	XFREE(links->link);
	*links = (TEXT_LINKS){0};
}

/** @brief Send a part of a text, with its colors */
static void queue_part(DESC *d, const char *text, size_t start, size_t end)
{
	if (start < end)
	{
		char *part = XMALLOC(end - start + 1, "part");

		XMEMCPY(part, text + start, end - start);
		part[end - start] = '\0';
		queue_string(d, NULL, part);
		XFREE(part);
	}
}

/**
 * @brief Send a message to a client, with its links if it wants them
 *
 * The softcode can send other messages during this one: only the text of notify_links() has the links.
 */
void queue_message(DESC *d, const char *text)
{
	static const char digits[] = "0123456789ABCDEF";
	size_t length = strlen(text), at = 0;

	if (!current || !(d->terminal_colors & TERMINAL_LINKS) || strcmp(text, current_text))
	{
		queue_string(d, NULL, text);
		return;
	}

	for (size_t i = 0; i < current->count && current->link[i].end <= length; i++)
	{
		const TEXT_LINK *link = &current->link[i];
		char address[3 * MAX_LINK_COMMAND + 1], *end = address;

		/* Nothing in the address can end it, or be an option of the client */
		for (const char *p = link->command; *p && end + 3 < address + sizeof(address); p++)
		{
			if (isalnum((unsigned char)*p) || strchr("-_.", *p))
			{
				*end++ = *p;
			}
			else
			{
				*end++ = '%';
				*end++ = digits[(unsigned char)*p >> 4];
				*end++ = digits[(unsigned char)*p & 15];
			}
		}

		*end = '\0';
		queue_part(d, text, at, link->start);
		queue_rawstring(d, "\033]8;;send:%s\033\\", address);
		queue_part(d, text, link->start, link->end);
		queue_rawstring(d, NULL, "\033]8;;\033\\");
		at = link->end;
	}

	queue_part(d, text, at, length);
}

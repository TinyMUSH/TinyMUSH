/**
 * @file net_links.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Commands in the text: a click types them. The clients that say so receive them as OSC 8 links
 * @ingroup net
 * @version 4.0
 *
 * A command goes through the evaluation, with the rights of the player who clicks: link_command() writes the
 * name of an object only if it has nothing that the evaluation reads, otherwise its number.
 *
 * The texts of the game carry the links of clickable() like a color: a code with a number, that the functions on
 * texts copy, cut and end as they do for the colors. Only queue_message() writes the command, from a table in
 * memory. The numbers are drawn at random: nobody can write by hand the code of a link that they did not receive.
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

#include <ctype.h>
#include <string.h>

#include "slaves/messages.h"

#define SLOT_BITS 14			   /*!< Bits of a number that give its place in the table */
#define MAX_LINKS (1 << SLOT_BITS) /*!< Commands of clickable() that are remembered: the oldest one leaves its place */

/** A command of clickable() */
typedef struct
{
	uint64_t number; /*!< Number in the texts, 0 if there is none here */
	char *command;	 /*!< What a click types */
	bool prompt;	 /*!< The click only writes it in the line of the player */
} KNOWN_LINK;

static KNOWN_LINK *known = NULL; /*!< Table of MAX_LINKS commands */
static int *known_by_hash = NULL; /*!< Last place given to the commands that have this hash */
static int next_place = 0;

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

/**
 * @brief Make a link of a part of a text. The links must be added in the order of the text
 *
 * @param links   Links
 * @param start   First byte
 * @param end     Byte after the last one
 * @param command Command of the link
 */
void add_link(TEXT_LINKS *links, size_t start, size_t end, const char *command)
{
	if (links->count == links->room)
	{
		links->room = links->room ? links->room * 2 : 16;
		links->link = XREALLOC(links->link, links->room * sizeof(TEXT_LINK), "links->link");
	}

	links->link[links->count++] = (TEXT_LINK){start, end, XSTRDUP(command, "command"), false};
}

/**
 * @brief Send a text to a player, as notify(). The clients that want links have them, the others and the puppets have the text. The links are released
 *
 * @param player Who does it
 * @param text   Text
 * @param links  Links
 */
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

/**
 * @brief Remember a command of clickable()
 *
 * @param command Command, of MAX_LINK_COMMAND bytes at most
 * @param prompt  The click only writes it in the line of the player
 * @return uint64_t Its number, or 0 if there cannot be a link
 */
uint64_t remember_link(const char *command, bool prompt)
{
	unsigned int hash = prompt ? 1 : 0;

	for (const char *p = command; *p; p++)
	{
		hash = (hash ^ (unsigned char)*p) * 16777619u;
	}

	hash = (hash ^ (hash >> 16)) % MAX_LINKS;

	if (!known)
	{
		known = XCALLOC(MAX_LINKS, sizeof(KNOWN_LINK), "known");
		known_by_hash = XCALLOC(MAX_LINKS, sizeof(int), "known_by_hash");
	}

	KNOWN_LINK *link = &known[known_by_hash[hash]];

	if (link->number && link->prompt == prompt && !strcmp(link->command, command))
	{
		return link->number;
	}

	uint64_t number = random_number() >> (SLOT_BITS + 1) << SLOT_BITS;

	if (!number)
	{
		return 0;
	}

	link = &known[next_place];
	XFREE(link->command);
	*link = (KNOWN_LINK){number | (uint64_t)next_place, XSTRDUP(command, "link->command"), prompt};
	known_by_hash[hash] = next_place;
	next_place = (next_place + 1) % MAX_LINKS;
	return link->number;
}

/** @brief The command that has this number, or NULL if it is no longer known */
static const KNOWN_LINK *find_link(uint64_t number)
{
	const KNOWN_LINK *link = known ? &known[number % MAX_LINKS] : NULL;

	return (link && number && link->number == number) ? link : NULL;
}

/**
 * @brief Find the links of clickable() in a text. A link never goes on the next line
 *
 * @param text  Text
 * @param links Links
 */
static void read_links(const char *text, TEXT_LINKS *links)
{
	const KNOWN_LINK *link = NULL;
	ColorState state = {0};
	size_t start = 0, end = 0;

	for (const char *p = text;;)
	{
		const char *next = p;

		if (*p == C_ANSI_ESC && ansi_apply_sequence(&next, &state))
		{
			p = next;
			continue;
		}

		const KNOWN_LINK *here = (*p && *p != '\r' && *p != '\n' && state.link) ? find_link(state.link) : NULL;

		if (here != link)
		{
			if (link)
			{
				add_link(links, start, end, link->command);
				links->link[links->count - 1].prompt = link->prompt;
			}

			link = here;
			start = p - text;
		}

		if (!*p)
		{
			return;
		}

		end = ++p - text;
	}
}

/**
 * @brief Send a part of a text, with its colors
 *
 * @param d     Connection
 * @param text  Text
 * @param start First byte
 * @param end   Byte after the last one
 */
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
 * @brief Start a link of OSC 8. Nothing in the address can end it, or be an option of the client
 *
 * @param d    Connection
 * @param link Link
 */
static void queue_link(DESC *d, const TEXT_LINK *link)
{
	static const char digits[] = "0123456789ABCDEF";
	char address[3 * MAX_LINK_COMMAND + 1], *end = address;

	for (const char *p = link->command; *p && end - address <= 3 * (MAX_LINK_COMMAND - 1); p++)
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
	queue_rawstring(d, "\033]8;;%s:%s\033\\", link->prompt ? "prompt" : "send", address);
}

/**
 * @brief Start a link of Pueblo, which always sends the command
 *
 * @param d    Connection
 * @param link Link
 */
static void queue_pueblo_link(DESC *d, const TEXT_LINK *link)
{
	char *command = XTEXT(LBUF_SIZE, "command");
	char *tag = NULL;

	html_escape(link->command, command, NULL);
	tag = XASPRINTF("tag", "<a xch_cmd=\"%s\">", command);
	queue_string(d, NULL, tag);
	XFREE(tag);
	XFREE(command);
}

/**
 * @brief Send a message to a client, with its links if it wants them
 *
 * The softcode can send other messages during this one: only the text of notify_links() has its links.
 *
 * @param d    Connection
 * @param text Text
 */
void queue_message(DESC *d, const char *text)
{
	const bool wanted = (d->terminal_colors & TERMINAL_LINKS);
	const bool pueblo = !wanted && mushconf.have_pueblo && Html(d->player);
	TEXT_LINKS found = {0};
	const TEXT_LINKS *links = NULL;
	size_t length = strlen(text), at = 0;

	if (wanted && current && !strcmp(text, current_text))
	{
		links = current;
	}
	else if ((wanted || pueblo) && next_link_code(text))
	{
		read_links(text, &found);
		links = &found;
	}

	if (!links)
	{
		queue_string(d, NULL, text);
		return;
	}

	for (size_t i = 0; i < links->count && links->link[i].end <= length; i++)
	{
		const TEXT_LINK *link = &links->link[i];

		if (pueblo && link->prompt)
		{
			continue;
		}

		queue_part(d, text, at, link->start);

		if (pueblo)
		{
			queue_pueblo_link(d, link);
		}
		else
		{
			queue_link(d, link);
		}

		queue_part(d, text, link->start, link->end);
		queue_rawstring(d, NULL, pueblo ? "</a>" : "\033]8;;\033\\");
		at = link->end;
	}

	queue_part(d, text, at, length);

	for (size_t i = 0; i < found.count; i++)
	{
		XFREE(found.link[i].command);
	}

	XFREE(found.link);
}

/**
 * @file functions_string_ansi.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief ANSI color string operations
 * @ingroup functions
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

#include <ctype.h>
#include <string.h>

/*
 * Determine the appropriate color type based on player capabilities.
 *
 * Checks the player's color flags to return the highest supported color type:
 * TrueColor if Color24Bit is set, XTerm if Color256 is set, Ansi if Ansi is set,
 * otherwise None.
 *
 * player: DBref of the player
 * cause: DBref of the cause (used if not NOTHING)
 * return: ColorType The resolved color type
 */
/**
 * @brief Check if two colors look the same. A color that was reset looks like one never set.
 *
 * @param a Color
 * @param b The other one
 */
static bool _colorinfo_equal(const ColorInfo *a, const ColorInfo *b)
{
	if (a->is_set != ColorStatusSet || b->is_set != ColorStatusSet)
	{
		return (a->is_set == ColorStatusSet) == (b->is_set == ColorStatusSet);
	}

	return a->ansi_index == b->ansi_index && a->xterm_index == b->xterm_index &&
		   a->truecolor.r == b->truecolor.r && a->truecolor.g == b->truecolor.g && a->truecolor.b == b->truecolor.b;
}

/**
 * @brief Check if texts with these two states look the same.
 *
 * The state after %xn and the one of a text without any color are equal: functions
 * would otherwise add codes to a plain text, which is then different from itself.
 *
 * @param a Pointer to first ColorState
 * @param b Pointer to second ColorState
 * @return bool True if equal, false otherwise
 */
bool colorstate_equal(const ColorState *a, const ColorState *b)
{
	return _colorinfo_equal(&a->foreground, &b->foreground) && _colorinfo_equal(&a->background, &b->background) &&
		   (a->flash == ColorStatusSet) == (b->flash == ColorStatusSet) && (a->highlight == ColorStatusSet) == (b->highlight == ColorStatusSet) &&
		   (a->underline == ColorStatusSet) == (b->underline == ColorStatusSet) && (a->inverse == ColorStatusSet) == (b->inverse == ColorStatusSet) && a->link == b->link;
}

/**
 * @brief Append ANSI escape sequence for color transition to buffer.
 *
 * Generates and appends the ANSI escape sequence needed to transition from
 * one color state to another, based on the specified color type. Does nothing
 * if color type is None or states are equal.
 *
 * @param from Pointer to source ColorState
 * @param to Pointer to target ColorState
 * @param type ColorType to use for the sequence
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 */
void append_color_transition(const ColorState *from, const ColorState *to, ColorType type, char *buff, char **bufc)
{
if (type == ColorTypeNone && from->link != to->link)
{
/* Without colors, there are still the links */
char code[LINK_CODE_SIZE];

link_code(code, to->link);
XSAFELBSTR(code, buff, bufc);
return;
}

if (type == ColorTypeNone || colorstate_equal(from, to))
{
return;
}

char *seq = ansi_transition_colorstate(*from, *to, type, false);

if (seq)
{
XSAFELBSTR(seq, buff, bufc);
XFREE(seq);
}
}

/**
 * @brief Tell if a part of a text has links
 *
 * @param states Color of each byte
 * @param start  First byte
 * @param end    Byte after the last one
 */
static bool has_links(const ColorState *states, int start, int end)
{
	for (int i = start; i < end; i++)
	{
		if (states[i].link)
		{
			return true;
		}
	}

	return false;
}

/**
 * @brief Emit a range of text with appropriate color transitions.
 *
 * Outputs the specified range of text to the buffer, inserting ANSI escape
 * sequences to maintain color state transitions. Handles initial and final
 * state transitions, and skips color handling if type is None.
 *
 * @param text The text string
 * @param states Array of ColorState for each character
 * @param start Start index in the text
 * @param end End index in the text
 * @param initial_state Initial ColorState
 * @param final_state Final ColorState
 * @param type ColorType to use
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 */
void emit_colored_range(const char *text, const ColorState *states, int start, int end, ColorState initial_state, ColorState final_state, ColorType type, char *buff, char **bufc)
{
if (start < 0)
{
start = 0;
}

if (end < start)
{
end = start;
}

if (type == ColorTypeNone && !has_links(states, start, end) && !initial_state.link && !final_state.link)
{
if (text && end > start)
{
XSAFESTRNCAT(buff, bufc, text + start, end - start, LBUF_SIZE);
}
return;
}

ColorState current = initial_state;

if (text && end > start)
{
append_color_transition(&current, &states[start], type, buff, bufc);
current = states[start];

/* Write together the characters that have the same color */
for (int i = start, next; i < end; i = next)
{
for (next = i + 1; next < end && colorstate_equal(&states[next], &current); next++)
	;

XSAFESTRNCAT(buff, bufc, text + i, next - i, LBUF_SIZE);
ColorState next_state = (next < end) ? states[next] : final_state;
append_color_transition(&current, &next_state, type, buff, bufc);
current = next_state;
}
}
else
{
append_color_transition(&current, &final_state, type, buff, bufc);
}
}

/**
 * @brief Remove the codes of the colors from a text, in its own place
 *
 * @param text Text, or NULL
 */
void remove_color_codes(char *text)
{
	char *to = text ? strchr(text, C_ANSI_ESC) : NULL;

	if (!to)
	{
		return;
	}

	for (char *from = to; *from;)
	{
		if (*from == C_ANSI_ESC)
		{
			skip_esccode(&from);
		}
		else
		{
			*to++ = *from++;
		}
	}

	*to = '\0';
}

/**
 * @brief Separate a text from its colors. Call free_colored_text() after it
 *
 * @param colored Result
 * @param text    Text. Without codes, the result uses it and does not copy it
 */
void read_colored_text(COLORED_TEXT *colored, char *text)
{
	*colored = (COLORED_TEXT){.text = text};

	if (strchr(text, C_ANSI_ESC))
	{
		ansi_map_states_colorstate(text, &colored->states, &colored->text);
	}
}

/** @brief Free what read_colored_text() allocated */
void free_colored_text(COLORED_TEXT *colored)
{
	if (colored->states)
	{
		XFREE(colored->states);
		XFREE(colored->text);
	}
}

/**
 * @brief Write a part of a text with its colors: they start and stop with it
 *
 * @param colored Text
 * @param part    Where it starts, in colored->text
 * @param length  Number of bytes
 * @param buff    Output buffer
 * @param bufc    Output buffer tracker
 */
void print_colored_part(const COLORED_TEXT *colored, const char *part, size_t length, char *buff, char **bufc)
{
	const int start = (int)(part - colored->text);

	if (colored->states)
	{
		emit_colored_range(colored->text, colored->states, start, start + (int)length, color_normal, color_normal, ColorTypeTrueColor, buff, bufc);
	}
	else
	{
		XSAFESTRNCAT(buff, bufc, part, length, LBUF_SIZE);
	}
}

/**
 * @brief Write a part of a text after another one, and do not end its color
 *
 * change_text_color(colored, NULL, ...) ends the last one.
 *
 * @param colored Text
 * @param part    Where it starts, in colored->text
 * @param length  Number of bytes
 * @param buff    Output buffer
 * @param bufc    Output buffer tracker
 */
void continue_colored_text(COLORED_TEXT *colored, const char *part, size_t length, char *buff, char **bufc)
{
	const int start = (int)(part - colored->text), end = start + (int)length;

	if (colored->states && length)
	{
		emit_colored_range(colored->text, colored->states, start, end, colored->now, colored->states[end - 1], ColorTypeTrueColor, buff, bufc);
		colored->now = colored->states[end - 1];
	}
	else
	{
		XSAFESTRNCAT(buff, bufc, part, length, LBUF_SIZE);
	}
}

/**
 * @brief Take the color of a place of the text, for what is written next
 *
 * @param colored Text
 * @param place   Place in colored->text, or NULL for no color
 * @param buff    Output buffer
 * @param bufc    Output buffer tracker
 */
void change_text_color(COLORED_TEXT *colored, const char *place, char *buff, char **bufc)
{
	if (colored->states)
	{
		const ColorState next = place ? colored->states[place - colored->text] : color_normal;

		append_color_transition(&colored->now, &next, ColorTypeTrueColor, buff, bufc);
		colored->now = next;
	}
}

/**
 * @brief Know the color after a text that comes from elsewhere, with its own codes
 *
 * @param colored Text that continues after it
 * @param written What was written
 */
void follow_text_color(COLORED_TEXT *colored, const char *written)
{
	while (colored->states && (written = strchr(written, C_ANSI_ESC)))
	{
		if (!ansi_apply_sequence(&written, &colored->now))
		{
			written++;
		}
	}
}

/**
 * @brief Consume an ANSI escape sequence and update ColorState.
 *
 * Parses an ANSI escape sequence at the cursor position and applies it to the
 * provided ColorState. Advances the cursor past the sequence if successful,
 * otherwise advances by one character.
 *
 * @param cursor Pointer to the current position in the string
 * @param state Pointer to ColorState to update
 */
inline void consume_ansi_sequence_state(char **cursor, ColorState *state)
{
const char *ptr = *cursor;

if (ansi_apply_sequence(&ptr, state))
{
*cursor = (char *)ptr;
}
else
{
++(*cursor);
}
}

/**
 * @brief Highlight a string using ANSI terminal effects.
 *
 * @code
 * +colorname
 * #RRGGBB  <#RRGGBB>
 * <RR GG BB>
 * XTERN
 * Old Style
 * @endcode
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player Not used
 * @param caller Not used
 * @param cause Not used
 * @param fargs Function's arguments
 * @param nfargs Not used
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_ansi(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
ColorState color_state = {0};
const ColorType color_type = ColorTypeTrueColor; // All the colors: each reader gets those that their client can show
char escape_buffer[256];
size_t escape_offset = 0;

// Are the ANSI colors on?
if (!mushconf.ansi_colors)
{
XSAFELBSTR(fargs[1], buff, bufc);
return;
}

// Check the arguments
if (!fargs[0] || !*fargs[0] || !fargs[1])
{
XSAFELBSTR(fargs[1], buff, bufc);
return;
}

// Read the color
if (!ansi_parse_color_from_string(&color_state, fargs[0], false))
{
// Not a color: give the text without color
XSAFELBSTR(fargs[1], buff, bufc);
return;
}

// Write the escape sequence of the color
to_ansi_escape_sequence(escape_buffer, sizeof(escape_buffer), &escape_offset, &color_state, color_type);
if (escape_offset > 0)
{
XSAFELBSTR(escape_buffer, buff, bufc);
}

// Add the text
XSAFELBSTR(fargs[1], buff, bufc);

// Write the sequence that ends the color
ColorState reset_state = {0};
reset_state.reset = ColorStatusReset;
escape_offset = 0;
to_ansi_escape_sequence(escape_buffer, sizeof(escape_buffer), &escape_offset, &reset_state, color_type);
if (escape_offset > 0)
{
XSAFELBSTR(escape_buffer, buff, bufc);
}
}

/** @brief stripansi(\<text>): the text without its colors */
void fun_stripansi(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
ColorSequence sequences;

if (!fargs[0] || !*fargs[0])
{
return;
}

if (ansi_parse_ansi_to_sequences(fargs[0], &sequences))
{
XSAFELBSTR(sequences.text, buff, bufc);
XFREE(sequences.text);
XFREE(sequences.data);
}
else
{
// Fallback: return original string if parsing fails
XSAFELBSTR(fargs[0], buff, bufc);
}
}

/**
 * @brief Read a color of colors(): a name, with or without + or < >, or what ansi() accepts
 *
 * @param color         Gets the color
 * @param text          Text
 * @param is_background It is the background
 */
static void read_color(ColorState *color, const char *text, bool is_background)
{
	const size_t start = strspn(text, "+<"), length = strcspn(text + start, ">");

	for (const ColorEntry *entry = colorDefinitions; length && entry->name; entry++)
	{
		if (strlen(entry->name) == length && !strncasecmp(entry->name, text + start, length))
		{
			ansi_get_color_from_rgb(color, entry->truecolor, is_background);

			/* The color of a name is known: do not look for the closest one */
			ColorInfo *info = is_background ? &color->background : &color->foreground;

			info->ansi_index = entry->ansi_index;
			info->xterm_index = entry->xterm_index;
			return;
		}
	}

	if (*text)
	{
		ansi_parse_color_from_string(color, text, is_background);
	}
}

/** @brief The names color16 to color255 only repeat a number */
static bool is_numbered_color(const char *name)
{
	return !strncmp(name, "color", 5) && isdigit((unsigned char)name[5]);
}

/** @brief colors(): the names of the colors. colors(\<pattern>): some of them. colors(\<codes>, \<format>): a color in another form */
void fun_colors(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	static const char *const formats[][2] = {{"hex", "x"}, {"rgb", "r"}, {"xterm256", "d"}, {"xterm256x", "h"}, {"16color", "c"}, {"name", "name"}};
	const size_t count = sizeof(formats) / sizeof(formats[0]);
	char *start = *bufc;
	size_t format = 0;

	(void)player;
	(void)caller;
	(void)cause;
	(void)cargs;
	(void)ncargs;

	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 0, 2, buff, bufc))
	{
		return;
	}

	if (nfargs < 2)
	{
		for (const ColorEntry *entry = colorDefinitions; entry->name; entry++)
		{
			if ((nfargs && *fargs[0]) ? quick_wild(fargs[0], entry->name) : !is_numbered_color(entry->name))
			{
				XSAFELBSTR((*bufc == start) ? "" : " ", buff, bufc);
				XSAFELBSTR(entry->name, buff, bufc);
			}
		}

		return;
	}

	while (format < count && strcasecmp(fargs[1], formats[format][0]) && strcasecmp(fargs[1], formats[format][1]))
	{
		format++;
	}

	if (format == count)
	{
		XSAFELBSTR("#-1 INVALID ARGUMENT", buff, bufc);
		return;
	}

	ColorState color = {0};
	char *background = strchr(fargs[0], '/');

	if (background)
	{
		*background++ = '\0';
		read_color(&color, background, true);
	}

	read_color(&color, fargs[0], false);

	const ColorInfo *const infos[] = {&color.foreground, &color.background};

	if (color.foreground.is_set != ColorStatusSet && color.background.is_set != ColorStatusSet)
	{
		XSAFELBSTR("#-1 INVALID COLOR", buff, bufc);
		return;
	}

	for (int i = 0; i < 2; i++)
	{
		const ColorInfo *info = infos[i];
		const ColorRGB rgb = info->truecolor;
		bool found = false;

		if (info->is_set != ColorStatusSet)
		{
			continue;
		}

		/* As ansi(): the background after a /, but its letters are capitals */
		if (i && format != 4)
		{
			XSAFELBCHR('/', buff, bufc);
		}

		switch (format)
		{
		case 0:
			XSAFESPRINTF(buff, bufc, "#%02x%02x%02x", rgb.r, rgb.g, rgb.b);
			break;
		case 1:
			XSAFESPRINTF(buff, bufc, "%d %d %d", rgb.r, rgb.g, rgb.b);
			break;
		case 2:
			XSAFESPRINTF(buff, bufc, "%d", info->xterm_index);
			break;
		case 3:
			XSAFESPRINTF(buff, bufc, "%x", (unsigned int)info->xterm_index);
			break;
		case 4:
			XSAFELBCHR((i ? "XRGYBMCW" : "xrgybmcw")[info->ansi_index & 7], buff, bufc);
			XSAFELBSTR((!i && (info->ansi_index > 7 || color.highlight == ColorStatusSet)) ? "h" : "", buff, bufc);
			break;
		default:
			for (const ColorEntry *entry = colorDefinitions; entry->name; entry++)
			{
				if (entry->truecolor.r == rgb.r && entry->truecolor.g == rgb.g && entry->truecolor.b == rgb.b && !is_numbered_color(entry->name))
				{
					XSAFELBSTR(found ? " " : "", buff, bufc);
					XSAFELBSTR(entry->name, buff, bufc);
					found = true;
				}
			}

			XSAFELBSTR(found ? "" : "#-1 NO MATCHING COLOR NAME", buff, bufc);
		}
	}
}

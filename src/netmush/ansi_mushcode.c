/**
 * @file ansi_mushcode.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Conversion between colors and MUSHcode
 * @ingroup ansi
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

#include <ctype.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

/**
 * @brief Find the letter of a color. Only the colors of the terminal have one: #800000 is not its red.
 *
 * @param color The color.
 * @param highlight true for the text with h: its bright colors then have a letter too.
 * @param bright Set to true for a bright color.
 * @return The letter of the foreground color, or '\0' if this color has none.
 */
static char color_letter(const ColorInfo *color, bool highlight, bool *bright)
{
    const int index = color->xterm_index;

    *bright = (index >= 8 && index < 16 && highlight);
    return (index >= 0 && (index < 8 || *bright)) ? (char)colorDefinitions[index % 8].mush_code : '\0';
}

/**
 * @brief Write a color without a letter: `#rrggbb`, or its number for a color of the terminal.
 *
 * @param buffer Result, of 16 bytes
 * @param prefix What comes before
 * @param color  The color
 * @param suffix What comes after
 */
static void write_color_number(char *buffer, const char *prefix, const ColorInfo *color, const char *suffix)
{
    const ColorRGB rgb = color->truecolor;

    if (color->xterm_index >= 0 && color->xterm_index < 16)
    {
        snprintf(buffer, 16, "%s%d%s", prefix, color->xterm_index, suffix);
    }
    else
    {
        snprintf(buffer, 16, "%s#%02x%02x%02x%s", prefix, rgb.r, rgb.g, rgb.b, suffix);
    }
}

/**
 * @brief Tell if a state has a color or an effect.
 *
 * @param color The color state.
 * @return true if at least one is set.
 */
bool color_state_is_set(const ColorState *color)
{
    return color->foreground.is_set == ColorStatusSet || color->background.is_set == ColorStatusSet ||
           color->highlight == ColorStatusSet || color->underline == ColorStatusSet ||
           color->flash == ColorStatusSet || color->inverse == ColorStatusSet;
}

/**
 * @brief Generates the percent substitutions of a ColorState, such as %xh%xr.
 *
 * A color without a letter is written `%x<#rrggbb>`, or `%x<9>` for one of the terminal. The substitutions apply to
 * a normal text: they start with %xn if the state has a reset.
 *
 * @param color The color state.
 * @return A newly allocated string with the substitutions.
 */
char *color_state_to_mush_code(const ColorState *color)
{
    char codes[2][16] = {"", ""}; /* Foreground, background */
    bool bright = false, not_used;
    bool highlight = (color->highlight == ColorStatusSet);

    for (int is_background = 0; is_background < 2; is_background++)
    {
        const ColorInfo *info = is_background ? &color->background : &color->foreground;

        if (info->is_set != ColorStatusSet)
        {
            continue;
        }

        char letter = color_letter(info, highlight && !is_background, is_background ? &not_used : &bright);

        if (letter)
        {
            snprintf(codes[is_background], sizeof(codes[is_background]), "%%x%c", is_background ? toupper((unsigned char)letter) : letter);
        }
        else
        {
            write_color_number(codes[is_background], is_background ? "%x</" : "%x<", info, ">");
        }
    }

    /* %xh makes the text color that follows it bright, and only this one */
    return XASPRINTF("mush code", "%s%s%s%s%s%s%s%s",
                     color->reset == ColorStatusReset ? "%xn" : "",
                     bright ? "%xh" : "", codes[0], codes[1],
                     (highlight && !bright) ? "%xh" : "",
                     color->underline == ColorStatusSet ? "%xu" : "",
                     color->flash == ColorStatusSet ? "%xf" : "",
                     color->inverse == ColorStatusSet ? "%xi" : "");
}

/**
 * @brief Generates the codes of a ColorState for ansi(), such as hrB.
 *
 * A color without a letter is written `#rrggbb`, after a / for the background.
 *
 * @param color The color state.
 * @return A newly allocated string with the codes.
 */
char *color_state_to_letters(const ColorState *color)
{
    char foreground[16] = "", background[16] = "", effects[8] = "";
    size_t len = 0;
    bool highlight = (color->highlight == ColorStatusSet);
    bool numbers = false, bright = false;

    if (color->reset == ColorStatusReset)
    {
        effects[len++] = 'n';
    }

    if (color->underline == ColorStatusSet)
    {
        effects[len++] = 'u';
    }

    if (color->flash == ColorStatusSet)
    {
        effects[len++] = 'f';
    }

    if (color->inverse == ColorStatusSet)
    {
        effects[len++] = 'i';
    }

    effects[len] = '\0';

    if (color->foreground.is_set == ColorStatusSet)
    {
        char letter = color_letter(&color->foreground, highlight, &bright);

        if (letter)
        {
            foreground[0] = letter;
        }
        else
        {
            write_color_number(foreground, "", &color->foreground, "");
            numbers = true;
        }
    }

    /* ansi() accepts + before a number, not h */
    const char *hilite = !highlight ? "" : (numbers && !len) ? "+" : "h";

    if (color->background.is_set == ColorStatusSet)
    {
        char letter = color_letter(&color->background, false, &bright);

        if (letter)
        {
            snprintf(background, sizeof(background), "%s%c", numbers ? "/" : "", toupper((unsigned char)letter));
        }
        else
        {
            write_color_number(background, "/", &color->background, "");
        }
    }

    return XASPRINTF("letters", "%s%s%s%s", hilite, effects, foreground, background);
}

/**
 * @brief Convert a mushcode color letter to an ANSI SGR number (30-37 / 40-47).
 *
 * Supports attribute letters used by ansiNum for compatibility (h,u,f,i,n).
 *
 * @param ch Mushcode character (foreground lowercase, background uppercase)
 * @return int Corresponding SGR code, or 0 if not found/unsupported
 */
int mushcode_to_sgr(int ch)
{
    /* Attribute shorthands retained for compatibility. */
    switch (ch)
    {
    case 'h':
        return 1; /* highlight/bold */
    case 'u':
        return 4; /* underline */
    case 'f':
        return 5; /* flash/blink */
    case 'i':
        return 7; /* inverse */
    case 'n':
        return 0; /* normal */
    default:
        break;
    }

    bool background = isupper(ch) ? true : false;
    int mush_code = tolower(ch);

    for (size_t i = 0; colorDefinitions[i].name != NULL; i++)
    {
        if (colorDefinitions[i].type != ColorTypeAnsi)
            continue;

        if (colorDefinitions[i].mush_code == mush_code &&
            colorDefinitions[i].ansi_index >= 0 && colorDefinitions[i].ansi_index <= 15)
        {
            int idx = colorDefinitions[i].ansi_index & 0xF;
            return (background ? 40 : 30) + idx;
        }
    }

    return 0;
}

/**
 * @brief Converts a string with ANSI escape sequences to a string with MUSHcode.
 *
 * Parses the input string for ANSI sequences, extracts the plain text and color changes,
 * then reconstructs the string with MUSHcode (`%x<code>`) inserted at the appropriate positions.
 *
 * @param input The input string containing ANSI escape sequences.
 * @return A newly allocated string with MUSHcode, or NULL on error.
 */
char *ansi_to_mushcode(const char *input)
{
    ColorSequence sequences;

    if (!input || !*input)
    {
        return XSTRDUP("", "empty mushcode");
    }

    if (!ansi_parse_ansi_to_sequences(input, &sequences))
    {
        return NULL;
    }

    // Allocate output buffer
    char *output = XTEXT(LBUF_SIZE, "ansi_to_mushcode");
    if (!output)
    {
        XFREE(sequences.text);
        XFREE(sequences.data);
        return NULL;
    }

    char *outp = output;
    size_t text_len = strlen(sequences.text);
    size_t pos = 0;

    for (size_t i = 0; i < sequences.count; i++)
    {
        size_t insert_pos = sequences.data[i].position;

        // Copy text from current pos to insert_pos
        while (pos < insert_pos && pos < text_len)
        {
            if (outp < output + LBUF_SIZE - 1)
            {
                *outp++ = sequences.text[pos++];
            }
            else
            {
                // Buffer overflow, truncate
                break;
            }
        }

        // Insert the substitutions, that start again from a normal text
        ColorState color = sequences.data[i].color;

        if (i > 0 && color_state_is_set(&sequences.data[i - 1].color))
        {
            color.reset = ColorStatusReset;
        }

        char *mush = color_state_to_mush_code(&color);
        if (mush)
        {
            size_t mush_len = strlen(mush);
            if (outp + mush_len < output + LBUF_SIZE - 1)
            {
                memcpy(outp, mush, mush_len);
                outp += mush_len;
            }
            XFREE(mush);
        }
    }

    // Copy remaining text
    while (pos < text_len)
    {
        if (outp < output + LBUF_SIZE - 1)
        {
            *outp++ = sequences.text[pos++];
        }
        else
        {
            break;
        }
    }

    *outp = '\0';

    // Clean up
    XFREE(sequences.text);
    XFREE(sequences.data);

    return output;
}

/**
 * @brief Converts a string with MUSHcode to a string with ANSI escape sequences.
 *
 * Parses the input string for embedded MUSHcode sequences (`%x<code>`), extracts the plain text
 * and color changes, then reconstructs the string with ANSI escape sequences inserted at the
 * appropriate positions. Ends with a reset to normal ANSI.
 *
 * @param input The input string containing MUSHcode.
 * @param type The ColorType to use for ANSI sequence generation.
 * @return A newly allocated string with ANSI sequences, or NULL on error.
 */
char *convert_mush_to_ansi(const char *input, ColorType type)
{
    ColorSequence seq;

    if (!input || !*input)
    {
        return XSTRDUP("", "empty ansi");
    }

    if (!ansi_parse_embedded_sequences(input, &seq))
    {
        return XSTRDUP(input, "convert_mush_to_ansi");
    }

    char *output = XTEXT(LBUF_SIZE, "convert_mush_to_ansi");
    if (!output)
    {
        XFREE(seq.text);
        XFREE(seq.data);
        return NULL;
    }

    char *outp = output;
    ColorState current = {0}; // Start with default state
    size_t text_len = strlen(seq.text);
    size_t pos = 0;

    for (size_t i = 0; i < seq.count; i++)
    {
        size_t next_pos = seq.data[i].position;

        // Copy text from current pos to next_pos
        while (pos < next_pos && pos < text_len)
        {
            if (outp < output + LBUF_SIZE - 1)
            {
                *outp++ = seq.text[pos++];
            }
            else
            {
                // Buffer overflow
                break;
            }
        }

        // Transition to new color
        char *trans = ansi_transition_colorstate(current, seq.data[i].color, type, false);
        if (trans)
        {
            size_t len = strlen(trans);
            if (outp + len < output + LBUF_SIZE - 1)
            {
                memcpy(outp, trans, len);
                outp += len;
            }
            XFREE(trans);
        }
        current = seq.data[i].color;
    }

    // Copy remaining text
    while (pos < text_len)
    {
        if (outp < output + LBUF_SIZE - 1)
        {
            *outp++ = seq.text[pos++];
        }
        else
        {
            break;
        }
    }

    // Add reset to normal
    ColorState reset_state = {
        .foreground = {ColorStatusReset, 0, 0, {0, 0, 0}},
        .background = {ColorStatusReset, 0, 0, {0, 0, 0}},
        .reset = ColorStatusReset,
        .flash = ColorStatusNone,
        .highlight = ColorStatusNone,
        .underline = ColorStatusNone,
        .inverse = ColorStatusNone
    };
    char *reset = ansi_transition_colorstate(current, reset_state, type, false);
    if (reset)
    {
        size_t len = strlen(reset);
        if (outp + len < output + LBUF_SIZE - 1)
        {
            memcpy(outp, reset, len);
            outp += len;
        }
        XFREE(reset);
    }

    *outp = '\0';

    XFREE(seq.text);
    XFREE(seq.data);

    return output;
}

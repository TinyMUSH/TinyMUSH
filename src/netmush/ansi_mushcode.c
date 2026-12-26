/**
 * @file ansi_mushcode.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Conversion between colors and MUSHcode
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2025 TinyMUSH development team.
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
 * @brief Generates a mushcode string from a ColorState.
 *
 * @param color The color state.
 * @return A newly allocated string with the mushcode, or NULL on error.
 */
char *color_state_to_mush_code(const ColorState *color)
{
    if (color->reset == ColorStatusReset)
    {
        return XSTRDUP("n", "mush code");
    }

    char buffer[256];
    size_t len = 0;

    if (color->highlight == true)
        buffer[len++] = '+';

    buffer[len++] = '<';

    // Foreground
    if (color->foreground.is_set == ColorStatusSet)
    {
        if (color->foreground.ansi_index >= 0 && color->foreground.ansi_index < 16)
        {
            // Find name
            for (size_t i = 0; colorDefinitions[i].name != NULL; i++)
            {
                if (colorDefinitions[i].ansi_index == color->foreground.ansi_index)
                {
                    strcpy(buffer + len, colorDefinitions[i].name);
                    len += strlen(colorDefinitions[i].name);
                    break;
                }
            }
        }
        else if (color->foreground.xterm_index >= 0)
        {
            len += sprintf(buffer + len, "xterm%d", color->foreground.xterm_index);
        }
        else
        {
            len += sprintf(buffer + len, "#%02x%02x%02x", color->foreground.truecolor.r, color->foreground.truecolor.g, color->foreground.truecolor.b);
        }
    }

    // Background
    if (color->background.is_set == ColorStatusSet)
    {
        buffer[len++] = '/';
        if (color->background.ansi_index >= 0 && color->background.ansi_index < 16)
        {
            for (size_t i = 0; colorDefinitions[i].name != NULL; i++)
            {
                if (colorDefinitions[i].ansi_index == color->background.ansi_index)
                {
                    strcpy(buffer + len, colorDefinitions[i].name);
                    len += strlen(colorDefinitions[i].name);
                    break;
                }
            }
        }
        else if (color->background.xterm_index >= 0)
        {
            len += sprintf(buffer + len, "xterm%d", color->background.xterm_index);
        }
        else
        {
            len += sprintf(buffer + len, "#%02x%02x%02x", color->background.truecolor.r, color->background.truecolor.g, color->background.truecolor.b);
        }
    }

    buffer[len++] = '>';
    buffer[len] = 0;

    char *result = XMALLOC(len + 1, "result");
    if (result) {
        strcpy(result, buffer);
    }
    return result;
}

/**
 * @brief Generates a letter code string from a ColorState.
 *
 * @param color The color state.
 * @return A newly allocated string with the letter codes, or NULL on error.
 */
char *color_state_to_letters(const ColorState *color)
{
    char buffer[256];
    size_t len = 0;

    // Reset if needed
    if (color->reset == ColorStatusReset)
    {
        buffer[len++] = 'n';
    }

    // Highlight
    if (color->highlight == ColorStatusSet)
    {
        buffer[len++] = 'h';
    }

    // Underline
    if (color->underline == ColorStatusSet)
    {
        buffer[len++] = 'u';
    }

    // Flash/blink
    if (color->flash == ColorStatusSet)
    {
        buffer[len++] = 'f';
    }

    // Inverse
    if (color->inverse == ColorStatusSet)
    {
        buffer[len++] = 'i';
    }

    // Foreground color
    if (color->foreground.is_set == ColorStatusSet)
    {
        if (color->foreground.truecolor.r != 0 || color->foreground.truecolor.g != 0 || color->foreground.truecolor.b != 0)
        {
            // Truecolor is set, use hex format
            len += sprintf(buffer + len, "#%02x%02x%02x", color->foreground.truecolor.r, color->foreground.truecolor.g, color->foreground.truecolor.b);
        }
        else if (color->foreground.ansi_index >= 0 && color->foreground.ansi_index < 16)
        {
            // Find the mush_code for this ANSI index
            for (size_t i = 0; colorDefinitions[i].name != NULL; i++)
            {
                if (colorDefinitions[i].ansi_index == color->foreground.ansi_index && colorDefinitions[i].mush_code != -1)
                {
                    buffer[len++] = (char)tolower(colorDefinitions[i].mush_code);
                    break;
                }
            }
        }
        else if (color->foreground.xterm_index >= 0)
        {
            // For XTerm colors, use 'x' followed by the index
            len += sprintf(buffer + len, "x%d", color->foreground.xterm_index);
        }
    }

    // Background color (if different from foreground)
    if (color->background.is_set == ColorStatusSet)
    {
        buffer[len++] = '/';
        if (color->background.truecolor.r != 0 || color->background.truecolor.g != 0 || color->background.truecolor.b != 0)
        {
            // Truecolor is set, use hex format
            len += sprintf(buffer + len, "#%02x%02x%02x", color->background.truecolor.r, color->background.truecolor.g, color->background.truecolor.b);
        }
        else if (color->background.ansi_index >= 0 && color->background.ansi_index < 16)
        {
            // Find the mush_code for this ANSI index
            for (size_t i = 0; colorDefinitions[i].name != NULL; i++)
            {
                if (colorDefinitions[i].ansi_index == color->background.ansi_index && colorDefinitions[i].mush_code != -1)
                {
                    buffer[len++] = (char)toupper(colorDefinitions[i].mush_code);
                    break;
                }
            }
        }
        else if (color->background.xterm_index >= 0)
        {
            // For XTerm colors, use 'X' followed by the index
            len += sprintf(buffer + len, "X%d", color->background.xterm_index);
        }
    }

    buffer[len] = '\0';

    char *result = XMALLOC(len + 1, "result");
    if (result) {
        strcpy(result, buffer);
    }
    return result;
}

/**
 * @brief Convert ansi character code (%x?) to ansi sequence.
 * Replacement for the ansiChar lookup table using colorDefinitions.
 *
 * @param ch Character to convert
 * @return const char* ANSI sequence or empty string if not found
 */
const char *ansi_char_to_sequence(int ch)
{
    for (size_t i = 0; colorDefinitions[i].name != NULL; i++)
    {
        if (colorDefinitions[i].mush_code == ch)
        {
            // Build ANSI escape sequence for this color
            static char buffer[16];
            if (colorDefinitions[i].ansi_index >= 30 && colorDefinitions[i].ansi_index <= 37)
            {
                // Foreground color
                snprintf(buffer, sizeof(buffer), "%c%c%dm", C_ANSI_ESC, C_ANSI_CSI, 30 + colorDefinitions[i].ansi_index);
                return buffer;
            }
            else if (colorDefinitions[i].ansi_index >= 40 && colorDefinitions[i].ansi_index <= 47)
            {
                // Background color
                snprintf(buffer, sizeof(buffer), "%c%c%dm", C_ANSI_ESC, C_ANSI_CSI, 40 + (colorDefinitions[i].ansi_index - 8));
                return buffer;
            }
        }
    }
    return STRING_EMPTY;
}

/**
 * @brief Convert ansi character code (%x? uppercase) to bright ansi sequence.
 * Replacement for the ansiChar_Bright lookup table using colorDefinitions.
 *
 * @param ch Character to convert (should match lowercase versions)
 * @return const char* Bright ANSI sequence or empty string if not found
 */
const char *ansi_char_bright_to_sequence(int ch)
{
    for (size_t i = 0; colorDefinitions[i].name != NULL; i++)
    {
        if (colorDefinitions[i].mush_code == ch)
        {
            // Build bright ANSI escape sequence for this color
            static char buffer[16];
            if (colorDefinitions[i].ansi_index >= 0 && colorDefinitions[i].ansi_index <= 7)
            {
                // Bright foreground color (90-97)
                snprintf(buffer, sizeof(buffer), "%c%c%dm", C_ANSI_ESC, C_ANSI_CSI, 90 + colorDefinitions[i].ansi_index);
                return buffer;
            }
        }
    }
    return STRING_EMPTY;
}

/**
 * @brief Convert ansi character code to numeric values.
 * Replacement for the ansiNum lookup table using colorDefinitions.
 *
 * @param ch ANSI character
 * @return int ANSI numeric value or 0 if not found
 */
int ansi_char_to_num(int ch)
{
    for (size_t i = 0; colorDefinitions[i].name != NULL; i++)
    {
        if (colorDefinitions[i].mush_code == ch)
        {
            return colorDefinitions[i].ansi_index;
        }
    }
    return 0; // Not found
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
    char *output = XMALLOC(LBUF_SIZE, "ansi_to_mushcode");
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

        // Insert `%x<code>`
        char *mush = color_state_to_mush_code(&sequences.data[i].color);
        if (mush)
        {
            size_t mush_len = strlen(mush);
            if (outp + 2 + mush_len < output + LBUF_SIZE - 1)
            {
                *outp++ = '%';
                *outp++ = 'x';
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

    char *output = XMALLOC(LBUF_SIZE, "convert_mush_to_ansi");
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

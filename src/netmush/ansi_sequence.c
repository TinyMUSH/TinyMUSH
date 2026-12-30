/**
 * @file ansi_sequence.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Reading of the ANSI sequences in a text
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
#include <string.h>

/**
 * @brief Sets a color by ANSI index for foreground or background.
 *
 * @param state The color state to update.
 * @param ansi_index The ANSI color index (0-15).
 * @param is_background true for background, false for foreground.
 */
static void set_color_by_ansi_index(ColorState *state, int ansi_index, bool is_background)
{
    if (ansi_index < 0 || ansi_index >= 16)
        return;

    ColorInfo *color_info = is_background ? &state->background : &state->foreground;
    color_info->is_set = true;
    color_info->ansi_index = ansi_index;
    color_info->xterm_index = colorDefinitions[ansi_index].xterm_index;
    color_info->truecolor = colorDefinitions[ansi_index].truecolor;
}

/**
 * @brief Sets a color by XTerm index for foreground or background.
 *
 * @param state The color state to update.
 * @param xterm_index The XTerm color index. It comes from the text of players: out of 0-255, it is ignored.
 * @param is_background true for background, false for foreground.
 */
static void set_color_by_xterm_index(ColorState *state, int xterm_index, bool is_background)
{
    if (xterm_index < 0 || xterm_index > 255)
        return;

    ColorInfo *color_info = is_background ? &state->background : &state->foreground;
    color_info->is_set = ColorStatusSet;
    color_info->ansi_index = colorDefinitions[xterm_index].ansi_index;
    color_info->xterm_index = colorDefinitions[xterm_index].xterm_index;
    color_info->truecolor = colorDefinitions[xterm_index].truecolor;
}

/**
 * @brief Parses an ANSI escape code and updates the color state.
 *
 * @param state The color state to update.
 * @param code The ANSI code string (e.g., "31" or "38;5;196").
 */
static bool ansi_parse_ansi_code(ColorState *state, const char *code)
{
    if (!code)
        return false;

    /* ESC[m is the same as ESC[0m */
    if (!*code)
        code = "0";

    bool changed = false;
    state->reset = ColorStatusNone;

    /* A link of clickable(): a reset ends it too */
    if (*code == '=')
    {
        state->link = strtoull(code + 1, NULL, 10);
        return true;
    }

    char *copy = XMALLOC(strlen(code) + 1, "copy");
    strcpy(copy, code);
    char *token = strtok(copy, ";");

    while (token)
    {
        int num = atoi(token);
        switch (num)
        {
        case 0: // reset
            *state = (ColorState){0};
            state->reset = ColorStatusReset;
            changed = true;
            break;
        case 1: // bold
            state->highlight = ColorStatusSet;
            break;
        case 4: // underline
            state->underline = ColorStatusSet;
            break;
        case 5: // flash
            state->flash = ColorStatusSet;
            break;
        case 7: // inverse
            state->inverse = ColorStatusSet;
            break;
        case 22: // no bold
            state->highlight = ColorStatusReset;
            break;
        case 24: // no underline
            state->underline = ColorStatusReset;
            break;
        case 25: // no flash
            state->flash = ColorStatusReset;
            break;
        case 27: // no inverse
            state->inverse = ColorStatusReset;
            break;
        // fg colors 30-37
        case 30: set_color_by_ansi_index(state, 0, false); changed = true; break;
        case 31: set_color_by_ansi_index(state, 1, false); changed = true; break;
        case 32: set_color_by_ansi_index(state, 2, false); changed = true; break;
        case 33: set_color_by_ansi_index(state, 3, false); changed = true; break;
        case 34: set_color_by_ansi_index(state, 4, false); changed = true; break;
        case 35: set_color_by_ansi_index(state, 5, false); changed = true; break;
        case 36: set_color_by_ansi_index(state, 6, false); changed = true; break;
        case 37: set_color_by_ansi_index(state, 7, false); changed = true; break;
        // bright fg 90-97
        case 90: set_color_by_ansi_index(state, 8, false); changed = true; break;
        case 91: set_color_by_ansi_index(state, 9, false); changed = true; break;
        case 92: set_color_by_ansi_index(state, 10, false); changed = true; break;
        case 93: set_color_by_ansi_index(state, 11, false); changed = true; break;
        case 94: set_color_by_ansi_index(state, 12, false); changed = true; break;
        case 95: set_color_by_ansi_index(state, 13, false); changed = true; break;
        case 96: set_color_by_ansi_index(state, 14, false); changed = true; break;
        case 97: set_color_by_ansi_index(state, 15, false); changed = true; break;
        // bg 40-47
        case 40: set_color_by_ansi_index(state, 0, true); changed = true; break;
        case 41: set_color_by_ansi_index(state, 1, true); changed = true; break;
        case 42: set_color_by_ansi_index(state, 2, true); changed = true; break;
        case 43: set_color_by_ansi_index(state, 3, true); changed = true; break;
        case 44: set_color_by_ansi_index(state, 4, true); changed = true; break;
        case 45: set_color_by_ansi_index(state, 5, true); changed = true; break;
        case 46: set_color_by_ansi_index(state, 6, true); changed = true; break;
        case 47: set_color_by_ansi_index(state, 7, true); changed = true; break;
        // bright bg 100-107
        case 100: set_color_by_ansi_index(state, 8, true); changed = true; break;
        case 101: set_color_by_ansi_index(state, 9, true); changed = true; break;
        case 102: set_color_by_ansi_index(state, 10, true); changed = true; break;
        case 103: set_color_by_ansi_index(state, 11, true); changed = true; break;
        case 104: set_color_by_ansi_index(state, 12, true); changed = true; break;
        case 105: set_color_by_ansi_index(state, 13, true); changed = true; break;
        case 106: set_color_by_ansi_index(state, 14, true); changed = true; break;
        case 107: set_color_by_ansi_index(state, 15, true); changed = true; break;
        case 39: // fg reset
            reset_color_data(&state->foreground);
            changed = true;
            break;
        case 49: // bg reset
            reset_color_data(&state->background);
            changed = true;
            break;
        case 38: // extended fg
        {
            token = strtok(NULL, ";");
            if (token)
            {
                int mode = atoi(token);
                if (mode == 5)
                {
                    token = strtok(NULL, ";");
                    if (token)
                    {
                        int idx = atoi(token);
                        set_color_by_xterm_index(state, idx, false);
                        changed = true;
                    }
                }
                else if (mode == 2)
                {
                    token = strtok(NULL, ";");
                    int r = token ? atoi(token) : 0;
                    token = strtok(NULL, ";");
                    int g = token ? atoi(token) : 0;
                    token = strtok(NULL, ";");
                    int b = token ? atoi(token) : 0;
                    state->foreground.is_set = true;
                    state->foreground.truecolor = (ColorRGB){r, g, b};
                    // Compute CIELAB once and reuse for both lookups
                    ColorCIELab lab = ansi_rgb_to_cielab(state->foreground.truecolor);
                    state->foreground.ansi_index = ansi_find_closest_color_with_lab(lab, ColorTypeAnsi).ansi_index;
                    state->foreground.xterm_index = ansi_find_closest_color_with_lab(lab, ColorTypeXTerm).xterm_index;
                    changed = true;
                }
            }
            break;
        }
        case 48: // extended bg similar
        {
            token = strtok(NULL, ";");
            if (token)
            {
                int mode = atoi(token);
                if (mode == 5)
                {
                    token = strtok(NULL, ";");
                    if (token)
                    {
                        int idx = atoi(token);
                        set_color_by_xterm_index(state, idx, true);
                        changed = true;
                    }
                }
                else if (mode == 2)
                {
                    token = strtok(NULL, ";");
                    int r = token ? atoi(token) : 0;
                    token = strtok(NULL, ";");
                    int g = token ? atoi(token) : 0;
                    token = strtok(NULL, ";");
                    int b = token ? atoi(token) : 0;
                    state->background.is_set = true;
                    state->background.truecolor = (ColorRGB){r, g, b};
                    // Compute CIELAB once and reuse for both lookups
                    ColorCIELab lab = ansi_rgb_to_cielab(state->background.truecolor);
                    state->background.ansi_index = ansi_find_closest_color_with_lab(lab, ColorTypeAnsi).ansi_index;
                    state->background.xterm_index = ansi_find_closest_color_with_lab(lab, ColorTypeXTerm).xterm_index;
                    changed = true;
                }
            }
            break;
        }
        default:
            break;
        }
        token = strtok(NULL, ";");
    }
    XFREE(copy);
    return changed;
}

/**
 * @brief Make the colors and effects that ended the same as those that never started.
 *
 * @param state The color state to update.
 */
static void forget_ends(ColorState *state)
{
    ColorStatus *effects[] = {&state->flash, &state->highlight, &state->underline, &state->inverse};

    for (size_t i = 0; i < sizeof(effects) / sizeof(effects[0]); i++)
    {
        if (*effects[i] == ColorStatusReset)
        {
            *effects[i] = ColorStatusNone;
        }
    }

    if (state->foreground.is_set == ColorStatusReset)
    {
        state->foreground.is_set = ColorStatusNone;
    }

    if (state->background.is_set == ColorStatusReset)
    {
        state->background.is_set = ColorStatusNone;
    }
}

/**
 * @brief Parses a string with ANSI escape sequences and converts it to a ColorSequence.
 *
 * This function scans the input string for ANSI escape sequences, interprets them to update the color state,
 * and records the color changes in the provided ColorSequence. It also returns the plain text with ANSI codes removed.
 *
 * @param input The input string containing ANSI sequences.
 * @param sequences The ColorSequence to populate with color changes.
 * @return A newly allocated string with ANSI sequences removed, or NULL on error.
 *
 * @note The caller is responsible for freeing the returned string and the sequences->data.
 */
bool ansi_parse_ansi_to_sequences(const char *input, ColorSequence *sequences)
{
    if (!input)
        return false;

    sequences->count = 0;
    sequences->data = NULL;
    sequences->text = NULL;
    size_t input_len = strlen(input);
    size_t output_pos = 0;
    ColorState current_color = {0};
    size_t i = 0;

    sequences->text = XMALLOC(input_len + 1, "sequences->text");
    if (!sequences->text)
        return false;

    while (i < input_len)
    {
        const char *code_end = NULL;

        if (input[i] == C_ANSI_ESC && input[i + 1] == C_ANSI_CSI)
        {
            code_end = strchr(input + i + 2, 'm');
        }

        // Without a final 'm', this is not a color sequence: keep it as text
        if (code_end)
        {
            // Extract code, between [ and m
            const char *code_start = input + i + 2;
            size_t code_len = code_end - code_start;
            char *code = XMALLOC(code_len + 1, "code");
            memcpy(code, code_start, code_len);
            code[code_len] = 0;
            i += code_len + 3; // skip ESC, [ and m

            // Parse code
            ColorState new_color = current_color;
            ansi_parse_ansi_code(&new_color, code);
            XFREE(code);
            forget_ends(&new_color);
            new_color.link = 0;

            // If a color or an effect changed, add sequence
            if (!colorstate_equal(&current_color, &new_color))
            {
                sequences->data = XREALLOC(sequences->data, (sequences->count + 1) * sizeof(ColorSequenceData), "sequences array");
                sequences->data[sequences->count].position = output_pos;
                sequences->data[sequences->count].length = 0;
                sequences->data[sequences->count].color = new_color;
                sequences->count++;
                current_color = new_color;
            }
        }
        else
        {
            sequences->text[output_pos++] = input[i++];
        }
    }

    sequences->text[output_pos] = 0;
    return true;
}

/**
 * @brief Write a color as MUSHcode, `%xr`
 *
 * @param state Color
 * @param plain The text before has no color
 * @param buff  Buffer of the result
 * @param bp    Where to write next in it
 */
static void append_mush_from_state(const ColorState *state, bool plain, char *buff, char **bp)
{
    /* Go back to normal first, unless the text before has no color: "%xrred%xn", as in TinyMUSH 3 */
    ColorState color = *state;
    color.reset = plain ? ColorStatusNone : ColorStatusReset;

    char *mush = color_state_to_mush_code(&color);
    XSAFELBSTR(mush, buff, bp);
    XFREE(mush);
}

/**
 * @brief Read a sequence, and change a color with it, even if a part of it is not valid
 *
 * @param ptr   Text. It goes after the sequence
 * @param state Color
 * @return false if there is no valid sequence here
 */
static bool parse_and_apply_ansi_sequence(const char **ptr, ColorState *state)
{
    if (!ptr || !*ptr || **ptr != C_ANSI_ESC)
        return false;

    const char *p = *ptr;

    /* Expect ESC [ ... m */
    if (*p != C_ANSI_ESC || *(p + 1) != '[')
        return false;

    p += 2; /* Skip ESC [ */
    const char *code_start = p;
    while (*p && *p != 'm')
    {
        p++;
    }

    if (*p != 'm')
    {
        return false; /* Unterminated sequence, do not advance */
    }

    size_t code_len = (size_t)(p - code_start);
    char *code = XMALLOC(code_len + 1, "ansi_code");
    XMEMCPY(code, code_start, code_len);
    code[code_len] = '\0';

    ansi_parse_ansi_code(state, code);

    XFREE(code);
    p++;          /* Skip trailing 'm' */
    *ptr = p;     /* Advance caller pointer */
    return true;
}

/**
 * @brief Read a sequence, and change a color with it only if it is valid
 *
 * @param ptr   Text. It goes after the sequence
 * @param state Color
 * @return false if there is no valid sequence here: nothing changes
 */
bool ansi_apply_sequence(const char **ptr, ColorState *state)
{
    if (!ptr || !*ptr || !state)
    {
        return false;
    }

    ColorState next = *state;
    const char *cursor = *ptr;

    if (!parse_and_apply_ansi_sequence(&cursor, &next))
    {
        return false;
    }

    *state = next;
    *ptr = cursor;
    return true;
}

/**
 * @brief Convert ANSI escape sequences to mushcode or strip ANSI codes using the new ANSI API.
 *
 * This mirrors translate_string() but relies solely on ansi_terminal.c helpers.
 *
 * @param str Input string (not modified)
 * @param type When 1 converts to mushcode, when 0 strips ANSI
 * @return Newly allocated string; caller frees with XFREE()
 */
char *translate_string_ansi(const char *str, int type)
{
    char *buff, *bp;
    size_t size;

    bp = buff = XTEXT(LBUF_SIZE, "buff");

    if (!str)
    {
        *bp = '\0';
        return buff;
    }

    if (type)
    {
        ColorState current = {0};
        const char *p = str;

        while (*p)
        {
            if (*p == C_ANSI_ESC && *(p + 1) == '[')
            {
                const char *cursor = p;
                ColorState next = current;

                if (parse_and_apply_ansi_sequence(&cursor, &next))
                {
                    next.link = 0;

                    if (!colorstate_equal(&next, &current))
                    {
                        append_mush_from_state(&next, colorstate_equal(&current, &(ColorState){0}), buff, &bp);
                        current = next;
                    }

                    p = cursor;
                    continue;
                }
            }

            switch (*p)
            {
            case ' ':
                if (*(p + 1) == ' ')
                {
                    XSAFESTRNCAT(buff, &bp, "%b", 2, LBUF_SIZE);
                }
                else
                {
                    XSAFELBCHR(' ', buff, &bp);
                }
                break;

            case '\\':
            case '%':
            case '[':
            case ']':
            case '{':
            case '}':
            case '(':
            case ')':
                XSAFELBCHR('%', buff, &bp);
                XSAFELBCHR(*p, buff, &bp);
                break;

            case '\r':
                break;

            case '\n':
                XSAFESTRNCAT(buff, &bp, "%r", 2, LBUF_SIZE);
                break;

            case '\t':
                XSAFESTRNCAT(buff, &bp, "%t", 2, LBUF_SIZE);
                break;

            default:
                size = utf8_size(p);
                XSAFESTRNCAT(buff, &bp, p, size, LBUF_SIZE);
                p += size;
                continue;
            }

            p++;
        }
    }
    else
    {
        const char *p = str;

        while (*p)
        {
            if (*p == C_ANSI_ESC && *(p + 1) == '[')
            {
                /* Skip ANSI sequence */
                const char *cursor = p;
                ColorState discard = {0};
                if (parse_and_apply_ansi_sequence(&cursor, &discard))
                {
                    p = cursor;
                    continue;
                }
            }

            switch (*p)
            {
            case '\r':
                break;

            case '\n':
            case '\t':
                XSAFELBCHR(' ', buff, &bp);
                break;

            default:
                size = utf8_size(p);
                XSAFESTRNCAT(buff, &bp, p, size, LBUF_SIZE);
                p += size;
                continue;
            }

            p++;
        }
    }

    *bp = '\0';
    return buff;
}

/** The text after the sequence of colors that starts here, or NULL if there is none. */
static const char *sequence_end(const char *p)
{
    if (*p != C_ANSI_ESC || *(p + 1) != C_ANSI_CSI)
    {
        return NULL;
    }

    const char *end = strchr(p + 2, 'm');

    return end ? end + 1 : NULL;
}

/**
 * @brief Remove ANSI escape codes using the ansi_terminal.c parser utilities.
 *
 * Caller frees the returned buffer with XFREE().
 */
char *ansi_strip_ansi(const char *str)
{
    if (!str || !*str)
    {
        char *empty = XMALLOC(1, "ansi_strip_ansi");
        *empty = '\0';
        return empty;
    }

    size_t len = strlen(str);
    char *buf = XMALLOC(len + 1, "ansi_strip_ansi");
    char *bp = buf;
    const char *p = str;

    while (*p)
    {
        const char *end = sequence_end(p);

        if (end)
        {
            p = end;
            continue;
        }

        *bp++ = *p++;
    }

    *bp = '\0';
    return buf;
}

/**
 * @brief Count visible characters ignoring ANSI escape sequences using ansi_terminal.c parser utilities.
 */
int ansi_strip_ansi_len(const char *str)
{
    if (!str || !*str)
    {
        return 0;
    }

    if (!utf8_is_ascii(str))
    {
        char *text = ansi_strip_ansi(str);
        int count = (int)utf8_count(text);

        XFREE(text);
        return count;
    }

    int len = 0;
    const char *p = str;

    while (*p)
    {
        const char *end = sequence_end(p);

        if (end)
        {
            p = end;
            continue;
        }

        ++len;
        ++p;
    }

    return len;
}

/** @brief Number of columns of a text, without its colors */
int ansi_strip_ansi_columns(const char *str)
{
    if (!str || utf8_is_ascii(str))
    {
        return ansi_strip_ansi_len(str);
    }

    char *text = ansi_strip_ansi(str);
    int columns = utf8_columns(text);

    XFREE(text);
    return columns;
}

/**
 * @brief Map ANSI state for every character using modern ColorState format.
 * 
 * Supports ANSI basic, xterm 256-color, and truecolor.
 * 
 * Caller must free `*states` with XFREE(states, "ansi_map_states_colorstate_states")
 * and `*stripped` with XFREE(stripped, "ansi_map_states_colorstate_stripped").
 *
 * @param s Input string (may contain ANSI/xterm/truecolor escape sequences)
 * @param states Out: allocated array of ColorState for each character
 * @param stripped Out: stripped string without ANSI codes
 * @return int Number of characters mapped
 */
int ansi_map_states_colorstate(const char *s, ColorState **states, char **stripped)
{
    ColorState *color_states;
    char *text;
    const char *p;
    ColorState current_state = {0};
    int n = 0;
    const int strip_cap = LBUF_SIZE - 1;

    // One state for each character, and one for the end
    color_states = (ColorState *)XCALLOC((s ? strnlen(s, strip_cap) : 0) + 1, sizeof(ColorState), "ansi_map_states_colorstate_states");
    text = XTEXT(LBUF_SIZE, "ansi_map_states_colorstate_stripped");
    
    if (!s || !*s)
    {
        color_states[0] = current_state;
        text[0] = '\0';
        *states = color_states;
        *stripped = text;
        return 0;
    }

    p = s;
    while (*p && n < strip_cap)
    {
        // Parse ANSI sequence and update current_state
        if (*p != C_ANSI_ESC || !parse_and_apply_ansi_sequence(&p, &current_state))
        {
            // Record color state for this character, or for an ESC that starts no valid sequence
            color_states[n] = current_state;
            text[n++] = *p++;
        }
    }

    // Skip any trailing ANSI sequences
    while (*p)
    {
        if (*p != C_ANSI_ESC || !parse_and_apply_ansi_sequence(&p, &current_state))
        {
            ++p;
        }
    }

    color_states[n] = current_state;  // Final state for transition at end
    text[n] = '\0';
    *states = color_states;
    *stripped = text;
    return n;
}

/**
 * @brief Parse ANSI escape sequence and return ColorState.
 * 
 * @param ansi_ptr Pointer to string pointer, will be advanced past the parsed sequence
 * @return ColorState Parsed color state
 *
 * @attention If there is no valid sequence, the pointer is left unchanged. Callers that
 *            loop over a string must check for this and advance by themselves.
 */
ColorState ansi_parse_sequence(const char **ansi_ptr)
{
    ColorState state = {0};
    
    if (!ansi_ptr || !*ansi_ptr || **ansi_ptr != C_ANSI_ESC)
        return state;
    
    const char *start = *ansi_ptr;
    (*ansi_ptr)++; // skip ESC
    
    if (**ansi_ptr == '[')
    {
        (*ansi_ptr)++; // skip [
        
        // Find the end of the sequence (ends with 'm')
        const char *code_start = *ansi_ptr;
        while (**ansi_ptr && **ansi_ptr != 'm')
            (*ansi_ptr)++;
        
        if (**ansi_ptr == 'm')
        {
            // Extract the code between [ and m
            size_t code_len = *ansi_ptr - code_start;
            char *code = XMALLOC(code_len + 1, "code");
            memcpy(code, code_start, code_len);
            code[code_len] = 0;
            
            // Parse the ANSI code using the existing function
            ansi_parse_ansi_code(&state, code);
            
            XFREE(code);
            (*ansi_ptr)++; // skip 'm'
        }
        else
        {
            // Invalid sequence, reset pointer
            *ansi_ptr = start;
        }
    }
    else
    {
        // Not a valid sequence, reset pointer
        *ansi_ptr = start;
    }
    
    return state;
}

/**
 * @brief Go after a sequence
 *
 * @param s Text, at the start of a sequence
 */
void skip_esccode(char **s)
{
    char *p = *s + 1;

    if (!*p)
    {
        *s = p;
        return;
    }

    if (*p == C_ANSI_CSI)
    {
        while (*++p && (*p & 0xf0) == 0x30)
            ;
    }

    while (*p && (*p & 0xf0) == 0x20)
    {
        ++p;
    }

    if (*p)
    {
        ++p;
    }

    *s = p;
}

/** @brief Find the next code of clickable() in a text, or NULL. Faster than strstr() in a text full of colors */
char *next_link_code(const char *text)
{
    for (const char *p = strchr(text, '='); p; p = strchr(p + 1, '='))
    {
        if (p - text >= 2 && p[-1] == C_ANSI_CSI && p[-2] == C_ANSI_ESC)
        {
            return (char *)p - 2;
        }
    }

    return NULL;
}

/** @brief Remove from a text the codes of clickable(), also the one that is cut at its end */
void remove_link_codes(char *text)
{
    char *from = next_link_code(text), *to = from;

    while (from && *from)
    {
        if (!strncmp(from, LINK_CODE_START, strlen(LINK_CODE_START)))
        {
            char *end = from + strlen(LINK_CODE_START);

            end += strspn(end, "0123456789");

            if (*end == 'm' || !*end)
            {
                from = *end ? end + 1 : end;
                continue;
            }
        }

        *to++ = *from++;
    }

    if (to)
    {
        *to = '\0';
    }
}

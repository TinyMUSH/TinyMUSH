/**
 * @file ansi_parse.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Colors written by the players: names, numbers and letters, %x substitutions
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
#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <strings.h>

static bool parse_color_value(const char *token, uint8_t *value)
{
    if (!token || !value)
        return false;
    errno = 0;
    long v = strtol(token[0] == '#' ? token + 1 : token, NULL, token[0] == '#' ? 16 : 10);
    if (errno == ERANGE || errno == EINVAL || v < 0 || v > 255)
        return false;
    *value = (uint8_t)v;
    return true;
}

/**
 * @brief Parses a hexadecimal or decimal string to set an RGB color.
 *
 * Supports formats like `#RRGGBB`, `RRGGBB`, `RRRGGGBBB`, etc., and sets the foreground
 * or background color accordingly.
 *
 * @param color Pointer to the color state to modify.
 * @param text The string to parse (modified in place).
 * @param is_background true to set background, false for foreground.
 * @return true if parsing succeeded, false otherwise.
 */
bool ansi_get_color_from_text(ColorState *color, char *text, bool is_background)
{
    if (!color || !text || *text == '\0')
        return false;

    bool success = false;
    char *lower_text = XSTRDUP(text, "lower_text");
    if (!lower_text)
        return false;

    // Convert to lowercase
    for (size_t i = 0; lower_text[i]; ++i)
    {
        lower_text[i] = tolower(lower_text[i]);
    }

    char *token[3] = {NULL}, *str = lower_text, *saveptr = NULL;
    size_t count = 0;
    ColorRGB rgb = {0, 0, 0};

    for (count = 0; count < 3; count++)
    {
        token[count] = strtok_r(str, " ", &saveptr);
        if (token[count] == NULL)
            break;
        str = NULL;
    }

    switch (count)
    {
    case 1:
        // Xterm index or truecolor value
        if (token[0][0] == '#')
        {
            // Try to parse as #RRGGBB
            if (sscanf(token[0] + 1, "%2hhx%2hhx%2hhx", &rgb.r, &rgb.g, &rgb.b) == 3)
            {
                ansi_get_color_from_rgb(color, rgb, is_background);
                success = true;
            }
            else
            {
                // Try as short hex #RGB or #R, treat as xterm index
                errno = 0;
                long idx = strtol(token[0] + 1, NULL, 16);
                if (errno != ERANGE && errno != EINVAL && idx >= 0 && idx <= 255)
                {
                    ansi_get_color_from_index(color, (int)idx, is_background);
                    success = true;
                }
            }
        }
        else
        {
            // Decimal or xterm index
            uint8_t val;
            if (parse_color_value(token[0], &val))
            {
                ansi_get_color_from_index(color, (int)val, is_background);
                success = true;
            }
        }
        break;
    case 2:
    case 3:
        // Truecolor value
        success = true; // Assume success until failure
        for (size_t i = 0; i < count; i++)
        {
            uint8_t val;
            if (!parse_color_value(token[i], &val))
            {
                success = false;
                break;
            }
            switch (i)
            {
            case 0:
                rgb.r = val;
                break;
            case 1:
                rgb.g = val;
                break;
            case 2:
                rgb.b = val;
                break;
            }
        }
        if (success)
        {
            ansi_get_color_from_rgb(color, rgb, is_background);
        }
        break;
    }

    XFREE(lower_text);
    return success;
}

/**
 * @brief Detects the type of color string (name, hex, MUSHcode, etc.).
 *
 * Analyzes the input string to determine if it represents a color name,
 * hexadecimal value, MUSHcode sequence, or invalid input.
 *
 * @param str The color string to analyze.
 * @param len The length of the string.
 * @return The detected ColorParseType.
 */
static ColorParseType detect_color_type(const char *str, size_t len)
{
    if (len == 0)
        return ColorParseTypeInvalid;
    const char *s = str;
    if (*s == '<' || *s == '+')
    {
        s++;
        if (*s == '<')
            s++; // +<VALUE>
    }
    // Now s points to the inner content
    size_t inner_len = len - (s - str);
    if (inner_len == 0)
        return ColorParseTypeInvalid;
    if (strncasecmp(s, "xterm", 5) == 0 || strncasecmp(s, "color", 5) == 0)
        return ColorParseTypeHex;
    if (isdigit(s[0]) || (s[0] == '#' && inner_len > 1 && isxdigit(s[1])))
        return ColorParseTypeHex;
    // Check for MUSHcode: only allowed chars
    // First, extract inner content
    const char *inner_start = s;
    if (*inner_start == '<' || *inner_start == '+')
    {
        inner_start++;
        if (*inner_start == '<')
            inner_start++;
    }
    const char *inner_end = inner_start + strlen(inner_start) - 1;
    while (inner_end > inner_start && *inner_end == '>')
        inner_end--;
    size_t inner_len2 = inner_end - inner_start + 1;
    char *inner_buf = XMALLOC(inner_len2 + 1, "inner buf for detect");
    if (!inner_buf)
        return ColorParseTypeInvalid;
    XMEMCPY(inner_buf, inner_start, inner_len2);
    inner_buf[inner_len2] = '\0';

    // Check if inner_buf is a color name
    bool is_color_name = false;
    for (size_t i = 0; colorDefinitions[i].name != NULL; i++)
    {
        if (strcasecmp(colorDefinitions[i].name, inner_buf) == 0)
        {
            is_color_name = true;
            break;
        }
    }
    XFREE(inner_buf);
    if (is_color_name)
        return ColorParseTypeName;

    // Check for MUSH
    bool is_mush = true;
    for (size_t i = 0; i < inner_len; i++)
    {
        char c = tolower(s[i]);
        if (strchr("fFhHuUiInNdDxXrRgGyYbBmMcCwW", c) == NULL)
        {
            is_mush = false;
            break;
        }
    }
    if (is_mush) {
        return ColorParseTypeMush;
    }

    return ColorParseTypeInvalid;
}

/**
 * @brief Trims whitespace from the beginning and end of a string using pointers.
 *
 * @param start Pointer to the start of the string (modified).
 * @param end Pointer to the end of the string (modified).
 */
static void trim_string(const char **start, const char **end)
{
    while (**start && isspace(**start))
        (*start)++;
    *end = *start + strlen(*start) - 1;
    while (*end > *start && isspace(**end))
        (*end)--;
}

/**
 * @brief Extracts the inner content of a string by removing < > or + wrappers.
 *
 * Allocates a new string for the inner content.
 *
 * @param start The source string.
 * @param out_len Pointer to the length of the extracted content.
 * @return The allocated extracted string, or NULL on error.
 */
static char *extract_inner_content(const char *start, size_t *out_len)
{
    const char *inner_start = start;
    if (*inner_start == '<' || *inner_start == '+')
    {
        inner_start++;
        if (*inner_start == '<')
            inner_start++;
    }

    const char *inner_end = inner_start + strlen(inner_start) - 1;
    while (inner_end > inner_start && *inner_end == '>')
        inner_end--;

    *out_len = inner_end - inner_start + 1;
    char *buf = XMALLOC(*out_len + 1, "buffer for inner content");
    if (!buf)
        return NULL;

    XMEMCPY(buf, inner_start, *out_len);
    buf[*out_len] = '\0';
    return buf;
}

/**
 * @brief Parses a complex color string and sets the corresponding color.
 *
 * Supports color names, hex values, and MUSH code.
 * Handles wrappers like &lt;color&gt; or +color.
 * If '/' is present, the part before is foreground, after is background.
 *
 * @param color Pointer to the color state to modify.
 * @param color_str The string to parse.
 * @param is_background true to set background, false for foreground (ignored if '/' present).
 * @return true if parsing succeeded, false otherwise.
 */
bool ansi_parse_color_from_string(ColorState *color, const char *color_str, bool is_background)
{
    if (!color_str)
        return false;

    // Check for '/' separator
    const char *slash_pos = strstr(color_str, "/");
    if (slash_pos)
    {
        // Split into foreground and background parts
        size_t fg_len = slash_pos - color_str;
        size_t bg_len = strlen(slash_pos + 1);

        bool fg_success = true;
        if (fg_len > 0)
        {
            char *fg_str = XMALLOC(fg_len + 1, "foreground string");
            if (!fg_str)
                return false;
            XMEMCPY(fg_str, color_str, fg_len);
            fg_str[fg_len] = '\0';
            fg_success = ansi_parse_color_from_string(color, fg_str, false);
            XFREE(fg_str);
        }

        bool bg_success = true;
        if (bg_len > 0)
        {
            char *bg_str = XMALLOC(bg_len + 1, "background string");
            if (!bg_str)
                return false;
            XMEMCPY(bg_str, slash_pos + 1, bg_len + 1);
            bg_success = ansi_parse_color_from_string(color, bg_str, true);
            XFREE(bg_str);
        }

        // If both parts are empty, it's invalid
        if (fg_len == 0 && bg_len == 0)
            return false;

        return fg_success && bg_success;
    }

    // Original parsing logic if no '/'
    const char *start = color_str;
    const char *end;
    trim_string(&start, &end);
    size_t trimmed_len = end - start + 1;

    bool highlight = false;
    if (*start == '+')
    {
        highlight = true;
        start++;
    }
    if (*start == '<')
    {
        start++;
    }
    trimmed_len = end - start + 1;

    ColorParseType type = detect_color_type(start, trimmed_len);

    if (type == ColorParseTypeName)
    {
        size_t name_len;
        char *name_buf = extract_inner_content(start, &name_len);
        if (!name_buf)
            return false;

        ansi_get_color_from_name(color, name_buf, is_background);
        XFREE(name_buf);
    }
    else if (type == ColorParseTypeHex)
    {
        size_t hex_len;
        char *hex_buf = extract_inner_content(start, &hex_len);
        if (!hex_buf)
            return false;

        // Remove "xterm" or "color" prefix if present
        if ((strncasecmp(hex_buf, "xterm", 5) == 0) || (strncasecmp(hex_buf, "color", 5) == 0))
        {
            memmove(hex_buf, hex_buf + 5, hex_len - 5 + 1);
            hex_len -= 5;
        }

        ansi_get_color_from_text(color, hex_buf, is_background);
        XFREE(hex_buf);
    }
    else if (type == ColorParseTypeMush)
    {
        // Parsing MUSHcode with table
        for (size_t i = 0; i < trimmed_len; i++)
        {
            char c = tolower(start[i]);
            bool is_upper = isupper(start[i]);
            switch (c)
            {
            case 'n':
                color->reset = ColorStatusReset;
                break;
            case 'd':
                if (is_upper)
                    reset_color_data(&color->background);
                else
                    reset_color_data(&color->foreground);
                break;
            case 'f':
                color->flash = is_upper ? ColorStatusReset : ColorStatusSet;
                break;
            case 'h':
                color->highlight = is_upper ? ColorStatusReset : ColorStatusSet;
                break;
            case 'u':
                color->underline = is_upper ? ColorStatusReset : ColorStatusSet;
                break;
            case 'i':
                color->inverse = is_upper ? ColorStatusReset : ColorStatusSet;
                break;
            default:
                for (size_t k = 0; colorDefinitions[k].name != NULL; k++)
                {
                    if (colorDefinitions[k].mush_code == c)
                    {
                        ansi_get_color_from_index(color, colorDefinitions[k].xterm_index, is_upper);
                        break;
                    }
                }
                break;
            }
        }
    }

    if (highlight && !is_background)
        color->highlight = ColorStatusSet;

    return true;
}

/**
 * @brief Parses embedded ANSI sequences in a string marked with '%x&lt;code&gt;'.
 *
 * Scans the input string for patterns like '%xred' or '%xred/blue', parses the code
 * using ansi_parse_color_from_string, and builds an array of ColorSequence with positions
 * and decoded ColorState.
 *
 * @param input The input string to parse.
 * @param sequences Pointer to the ColorSequence structure to populate (allocated by the function).
 * @return true on success, false on error (memory allocation failure).
 *
 * @note The caller is responsible for freeing the allocated sequences array.
 */
bool ansi_parse_embedded_sequences(const char *input, ColorSequence *sequences)
{
    if (!input || !sequences)
        return false;

    sequences->data = NULL;
    sequences->text = NULL;
    sequences->count = 0;

    bool current_highlight = false;

    size_t capacity = 0;
    size_t len = strlen(input);
    size_t text_capacity = len + 1;
    char *text_buffer = XMALLOC(text_capacity, "text_buffer");
    if (!text_buffer)
        return false;
    size_t text_pos = 0;

    for (size_t i = 0; i < len;)
    {
        if (input[i] == '%' && i + 1 < len && input[i + 1] == 'x')
        {
            size_t pos = text_pos; // position in plain text
            i += 2;                // skip %x
            size_t code_start = i;
            size_t code_len = 0;
            // If code is bracketed (<...> or +<...>), limit to the first closing '>' if present
            if (code_start < len && (input[code_start] == '<' || input[code_start] == '+'))
            {
                size_t j = code_start;
                // find end of first bracketed part
                while (j < len && input[j] != '>')
                    j++;
                if (j < len && input[j] == '>')
                    j++; // include '>'

                // If there's a '/' directly after, include second part (bracketed or not)
                if (j < len && input[j] == '/')
                {
                    size_t k = j + 1;
                    if (k < len && (input[k] == '<' || input[k] == '+'))
                    {
                        // second is bracketed: find its closing '>'
                        size_t m = k;
                        while (m < len && input[m] != '>')
                            m++;
                        if (m < len && input[m] == '>')
                            j = m + 1; // include second closing
                        else
                            j = k; // malformed, end at start of second
                    }
                    else
                    {
                        // second unbracketed: read until space
                        size_t m = k;
                        while (m < len && input[m] != ' ')
                            m++;
                        j = m;
                    }
                }

                code_len = j - code_start;
                // advance i to j (after the combined parts)
                i = j;
            }
            else
            {
                // Non-bracketed code: read until space or end
                size_t j = code_start;
                while (j < len && input[j] != ' ')
                    j++;
                code_len = j - code_start;
                i = j;
            }
            if (code_len > 0)
            {
                char *full = XMALLOC(code_len + 1, "code buffer");
                if (!full)
                    return false;
                XMEMCPY(full, input + code_start, code_len);
                full[code_len] = '\0';

                ColorState color = {0};
                bool found = false;

                // Decide search direction: if code contains special delimiters ('/','#','<','+') or digits,
                // prefer longest-first to capture combined forms like 'blue/green' or '#rrggbb'.
                bool contains_special = false;
                for (size_t si = 0; si < code_len; si++)
                {
                    char ch = full[si];
                    if (ch == '/' || ch == '#' || ch == '<' || ch == '+' || isdigit((unsigned char)ch))
                    {
                        contains_special = true;
                        break;
                    }
                }

                if (contains_special)
                {
                    // Try longest-first then shorten to find a valid color code prefix.
                    for (ssize_t L = (ssize_t)code_len; L >= 1; L--)
                    {
                        char *part = XMALLOC(L + 1, "code part");
                        if (!part)
                        {
                            XFREE(full);
                            return false;
                        }
                        XMEMCPY(part, full, L);
                        part[L] = '\0';

                        // Attempt parse on this prefix
                        if (ansi_parse_color_from_string(&color, part, false))
                        {
                            // Ensure the parsed color actually sets something (not a noop)
                            bool has_effect = false;
                            if (color.foreground.is_set == ColorStatusSet || color.background.is_set == ColorStatusSet)
                                has_effect = true;
                            if (color.reset == ColorStatusReset || color.highlight != ColorStatusNone || color.underline != ColorStatusNone || color.flash != ColorStatusNone || color.inverse != ColorStatusNone)
                                has_effect = true;
                            if (!has_effect)
                            {
                                XFREE(part);
                                continue; // try shorter prefix
                            }
                            // Update current highlight state
                            if (color.highlight == ColorStatusSet) {
                                current_highlight = true;
                            } else if (color.highlight == ColorStatusReset) {
                                current_highlight = false;
                            }
                            if (color.reset == ColorStatusReset) {
                                current_highlight = false;
                            }
                            // Apply current highlight to color changes
                            if ((color.foreground.is_set == ColorStatusSet || color.background.is_set == ColorStatusSet) && color.highlight == ColorStatusNone) {
                                color.highlight = current_highlight ? ColorStatusSet : ColorStatusNone;
                            }
                            // Resize array if needed
                            if (sequences->count >= capacity)
                            {
                                capacity = capacity ? capacity * 2 : 4;
                                sequences->data = XREALLOC(sequences->data, capacity * sizeof(ColorSequenceData), "sequences array");
                                if (!sequences->data)
                                {
                                    XFREE(part);
                                    XFREE(full);
                                    return -1;
                                }
                            }
                            sequences->data[sequences->count].position = pos;
                            sequences->data[sequences->count].length = 2 + (size_t)L; // %x + accepted prefix length
                            sequences->data[sequences->count].color = color;
                            sequences->count++;

                            // advance main index to just after the accepted prefix
                            i = code_start + (size_t)L;
                            found = true;
                            XFREE(part);
                            break;
                        }
                        XFREE(part);
                    }
                }
                else
                {
                    // Prefer shortest-first for plain letter sequences so %xn in 'nlain' matches 'n' not 'nlain'.
                    for (size_t L = 1; L <= code_len; L++)
                    {
                        char *part = XMALLOC(L + 1, "code part");
                        if (!part)
                        {
                            XFREE(full);
                            return false;
                        }
                        XMEMCPY(part, full, L);
                        part[L] = '\0';

                        if (ansi_parse_color_from_string(&color, part, false))
                        {
                            // Ensure the parsed color actually sets something (not a noop)
                            bool has_effect = false;
                            if (color.foreground.is_set == ColorStatusSet || color.background.is_set == ColorStatusSet)
                                has_effect = true;
                            if (color.reset == ColorStatusReset || color.highlight != ColorStatusNone || color.underline != ColorStatusNone || color.flash != ColorStatusNone || color.inverse != ColorStatusNone)
                                has_effect = true;
                            if (!has_effect)
                            {
                                XFREE(part);
                                continue; // try next
                            }
                            // Update current highlight state
                            if (color.highlight == ColorStatusSet) {
                                current_highlight = true;
                            } else if (color.highlight == ColorStatusReset) {
                                current_highlight = false;
                            }
                            if (color.reset == ColorStatusReset) {
                                current_highlight = false;
                            }
                            // Apply current highlight to color changes
                            if ((color.foreground.is_set == ColorStatusSet || color.background.is_set == ColorStatusSet) && color.highlight == ColorStatusNone) {
                                color.highlight = current_highlight ? ColorStatusSet : ColorStatusNone;
                            }

                            // Resize array if needed
                            if (sequences->count >= capacity)
                            {
                                capacity = capacity ? capacity * 2 : 4;
                                sequences->data = XREALLOC(sequences->data, capacity * sizeof(ColorSequenceData), "sequences array");
                                if (!sequences->data)
                                {
                                    XFREE(part);
                                    XFREE(full);
                                    return false;
                                }
                            }
                            sequences->data[sequences->count].position = pos;
                            sequences->data[sequences->count].length = 2 + (size_t)L; // %x + accepted prefix length
                            sequences->data[sequences->count].color = color;
                            sequences->count++;

                            // advance main index to just after the accepted prefix
                            i = code_start + (size_t)L;
                            found = true;
                            XFREE(part);
                            break;
                        }
                        XFREE(part);
                    }
                }

                XFREE(full);
                // if nothing matched, add sequence for invalid %x and skip
                if (!found)
                {
                    if (sequences->count >= capacity)
                    {
                        capacity = capacity ? capacity * 2 : 4;
                        sequences->data = XREALLOC(sequences->data, capacity * sizeof(ColorSequenceData), "sequences array");
                        if (!sequences->data)
                        {
                            return false;
                        }
                    }
                    sequences->data[sequences->count].position = pos;
                    sequences->data[sequences->count].length = 2 + code_len;
                    sequences->data[sequences->count].color = (ColorState){0};
                    sequences->data[sequences->count].color.reset = ColorStatusSet;
                    sequences->count++;
                }
                if (!found)
                    i = code_start + code_len;
            }
        }
        else
        {
            // copy character to text_buffer
            if (text_pos + 1 >= text_capacity)
            {
                text_capacity *= 2;
                text_buffer = XREALLOC(text_buffer, text_capacity, "text buffer");
                if (!text_buffer)
                    return false;
            }
            text_buffer[text_pos++] = input[i++];
        }
    }

    text_buffer[text_pos] = 0;
    sequences->text = text_buffer;
    return true;
}

/**
 * @brief Parses a single %x color code from the current position.
 *
 * This function is designed for incremental parsing in eval_expression_string().
 * It parses one color code starting at *input_ptr and advances the pointer past
 * the consumed characters.
 *
 * Supported formats:
 * - Bracketed: %x&lt;color&gt;, %x&lt;color/bgcolor&gt;, %x+&lt;color&gt;
 * - Non-bracketed: %xr, %xh, %xn, etc.
 * - Combined: %x&lt;red&gt;/&lt;blue&gt;
 *
 * @param input_ptr Pointer to pointer to current position (after "%x"). Updated on success.
 * @param color_out Output ColorState structure. Must be initialized by caller.
 * @param current_highlight Pointer to persistent highlight state tracker.
 * @return Number of characters consumed (>0) on success, 0 if invalid or no code found.
 *
 * @note The caller must initialize color_out before calling (typically zero it).
 * @note The input_ptr is only advanced on successful parsing.
 */
int ansi_parse_single_x_code(char **input_ptr, ColorState *color_out, bool *current_highlight)
{
    if (!input_ptr || !*input_ptr || !color_out)
        return 0;

    char *start = *input_ptr;
    char *pos = start;
    size_t code_len = 0;

    // Detect if bracketed (<...> or +<...>) or plain letter code
    bool is_bracketed = (*pos == '<' || *pos == '+');

    if (is_bracketed)
    {
        // Bracketed format: read until closing '>' or end
        char *bracket_start = pos;
        size_t bracket_depth = 0;

        // Find the end of the first bracketed part
        while (*pos)
        {
            if (*pos == '<')
                bracket_depth++;
            else if (*pos == '>')
            {
                if (bracket_depth > 0)
                    bracket_depth--;
                if (bracket_depth == 0)
                {
                    pos++; // include closing '>'
                    break;
                }
            }
            pos++;
        }

        // Check for '/' separator for background color
        if (*pos == '/')
        {
            pos++; // skip '/'
            // Read second part (may be bracketed or not)
            if (*pos == '<' || *pos == '+')
            {
                // Second part is bracketed
                bracket_depth = 0;
                while (*pos)
                {
                    if (*pos == '<')
                        bracket_depth++;
                    else if (*pos == '>')
                    {
                        if (bracket_depth > 0)
                            bracket_depth--;
                        if (bracket_depth == 0)
                        {
                            pos++; // include closing '>'
                            break;
                        }
                    }
                    pos++;
                }
            }
            else
            {
                // Second part is non-bracketed: read until space or special char
                while (*pos && !isspace(*pos) && *pos != '%' && *pos != '<' && *pos != '>')
                    pos++;
            }
        }

        code_len = pos - start;
    }
    else
    {
        // Non-bracketed: For simple letter codes like 'r', 'g', 'h', etc.
        // Read exactly ONE character
        // MUSHcode standard: %xr, %xg, %xb, %xh, %xn are all single-char codes
        if (*pos)
        {
            pos++;
        }
        code_len = pos - start;
    }

    if (code_len == 0)
        return 0;

    // Extract the code string
    char *code_buf = XMALLOC(code_len + 1, "single_x_code");
    if (!code_buf)
        return 0;
    XMEMCPY(code_buf, start, code_len);
    code_buf[code_len] = '\0';

    // Attempt to parse the color code
    ColorState temp_color = {0};
    bool parse_success = ansi_parse_color_from_string(&temp_color, code_buf, false);

    if (parse_success)
    {
        // Check if the parsed color actually does something
        bool has_effect = false;
        if (temp_color.foreground.is_set == ColorStatusSet || temp_color.background.is_set == ColorStatusSet)
            has_effect = true;
        if (temp_color.reset == ColorStatusReset || temp_color.highlight != ColorStatusNone ||
            temp_color.underline != ColorStatusNone || temp_color.flash != ColorStatusNone ||
            temp_color.inverse != ColorStatusNone)
            has_effect = true;

        if (has_effect)
        {
            // Update persistent highlight state if provided
            if (current_highlight)
            {
                if (temp_color.highlight == ColorStatusSet)
                    *current_highlight = true;
                else if (temp_color.highlight == ColorStatusReset)
                    *current_highlight = false;
                if (temp_color.reset == ColorStatusReset)
                    *current_highlight = false;

                // Apply persistent highlight to color changes
                if ((temp_color.foreground.is_set == ColorStatusSet || temp_color.background.is_set == ColorStatusSet) &&
                    temp_color.highlight == ColorStatusNone && *current_highlight)
                {
                    temp_color.highlight = ColorStatusSet;
                }
            }

            *color_out = temp_color;
            *input_ptr = pos; // Advance pointer
            XFREE(code_buf);
            return (int)code_len;
        }
    }

    // Parsing failed or had no effect
    XFREE(code_buf);
    return 0;
}

/**
 * @brief Parses a %x color code and generates the corresponding ANSI escape sequence.
 *
 * Parses a color code starting from %x, advances the pointer, and generates the ANSI sequence
 * based on the specified color type (ANSI, XTerm, TrueColor).
 *
 * @param ptr Pointer to the string pointer (advanced after parsing).
 * @param type The color type to generate the sequence for.
 * @return A newly allocated string with the ANSI escape sequence, or NULL on error.
 */
char *ansi_parse_x_to_sequence(char **ptr, ColorType type)
{
    if (!ptr || !*ptr)
        return NULL;

    // No need to check for %x prefix since caller already did that
    // *ptr should point to the character after %x
    ColorState color = {0};
    bool parsed = false;

    // Check for bracketed color <...>
    if (**ptr == '<' || **ptr == '+')
    {
        char *start = *ptr;
        (*ptr)++; // Skip < or +
        if (**ptr == '<') {
            (*ptr)++; // Skip second <
        }

        // Find the end >
        while (**ptr && **ptr != '>')
            (*ptr)++;
        if (**ptr == '>')
        {
            size_t len = *ptr - start + 1; // Include the closing >
            char *code = XMALLOC(len + 1, "code");
            if (code) {
                XMEMCPY(code, start, len);
                code[len] = '\0';
                parsed = ansi_parse_color_from_string(&color, code, false);
                XFREE(code);
            }
            (*ptr)++; // Skip >
        }
        else
        {
            *ptr = start; // Reset on error
        }
    }
    else
    {
        // Single character code
        char code[2] = {**ptr, '\0'};
        if (**ptr) {
            parsed = ansi_parse_color_from_string(&color, code, false);
            (*ptr)++;
        }
    }

    if (parsed)
    {
        char buffer[256];
        size_t offset = 0;
        if (to_ansi_escape_sequence(buffer, sizeof(buffer), &offset, &color, type) == ColorStatusSet)
        {
            char *result = XMALLOC(offset + 1, "sequence");
            if (result) {
                XMEMCPY(result, buffer, offset);
                result[offset] = '\0';
            }
            return result;
        }
    }

    return NULL;
}

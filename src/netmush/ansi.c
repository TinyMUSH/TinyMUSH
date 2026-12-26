/**
 * @file ansi.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief ANSI sequences for the terminal of each player
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2025 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 */

#include "config.h"

#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"
#include "ansi.h"

#include <stdbool.h>
#include <ctype.h>
#include <stddef.h>
#include <string.h>

// ANSI color constants
const int C_ANSI_BLACK = 30;
const int C_ANSI_NUM = 48;

// ANSI constants for escape sequences
const char C_ANSI_CSI = '[';
const char C_ANSI_RESET[] = "0";
const char C_ANSI_BOLD[] = "1";
const char C_ANSI_UNDERLINE[] = "4";
const char C_ANSI_BLINK[] = "5";
const char C_ANSI_REVERSE[] = "7";
const char C_ANSI_NORMAL_INTENSITY[] = "22";
const char C_ANSI_NO_UNDERLINE[] = "24";
const char C_ANSI_NO_BLINK[] = "25";
const char C_ANSI_NO_REVERSE[] = "27";
const char C_ANSI_FOREGROUND_RESET[] = "39";
const char C_ANSI_BACKGROUND_RESET[] = "49";
const char C_ANSI_END[] = "m";
const char C_ANSI_RESET_SEQUENCE[] = "\033[0m";
const char C_ANSI_XTERM_PREFIX_FG[] = "38;5;";
const char C_ANSI_XTERM_PREFIX_BG[] = "48;5;";
const char C_ANSI_TRUECOLOR_PREFIX_FG[] = "38;2;";
const char C_ANSI_TRUECOLOR_PREFIX_BG[] = "48;2;";

const char C_ANSI_NORMAL_SEQ[] = "\033[0m";
const char C_ANSI_BOLD_SEQ[] = "\033[1m";

/**
 * @brief Adds an ANSI attribute code to the buffer if applicable.
 *
 * @param buffer The output buffer.
 * @param buffer_size Buffer size.
 * @param offset Current offset in the buffer.
 * @param attr The attribute to add.
 * @param code The corresponding ANSI code.
 */
static void append_attribute(char *buffer, size_t buffer_size, size_t *offset, ColorStatus attr, const char *code)
{
    if (code)
    {
        if (*offset < buffer_size - (strlen(code) + 2))
        {
            if (attr != ColorStatusNone)
            {
                // Add separator if necessary
                *offset += XSPRINTF(buffer + *offset, "%s%s", (*offset > 2 ? ";" : ""), code);
            }
        }
    }
}

/**
 * @brief Adds an ANSI color code to the buffer according to the type.
 *
 * @param buffer The output buffer.
 * @param buffer_size Buffer size.
 * @param offset Current offset in the buffer.
 * @param color The color state.
 * @param type The color type (ANSI, XTerm, TrueColor).
 * @param is_foreground true for foreground, false for background.
 */
static void append_color(char *buffer, size_t buffer_size, size_t *offset, ColorState *color, ColorType type, bool is_foreground)
{
    ColorInfo color_data = is_foreground ? color->foreground : color->background;
    if (*offset >= buffer_size - 20)
        return; // Margin for truecolor
    if (color_data.is_set == ColorStatusNone)
        return;

    int len = XSPRINTF(buffer + *offset, "%s", (*offset > 2 ? ";" : ""));
    *offset += len;

    if (color_data.is_set == ColorStatusReset)
    {
        // Add reset sequence for foreground or background
        len = XSPRINTF(buffer + *offset, "%s", is_foreground ? C_ANSI_FOREGROUND_RESET : C_ANSI_BACKGROUND_RESET);
        *offset += len;
        return;
    }

    // Handle ColorStatusSet cases
    switch (type)
    {
    case ColorTypeAnsi:
    {
        int ansi_idx = color_data.ansi_index;
        if (color_data.ansi_index >= 0 && color_data.ansi_index < 8 && color->highlight == ColorStatusSet) {
            ansi_idx = color_data.ansi_index + 8;
        }
        int base = is_foreground ? ((ansi_idx & 0x08) ? 90 : 30) : ((ansi_idx & 0x08) ? 100 : 40);
        len = XSPRINTF(buffer + *offset, "%d", (ansi_idx & 0x07) + base);
        if (is_foreground && (ansi_idx & 0x08) && (color->highlight != ColorStatusSet))
        {
            len += XSPRINTF(buffer + *offset + len, ";1"); // Bold for bright colors if highlight not set
        }
        *offset += len;
        break;
    }
    case ColorTypeXTerm:
    {
        int xterm_idx = color_data.xterm_index;
        if (color_data.ansi_index >= 0 && color_data.ansi_index < 8 && color->highlight == ColorStatusSet) {
            xterm_idx = colorDefinitions[color_data.ansi_index + 8].xterm_index;
        }
        len = XSPRINTF(buffer + *offset, "%s%d", is_foreground ? C_ANSI_XTERM_PREFIX_FG : C_ANSI_XTERM_PREFIX_BG, xterm_idx);
        *offset += len;
        break;
    }
    case ColorTypeTrueColor:
    {
        ColorRGB rgb = color_data.truecolor;
        if (color_data.ansi_index >= 0 && color_data.ansi_index < 8 && color->highlight == ColorStatusSet) {
            rgb = colorDefinitions[color_data.ansi_index + 8].truecolor;
        }
        len = XSPRINTF(buffer + *offset, "%s%d;%d;%d", is_foreground ? C_ANSI_TRUECOLOR_PREFIX_FG : C_ANSI_TRUECOLOR_PREFIX_BG, rgb.r, rgb.g, rgb.b);
        *offset += len;
        break;
    }
    default:
        break;
    }
}

/**
 * @brief Generates an ANSI escape sequence from the color state.
 *
 * Builds an escape string for attributes and colors according to the specified type.
 * Resets the state after generation if a reset is requested.
 *
 * @param buffer The buffer to write the sequence to.
 * @param buffer_size The buffer size.
 * @param offset Pointer to the current offset in the buffer (updated).
 * @param to The color state to convert.
 * @param type The sequence type (ANSI, XTerm, TrueColor).
 * @return The resulting attribute (Set, Reset, or None).
 */
ColorStatus to_ansi_escape_sequence(char *buffer, size_t buffer_size, size_t *offset, ColorState *to, ColorType type)
{
    ColorStatus state = ColorStatusNone;

    if (buffer)
    {
        bool has_bg = to->background.is_set == ColorStatusSet || to->background.is_set == ColorStatusReset;
        bool has_fg = to->foreground.is_set == ColorStatusSet || to->foreground.is_set == ColorStatusReset;
        bool has_attr = to->reset == ColorStatusReset || to->highlight != ColorStatusNone || to->underline != ColorStatusNone || to->flash != ColorStatusNone || to->inverse != ColorStatusNone;

        if (has_bg || has_fg || has_attr)
        {
            *offset += XSPRINTF(buffer + *offset, "%c%c", C_ANSI_ESC, C_ANSI_CSI);
            append_attribute(buffer, buffer_size, offset, to->reset, to->reset == ColorStatusReset ? C_ANSI_RESET : NULL);
            append_attribute(buffer, buffer_size, offset, to->highlight, to->highlight == ColorStatusReset ? C_ANSI_NORMAL_INTENSITY : C_ANSI_BOLD);
            append_attribute(buffer, buffer_size, offset, to->underline, to->underline == ColorStatusReset ? C_ANSI_NO_UNDERLINE : C_ANSI_UNDERLINE);
            append_attribute(buffer, buffer_size, offset, to->flash, to->flash == ColorStatusReset ? C_ANSI_NO_BLINK : C_ANSI_BLINK);
            append_attribute(buffer, buffer_size, offset, to->inverse, to->inverse == ColorStatusReset ? C_ANSI_NO_REVERSE : C_ANSI_REVERSE);
            if (has_fg)
            {
                append_color(buffer, buffer_size, offset, to, type, true);
            }
            if (has_bg)
            {
                append_color(buffer, buffer_size, offset, to, type, false);
            }
            *offset += XSPRINTF(buffer + *offset, "%s", C_ANSI_END);
            state = ColorStatusSet;
        }
        else
        {
            buffer[0] = '\0';
            state = ColorStatusNone;
        }

        if (to->reset == ColorStatusReset)
        {
            // After generating the sequence, reset the ColorState
            *to = (ColorState){
                .foreground = {ColorStatusReset, 0, 0, {0, 0, 0}},
                .background = {ColorStatusReset, 0, 0, {0, 0, 0}},
                .reset = ColorStatusNone,
                .flash = ColorStatusNone,
                .highlight = ColorStatusNone,
                .underline = ColorStatusNone,
                .inverse = ColorStatusNone,
            };
            state = ColorStatusReset;
        }
    }

    return state;
}

/**
 * @brief Build an ANSI escape sequence to transition between two ColorState values.
 *
 * Uses the modern ColorState API and honors the requested ColorType (ANSI, XTerm,
 * TrueColor). When attributes or colors are being cleared, the function emits a
 * reset (ESC[0m) before applying the target state to keep the transition safe.
 *
 * Caller must free the returned buffer with XFREE().
 */
char *ansi_transition_colorstate(const ColorState from, const ColorState to, ColorType type, bool no_default_bg)
{
    static const ColorState kEmpty = {0};

    char *buffer = XMALLOC(SBUF_SIZE, "ansi_transition_colorstate");
    size_t offset = 0;

    if (memcmp(&from, &to, sizeof(ColorState)) == 0)
    {
        buffer[0] = '\0';
        return buffer;
    }

    ColorState state = to;

    /* Respect no_default_bg: do not emit a background reset when target is default. */
    if (no_default_bg)
    {
        bool dst_bg_default = (state.background.is_set != ColorStatusSet) ||
                              (state.background.ansi_index == 0 && state.background.xterm_index == 0 &&
                               state.background.truecolor.r == 0 && state.background.truecolor.g == 0 && state.background.truecolor.b == 0);
        if (dst_bg_default)
        {
            state.background.is_set = ColorStatusNone;
        }
    }

    /* Emit a reset when clearing attributes or colors. */
    bool clearing_attr = (from.highlight == ColorStatusSet && state.highlight != ColorStatusSet) ||
                         (from.underline == ColorStatusSet && state.underline != ColorStatusSet) ||
                         (from.flash == ColorStatusSet && state.flash != ColorStatusSet) ||
                         (from.inverse == ColorStatusSet && state.inverse != ColorStatusSet);

    bool clearing_fg = (from.foreground.is_set == ColorStatusSet) && (state.foreground.is_set != ColorStatusSet);
    bool clearing_bg = (from.background.is_set == ColorStatusSet) && (state.background.is_set != ColorStatusSet);

    if (clearing_attr || clearing_fg || clearing_bg)
    {
        state.reset = ColorStatusReset;
    }

    if (to_ansi_escape_sequence(buffer, SBUF_SIZE, &offset, &state, type) == ColorStatusNone)
    {
        buffer[0] = '\0';
    }

    return buffer;
}

/**
 * @brief Convert a ColorState to an ANSI escape sequence string.
 *
 * @param color The ColorState to convert
 * @param type The ColorType to use for the sequence
 * @return char* Allocated string containing the ANSI escape sequence, or NULL on failure
 */
char *color_state_to_escape(const ColorState *color, ColorType type)
{
    char buffer[256];
    size_t offset = 0;
    if (to_ansi_escape_sequence(buffer, sizeof(buffer), &offset, (ColorState *)color, type) == ColorStatusSet)
    {
        char *result = XMALLOC(offset + 1, "escape");
        if (result) {
            XMEMCPY(result, buffer, offset);
            result[offset] = '\0';
        }
        return result;
    }
    return NULL;
}

/**
 * @brief Safely append an ANSI reset using the ColorState pipeline.
 */
void xsafe_ansi_normal(char *buff, char **bufc)
{
    if (!buff || !bufc || !*bufc)
    {
        return;
    }

    ColorState reset_state = {
        .foreground = {ColorStatusReset, 0, 0, {0, 0, 0}},
        .background = {ColorStatusReset, 0, 0, {0, 0, 0}},
        .reset = ColorStatusReset,
        .flash = ColorStatusNone,
        .highlight = ColorStatusNone,
        .underline = ColorStatusNone,
        .inverse = ColorStatusNone,
    };

    char seq[32];
    size_t offset = 0;

    if (to_ansi_escape_sequence(seq, sizeof(seq), &offset, &reset_state, ColorTypeAnsi) != ColorStatusNone)
    {
        XSAFESTRNCAT(buff, bufc, seq, offset, LBUF_SIZE);
    }
}

/**
 * @brief Generate ANSI escape sequence string from an array of ColorState.
 * 
 * Iterates through the array of ColorState, generating transition sequences
 * for state changes, and appends a final reset to normal.
 * 
 * Caller must free the returned string with XFREE().
 * 
 * @param states Array of ColorState structures
 * @param count Number of states in the array
 * @param type ColorType to use for sequence generation
 * @return Newly allocated string with ANSI sequences, or NULL on error
 */
char *ansi_states_to_sequence(ColorState *states, int count, ColorType type)
{
    if (!states || count <= 0)
        return NULL;

    char *buffer = XMALLOC(LBUF_SIZE, "ansi_states_to_sequence");
    if (!buffer)
        return NULL;

    char *bp = buffer;
    ColorState current = {0}; // Start with default state

    for (int i = 0; i < count; i++)
    {
        char *seq = ansi_transition_colorstate(current, states[i], type, false);
        if (seq)
        {
            size_t len = strlen(seq);
            if (bp + len < buffer + LBUF_SIZE - 1)
            {
                XMEMCPY(bp, seq, len);
                bp += len;
            }
            XFREE(seq);
        }
        current = states[i];
    }

    // Append reset to normal using transition function
    ColorState reset_state = {
        .foreground = {ColorStatusReset, 0, 0, {0, 0, 0}},
        .background = {ColorStatusReset, 0, 0, {0, 0, 0}},
        .reset = ColorStatusReset,
        .flash = ColorStatusNone,
        .highlight = ColorStatusNone,
        .underline = ColorStatusNone,
        .inverse = ColorStatusNone,
    };
    char *reset_seq = ansi_transition_colorstate(current, reset_state, type, false);
    if (reset_seq)
    {
        size_t len = strlen(reset_seq);
        if (bp + len < buffer + LBUF_SIZE - 1)
        {
            XMEMCPY(bp, reset_seq, len);
            bp += len;
        }
        XFREE(reset_seq);
    }

    *bp = '\0';
    return buffer;
}

/*
 * The following functions were moved from string_ansi.c to consolidate ANSI
 * helpers in a single translation unit.
 */

static void convert_color_to_sequence(const ColorState *attr, bool ansi, bool xterm,
                                      void (*check_space_fn)(size_t needed, void *ctx),
                                      void (*write_fn)(const char *data, size_t len, void *ctx),
                                      void *ctx)
{
    // If client does not need colors, nothing needs to be done - return early
    if (!ansi && !xterm) return;

    bool has_fg = (attr->foreground.is_set == ColorStatusSet);
    bool has_bg = (attr->background.is_set == ColorStatusSet);
    bool has_effect = (attr->flash == ColorStatusSet || attr->highlight == ColorStatusSet || attr->inverse == ColorStatusSet || attr->underline == ColorStatusSet);
    bool has_reset = (attr->reset == ColorStatusReset);

    // If no color change needs to be emitted, nothing needs to be done - return early
    if (!has_fg && !has_bg && !has_effect && !has_reset) return;

    // Now we know for sure that we do need an escape sequence.
    if (check_space_fn)
        check_space_fn(64, ctx);

    char seq[64];
    int seq_len = 0;
    seq_len += XSNPRINTF(seq + seq_len, sizeof(seq) - seq_len, "%c[", C_ANSI_ESC);

    bool is_first_code = true;

    if (has_fg || has_bg) {

        if (xterm)
        {
            if (has_fg)
            {
                int xterm_fg;
                if (attr->foreground.xterm_index >= 0 && attr->foreground.xterm_index <= 255)
                    xterm_fg = attr->foreground.xterm_index;
                else
                {
                    ColorCIELab lab = ansi_rgb_to_cielab(attr->foreground.truecolor);
                    ColorEntry closest = ansi_find_closest_color_with_lab(lab, ColorTypeXTerm);
                    xterm_fg = closest.xterm_index;
                }

                seq_len += XSNPRINTF(seq + seq_len, sizeof(seq) - seq_len, "38;5;%d", xterm_fg);
                is_first_code = false;
            }

            if (has_bg)
            {
                int xterm_bg;
                if (attr->background.xterm_index >= 0 && attr->background.xterm_index <= 255)
                    xterm_bg = attr->background.xterm_index;
                else
                {
                    ColorCIELab lab = ansi_rgb_to_cielab(attr->background.truecolor);
                    ColorEntry closest = ansi_find_closest_color_with_lab(lab, ColorTypeXTerm);
                    xterm_bg = closest.xterm_index;
                }

                if (is_first_code)
                    seq_len += XSNPRINTF(seq + seq_len, sizeof(seq) - seq_len, "48;5;%d", xterm_bg);
                else
                    seq_len += XSNPRINTF(seq + seq_len, sizeof(seq) - seq_len, ";48;5;%d", xterm_bg);
                is_first_code = false;
            }

        }
        else if (ansi)
        {
            if (has_fg)
            {
                int f;
                if (attr->foreground.ansi_index >= 0 && attr->foreground.ansi_index <= 15)
                {
                    uint8_t idx = attr->foreground.ansi_index;
                    f = (idx < 8) ? (30 + idx) : (90 + (idx - 8));
                }
                else
                {
                    ColorCIELab lab = ansi_rgb_to_cielab(attr->foreground.truecolor);
                    ColorEntry closest = ansi_find_closest_color_with_lab(lab, ColorTypeAnsi);
                    uint8_t a = closest.ansi_index;
                    f = (a < 8) ? (30 + a) : (90 + (a - 8));
                }
                seq_len += XSNPRINTF(seq + seq_len, sizeof(seq) - seq_len, "%d", f);
                is_first_code = false;
            }

            if (has_bg)
            {
                int b;
                if (attr->background.ansi_index >= 0 && attr->background.ansi_index <= 15)
                {
                    uint8_t idx = attr->background.ansi_index;
                    b = (idx < 8) ? (40 + idx) : (100 + (idx - 8));
                }
                else
                {
                    ColorCIELab lab = ansi_rgb_to_cielab(attr->background.truecolor);
                    ColorEntry closest = ansi_find_closest_color_with_lab(lab, ColorTypeAnsi);
                    uint8_t a = closest.ansi_index;
                    b = (a < 8) ? (40 + a) : (100 + (a - 8));
                }

                if (is_first_code)
                    seq_len += XSNPRINTF(seq + seq_len, sizeof(seq) - seq_len, "%d", b);
                else
                    seq_len += XSNPRINTF(seq + seq_len, sizeof(seq) - seq_len, ";%d", b);
                is_first_code = false;
            }
        }
    }

    if (attr->highlight == ColorStatusSet)
    {
        if (is_first_code)
            seq_len += XSNPRINTF(seq + seq_len, sizeof(seq) - seq_len, "1");
        else
            seq_len += XSNPRINTF(seq + seq_len, sizeof(seq) - seq_len, ";1");
        is_first_code = false;
    }

    if (attr->underline == ColorStatusSet)
    {
        if (is_first_code)
            seq_len += XSNPRINTF(seq + seq_len, sizeof(seq) - seq_len, "4");
        else
            seq_len += XSNPRINTF(seq + seq_len, sizeof(seq) - seq_len, ";4");
        is_first_code = false;
    }

    if (attr->flash == ColorStatusSet)
    {
        if (is_first_code)
            seq_len += XSNPRINTF(seq + seq_len, sizeof(seq) - seq_len, "5");
        else
            seq_len += XSNPRINTF(seq + seq_len, sizeof(seq) - seq_len, ";5");
        is_first_code = false;
    }

    if (attr->inverse == ColorStatusSet)
    {
        if (is_first_code)
            seq_len += XSNPRINTF(seq + seq_len, sizeof(seq) - seq_len, "7");
        else
            seq_len += XSNPRINTF(seq + seq_len, sizeof(seq) - seq_len, ";7");
        is_first_code = false;
    }

    // NOTE(aa): We currently don't handle `ColorStatusReset` for any of the above attributes.
    // This is probably fine, since it's not possible to generate individual attribute resets with MUSHcode.

    if (attr->reset == ColorStatusReset)
    {
        if (is_first_code)
            seq_len += XSNPRINTF(seq + seq_len, sizeof(seq) - seq_len, "0");
        else
            seq_len += XSNPRINTF(seq + seq_len, sizeof(seq) - seq_len, ";0");
        is_first_code = false;
    }

    seq_len += XSNPRINTF(seq + seq_len, sizeof(seq) - seq_len, "m");

    write_fn(seq, seq_len, ctx);
}

typedef struct LevelAnsiStreamContext
{
    char *buf;
    char **p_ptr;
    const char *end;
    size_t flush_threshold;
    void (*flush_fn)(const char *data, size_t len, void *ctx);
    void *flush_ctx;
} LevelAnsiStreamContext;

static inline void flush_if_needed(char **p_ptr, char *buf, size_t flush_threshold,
                                   void (*flush_fn)(const char *data, size_t len, void *ctx),
                                   void *ctx)
{
    size_t used = (size_t)(*p_ptr - buf);
    if (used >= flush_threshold)
    {
        **p_ptr = '\0';
        flush_fn(buf, used, ctx);
        *p_ptr = buf;
    }
}

static void level_ansi_stream_write(const char *data, size_t len, void *ctx)
{
    LevelAnsiStreamContext *context = (LevelAnsiStreamContext *)ctx;
    size_t copy_len = (len < (size_t)(context->end - *context->p_ptr)) ? len : (context->end - *context->p_ptr);
    XMEMCPY(*context->p_ptr, data, copy_len);
    *context->p_ptr += copy_len;

    size_t used = *context->p_ptr - context->buf;
    if (used >= context->flush_threshold)
    {
        **context->p_ptr = '\0';
        context->flush_fn(context->buf, used, context->flush_ctx);
        *context->p_ptr = context->buf;
    }
}

static inline void ensure_buffer_space(size_t needed, char **buf, char **p, char **end, size_t *buf_size)
{
    size_t used = (size_t)(*p - *buf);
    if (used + needed >= *buf_size - 1)
    {
        *buf_size *= 2;
        *buf = XREALLOC(*buf, *buf_size, "buf");
        *p = *buf + used;
        *end = *buf + *buf_size - 1;
    }
}

void level_ansi_stream(const char *s, bool ansi, bool xterm, bool truecolors,
               void (*flush_fn)(const char *data, size_t len, void *ctx), void *ctx)
{
    char buf[8192];
    char *p = buf;
    char *end = buf + sizeof(buf) - 1;
    const size_t flush_threshold = sizeof(buf) * 80 / 100;

    if (!s || !*s)
        return;

    while (*s)
    {
        if (*s == C_ANSI_ESC)
        {
            if (truecolors)
            {
                const char *s_start = s;
                s++;
                if (*s == '[')
                {
                    s++;
                    while (*s && !isalpha(*s))
                        s++;
                    if (*s)
                        s++;
                }

                while (s_start < s && *s_start)
                {
                    *p++ = *s_start++;
                    flush_if_needed(&p, buf, flush_threshold, flush_fn, ctx);
                }
            }
            else
            {
                const char *seq_start = s;
                ColorState attr = ansi_parse_sequence(&s);

                if (s == seq_start)
                {
                    /* Not a color sequence, nothing was consumed: drop the ESC and move on. */
                    s++;
                    continue;
                }

                LevelAnsiStreamContext stream_ctx = {buf, &p, end, flush_threshold, flush_fn, ctx};
                convert_color_to_sequence(&attr, ansi, xterm, NULL, level_ansi_stream_write, &stream_ctx);

                p = *stream_ctx.p_ptr;
            }
        }
        else
        {
            *p++ = *s++;
            flush_if_needed(&p, buf, flush_threshold, flush_fn, ctx);
        }
    }

    if (p > buf)
    {
        *p = '\0';
        flush_fn(buf, (size_t)(p - buf), ctx);
    }
}

char *normal_to_white(const char *raw)
{
    char *buf, *p;
    const char *s = raw;
    const char *last_pos = s;
    size_t buf_size = LBUF_SIZE;

    buf = XMALLOC(buf_size, "buf");
    p = buf;

    if (!s || !*s)
    {
        *p = '\0';
        return buf;
    }

    while (*s)
    {
        if (*s == C_ANSI_ESC)
        {
            size_t text_len = s - last_pos;
            if (text_len > 0)
            {
                ensure_buffer_space(text_len, &buf, &p, &p + buf_size - 1, &buf_size);
                XMEMCPY(p, last_pos, text_len);
                p += text_len;
            }

            const char *seq_start = s;
            ColorState state = ansi_parse_sequence(&s);

            if (s == seq_start)
            {
                /* Not a color sequence, nothing was consumed: copy the ESC as is and move on. */
                s++;
            }

            if (state.reset == ColorStatusReset)
            {
                ColorState white_state = {0};
                white_state.foreground.is_set = ColorStatusSet;
                white_state.foreground.ansi_index = 7;
                white_state.foreground.xterm_index = 7;
                white_state.foreground.truecolor = (ColorRGB){255, 255, 255};

                white_state.background = state.background;
                white_state.highlight = state.highlight;
                white_state.underline = state.underline;
                white_state.flash = state.flash;
                white_state.inverse = state.inverse;

                char temp_buf[128];
                size_t offset = 0;
                to_ansi_escape_sequence(temp_buf, sizeof(temp_buf), &offset, &white_state, ColorTypeAnsi);

                ensure_buffer_space(offset, &buf, &p, &p + buf_size - 1, &buf_size);
                XMEMCPY(p, temp_buf, offset);
                p += offset;
            }
            else
            {
                size_t seq_len = s - seq_start;
                ensure_buffer_space(seq_len, &buf, &p, &p + buf_size - 1, &buf_size);
                XMEMCPY(p, seq_start, seq_len);
                p += seq_len;
            }

            last_pos = s;
        }
        else
        {
            s++;
        }
    }

    size_t text_len = s - last_pos;
    if (text_len > 0)
    {
        ensure_buffer_space(text_len, &buf, &p, &p + buf_size - 1, &buf_size);
        XMEMCPY(p, last_pos, text_len);
        p += text_len;
    }

    *p = '\0';
    return buf;
}

static inline int fg_sgr_from_state(const ColorState *state)
{
    if (!state || state->foreground.is_set != ColorStatusSet)
    {
        return -1;
    }

    int idx = state->foreground.ansi_index;
    if (idx >= 0 && idx < 8)
    {
        return 30 + idx;
    }

    if (idx >= 8 && idx < 16)
    {
        return 90 + (idx - 8);
    }

    return -1;
}

static inline int bg_sgr_from_state(const ColorState *state)
{
    if (!state || state->background.is_set != ColorStatusSet)
    {
        return -1;
    }

    int idx = state->background.ansi_index;
    if (idx >= 0 && idx < 8)
    {
        return 40 + idx;
    }

    if (idx >= 8 && idx < 16)
    {
        return 100 + (idx - 8);
    }

    return -1;
}

static inline void apply_sgr_to_state(ColorState *state, int sgr)
{
    if (!state)
    {
        return;
    }

    if (sgr >= 30 && sgr <= 37)
    {
        int idx = sgr - 30;
        state->foreground.is_set = ColorStatusSet;
        state->foreground.ansi_index = idx;
        state->foreground.xterm_index = idx;
    }
    else if (sgr >= 40 && sgr <= 47)
    {
        int idx = sgr - 40;
        state->background.is_set = ColorStatusSet;
        state->background.ansi_index = idx;
        state->background.xterm_index = idx;
    }
}

char *remap_colors(const char *s, int *cmap)
{
    char *buf;
    char *bp;
    int n;
    buf = XMALLOC(LBUF_SIZE, "buf");

    if (!s || !*s || !cmap)
    {
        if (s)
        {
            XSTRNCPY(buf, s, LBUF_SIZE - 1);
            buf[LBUF_SIZE - 1] = '\0';
        }
        else
        {
            buf[0] = '\0';
        }

        return (buf);
    }

    bp = buf;

    while (*s)
    {
        if (*s != C_ANSI_ESC)
        {
            XSAFELBCHR(*s, buf, &bp);
            ++s;
            continue;
        }

        const char *seq_start = s;
        ColorState state = ansi_parse_sequence(&s);

        if (s == seq_start)
        {
            XSAFELBCHR(*s, buf, &bp);
            ++s;
            continue;
        }

        n = fg_sgr_from_state(&state);
        if (n >= C_ANSI_BLACK && n < C_ANSI_NUM && cmap[n - C_ANSI_BLACK] != 0)
        {
            apply_sgr_to_state(&state, cmap[n - C_ANSI_BLACK]);
        }

        n = bg_sgr_from_state(&state);
        if (n >= C_ANSI_BLACK && n < C_ANSI_NUM && cmap[n - C_ANSI_BLACK] != 0)
        {
            apply_sgr_to_state(&state, cmap[n - C_ANSI_BLACK]);
        }

        char seq_buf[128];
        size_t offset = 0;
        ColorStatus status = to_ansi_escape_sequence(seq_buf, sizeof(seq_buf), &offset, &state, ColorTypeAnsi);
        if (status == ColorStatusNone || offset == 0)
        {
            for (const char *p = seq_start; p < s; ++p)
            {
                XSAFELBCHR(*p, buf, &bp);
            }
        }
        else
        {
            seq_buf[offset] = '\0';
            XSAFELBSTR(seq_buf, buf, &bp);
        }
    }

    return (buf);
}

ColorType resolve_color_type(dbref player, dbref cause)
{
	dbref target = (cause != NOTHING) ? cause : player;

	if (target != NOTHING && Color24Bit(target))
	{
		return ColorTypeTrueColor;
	}

	if (target != NOTHING && Color256(target))
	{
		return ColorTypeXTerm;
	}

	if (target != NOTHING && Ansi(target))
	{
		return ColorTypeAnsi;
	}

	return ColorTypeNone;
}

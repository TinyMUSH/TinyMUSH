/**
 * @file ansi_terminal.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief ANSI sequences for the terminal of each player
 * @ingroup ansi
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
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
#include <inttypes.h>
#include <stddef.h>
#include <string.h>

// ANSI color constants
const int C_ANSI_BLACK = 30;
const int C_ANSI_NUM = 48;

// ANSI constants for escape sequences
const char C_ANSI_CSI = '[';
static const char C_ANSI_RESET[] = "0";
static const char C_ANSI_BOLD[] = "1";
static const char C_ANSI_UNDERLINE[] = "4";
static const char C_ANSI_BLINK[] = "5";
static const char C_ANSI_REVERSE[] = "7";
static const char C_ANSI_NORMAL_INTENSITY[] = "22";
static const char C_ANSI_NO_UNDERLINE[] = "24";
static const char C_ANSI_NO_BLINK[] = "25";
static const char C_ANSI_NO_REVERSE[] = "27";
static const char C_ANSI_FOREGROUND_RESET[] = "39";
static const char C_ANSI_BACKGROUND_RESET[] = "49";
static const char C_ANSI_END[] = "m";
static const char C_ANSI_XTERM_PREFIX_FG[] = "38;5;";
static const char C_ANSI_XTERM_PREFIX_BG[] = "48;5;";
static const char C_ANSI_TRUECOLOR_PREFIX_FG[] = "38;2;";
static const char C_ANSI_TRUECOLOR_PREFIX_BG[] = "48;2;";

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
        bool has_bg = type != ColorTypeNone && to->background.is_set != ColorStatusNone;
        bool has_fg = type != ColorTypeNone && to->foreground.is_set != ColorStatusNone;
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
 * @brief Write the code that starts a link in a text of the game, or ends it with 0. The text needs LINK_CODE_SIZE bytes
 *
 * @param code Buffer of the code
 * @param link Number of the link, or 0
 */
void link_code(char *code, uint64_t link)
{
    if (link)
    {
        XSNPRINTF(code, LINK_CODE_SIZE, LINK_CODE_START "%" PRIu64 "m", link);
    }
    else
    {
        XSNPRINTF(code, LINK_CODE_SIZE, LINK_CODE_START "m");
    }
}

/**
 * @brief Build an ANSI escape sequence to transition between two ColorState values.
 *
 * Uses the modern ColorState API and honors the requested ColorType (ANSI, XTerm,
 * TrueColor). When attributes or colors are being cleared, the function emits a
 * reset (ESC[0m) before applying the target state to keep the transition safe.
 *
 * Caller must free the returned buffer with XFREE().
 *
 * @param from          Color before
 * @param to            Color after
 * @param type          Colors that the client can show
 * @param no_default_bg Do not use the codes of the default background
 */
char *ansi_transition_colorstate(const ColorState from, const ColorState to, ColorType type, bool no_default_bg)
{

    char *buffer = XMALLOC(SBUF_SIZE + LINK_CODE_SIZE, "ansi_transition_colorstate");
    size_t offset = 0;
    ColorState from_colors = from;

    if (colorstate_equal(&from, &to))
    {
        buffer[0] = '\0';
        return buffer;
    }

    ColorState state = to;

    from_colors.link = to.link;

    if (colorstate_equal(&from_colors, &to))
    {
        /* Only the link changes */
        link_code(buffer, to.link);
        return buffer;
    }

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

    bool ends_link = (state.reset == ColorStatusReset);

    if (to_ansi_escape_sequence(buffer, SBUF_SIZE, &offset, &state, type) == ColorStatusNone)
    {
        buffer[0] = '\0';
        ends_link = false;
    }

    if ((ends_link ? 0 : from.link) != to.link)
    {
        link_code(buffer + strlen(buffer), to.link);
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
 * @brief Write the sequence that gives a color
 *
 * @param attr     Color
 * @param ansi     Can the client show colors?
 * @param xterm    Can it show 256 colors?
 * @param write_fn Function that gets the sequence
 * @param ctx      Argument for this function
 */
static void convert_color_to_sequence(const ColorState *attr, bool ansi, bool xterm,
                                      void (*write_fn)(const char *data, size_t len, void *ctx),
                                      void *ctx)
{
    // If client does not need colors, nothing needs to be done - return early
    if (!ansi && !xterm)
        return;

    const struct
    {
        ColorStatus status;
        const char *start, *end;
    } effects[] = {
        {attr->highlight, C_ANSI_BOLD, C_ANSI_NORMAL_INTENSITY},
        {attr->underline, C_ANSI_UNDERLINE, C_ANSI_NO_UNDERLINE},
        {attr->flash, C_ANSI_BLINK, C_ANSI_NO_BLINK},
        {attr->inverse, C_ANSI_REVERSE, C_ANSI_NO_REVERSE},
    };
    char seq[64];
    int seq_len = XSNPRINTF(seq, sizeof(seq), "%c[", C_ANSI_ESC);
    const int empty_len = seq_len;

    // The reset comes first: after them, it would remove the colors of the same sequence.
    // It ends everything, no need to end each color and effect too.
    const bool has_reset = (attr->reset == ColorStatusReset);

    if (has_reset)
    {
        seq_len += XSNPRINTF(seq + seq_len, sizeof(seq) - seq_len, "%s", C_ANSI_RESET);
    }

    for (int is_background = 0; is_background < 2; is_background++)
    {
        const ColorInfo *color = is_background ? &attr->background : &attr->foreground;
        const char *separator = (seq_len > empty_len) ? ";" : "";

        if (color->is_set == ColorStatusNone || (has_reset && color->is_set == ColorStatusReset))
        {
            continue;
        }

        if (color->is_set == ColorStatusReset)
        {
            seq_len += XSNPRINTF(seq + seq_len, sizeof(seq) - seq_len, "%s%s", separator, is_background ? C_ANSI_BACKGROUND_RESET : C_ANSI_FOREGROUND_RESET);
        }
        else if (xterm)
        {
            int index = color->xterm_index;

            if (index < 0 || index > 255)
            {
                index = ansi_find_closest_color_with_lab(ansi_rgb_to_cielab(color->truecolor), ColorTypeXTerm).xterm_index;
            }

            seq_len += XSNPRINTF(seq + seq_len, sizeof(seq) - seq_len, "%s%s%d", separator, is_background ? C_ANSI_XTERM_PREFIX_BG : C_ANSI_XTERM_PREFIX_FG, index);
        }
        else
        {
            int index = color->ansi_index;

            if (index < 0 || index > 15)
            {
                index = ansi_find_closest_color_with_lab(ansi_rgb_to_cielab(color->truecolor), ColorTypeAnsi).ansi_index;
            }

            seq_len += XSNPRINTF(seq + seq_len, sizeof(seq) - seq_len, "%s%d", separator, ((index < 8) ? 30 + index : 90 + (index - 8)) + (is_background ? 10 : 0));
        }
    }

    for (size_t i = 0; i < sizeof(effects) / sizeof(effects[0]); i++)
    {
        if (effects[i].status == ColorStatusSet || (effects[i].status == ColorStatusReset && !has_reset))
        {
            seq_len += XSNPRINTF(seq + seq_len, sizeof(seq) - seq_len, "%s%s", (seq_len > empty_len) ? ";" : "", (effects[i].status == ColorStatusSet) ? effects[i].start : effects[i].end);
        }
    }

    if (seq_len == empty_len)
    {
        return;
    }

    seq_len += XSNPRINTF(seq + seq_len, sizeof(seq) - seq_len, "%s", C_ANSI_END);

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

/**
 * @brief Send a buffer when it is almost full
 *
 * @param p_ptr           Where to write next in the buffer
 * @param buf             Buffer
 * @param flush_threshold Send it from this size
 * @param flush_fn        Function that gets the text
 * @param ctx             Argument for this function
 */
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

/**
 * @brief Add bytes to the buffer of level_ansi_stream()
 *
 * @param data Bytes
 * @param len  How many
 * @param ctx  LevelAnsiStreamContext
 */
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

/** @brief The text after the code of colors that starts here, or NULL if it is another code */
static const char *color_code_end(const char *s)
{
    if (s[1] != C_ANSI_CSI)
    {
        return NULL;
    }

    for (s += 2; (*s >= '0' && *s <= '9') || *s == ';' || *s == ':'; s++)
        ;

    return (*s == 'm') ? s + 1 : NULL;
}

/**
 * @brief Send a text with only the colors that the client can show
 *
 * @param s          Text
 * @param ansi       Can the client show colors?
 * @param xterm      256 colors?
 * @param truecolors All of them?
 * @param flush_fn   Function that gets each part of the text
 * @param ctx        Argument for this function
 */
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
                const char *end_of_color = color_code_end(s);

                if (!end_of_color)
                {
                    /* The other codes could command the terminal of the player: drop the ESC, the rest is only text. */
                    s++;
                    continue;
                }

                while (s < end_of_color)
                {
                    *p++ = *s++;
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
                convert_color_to_sequence(&attr, ansi, xterm, level_ansi_stream_write, &stream_ctx);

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

/**
 * @brief Which colors can be used for a player?
 *
 * @param player Object that runs the code
 * @param cause  Object that started everything: it decides, if there is one
 * @return ColorType*
 */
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

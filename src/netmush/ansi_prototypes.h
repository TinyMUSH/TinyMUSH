/**
 * @file ansi_prototypes.h
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Functions of the files ansi_*.c: colors, the others are in ansi.h
 * @ingroup ansi
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2026 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "ansi.h"

/* ansi_mushcode.c */
extern int mushcode_to_sgr(int ch);

/* ansi_sequence.c */
extern char *ansi_strip_ansi(const char *str);
extern int ansi_strip_ansi_len(const char *s);
extern int ansi_strip_ansi_columns(const char *str);
extern int ansi_map_states_colorstate(const char *s, ColorState **states, char **stripped);
extern void skip_esccode(char **s);
extern char *next_link_code(const char *text);
extern void remove_link_codes(char *text);
extern char *translate_string_ansi(const char *str, int type);
extern bool ansi_apply_sequence(const char **ptr, ColorState *state);

/* ansi_terminal.c */
extern void level_ansi_stream(const char *s, bool ansi, bool xterm, bool truecolors, void (*flush_fn)(const char *, size_t, void *), void *ctx);
extern void link_code(char *code, uint64_t link);
extern char *ansi_transition_colorstate(const ColorState from, const ColorState to, ColorType type, bool no_default_bg);

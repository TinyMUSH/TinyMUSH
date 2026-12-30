/**
 * @file connection_terminal.h
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief The person behind a client, whatever the protocol: the line typed, the characters, the screen
 * @ingroup slaves
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#pragma once

#include "connection.h"
#include "constants.h"
#include "typedefs.h"

/** @brief State of the terminal of a client */
typedef struct terminal
{
	CLIENT_CHARSET charset; /*!< Characters that the client reads */
	bool charset_chosen;	/*!< The client or the player chose them: do not guess */
	bool hidden;			/*!< Do not show what is typed */
	bool line_wanted;		/*!< Send the next line even if it is empty */
	int width;				/*!< Size of the screen that the game knows */
	int height; /*!< Its lines */
	char *line;		/*!< Line that is not finished, in LBUF_SIZE bytes, or NULL */
	char *line_end; /*!< Its end */
} TERMINAL;

extern bool is_text(unsigned char ch);
extern void type_character(CLIENT *c, TERMINAL *t, char ch);
extern int erase_character(TERMINAL *t);
extern void finish_line(CLIENT *c, TERMINAL *t);
extern void forget_line(TERMINAL *t);
extern bool choose_charset(CLIENT *c, TERMINAL *t, const char *name, size_t size);
extern void read_charset(TERMINAL *t, const char *content);
extern void send_text(CLIENT *c, const TERMINAL *t, const char *text);
extern void set_screen(CLIENT *c, TERMINAL *t, int width, int height);
extern void terminal_name(char *name, const char *data, size_t size);
extern int terminal_colors(const char *name);

/**
 * @file control.h
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Control connection, on the side of the slaves
 * @ingroup slaves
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

/** @brief Uses a value that the game sent. It is erased after. NULL if the game does not have it. Ignores a name that it does not know */
typedef void (*RECEIVED)(const char *name, char *value);

extern void *allocate(size_t size);
extern void log_text(const char *text);
extern bool control_start(int argc, char *argv[]);
extern bool control_ask(const char *name);
extern bool control_send(const char *name, const char *value);
extern bool control_read(RECEIVED received);

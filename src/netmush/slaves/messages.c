/**
 * @file messages.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Values on the control connection: the same code for the game and for its slaves
 * @ingroup slaves
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#include "messages.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/**
 * @brief Erase a secret. The compiler cannot skip it, and macOS has no explicit_bzero()
 *
 * @param secret Secret
 * @param size   Its size
 */
void erase_secret(void *secret, size_t size)
{
	volatile unsigned char *byte = secret;

	while (size-- > 0)
	{
		*byte++ = 0;
	}
}

/**
 * @brief Write the next message of a value
 *
 * @param message Receives the message
 * @param name    Name of the value, without spaces
 * @param value   What is left of the value
 * @return const char* What is left after this message, or NULL if it is the last one
 */
const char *write_value(char message[CONTROL_SIZE], const char *name, const char *value)
{
	size_t start = strlen(name) + 2, room = CONTROL_SIZE - 1 - start, size = strnlen(value, room + 1);
	int last = size <= room;

	erase_secret(message, CONTROL_SIZE);
	snprintf(message, CONTROL_SIZE, "%c%s ", last ? CONTROL_VALUE : CONTROL_PART, name);
	memcpy(message + start, value, last ? size : room);
	return last ? NULL : value + room;
}

/** @brief Forget a value that was read */
void forget_value(VALUE *v)
{
	if (v->text)
	{
		erase_secret(v->text, v->size);
	}

	free(v->text);
	v->text = NULL;
	v->size = 0;
}

/**
 * @brief Read a message of a value
 *
 * @param v       What the messages before had. After the last message, its text is the whole value
 * @param message Message, with a 0 after it. This function changes it
 * @return const char* Name of the value if it is whole, or NULL. The caller then uses it, and calls forget_value()
 */
const char *read_value(VALUE *v, char *message)
{
	char *text = strchr(message, ' ');
	size_t size = text ? strlen(text + 1) : 0;
	char *whole = (text && v->size + size <= MAX_VALUE) ? malloc(v->size + size + 1) : NULL;

	if (!whole)
	{
		forget_value(v);
		return NULL;
	}

	if (v->size)
	{
		memcpy(whole, v->text, v->size);
	}

	*text = '\0';
	memcpy(whole + v->size, text + 1, size + 1);
	size += v->size;
	forget_value(v); /* realloc() would leave a copy of a secret */
	v->text = whole;
	v->size = size;
	return (*message == CONTROL_VALUE) ? message + 1 : NULL;
}

/**
 * @file password.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Hash the passwords: a good hash is slow on purpose, and the game goes on meanwhile
 * @ingroup slaves
 * @version 4.0
 *
 * The game keeps the order of the requests, and compares the hashes. This slave knows no player.
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#include "control.h"
#include "messages.h"

#ifdef HAVE_CRYPT_H
#include <crypt.h>
#endif
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/** @brief What the game sends before VALUE_GO. An empty text is a value too: NULL if it was not sent */
static struct
{
	const char *name;
	char *text;
} request[] = {{VALUE_PASSWORD, NULL}, {VALUE_OLD_PASSWORD, NULL}, {VALUE_SETTING, NULL}, {VALUE_NEW_PASSWORD, NULL}, {VALUE_NEW_SETTING, NULL}};

enum
{
	PASSWORD,
	OLD_PASSWORD, /*!< Only hashed if the password is wrong: see old_password() in the game */
	SETTING,	  /*!< Hash of the player: it has the settings, and tells if the password is right */
	NEW_PASSWORD, /*!< Only hashed if the other one is right, or if there is no other one */
	NEW_SETTING,
	REQUESTS
};

/**
 * @brief Erase a password or a hash that the game sent
 *
 * @param which Its place in the request
 */
static void forget(int which)
{
	if (request[which].text)
	{
		erase_secret(request[which].text, strlen(request[which].text));
		free(request[which].text);
		request[which].text = NULL;
	}
}

/**
 * @brief Hash a password and send the result, empty if it failed. Returns true if it is the one of the setting
 *
 * @param name     Name of the answer
 * @param password Place of the password in the request
 * @param setting  Place of the hash that gives the way to do it
 */
static bool answer(const char *name, int password, int setting)
{
	const char *hash = NULL;
	bool right = false;

	if (request[password].text && request[setting].text)
	{
		hash = crypt(request[password].text, request[setting].text);
		hash = (hash && *hash != '*') ? hash : "";
		right = *hash && !strcmp(hash, request[setting].text);
		control_send(name, hash);
	}

	return right;
}

/**
 * @brief Read a value that the game sent. The last one starts the work
 *
 * @param name  Name
 * @param value Value, which is erased
 */
static void receive(const char *name, char *value)
{
	if (!value)
	{
		return;
	}

	if (!strcmp(name, VALUE_GO))
	{
		bool right = answer(VALUE_HASH, PASSWORD, SETTING) || answer(VALUE_OLD_HASH, OLD_PASSWORD, SETTING);

		if (right || !request[PASSWORD].text)
		{
			answer(VALUE_NEW_HASH, NEW_PASSWORD, NEW_SETTING);
		}

		for (int i = 0; i < REQUESTS; i++)
		{
			forget(i);
		}

		control_send(VALUE_DONE, "");
		return;
	}

	for (int i = 0; i < REQUESTS; i++)
	{
		if (!strcmp(name, request[i].name))
		{
			forget(i);
			request[i].text = allocate(strlen(value) + 1);
			strcpy(request[i].text, value);
		}
	}
}

/** @brief Start of netmush-password */
int main(int argc, char *argv[])
{
	if (!control_start(argc, argv))
	{
		return EXIT_FAILURE;
	}

	while (control_read(receive))
	{
		continue;
	}

	return EXIT_SUCCESS;
}

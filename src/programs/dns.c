/**
 * @file dns.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Find the names of the addresses: a search can take several seconds, and the game goes on meanwhile
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2026 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#include "control.h"
#include "messages.h"

#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

/** @brief Find a name, and send it. Empty: there is none */
static void *find_name(void *data)
{
	struct sockaddr_in *address = data;
	char host[NI_MAXHOST] = "";

	if (getnameinfo((struct sockaddr *)address, sizeof(*address), host, sizeof(host), NULL, 0, NI_NAMEREQD))
	{
		*host = '\0';
	}

	control_send(VALUE_HOST, host);
	free(address);
	return NULL;
}

/** @brief The search is in a thread, so that this program sees at once that the game stops */
static void receive(const char *name, char *value)
{
	pthread_t thread;

	if (!value || strcmp(name, VALUE_ADDRESS))
	{
		return;
	}

	struct sockaddr_in *address = allocate(sizeof(*address));

	address->sin_family = AF_INET;

	if (inet_pton(AF_INET, value, &address->sin_addr) != 1 || pthread_create(&thread, NULL, find_name, address))
	{
		free(address);
		control_send(VALUE_HOST, "");
		return;
	}

	pthread_detach(thread);
}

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

	/* Do not wait for a search */
	_exit(EXIT_SUCCESS);
}

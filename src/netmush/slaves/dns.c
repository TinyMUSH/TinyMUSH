/**
 * @file dns.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Find the names of the addresses: a search can take several seconds, and the game goes on meanwhile
 * @ingroup slaves
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#include "control.h"
#include "messages.h"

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
	struct addrinfo *address = data;
	char host[NI_MAXHOST] = "";

	if (getnameinfo(address->ai_addr, address->ai_addrlen, host, sizeof(host), NULL, 0, NI_NAMEREQD))
	{
		*host = '\0';
	}

	control_send(VALUE_HOST, host);
	freeaddrinfo(address);
	return NULL;
}

/** @brief The search is in a thread, so that this slave sees at once that the game stops */
static void receive(const char *name, char *value)
{
	pthread_t thread;

	if (!value || strcmp(name, VALUE_ADDRESS))
	{
		return;
	}

	struct addrinfo *address = NULL, kind = {.ai_flags = AI_NUMERICHOST, .ai_socktype = SOCK_STREAM};

	if (getaddrinfo(value, NULL, &kind, &address) || pthread_create(&thread, NULL, find_name, address))
	{
		if (address)
		{
			freeaddrinfo(address);
		}

		control_send(VALUE_HOST, "");
		return;
	}

	pthread_detach(thread);
}

/** @brief Start of netmush-dns */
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

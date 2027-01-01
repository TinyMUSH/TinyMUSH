/**
 * @file net_socket.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Socket creation and configuration for the server loop
 * @ingroup net
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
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

#include <errno.h>
#include <math.h>
#include <string.h>
#include <time.h>
#include <netinet/in.h>
#include <fcntl.h>
#include <unistd.h>

#define PORT_WAIT 10        /*!< At startup, seconds to wait for the ports in use, all together */
#define PORT_WAIT_RESTART 1 /*!< The same for the new ports of a restart: the players wait too */

/** @brief Time of a clock that nobody changes, in seconds */
static double monotonic_seconds(void)
{
	struct timespec now = {0};

	clock_gettime(CLOCK_MONOTONIC, &now);
	return (double)now.tv_sec + now.tv_nsec / 1e9;
}

/**
 * @brief Create the TCP socket of the server and reserve its port
 *
 * Creates an IPv4 TCP socket, configures it for address reuse, and binds it to the
 * specified port on all available interfaces. The main loop then listens on it, once
 * the game is ready. This socket serves as the main game server port for accepting
 * player connections.
 *
 * @param port The port number to bind to (1-65535). Should be a valid, unused port.
 * @param local Only for this computer
 * @return int The file descriptor of the created socket on success, -1 on failure.
 *
 * @note The socket is configured with SO_REUSEADDR to allow quick restarts
 * @note During server restart (mushstate.restarting), binding is skipped to
 *       allow the existing socket to remain active
 * @note On failure, the function returns -1 instead of exiting to allow
 *       graceful error handling by the caller
 *
 * Error conditions:
 * - Socket creation fails: Returns -1, logs error
 * - setsockopt fails: Returns -1, logs error, closes socket
 * - bind fails: Returns -1, logs error, closes socket
 *
 * @warning This function may return -1, caller must check return value
 */
static int _bsd_socket_create(int port, bool local)
{
	struct sockaddr_in ipv4 = {.sin_family = AF_INET, .sin_port = htons((uint16_t)port), .sin_addr.s_addr = htonl(local ? INADDR_LOOPBACK : INADDR_ANY)};
	struct sockaddr_in6 ipv6 = {.sin6_family = AF_INET6, .sin6_port = htons((uint16_t)port), .sin6_addr = IN6ADDR_ANY_INIT};
	struct sockaddr *address = (struct sockaddr *)&ipv6;
	socklen_t size = sizeof(ipv6);
	int reuse_addr = 1, only_ipv6 = 0;
	int sock_fd = (mushconf.ipv6 && !local) ? socket(AF_INET6, SOCK_STREAM, 0) : -1;

	/* The same port for IPv4 and IPv6 */
	if (sock_fd >= 0 && setsockopt(sock_fd, IPPROTO_IPV6, IPV6_V6ONLY, &only_ipv6, sizeof(only_ipv6)) < 0)
	{
		close(sock_fd);
		sock_fd = -1;
	}

	if (sock_fd < 0)
	{
		if (mushconf.ipv6 && !local)
		{
			log_write(LOG_ALWAYS, "NET", "IPV6", "This computer does not have IPv6: port %d only accepts IPv4", port);
		}

		address = (struct sockaddr *)&ipv4;
		size = sizeof(ipv4);
		sock_fd = socket(AF_INET, SOCK_STREAM, 0);
	}

	if (sock_fd < 0)
	{
		log_perror("NET", "FAIL", NULL, "creating master socket");
		return -1;
	}

	/* Enable address reuse to allow quick server restarts */
	if (setsockopt(sock_fd, SOL_SOCKET, SO_REUSEADDR, &reuse_addr, sizeof(reuse_addr)) < 0)
	{
		log_perror("NET", "FAIL", NULL, "setsockopt SO_REUSEADDR");
		close(sock_fd);
		return -1;
	}

	/* Bind socket to address */
	int refused = bind(sock_fd, address, size);

	/* The connection program of a server that was killed releases the port a moment after it, more on a busy computer */
	static double waited = 0;
	double limit = (mushstate.restarting ? PORT_WAIT_RESTART : PORT_WAIT) - waited;

	if (refused < 0 && errno == EADDRINUSE && limit > 0)
	{
		double start = monotonic_seconds();

		log_write(LOG_ALWAYS, "NET", "WAIT", "Port %d is in use: waiting for it, %.0f seconds at most.", port, ceil(limit));

		/* A clock, and not a number of tries: some systems take a long time to refuse a port */
		do
		{
			usleep(100000);
			refused = bind(sock_fd, address, size);
		} while (refused < 0 && errno == EADDRINUSE && monotonic_seconds() - start < limit);

		int error = errno;

		waited += monotonic_seconds() - start;
		errno = error;
	}

	if (refused < 0)
	{
		log_perror("NET", "FAIL", NULL, "bind socket");
		close(sock_fd);
		return -1;
	}

	return sock_fd;
}

/**
 * @brief Open a port of the server
 *
 * @param port Port
 * @return Descriptor, or -1
 */
int bsd_socket_create(int port)
{
	return _bsd_socket_create(port, false);
}

/** @brief The same, but only for the programs of this computer: 127.0.0.1 */
int bsd_socket_create_local(int port)
{
	return _bsd_socket_create(port, true);
}

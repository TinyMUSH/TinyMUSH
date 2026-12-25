/**
 * @file bsd_dns.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief DNS resolver functionality for the server loop
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2025 TinyMUSH development team.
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
#include <pthread.h>
#include <signal.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <sys/msg.h>


/**
 * @brief Create a DNS resolver message queue entry from an IP address string
 *
 * Converts a textual IP address (IPv4 or IPv6) into a binary format suitable
 * for the DNS resolver message queue. This function validates the IP address
 * format and stores it in the appropriate union member based on the address family.
 *
 * @param addr Null-terminated string containing the IP address to convert.
 *             Can be NULL, in which case an empty/unset entry is returned.
 *
 * @return MSGQ_DNSRESOLVER structure with the converted IP address.
 *         - If addr is NULL or invalid: payload.addrf = AF_UNSPEC, payload.ip unset
 *         - If addr is valid IPv4: payload.addrf = AF_INET, payload.ip.v4 contains binary address
 *         - If addr is valid IPv6: payload.addrf = AF_INET6, payload.ip.v6 contains binary address
 *
 * @note This function performs format validation but does not perform DNS resolution.
 *       The returned structure is intended to be sent to the DNS resolver thread
 *       via the message queue for hostname lookup.
 *
 * @note Thread-safe: No global state is modified.
 */
MSGQ_DNSRESOLVER bsd_dns_message_create_request(const char *addr)
{
	MSGQ_DNSRESOLVER h;

	/* Initialize structure to zero */
	memset(&h, 0, sizeof(h));
	h.destination = MSGQ_DEST_DNSRESOLVER;
	h.payload.addrf = AF_UNSPEC;

	if (addr && *addr)
	{
		/* Try IPv4 first (most common case) */
		if (inet_pton(AF_INET, addr, &h.payload.ip.v4) == 1)
		{
			h.payload.addrf = AF_INET;
		}
		/* If not IPv4, try IPv6 */
		else if (inet_pton(AF_INET6, addr, &h.payload.ip.v6) == 1)
		{
			h.payload.addrf = AF_INET6;
		}
		/* Invalid address format - leave as AF_UNSPEC */
	}

	return h;
}

/**
 * @brief DNS resolver thread function for asynchronous hostname lookups
 *
 * Background thread that processes DNS resolution requests from the main server thread.
 * Receives IP addresses via System V message queue, performs reverse DNS lookups using
 * getnameinfo(), and sends back the resolved hostnames. This allows non-blocking DNS
 * resolution without stalling the main game loop.
 *
 * @param args Pointer to key_t containing the message queue key for communication
 *
 * @return void* Always returns NULL (thread termination)
 *
 * @note This function runs in a separate POSIX thread created during server initialization
 * @note Message queue: Uses System V IPC for thread-safe communication with main thread
 * @note DNS resolution: Uses getnameinfo() for IPv4/IPv6 hostname resolution
 * @note Thread lifecycle: Runs indefinitely until receiving AF_UNSPEC message to terminate
 * @note Error handling: Logs failures but continues processing other requests
 * @note Performance: Processes requests sequentially, suitable for low-frequency lookups
 *
 * Thread communication protocol:
 * 1. Main thread sends MSGQ_DNSRESOLVER with IP address (addrf=AF_INET/AF_INET6)
 * 2. DNS thread receives, performs getnameinfo() lookup
 * 3. If successful, sends MSGQ_DNSRESOLVER response with hostname
 * 4. Main thread receives and processes the hostname
 * 5. Shutdown: Main thread sends message with addrf=AF_UNSPEC to terminate thread
 */
void *bsd_dns_resolver_thread_main(void *args)
{
	int msgq_id = msgq_Id;
	MSGQ_DNSRESOLVER request_msg;

	/* Main processing loop */
	while(true)
	{
		MSGQ_DNSRESOLVER response_msg;
		int lookup_success = 0;
		char hostname[NI_MAXHOST];

		/* Receive next DNS resolution request */
		memset(&request_msg, 0, sizeof(request_msg));
		if (msgrcv(msgq_id, &request_msg, sizeof(request_msg.payload),
				   MSGQ_DEST_DNSRESOLVER, 0) <= 0)
		{
			/* Error receiving message or shutdown signal */
			break;
		}

		/* Check for shutdown signal (unspecified address family) */
		if (request_msg.payload.addrf == AF_UNSPEC)
		{
			break;
		}

		/* Prepare response message */
		response_msg = request_msg;
		response_msg.destination = MSGQ_DEST_REPLY - MSGQ_DEST_DNSRESOLVER;
		response_msg.payload.hostname = NULL;

		/* Perform reverse DNS lookup based on address family */
		if (request_msg.payload.addrf == AF_INET)
		{
			/* IPv4 lookup */
			struct sockaddr_in sa = {
				.sin_family = AF_INET,
				.sin_addr = request_msg.payload.ip.v4};

			if (getnameinfo((struct sockaddr *)&sa, sizeof(sa), hostname, sizeof(hostname),
							NULL, 0, NI_NAMEREQD) == 0)
			{
				response_msg.payload.hostname = strdup(hostname);
				lookup_success = (response_msg.payload.hostname != NULL);
			}
		}
		else if (request_msg.payload.addrf == AF_INET6)
		{
			/* IPv6 lookup */
			struct sockaddr_in6 sa6 = {
				.sin6_family = AF_INET6,
				.sin6_addr = request_msg.payload.ip.v6};

			if (getnameinfo((struct sockaddr *)&sa6, sizeof(sa6), hostname, sizeof(hostname),
							NULL, 0, NI_NAMEREQD) == 0)
			{
				response_msg.payload.hostname = strdup(hostname);
				lookup_success = (response_msg.payload.hostname != NULL);
			}
		}

		/* Send response only if lookup was successful */
		if (lookup_success)
		{
			msgsnd(msgq_id, &response_msg, sizeof(response_msg.payload), 0);
		}
	}

	return NULL;
}

/** @brief Process that owns the message queue. Children must not remove it. */
static pid_t msgq_owner = 0;

/**
 * @brief Create the message queue and start the DNS resolver thread.
 *
 * Without them the server still runs, but hostnames are not resolved.
 */
void bsd_dns_start(void)
{
	pthread_t thread;
	sigset_t blocked, previous;
	int err;

	/* Only this process uses the queue: it needs no key, and no other access. */
	msgq_Id = msgget(IPC_PRIVATE, 0600 | IPC_CREAT);

	if (msgq_Id == -1)
	{
		log_perror("DNS", "FAIL", "bsd_dns_start", "msgget");
		return;
	}

	msgq_owner = getpid();

	/* Signals are for the main thread, they must wake up its select(). Those of
	 * a crash stay enabled: they concern the thread that caused them. */
	sigfillset(&blocked);
	sigdelset(&blocked, SIGSEGV);
	sigdelset(&blocked, SIGBUS);
	sigdelset(&blocked, SIGILL);
	sigdelset(&blocked, SIGFPE);
	sigdelset(&blocked, SIGABRT);
	pthread_sigmask(SIG_SETMASK, &blocked, &previous);
	err = pthread_create(&thread, NULL, bsd_dns_resolver_thread_main, NULL);
	pthread_sigmask(SIG_SETMASK, &previous, NULL);

	if (err)
	{
		log_write(LOG_ALWAYS, "DNS", "FAIL", "Cannot start the DNS resolver thread: %s", strerror(err));
		bsd_dns_queue_remove();
		return;
	}

	/* A lookup can take a long time: nothing waits for the end of the thread. */
	pthread_detach(thread);
}

/**
 * @brief Remove the message queue, which also ends the DNS resolver thread.
 *
 * The system keeps the queue after the end of the process, so this must be
 * called before each exit or restart. Safe to call from a signal handler.
 */
void bsd_dns_queue_remove(void)
{
	if (msgq_Id != -1 && msgq_owner == getpid())
	{
		msgctl(msgq_Id, IPC_RMID, NULL);
		msgq_Id = -1;
	}
}

/**
 * @brief Check and report DNS resolver thread status
 *
 * Administrative command to display the current status of the DNS resolver subsystem.
 * Provides information about the DNS resolution thread, message queue status, and
 * basic statistics. This function is intended to be called by administrative commands
 * to monitor the health and performance of the DNS resolution system.
 *
 * @param player The database reference of the player executing the command
 * @param cause The database reference of the object causing the command execution
 * @param key Additional command flags (currently unused)
 *
 * @note This function is a placeholder and does not yet implement actual status reporting.
 * @note Future implementation will include thread health, queue status, and performance metrics
 * @note Requires administrative privileges to access system diagnostics
 *
 * @todo Implement comprehensive DNS resolver status reporting:
 *       - Message queue ID and key validation
 *       - Thread responsiveness and uptime
 *       - Pending request queue length
 *       - Resolution success/failure statistics
 *       - Cache performance metrics
 *       - Error conditions and recovery status
 */
void bsd_dns_status_check(dbref player, dbref cause, int key)
{
	/** @todo Implement DNS resolver status reporting */
	notify(player, "This feature is not currently available.");
}


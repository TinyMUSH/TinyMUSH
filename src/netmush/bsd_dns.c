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

#include <pthread.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <netinet/in.h>
#include <netdb.h>

#define DNS_MAX_REQUESTS 512 /*!< Addresses that can wait. Beyond, they keep their number */

/**
 * @brief An address to look up, then its name
 */
typedef struct dns_entry
{
	struct dns_entry *next;
	struct in_addr ip;
	char *hostname;
} DNS_ENTRY;

/* These lists are shared with the thread: use them with the lock, and never wait while you hold it */
static pthread_mutex_t dns_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t dns_wakeup = PTHREAD_COND_INITIALIZER;
static DNS_ENTRY *dns_requests = NULL; /*!< The first one is being looked up */
static DNS_ENTRY *dns_answers = NULL;
static bool dns_started = false;

/**
 * @brief Thread that looks up the names of the addresses, one after the other
 *
 * A lookup can take several seconds: the game goes on meanwhile. The memory comes from malloc(),
 * because XMALLOC() is only for the main thread.
 */
static void *dns_thread(void *args)
{
	(void)args;

	pthread_mutex_lock(&dns_lock);

	while (true)
	{
		struct sockaddr_in address = {.sin_family = AF_INET};
		char hostname[NI_MAXHOST];
		DNS_ENTRY *entry = NULL;
		bool found = false;

		while (dns_requests == NULL)
		{
			pthread_cond_wait(&dns_wakeup, &dns_lock);
		}

		address.sin_addr = dns_requests->ip;
		pthread_mutex_unlock(&dns_lock);
		found = getnameinfo((struct sockaddr *)&address, sizeof(address), hostname, sizeof(hostname), NULL, 0, NI_NAMEREQD) == 0;
		pthread_mutex_lock(&dns_lock);

		entry = dns_requests;
		dns_requests = entry->next;
		entry->hostname = found ? strdup(hostname) : NULL;

		if (entry->hostname != NULL)
		{
			entry->next = dns_answers;
			dns_answers = entry;
		}
		else
		{
			free(entry);
		}
	}

	return NULL;
}

/**
 * @brief Ask for the name of an address. Never waits.
 *
 * bsd_dns_answer() gives the name later, if there is one.
 */
void bsd_dns_request(struct in_addr ip)
{
	DNS_ENTRY **last = &dns_requests;
	int count = 0;

	if (!dns_started)
	{
		return;
	}

	pthread_mutex_lock(&dns_lock);

	/* One request is enough for all the connections of an address */
	while (*last != NULL && (*last)->ip.s_addr != ip.s_addr)
	{
		last = &(*last)->next;
		count++;
	}

	if (*last == NULL && count < DNS_MAX_REQUESTS && (*last = calloc(1, sizeof(DNS_ENTRY))) != NULL)
	{
		(*last)->ip = ip;
		pthread_cond_signal(&dns_wakeup);
	}

	pthread_mutex_unlock(&dns_lock);
}

/**
 * @brief Take the next name that was found. Never waits.
 *
 * @param ip Receives the address
 * @return Its name, to release with free(), or NULL if there is no answer
 */
char *bsd_dns_answer(struct in_addr *ip)
{
	DNS_ENTRY *entry = NULL;
	char *hostname = NULL;

	pthread_mutex_lock(&dns_lock);

	if ((entry = dns_answers) != NULL)
	{
		dns_answers = entry->next;
	}

	pthread_mutex_unlock(&dns_lock);

	if (entry != NULL)
	{
		*ip = entry->ip;
		hostname = entry->hostname;
		free(entry);
	}

	return hostname;
}

/**
 * @brief Start the thread. If it cannot start, the addresses keep their number.
 */
void bsd_dns_start(void)
{
	pthread_t thread;
	sigset_t blocked, previous;
	int err;

	/* Signals are for the main thread, they must wake up its select(). Those of
	 * a crash stay enabled: they concern the thread that caused them. */
	sigfillset(&blocked);
	sigdelset(&blocked, SIGSEGV);
	sigdelset(&blocked, SIGBUS);
	sigdelset(&blocked, SIGILL);
	sigdelset(&blocked, SIGFPE);
	sigdelset(&blocked, SIGABRT);
	pthread_sigmask(SIG_SETMASK, &blocked, &previous);
	err = pthread_create(&thread, NULL, dns_thread, NULL);
	pthread_sigmask(SIG_SETMASK, &previous, NULL);

	if (err)
	{
		log_write(LOG_ALWAYS, "DNS", "FAIL", "Cannot start the DNS resolver thread: %s", strerror(err));
		return;
	}

	/* A lookup can take a long time: nothing waits for the end of the thread. */
	pthread_detach(thread);
	dns_started = true;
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

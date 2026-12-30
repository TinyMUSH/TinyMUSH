/**
 * @file net_session.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Connections, whatever their protocol
 * @ingroup net
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 * A session is a connection to the game: logins, permissions, quotas and
 * timeouts do not depend on its protocol. The protocol, Telnet or the one of a
 * module, reads its input and sends its output. A module can also ask the main
 * loop to watch a descriptor.
 *
 * See docs/Code/MODULES.md.
 */

#include "config.h"

#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <string.h>
#include <sys/select.h>

/** @brief Output waiting for a client that does not read it, before we give up */
#define SESSION_OUTPUT_LIMIT (4 * 1024 * 1024)

/** @brief A descriptor watched for a module */
typedef struct fd_watch
{
	int fd;
	void (*ready)(int fd, void *data);
	void *data;
	struct fd_watch *next;
} FD_WATCH;

static FD_WATCH *watches = NULL;

/**
 * @brief Choose if a descriptor stays open when this process runs another program
 *
 * Only the new server of a restart needs it: a program that we run must not keep it.
 *
 * @param fd   Descriptor
 * @param keep Keep it open
 */
bool session_keep(int fd, bool keep)
{
	return fcntl(fd, F_SETFD, keep ? 0 : FD_CLOEXEC) >= 0;
}

/** @brief Prepare a descriptor for the main loop */
static bool _session_fd_prepare(int fd)
{
	int flags = 0;

	/* select() cannot watch a higher descriptor */
	if (fd < 0 || fd >= FD_SETSIZE)
	{
		return false;
	}

	if ((flags = fcntl(fd, F_GETFL)) < 0 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0 || !session_keep(fd, false))
	{
		log_perror("NET", "FAIL", "_session_fd_prepare", "fcntl");
		return false;
	}

	if (fd >= maxd)
	{
		maxd = fd + 1;
	}

	return true;
}

/**
 * @brief Call a function each time a descriptor can be read.
 *
 * The descriptor becomes non-blocking and is closed by a restart.
 *
 * @param fd    Descriptor to watch
 * @param ready Function to call, from the main loop
 * @param data  Passed to the function
 * @return false if this descriptor cannot be watched
 */
bool fd_watch_add(int fd, void (*ready)(int fd, void *data), void *data)
{
	FD_WATCH *watch = NULL;

	if (!ready || !_session_fd_prepare(fd))
	{
		return false;
	}

	fd_watch_remove(fd);
	watch = XMALLOC(sizeof(FD_WATCH), "watch");
	watch->fd = fd;
	watch->ready = ready;
	watch->data = data;
	watch->next = watches;
	watches = watch;
	return true;
}

/**
 * @brief Stop watching a descriptor. Call it before closing the descriptor.
 *
 * @param fd Descriptor
 */
void fd_watch_remove(int fd)
{
	for (FD_WATCH **link = &watches; *link; link = &(*link)->next)
	{
		if ((*link)->fd == fd)
		{
			FD_WATCH *watch = *link;
			*link = watch->next;
			XFREE(watch);
			return;
		}
	}
}

/** @brief Main loop: add the watched descriptors to the set for select() */
void fd_watch_prepare(fd_set *input_set)
{
	for (FD_WATCH *watch = watches; watch; watch = watch->next)
	{
		FD_SET(watch->fd, input_set);

		/* The main loop resets maxd when it starts */
		if (watch->fd >= maxd)
		{
			maxd = watch->fd + 1;
		}
	}
}

/** @brief Main loop: call the functions of the descriptors that are ready */
void fd_watch_dispatch(fd_set *input_set)
{
	FD_WATCH *watch = watches;

	while (watch)
	{
		int fd = watch->fd;

		if (FD_ISSET(fd, input_set))
		{
			FD_CLR(fd, input_set);
			watch->ready(fd, watch->data);
			watch = watches; /* The list may have changed */
		}
		else
		{
			watch = watch->next;
		}
	}
}

/**
 * @brief Add a connection, logged out, to those of the game
 *
 * @param fd      Descriptor
 * @param handler Functions of the protocol
 * @param data    What the protocol keeps
 */
static DESC *_session_add(int fd, const SESSION_HANDLER *handler, void *data)
{
	DESC *d = XMALLOC(sizeof(DESC), "d");

	ndescriptors++;
	d->descriptor = fd;
	d->handler = handler;
	d->session_data = data;
	d->connected_at = time(NULL);
	d->retries_left = mushconf.retry_limit;
	d->timeout = mushconf.idle_timeout;
	d->quota = mushconf.cmd_quota_max;

	if (descriptor_list)
	{
		descriptor_list->prev = &d->next;
	}

	d->next = descriptor_list;
	d->prev = &descriptor_list;
	descriptor_list = d;
	return d;
}

/**
 * @brief Open a session on a connected descriptor.
 *
 * It starts logged out. From here on the server closes the descriptor.
 *
 * @param fd      Descriptor of the client
 * @param addr    Origin, shown to wizards by WHO and in the logs
 * @param handler Functions of the module, must stay valid
 * @param data    Data of the module, in d->session_data
 * @return The session, or NULL if it is refused: then the caller closes fd
 */
DESC *session_open(int fd, const char *addr, const SESSION_HANDLER *handler, void *data)
{
	DESC *d = NULL;

	if (!handler || !handler->input || !handler->output || ndescriptors >= FD_SETSIZE - 32 || !_session_fd_prepare(fd))
	{
		return NULL;
	}

	d = _session_add(fd, handler, data);
	XSTRNCPY(d->addr, addr, sizeof(d->addr) - 1);
	log_write(LOG_NET, "NET", "CONN", "[%d/%s] %s session opened", d->descriptor, d->addr, handler->name);
	return d;
}

/**
 * @brief Open a session for a client that comes from the network: the rules on the sites apply to it
 *
 * @param fd      Descriptor of the client
 * @param address Its address
 * @param port    Its port, for the log
 * @param handler Functions of the protocol, must stay valid
 * @param data    Data of the protocol, in d->session_data
 * @return The session, or NULL if it is refused: then the caller closes fd
 */
DESC *session_open_from(int fd, const struct in6_addr *address, unsigned int port, const SESSION_HANDLER *handler, void *data)
{
	DESC *d = NULL;
	char addr[INET6_ADDRSTRLEN];

	address_text(address, addr);

	if (site_check(address, mushstate.access_list) & H_FORBIDDEN)
	{
		log_write(LOG_NET | LOG_SECURITY, "NET", "SITE", "[%d/%s] Connection refused.  (Remote port %u)", fd, addr, port);
		return NULL;
	}

	if (!_session_fd_prepare(fd))
	{
		return NULL;
	}

	/* Ask DNS Resolver for hostname */
	bsd_dns_request(address);
	log_write(LOG_NET, "NET", "CONN", "[%d/%s] Connection opened (remote port %u)", fd, addr, port);
	d = _session_add(fd, handler, data);
	d->address = *address;
	d->host_info = session_site(d);
	XSTRNCPY(d->addr, addr, sizeof(d->addr) - 1);
	return d;
}

/** @brief What the rules on the sites say of a session: 0 if it does not come from the network */
int session_site(DESC *d)
{
	return IN6_IS_ADDR_UNSPECIFIED(&d->address) ? 0 : site_check(&d->address, mushstate.access_list) | site_check(&d->address, mushstate.suspect_list);
}

/**
 * @brief Send a text that waits for an answer on the same line
 *
 * @param d    Connection
 * @param text Text
 */
void session_prompt(DESC *d, const char *text)
{
	if (d->handler->prompt && !(d->flags & DS_CLOSED))
	{
		d->handler->prompt(d, text);
	}
	else
	{
		queue_write(d, text, (int)strlen(text));
	}
}

/**
 * @brief Hide the next line typed, because it is a password, or show what is typed again
 *
 * @param d      Connection
 * @param hidden Hide it, or show it
 */
void session_hide(DESC *d, bool hidden)
{
	if (d->handler->hide && !(d->flags & DS_CLOSED))
	{
		d->handler->hide(d, hidden);
	}
}

/**
 * @brief Queue a command, as if it was typed on this connection.
 *
 * It runs from the main loop, between command_begin() and command_end().
 *
 * @param d       Session
 * @param command One line, without its end
 * @return false if the command is too long
 */
bool session_command(DESC *d, const char *command)
{
	size_t len = strlen(command);

	if (len >= sizeof(((CBLK *)NULL)->cmd))
	{
		return false;
	}

	d->input_size += len + 1;
	d->input_tot += len + 1;
	save_command(d, command);
	return true;
}

/**
 * @brief Let the module run a command that it queued, instead of the game.
 *
 * The limits on functions and processor time are the ones of a command.
 *
 * @param d       Session, or an ordinary connection
 * @param command Command
 * @return false if the game must run it
 */
bool session_run_command(DESC *d, const char *command)
{
	bool done = false;
	char *cmdsave = mushstate.debug_cmd, *name = NULL;
	dbref player = d->player;

	if (!d->handler->command)
	{
		return false;
	}

	restore_global_regs("session_run_command", NULL);
	mushstate.debug_cmd = (char *)"< session_run_command >";
	mushstate.curr_cmd = (char *)command;
	mushstate.curr_player = player;
	mushstate.curr_enactor = player;
	mushstate.cmd_invk_ctr = 0;
	mushstate.func_nest_lev = 0;
	mushstate.func_invk_ctr = 0;
	mushstate.slave_waited = 0;
	mushstate.f_limitmask = 0;
	mushstate.ntfy_nest_lev = 0;
	mushstate.lock_nest_lev = 0;

	if (mushconf.func_cpu_lim > 0)
	{
		mushstate.cputime_base = clock();
	}

	/* The command can close the session */
	done = d->handler->command(d, command);

	if (done)
	{
		if (desc_is_active(d))
		{
			d->command_count++;
		}

		name = log_getname(player);
		char *text = log_command_text(command);
		log_write(log_command_key(player), "CMD", Suspect(player) ? "SUSP" : "ALL", "%s entered: %s", name, text);
		XFREE(text);
		XFREE(name);
	}

	mushstate.curr_cmd = (char *)"";
	mushstate.debug_cmd = cmdsave;
	return done;
}

/**
 * @brief Send data to the client, as is.
 *
 * All or nothing: if the client does not read its output, the session is
 * closed instead of losing a part of it.
 *
 * @param d    Session
 * @param data Data
 * @param len  Length
 * @return false if the data was not sent
 */
bool session_write(DESC *d, const char *data, size_t len)
{
	if (d->close_reason)
	{
		return false;
	}

	if (len > SESSION_OUTPUT_LIMIT || (size_t)d->output_size + len > SESSION_OUTPUT_LIMIT)
	{
		log_write(LOG_PROBLEMS, "NET", "WRITE", "[%d/%s] The client does not read its output, closing", d->descriptor, d->addr);
		session_close(d, R_SOCKDIED);
		return false;
	}

	queue_raw(d, data, (int)len);
	return true;
}

/**
 * @brief Close a session, at the next turn of the main loop.
 *
 * So it is safe from any function of the module.
 *
 * @param d      Session
 * @param reason R_QUIT, R_SOCKDIED...
 */
void session_close(DESC *d, int reason)
{
	if (!d->close_reason)
	{
		d->close_reason = reason;
	}
}

/** @brief Main loop: close what must be, and send what waits for a line end */
void session_update_all(void)
{
	for (DESC *d = descriptor_list, *dnext = NULL; d; d = dnext)
	{
		dnext = d->next;

		if (d->close_reason)
		{
			int reason = d->close_reason;

			d->close_reason = 0; /* The module can still say goodbye */
			bsd_conn_shutdown(d, reason);

			/* Announcing it can close others */
			if (dnext && !desc_is_active(dnext))
			{
				dnext = descriptor_list;
			}
		}
		else if (d->handler->flush)
		{
			d->handler->flush(d);
		}
	}
}

/** @brief Close the sessions that a restart cannot keep: the state of their module is lost */
void session_close_all(int reason)
{
	DESC *d = descriptor_list;

	while (d)
	{
		if (!d->handler->terminal)
		{
			bsd_conn_shutdown(d, reason);
			d = descriptor_list;
		}
		else
		{
			d = d->next;
		}
	}
}

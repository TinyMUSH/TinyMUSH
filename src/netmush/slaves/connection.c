/**
 * @file connection.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Common part of the connection slaves: clients, connections to the game, main loop
 * @ingroup slaves
 * @version 4.0
 *
 * The game starts these slaves, see messages.h. They know nothing of the game: they carry lines
 * and texts. They read and write no file, except the sounds of api.c, and stop when the game stops.
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#include "config.h"

#include "connection.h"
#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"
#include "messages.h"

#include <arpa/inet.h>
#include <errno.h>
#include <limits.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/uio.h>
#include <unistd.h>

#define CLIENT_WAITING 65536	  /*!< Bytes waiting for a client: over this, the text stays in the game, with its limits */
#define LOCAL_BUFFER 262144		  /*!< Size asked for the buffers of the connections to the game: its last text must fit */
#define MAX_MESSAGE 256			  /*!< A longer message of the game is dropped */
#define LAST_TEXT_TIME 30		  /*!< Seconds that a client has to read its last text, once the game closed it */
#define STOP_TIME 5				  /*!< The same, when the slave stops */
#define HOLD_TIME 50 /*!< Milliseconds to wait for the end of a line: the game sends its texts in blocks, which can cut one */
#define FINISH_TIME 2 /*!< The same for a client that has to close the connection itself, once it has everything */
#define FIRST_CLIENT 2			  /*!< Place of the first client in the list for poll() */
#define ACCEPT_AT_ONCE 16		  /*!< New clients accepted before the others are served */
#define START_TIME 10			  /*!< Seconds that a client has to call open_game(), with opens_later */
#define MAX_STARTING 200		  /*!< Clients that did not do it yet: the next ones are refused */
#define MAX_STARTING_ADDRESS 20	  /*!< The same for one address */

bool utf8_mode = false;

static CLIENT *clients = NULL;
static size_t client_count = 0;
/* No client before the game sent both */
static bool charset_known = false;
static bool prepared = false; /*!< The values that the protocol needs */
static bool stopping = false; /*!< The game closed the control connection */
static time_t accept_at = 0;  /*!< No new client before this time: there was no descriptor left */

/** @brief A client that the game does not know yet */
static struct
{
	int client;
	int game; /*!< Our end of its connection */
	int end;  /*!< The end for the game */
	char message[CONTROL_SIZE];
} opening = {.client = -1};

/** @brief Seconds of a clock that nobody can change, to measure times */
static time_t clock_now(void)
{
	struct timespec now;

	clock_gettime(CLOCK_MONOTONIC, &now);
	return now.tv_sec;
}

/** @brief The same in milliseconds */
static long clock_precise(void)
{
	struct timespec now;

	clock_gettime(CLOCK_MONOTONIC, &now);
	return (long)now.tv_sec * 1000 + now.tv_nsec / 1000000;
}

/** @brief Number of bytes that a buffer keeps */
static size_t waiting(const BUFFER *buffer)
{
	return buffer->end - buffer->start;
}

/**
 * @brief Add bytes to a buffer, which grows as needed
 *
 * @param buffer Buffer
 * @param data   Data
 * @param size   Its size
 */
static void append(BUFFER *buffer, const char *data, size_t size)
{
	if (buffer->room - buffer->end < size)
	{
		size_t used = waiting(buffer), room = buffer->room ? buffer->room : 1024;

		while (room < used + size)
		{
			room *= 2;
		}

		if (room > buffer->room)
		{
			char *larger = allocate(room);

			if (used)
			{
				memcpy(larger, buffer->data + buffer->start, used);
			}

			free(buffer->data);
			buffer->data = larger;
			buffer->room = room;
		}
		else
		{
			memmove(buffer->data, buffer->data + buffer->start, used);
		}

		buffer->start = 0;
		buffer->end = used;
	}

	if (size)
	{
		memcpy(buffer->data + buffer->end, data, size);
		buffer->end += size;
	}
}

/** @brief Empty a buffer, and free its memory */
static void discard(BUFFER *buffer)
{
	free(buffer->data);
	memset(buffer, 0, sizeof(*buffer));
}

/** @brief Tell if an error only means that the call must be done again later */
static bool is_temporary(int error)
{
	return error == EAGAIN || error == EWOULDBLOCK || error == EINTR;
}

/**
 * @brief Write what waits. Returns false after an error
 *
 * @param fd     Descriptor
 * @param buffer Buffer
 */
static bool flush(int fd, BUFFER *buffer)
{
	while (waiting(buffer))
	{
		ssize_t written = write(fd, buffer->data + buffer->start, waiting(buffer));

		if (written < 0)
		{
			return is_temporary(errno);
		}

		buffer->start += (size_t)written;
	}

	/* Most clients wait for nothing: keep no memory for them */
	discard(buffer);
	return true;
}

/**
 * @brief Add bytes that go to a client as they are
 *
 * @param c    Client
 * @param data Data
 * @param size Its size
 */
void add_client_bytes(CLIENT *c, const char *data, size_t size)
{
	append(&c->to_client, data, size);
}

/**
 * @brief Send bytes to a client
 *
 * @param c    Client
 * @param data Data
 * @param size Its size
 */
void send_client(CLIENT *c, const char *data, size_t size)
{
	if (c->client >= 0 && protocol.pack)
	{
		protocol.pack(c, data, size, false);
	}
	else if (c->client >= 0)
	{
		append(&c->to_client, data, size);
	}
}

/** @brief Call a function for each client */
void for_each_client(void (*use)(CLIENT *c, const char *value), const char *value)
{
	for (CLIENT *c = clients; c; c = c->next)
	{
		use(c, value);
		c->again = protocol.exchange && waiting(&c->to_client);
	}
}

/**
 * @brief Send a line to the game, about a client
 *
 * @param c      Client
 * @param type   MESSAGE_*
 * @param format As printf()
 */
void send_game(CLIENT *c, char type, const char *format, ...)
{
	char line[MAX_MESSAGE];
	va_list ap;

	line[0] = type;
	va_start(ap, format);
	vsnprintf(line + 1, sizeof(line) - 2, format, ap);
	va_end(ap);
	strcat(line, "\n");
	append(&c->to_game, line, strlen(line));
}

/**
 * @brief Send to the game a line that a player typed
 *
 * @param c    Client
 * @param line Line
 */
void send_line(CLIENT *c, const char *line)
{
	char start[64];

	append(&c->to_game, start, (size_t)snprintf(start, sizeof(start), "%c%u %u ", LINE_TYPED, c->received, c->lost));
	append(&c->to_game, line, strlen(line));
	append(&c->to_game, "\n", 1);
	c->received = c->lost = 0;
}

/**
 * @brief Send to the game a line whose text can be longer than the ones of send_game()
 *
 * @param c    Client
 * @param type MESSAGE_*
 * @param text Text
 */
void send_text_line(CLIENT *c, char type, const char *text)
{
	append(&c->to_game, &type, 1);
	append(&c->to_game, text, strlen(text));
	append(&c->to_game, "\n", 1);
}

/** @brief For the protocols whose library does not accept the headers of the server */
bool is_utf8(const char *text)
{
	return utf8_is_ascii(text) || utf8_is_valid(text);
}

/**
 * @brief Text that waits for the client: for exchange()
 *
 * @param c    Client
 * @param data Gets the text
 */
size_t client_waiting(CLIENT *c, const char **data)
{
	*data = c->to_client.data + c->to_client.start;
	return waiting(&c->to_client);
}

/**
 * @brief exchange() sent bytes of this text
 *
 * @param c    Client
 * @param size Its size
 */
void client_sent(CLIENT *c, size_t size)
{
	c->to_client.start += size;

	if (!waiting(&c->to_client))
	{
		discard(&c->to_client);
	}
}

/**
 * @brief Make a descriptor never wait, and not go to other programs
 *
 * @param fd Descriptor
 * @return false after an error
 */
static bool prepare(int fd)
{
	return fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK) >= 0 && fcntl(fd, F_SETFD, FD_CLOEXEC) >= 0;
}

/**
 * @brief Close our copy of the end of the game
 *
 * macOS can shut a connection whose only copy is still on its way to another process. With this copy,
 * we do not see that the game closed the connection.
 */
static void close_copy(CLIENT *c)
{
	if (c->copy >= 0)
	{
		close(c->copy);
		c->copy = -1;
	}
}

/** @brief Close the connection with the client. What it did not receive yet is lost */
static void close_client(CLIENT *c)
{
	if (c->client >= 0)
	{
		shutdown(c->client, SHUT_RDWR);
		close(c->client);
		c->client = -1;
	}

	c->client_ended = true;
	discard(&c->to_client);
}

/** @brief Close the connection with the game */
static void close_game(CLIENT *c)
{
	close_copy(c);

	if (c->game >= 0)
	{
		close(c->game);
		c->game = -1;
	}

	c->game_ended = true;
	discard(&c->to_game);
}

/**
 * @brief Send the texts and the messages of the game to the protocol
 *
 * @param c    Client
 * @param data Bytes, with room for one more after them. This function changes them
 * @param size Their number
 * @param more There is more to read: do not cut a line if it is possible
 * @return size_t Bytes at the end that are not complete: keep them for the next time
 */
static size_t read_text(CLIENT *c, char *data, size_t size, bool more)
{
	char *end = data + size;

	*end = '\0';

	while (data < end)
	{
		size_t length = strlen(data);

		if (data + length == end)
		{
			/* The last text: a character, or a letter and its accents, can come in two parts */
			char *last = more ? strrchr(data, '\n') : NULL;
			bool part = last || (more && protocol.whole_lines && length < CLIENT_READ);
			size_t kept = last ? (size_t)(end - last) - 1 : part ? length : (utf8_mode && !c->game_ended) ? utf8_unfinished(data, end) : 0;

			c->held = (part && kept && protocol.whole_lines) ? clock_precise() + HOLD_TIME : 0;

			if (kept)
			{
				char first = end[-(ptrdiff_t)kept];

				end[-(ptrdiff_t)kept] = '\0';
				protocol.text(c, data);
				end[-(ptrdiff_t)kept] = first;
			}
			else
			{
				protocol.text(c, data);
			}

			return kept;
		}

		if (length)
		{
			protocol.text(c, data);
			data += length;
		}

		/* A message: another one can start before its end, if a restart cut it */
		char *start = data + 1, *stop = start;

		while (stop < end && *stop && *stop != '\n')
		{
			stop++;
		}

		if (stop == end)
		{
			return (end - data > MAX_MESSAGE) ? 0 : (size_t)(end - data);
		}

		if (*stop == '\n')
		{
			*stop = '\0';

			if (*start == MESSAGE_RECEIVED)
			{
				close_copy(c);
			}
			else if (*start)
			{
				protocol.message(c, *start, start + 1);
			}

			stop++;
		}

		data = stop;
	}

	return 0;
}

/**
 * @brief Give the text that waited for the end of its line, or for the other bytes of a character
 *
 * @param c    Client
 * @param more Bytes that came
 * @param size How many
 * @param part It is not the end of the text
 */
static void use_text(CLIENT *c, const char *more, size_t size, bool part)
{
	size_t total = c->text_size + size, kept = 0;
	long held = c->held;
	char *data = allocate(total + 1);

	if (c->text_size)
	{
		memcpy(data, c->text, c->text_size);
	}

	if (size)
	{
		memcpy(data + c->text_size, more, size);
	}

	free(c->text);
	c->text = NULL;
	c->held = 0;
	kept = read_text(c, data, total, part);

	/* A text without an end that grows slowly must not wait forever */
	if (c->held && held && kept == total)
	{
		c->held = held;
	}

	c->text_size = c->game_ended ? 0 : kept;

	if (c->text_size)
	{
		c->text = allocate(kept);
		memcpy(c->text, data + total - kept, kept);
	}

	free(data);
}

/** @brief Read what the game sent for a client */
static void read_game(CLIENT *c)
{
	static char data[CLIENT_READ];
	ssize_t got = read(c->game, data, sizeof(data));

	if (got < 0 && is_temporary(errno))
	{
		return;
	}

	if (got <= 0)
	{
		/* Bytes that will never be complete */
		got = 0;
		c->game_ended = true;
	}

	use_text(c, data, (size_t)got, got == CLIENT_READ || (got && protocol.whole_lines));

	if (c->game_ended)
	{
		close_game(c);
		c->client_ended = true;
		c->deadline = clock_now() + (stopping ? STOP_TIME : LAST_TEXT_TIME);
	}
}

/** @brief Read what a client sent */
static void read_client(CLIENT *c)
{
	static char data[CLIENT_READ];
	ssize_t got = read(c->client, data, sizeof(data));

	if (got < 0 && is_temporary(errno))
	{
		return;
	}

	if (got <= 0)
	{
		/* The game still runs the commands that wait, and their answers go to the client if it reads them */
		c->client_ended = true;
		return;
	}

	c->received += (unsigned int)got;
	protocol.input(c, data, (size_t)got);
}

/**
 * @brief Give the end of a connection to the game. Returns false if it must wait
 *
 * @param message_text Message
 * @param end          Descriptor
 */
static bool send_end(char message_text[CONTROL_SIZE], int end)
{
	union
	{
		struct cmsghdr header;
		char room[CMSG_SPACE(sizeof(int))];
	} control = {0};
	struct iovec part = {.iov_base = message_text, .iov_len = CONTROL_SIZE};
	struct msghdr message = {.msg_iov = &part, .msg_iovlen = 1, .msg_control = control.room, .msg_controllen = sizeof(control.room)};
	struct cmsghdr *header = CMSG_FIRSTHDR(&message);

	header->cmsg_level = SOL_SOCKET;
	header->cmsg_type = SCM_RIGHTS;
	header->cmsg_len = CMSG_LEN(sizeof(int));
	memcpy(CMSG_DATA(header), &end, sizeof(int));
	return sendmsg(CONTROL_DESCRIPTOR, &message, 0) >= 0;
}

/** @brief Create a connection to the game: our end, then the one of the game. Returns false if there is no descriptor left */
static bool make_connection(int pair[2])
{
	int room = LOCAL_BUFFER;

	if (socketpair(AF_UNIX, SOCK_STREAM, 0, pair) < 0)
	{
		return false;
	}

	for (int end = 0; end < 2; end++)
	{
		setsockopt(pair[end], SOL_SOCKET, SO_SNDBUF, &room, sizeof(room));
		setsockopt(pair[end], SOL_SOCKET, SO_RCVBUF, &room, sizeof(room));
	}

	return true;
}

/**
 * @brief Write the message that tells the game about a new client
 *
 * @param message Message
 * @param address Address of the client
 * @param port    Its port
 */
static void write_opening(char message[CONTROL_SIZE], const char *address, int port)
{
	memset(message, 0, CONTROL_SIZE);
	snprintf(message, CONTROL_SIZE, "%c%s %d", CONTROL_OPEN, address, port);
}

/**
 * @brief Add a client whose connections are open
 *
 * @param client Descriptor of the client
 * @param game   Descriptor of the connection to the game
 * @param copy   Descriptor of a copy of the connection, for a protocol that needs it
 * @return The client
 */
static CLIENT *add_client(int client, int game, int copy)
{
	CLIENT *c = allocate(sizeof(CLIENT));

	c->copy = copy;
	c->client = client;
	c->game = game;
	c->state = allocate(protocol.state_size);
	c->next = clients;
	clients = c;
	client_count++;

	if (protocol.opened && !protocol.opened(c))
	{
		close_client(c);
		close_game(c);
	}

	return c;
}

/** @brief Give the new client to the game. Returns false if it must wait */
static bool send_opening(void)
{
	int client = opening.client;

	if (!send_end(opening.message, opening.end))
	{
		return false;
	}

	opening.client = -1;
	add_client(client, opening.game, opening.end);
	return true;
}

/** @brief Give a client to the game, or try again later if it cannot take one now */
static void give_client(CLIENT *c)
{
	char message[CONTROL_SIZE];

	if (c->game < 0)
	{
		int pair[2];

		if (!make_connection(pair))
		{
			return;
		}

		c->game = pair[0];
		c->copy = pair[1];
		prepare(c->game);
	}

	write_opening(message, c->address, c->port);

	if (send_end(message, c->copy))
	{
		c->opening = false;
		c->deadline = 0;
	}
}

/** @brief The game must know this client, with its address: for a protocol that opens_later */
void open_game(CLIENT *c)
{
	c->opening = true;
	give_client(c);
}

/** @brief The protocol ends the connection, once what waits for the client is sent */
void end_client(CLIENT *c)
{
	if (c->game >= 0)
	{
		flush(c->game, &c->to_game);
	}

	close_game(c);
	c->opening = false;
	c->client_ended = true;
	give_time(c);
}

/** @brief A client that is not in the game, or not any more, has this time to go on */
void give_time(CLIENT *c)
{
	/* stop() already gave the last moment */
	if (!stopping)
	{
		c->deadline = clock_now() + START_TIME;
	}
}

/** @brief Tell if there are too many clients that the game does not know, or too many from this address */
static bool is_refused(const char *address)
{
	int count = 0, same = 0;

	for (const CLIENT *c = clients; c; c = c->next)
	{
		if ((c->game < 0 && !c->leaving) || c->opening)
		{
			count++;
			same += !strcmp(c->address, address);
		}
	}

	return count >= MAX_STARTING || same >= MAX_STARTING_ADDRESS;
}

/**
 * @brief A new client, for a protocol that opens_later
 *
 * @param fd      Descriptor
 * @param address Its address
 * @param port    Its port
 */
static void start_client(int fd, const char *address, int port)
{
	if (is_refused(address) || !prepare(fd))
	{
		close(fd);
		return;
	}

	CLIENT *c = add_client(fd, -1, -1);

	c->port = port;
	c->deadline = clock_now() + START_TIME;
	snprintf(c->address, sizeof(c->address), "%s", address);
}

/** @brief Forget the client whose connection to the game is not done yet */
static void drop_opening(void)
{
	if (opening.client >= 0)
	{
		close(opening.client);
		close(opening.game);
		close(opening.end);
		opening.client = -1;
	}
}

/** @brief Accept new clients */
static void accept_clients(void)
{
	for (int i = 0; i < ACCEPT_AT_ONCE && opening.client < 0; i++)
	{
		struct sockaddr_in6 address = {0}; /* Large enough for IPv4 */
		socklen_t size = sizeof(address);
		char name[INET6_ADDRSTRLEN] = "";
		int fd = accept(LISTENER_DESCRIPTOR, (struct sockaddr *)&address, &size), pair[2];

		if (fd < 0)
		{
			if (!is_temporary(errno) && errno != ECONNABORTED)
			{
				accept_at = clock_now() + 1;
			}

			return;
		}

		/* The game reads both ways to write an IPv4 address, ::ffff:1.2.3.4 is the one of a port for IPv6 */
		if (address.sin6_family == AF_INET)
		{
			inet_ntop(AF_INET, &((struct sockaddr_in *)&address)->sin_addr, name, sizeof(name));
		}
		else
		{
			inet_ntop(AF_INET6, &address.sin6_addr, name, sizeof(name));
		}

		if (protocol.opens_later)
		{
			start_client(fd, name, ntohs(address.sin6_port));
			continue;
		}

		if (!make_connection(pair))
		{
			close(fd);
			accept_at = clock_now() + 1;
			return;
		}

		write_opening(opening.message, name, ntohs(address.sin6_port));
		opening.client = fd;
		opening.game = pair[0];
		opening.end = pair[1];

		if (!prepare(fd) || !prepare(pair[0]))
		{
			drop_opening();
		}
		else
		{
			send_opening();
		}
	}
}

/** @brief The game is gone, or closes everybody: send the last texts, then stop */
static void stop(void)
{
	time_t end = clock_now() + STOP_TIME;

	stopping = true;
	close(LISTENER_DESCRIPTOR);
	close(CONTROL_DESCRIPTOR);
	drop_opening();

	for (CLIENT *c = clients; c; c = c->next)
	{
		c->deadline = end;
		close_copy(c);
	}
}

/** @brief Use a value that the game sent */
static void use_value(const char *name, char *value)
{
	if (!strcmp(name, VALUE_CHARSET))
	{
		utf8_mode = value && !strcmp(value, "utf-8");
		charset_known = true;
	}
	else if (protocol.value && protocol.value(name, value))
	{
		prepared = true;
	}
}

/** @brief A client is gone. The game must know it now, as it did with the socket of the client */
static void lose_client(CLIENT *c)
{
	close_client(c);

	if (c->game >= 0)
	{
		flush(c->game, &c->to_game);
		close_game(c);
	}
}

/**
 * @brief Read and write for a client, then close what is finished
 *
 * @param c             Client
 * @param client_events What poll() says of the client
 * @param game_events   What it says of the game
 * @param now           Time
 */
static void serve(CLIENT *c, short client_events, short game_events, time_t now)
{
	if ((game_events & (POLLHUP | POLLERR)) && !c->game_closed)
	{
		/* A client that does not read keeps read_game() from seeing the end: its time starts now */
		c->game_closed = true;

		if (!c->deadline)
		{
			c->deadline = now + LAST_TEXT_TIME;
		}
	}

	if (game_events && c->game >= 0 && waiting(&c->to_client) < CLIENT_WAITING)
	{
		read_game(c);
	}
	else if (c->held && waiting(&c->to_client) < CLIENT_WAITING && clock_precise() >= c->held)
	{
		/* The game does not finish this line now */
		use_text(c, NULL, 0, false);
		game_events = POLLIN; /* There is something to send */
	}

	if (protocol.exchange)
	{
		if (c->client >= 0 && (client_events || game_events || c->again) && !protocol.exchange(c))
		{
			lose_client(c);
		}
	}
	else if (client_events && c->client >= 0 && !c->client_ended && !waiting(&c->to_game))
	{
		read_client(c);
	}

	if (c->game >= 0 && !flush(c->game, &c->to_game))
	{
		/* The game closed it. Its last text can still be read */
		discard(&c->to_game);
		c->client_ended = true;
	}

	if (protocol.pack && c->client >= 0)
	{
		protocol.pack(c, "", 0, true);
	}

	if (!protocol.exchange && c->client >= 0 && !flush(c->client, &c->to_client))
	{
		lose_client(c);
	}

	/* The game sees the end of the client after its last lines */
	if (c->client_ended && c->game >= 0 && !waiting(&c->to_game))
	{
		shutdown(c->game, SHUT_WR);
	}

	bool late = c->deadline && now >= c->deadline;

	if ((c->game_ended && !waiting(&c->to_client) && !c->writing) || late)
	{
		if (protocol.finish && c->client >= 0 && !protocol.finish(c, late))
		{
			if (c->deadline > now + FINISH_TIME)
			{
				c->deadline = now + FINISH_TIME;
			}

			return;
		}

		close_client(c);
		close_game(c);
	}
}

/** @brief Free the clients whose two connections are closed */
static void remove_closed_clients(void)
{
	for (CLIENT **link = &clients; *link;)
	{
		CLIENT *c = *link;

		if (c->client >= 0 || c->game >= 0)
		{
			link = &c->next;
			continue;
		}

		*link = c->next;
		client_count--;
		protocol.closed(c);
		free(c->state);
		free(c->text);
		free(c);
	}
}

/**
 * @brief What to wait for on a descriptor. Nothing: poll() must ignore it, even its errors
 *
 * @param fd     Descriptor
 * @param input  Something to read
 * @param output Something to write
 */
static struct pollfd wait_for(int fd, bool input, bool output)
{
	return (struct pollfd){.fd = (input || output) ? fd : -1, .events = (short)((input ? POLLIN : 0) | (output ? POLLOUT : 0))};
}

/** @brief What to wait for from a client */
static struct pollfd wait_for_client(const CLIENT *c)
{
	if (protocol.exchange)
	{
		/* Always read: even at the end, a client says when it can take more text */
		return wait_for(c->client, c->client >= 0 && !waiting(&c->to_game), c->writing);
	}

	return wait_for(c->client, !c->client_ended && !waiting(&c->to_game), waiting(&c->to_client));
}

/** @brief What to wait for from the game: always its end, even when the client has too much text to take more */
static struct pollfd wait_for_game(const CLIENT *c)
{
	struct pollfd wanted = wait_for(c->game, waiting(&c->to_client) < CLIENT_WAITING, waiting(&c->to_game));

	if (wanted.fd < 0 && !c->game_closed)
	{
		/* Without events, poll() only tells that it is closed */
		wanted.fd = c->game;
	}

	return wanted;
}

/**
 * @brief Wait for the network, and give what comes to the protocol, until the game asks to stop and the last client
 * leaves
 */
static void main_loop(void)
{
	struct pollfd *list = NULL;
	size_t room = 0;

	while (!stopping || clients)
	{
		size_t count = FIRST_CLIENT;
		time_t now = clock_now();
		bool wake = opening.client >= 0 || accept_at > now, again = false;
		long hold = LONG_MAX;

		if (room < FIRST_CLIENT + 2 * client_count)
		{
			room = 2 * (FIRST_CLIENT + 2 * client_count);
			free(list);
			list = allocate(room * sizeof(struct pollfd));
		}

		list[0] = wait_for(CONTROL_DESCRIPTOR, !stopping, false);
		list[1] = wait_for(LISTENER_DESCRIPTOR, !stopping && charset_known && prepared && opening.client < 0 && accept_at <= now, false);

		for (CLIENT *c = clients; c; c = c->next)
		{
			list[count++] = wait_for_client(c);
			list[count++] = wait_for_game(c);
			wake |= c->deadline != 0 || c->opening;
			again |= c->again && c->client >= 0 && !waiting(&c->to_game);

			if (c->held && waiting(&c->to_client) < CLIENT_WAITING)
			{
				long left = c->held - clock_precise();

				hold = (left < 0) ? 0 : (left < hold) ? left : hold;
			}
		}

		if (poll(list, (nfds_t)count, again ? 0 : hold < LONG_MAX ? (int)hold : wake ? 1000 : -1) < 0 && errno != EINTR)
		{
			break;
		}

		now = clock_now();
		count = FIRST_CLIENT;

		/* First: a player that the game disconnects when it stops must not find the port still open */
		if (list[0].revents && !control_read(use_value))
		{
			stop();
		}

		for (CLIENT *c = clients; c; c = c->next, count += 2)
		{
			if (c->opening && !stopping)
			{
				give_client(c);
			}

			serve(c, list[count].revents, list[count + 1].revents, now);
		}

		remove_closed_clients();

		if (!stopping && opening.client >= 0)
		{
			send_opening();
		}

		if (!stopping && list[1].revents)
		{
			accept_clients();
		}
	}

	free(list);
}

/** @brief Start of a connection slave. The game gives it the control connection and the port, already open */
int main(int argc, char *argv[])
{
	if (!control_start(argc, argv) || !prepare(CONTROL_DESCRIPTOR) || !prepare(LISTENER_DESCRIPTOR))
	{
		return EXIT_FAILURE;
	}

	control_ask(VALUE_CHARSET);
	prepared = !protocol.start;

	if (protocol.start)
	{
		protocol.start();
	}

	main_loop();
	return EXIT_SUCCESS;
}

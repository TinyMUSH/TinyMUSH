/**
 * @file net_programs.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Connection programs: start, control connection, and the sessions of their clients
 * @version 4.0
 *
 * Each protocol of the players has its own program, in src/connections. The game starts it, gives it
 * the socket of the port, and starts it again if it stops. See src/connections/messages.h.
 *
 * @copyright Copyright (C) 1989-2026 TinyMUSH development team.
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
#include "../connections/messages.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <signal.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/uio.h>
#include <unistd.h>

#define TELNET_PROGRAM "mush-telnet"
#define FREE_DESCRIPTORS 32	  /*!< Kept for the database, the logs, the backups... */
#define FIRST_FREE_CHILD 10	  /*!< Over the descriptors that a program inherits */
#define LAST_CHILD 65536	  /*!< Last descriptor to close one by one, on a system without close_range() */
#define SHORT_RUN 60		  /*!< A program that runs less than these seconds waits before the next start */
#define LONGEST_WAIT 60		  /*!< Seconds */

/** @brief State of the program */
static struct
{
	int control;	/*!< Control connection, or -1 */
	time_t started; /*!< Last start */
	time_t next;	/*!< Do not start before */
	int wait;		/*!< Seconds of the last wait */
	char *version;	/*!< The program that runs: see program_version() */
} telnet = {.control = -1};

/** @brief State of a session: what was read of a line that is not complete, or NULL */
typedef struct
{
	char *start;
} PROGRAM_SESSION;

/** @brief Keep the name of a client and what it can do. The softcode reads it: refuse a name that the program must not send */
static void set_terminal(DESC *d, int colors, const char *name)
{
	size_t size = strlen(name);

	if (size >= TERMINAL_NAME_SIZE || strspn(name, TERMINAL_NAME_CHARACTERS) != size)
	{
		return;
	}

	d->terminal_colors = colors;
	XFREE(d->terminal_name);
	d->terminal_name = size ? XSTRDUP(name, "d->terminal_name") : NULL;
}

/** @brief Read a line of a program about a client */
static void read_line(DESC *d, char *line)
{
	unsigned int received = 0, lost = 0;
	int start = 0, width = 0, height = 0, colors = 0;

	switch (*line)
	{
	case LINE_TYPED:
		if (sscanf(line + 1, "%9u %9u%n", &received, &lost, &start) != 2 || line[1 + start] != ' ')
		{
			return;
		}

		line += start + 2;

		if (strlen(line) >= sizeof(((CBLK *)NULL)->cmd))
		{
			return;
		}

		/* The program already did it. If it is wrong, the texts of the game must stay valid */
		if (mushconf.charset == CHARSET_UTF8 && !utf8_is_ascii(line) && !utf8_is_valid(line))
		{
			return;
		}

		d->input_tot += (int)received;
		d->input_lost += (int)lost;
		d->input_size += (int)strlen(line) + 1;
		save_command(d, line);
		break;

	case LINE_CHARSET:
		d->flags &= ~(DS_LATIN1 | DS_ASCII);
		d->flags |= (line[1] == '0' + CLIENT_LATIN1) ? DS_LATIN1 : (line[1] == '0' + CLIENT_ASCII) ? DS_ASCII : 0;
		break;

	case LINE_SCREEN:
		if (sscanf(line + 1, "%5d %5d", &width, &height) == 2 && width >= 0 && height >= 0)
		{
			d->width = width;
			d->height = height;
		}
		break;

	case LINE_TERMINAL:
		if (sscanf(line + 1, "%5d %n", &colors, &start) == 1)
		{
			set_terminal(d, colors, line + 1 + start);
		}
		break;

	case LINE_LOG:
		log_write(LOG_NET, "NET", "TELNEG", "[%d] %.200s", d->descriptor, line + 1);
		break;
	}
}

/** @brief Read the lines of a program about a client */
static bool program_input(DESC *d)
{
	PROGRAM_SESSION *session = (PROGRAM_SESSION *)d->session_data;
	size_t kept = session->start ? strlen(session->start) : 0;
	char *data = XMALLOC(kept + LBUF_SIZE + 1, "data");
	ssize_t got = read(d->descriptor, data + kept, LBUF_SIZE);

	if (got <= 0 || kept > 2 * LBUF_SIZE)
	{
		bool later = got < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR);

		XFREE(data);
		return later;
	}

	if (kept)
	{
		XMEMCPY(data, session->start, kept);
		XFREE(session->start);
		session->start = NULL;
	}

	char *line = data, *end = data + kept + got, *stop = NULL;

	*end = '\0';

	while ((stop = memchr(line, '\n', (size_t)(end - line))) != NULL)
	{
		*stop = '\0';
		read_line(d, line);
		line = stop + 1;
	}

	if (line < end)
	{
		session->start = XSTRDUP(line, "session->start");
	}

	XFREE(data);
	return true;
}

/** @brief Send text to a client. The byte 0 starts a message: a text cannot have it */
static void program_output(DESC *d, const char *data, size_t len)
{
	while (len)
	{
		size_t part = strnlen(data, len);

		queue_raw(d, data, (int)part);

		if (part == len)
		{
			return;
		}

		data += part + 1;
		len -= part + 1;
	}
}

static void send_message(DESC *d, char type, const char *content)
{
	char message[SBUF_SIZE];

	queue_raw(d, message, XSNPRINTF(message, sizeof(message), "%c%c%s\n", 0, type, content));
}

static void program_prompt(DESC *d, const char *text)
{
	queue_write(d, text, (int)strlen(text));
	send_message(d, MESSAGE_PROMPT, "");
}

static void program_hide(DESC *d, bool hidden)
{
	send_message(d, MESSAGE_HIDE, hidden ? "1" : "0");
}

/** @brief Name of the character set of a client, once changed if there is a name */
static const char *program_charset(DESC *d, const char *name)
{
	if (*name)
	{
		int charset = utf8_find_charset(name, strlen(name));
		char content[2] = "";

		if (charset < 0)
		{
			return NULL;
		}

		content[0] = (char)('0' + charset);
		d->flags = (d->flags & ~(DS_LATIN1 | DS_ASCII)) | ((charset == CLIENT_LATIN1) ? DS_LATIN1 : (charset == CLIENT_ASCII) ? DS_ASCII : 0);
		send_message(d, MESSAGE_CHARSET, content);
	}

	return (d->flags & DS_LATIN1) ? "Latin-1" : (d->flags & DS_ASCII) ? "ASCII" : "UTF-8";
}

static void program_closed(DESC *d, int reason __attribute__((unused)))
{
	PROGRAM_SESSION *session = (PROGRAM_SESSION *)d->session_data;

	if (session)
	{
		XFREE(session->start);
		XFREE(session);
		d->session_data = NULL;
	}
}

static const SESSION_HANDLER program_handler = {
	.name = "Telnet",
	.input = program_input,
	.output = program_output,
	.closed = program_closed,
	.prompt = program_prompt,
	.charset = program_charset,
	.hide = program_hide,
	.terminal = true,
};

/** @brief Go on with a session that a restart kept */
void program_resume(DESC *d)
{
	d->handler = &program_handler;
	d->session_data = XMALLOC(sizeof(PROGRAM_SESSION), "session_data");
}

/** @brief Open the session of a client that a program accepted */
static void open_client(int fd, const char *content)
{
	static const char received[] = {0, MESSAGE_RECEIVED, '\n'};
	struct sockaddr_in address = {.sin_family = AF_INET};
	char name[INET_ADDRSTRLEN] = "";
	unsigned int port = 0;

	if (write(fd, received, sizeof(received)) != sizeof(received) || sscanf(content, "%15s %5u", name, &port) != 2 || inet_pton(AF_INET, name, &address.sin_addr) != 1)
	{
		close(fd);
		return;
	}

	address.sin_port = htons((uint16_t)port);

	PROGRAM_SESSION *session = XMALLOC(sizeof(PROGRAM_SESSION), "session_data");
	DESC *d = session_open_from(fd, &address, &program_handler, session);

	if (!d)
	{
		XFREE(session);
		fcache_rawdump(fd, FC_CONN_SITE);
		close(fd);
		return;
	}

	welcome_user(d);
}

/** @brief Path of the program: it is next to the server */
static char *program_path(void)
{
	const char *end = mushconf.game_exec ? strrchr(mushconf.game_exec, '/') : NULL;

	return XASPRINTF("path", "%.*s/%s", end ? (int)(end - mushconf.game_exec) : 1, end ? mushconf.game_exec : ".", TELNET_PROGRAM);
}

/** @brief Tell if the game can run its connection programs. Writes the reason in the log if it cannot */
bool programs_exist(void)
{
	char *path = program_path();
	bool found = !access(path, X_OK);

	if (!found)
	{
		log_write(LOG_ALWAYS, "NET", "PROG", "Cannot run %s, which carries the connections of the players", path);
	}

	XFREE(path);
	return found;
}

/**
 * @brief Describe the program that is installed
 *
 * An upgrade changes its file. The version of the server is not enough: without Git, it is always the same.
 */
static char *program_version(void)
{
	char *path = program_path();
	struct stat info = {0};

	if (stat(path, &info) < 0)
	{
		log_perror("NET", "PROG", "stat", path);
	}

	XFREE(path);
	return XASPRINTF("version", "%s %s %lld %lld %llu", TELNET_PROGRAM, MESSAGES_VERSION, (long long)info.st_mtime, (long long)info.st_size, (unsigned long long)info.st_ino);
}

/** @brief Close all the descriptors from a first one, in a child that runs a program */
static void close_from(int first)
{
#ifdef CLOSE_RANGE_CLOEXEC
	if (close_range((unsigned int)first, ~0U, 0) == 0)
	{
		return;
	}
#endif

	int last = getdtablesize();

	for (int fd = first; fd < ((last < LAST_CHILD) ? last : LAST_CHILD); fd++)
	{
		close(fd);
	}
}

/** @brief Give its settings to the program */
static void send_settings(void)
{
	char message[CONTROL_SIZE] = {CONTROL_CHARSET};

	XSNPRINTF(message + 1, sizeof(message) - 1, "%s", (mushconf.charset == CHARSET_UTF8) ? "utf-8" : "legacy");

	if (write(telnet.control, message, sizeof(message)) != sizeof(message))
	{
		log_perror("NET", "PROG", "send_settings", "write");
	}
}

/** @brief Start the program */
static void start_program(void)
{
	int pair[2] = {-1, -1};
	char *path = program_path();
	pid_t child = -1;

	telnet.started = time(NULL);
	XFREE(telnet.version);
	telnet.version = program_version();

	if (socketpair(AF_UNIX, SOCK_STREAM, 0, pair) == 0 && (child = fork()) == 0)
	{
		/* The other threads do not exist here: only make calls that are safe in a signal handler */
		int control = fcntl(pair[1], F_DUPFD, FIRST_FREE_CHILD), listener = fcntl(sock, F_DUPFD, FIRST_FREE_CHILD);

		close(STDIN_FILENO); /* The next one takes this number */
		open(DEV_NULL, O_RDONLY);
		dup2(control, CONTROL_DESCRIPTOR);
		dup2(listener, LISTENER_DESCRIPTOR);
		close_from(LISTENER_DESCRIPTOR + 1);
		execl(path, path, MESSAGES_VERSION, (char *)NULL);
		_exit(EXIT_FAILURE);
	}

	if (child < 0)
	{
		log_perror("NET", "PROG", "Cannot start a connection program", (pair[0] < 0) ? "socketpair" : "fork");
	}

	if (pair[0] >= 0)
	{
		close(pair[1]);
	}

	if (child < 0 || pair[0] >= FD_SETSIZE)
	{
		if (pair[0] >= 0)
		{
			close(pair[0]);
		}
	}
	else
	{
		telnet.control = pair[0];
		fcntl(telnet.control, F_SETFL, fcntl(telnet.control, F_GETFL) | O_NONBLOCK);
		session_keep(telnet.control, false);
		send_settings();
		log_write(LOG_STARTUP | LOG_NET, "NET", "PROG", "%s started (Process ID : %d)", TELNET_PROGRAM, (int)child);
	}

	XFREE(path);
}

/** @brief The program stopped: start it again at once, or later if it runs for a short time */
static void program_stopped(void)
{
	time_t now = time(NULL);

	if (telnet.control >= 0)
	{
		close(telnet.control);
		telnet.control = -1;
	}

	telnet.wait = (now - telnet.started >= SHORT_RUN) ? 0 : telnet.wait ? telnet.wait * 2 : 1;

	if (telnet.wait > LONGEST_WAIT)
	{
		telnet.wait = LONGEST_WAIT;
	}

	telnet.next = now + telnet.wait;
	log_write(LOG_ALWAYS, "NET", "PROG", "%s stopped. It starts again in %d seconds.", TELNET_PROGRAM, telnet.wait);
}

/** @brief Start the programs, or go on with those that a restart kept */
void programs_start(void)
{
	if (telnet.control >= 0)
	{
		send_settings();
	}
	else
	{
		start_program();
	}
}

/** @brief Main loop: start again the programs that stopped */
void programs_update(void)
{
	/* After a change of the clock too */
	if (telnet.control < 0 && (time(NULL) >= telnet.next || time(NULL) < telnet.started))
	{
		start_program();

		if (telnet.control < 0)
		{
			program_stopped();
		}
	}
}

/** @brief Main loop: watch the programs. New clients wait there when too many are connected */
void programs_prepare(fd_set *input_set)
{
	int most = getdtablesize();

	if (telnet.control >= 0 && ndescriptors < ((most < FD_SETSIZE) ? most : FD_SETSIZE) - FREE_DESCRIPTORS)
	{
		FD_SET(telnet.control, input_set);

		if (telnet.control >= maxd)
		{
			maxd = telnet.control + 1;
		}
	}
}

/** @brief Main loop: read the messages of the programs, one at each turn */
void programs_dispatch(fd_set *input_set)
{
	/* Each message is written at once, and the size of all is the same: they come whole */
	char message[CONTROL_SIZE + 1];
	union
	{
		struct cmsghdr header;
		char room[CMSG_SPACE(sizeof(int))];
	} control;
	struct iovec part = {.iov_base = message, .iov_len = CONTROL_SIZE};
	struct msghdr received = {.msg_iov = &part, .msg_iovlen = 1, .msg_control = control.room, .msg_controllen = sizeof(control.room)};
	int fd = -1;

	if (telnet.control < 0 || !FD_ISSET(telnet.control, input_set))
	{
		return;
	}

	/* A session can take the number of a descriptor that we close here */
	FD_CLR(telnet.control, input_set);

	ssize_t size = recvmsg(telnet.control, &received, 0);

	if (size < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR))
	{
		return;
	}

	struct cmsghdr *header = (size > 0) ? CMSG_FIRSTHDR(&received) : NULL;

	if (header && header->cmsg_level == SOL_SOCKET && header->cmsg_type == SCM_RIGHTS && header->cmsg_len == CMSG_LEN(sizeof(int)))
	{
		memcpy(&fd, CMSG_DATA(header), sizeof(int));
	}

	if (size != CONTROL_SIZE)
	{
		if (fd >= 0)
		{
			close(fd);
		}

		program_stopped();
		return;
	}

	message[CONTROL_SIZE] = '\0';

	if (*message == CONTROL_OPEN && fd >= 0)
	{
		open_client(fd, message + 1);
		return;
	}

	if (*message == CONTROL_LOG)
	{
		log_write(LOG_ALWAYS, "NET", "PROG", "%s: %s", TELNET_PROGRAM, message + 1);
	}

	if (fd >= 0)
	{
		close(fd);
	}
}

/**
 * @brief Close the control connection. The programs send the last texts to their clients, and stop
 *
 * A child of the game calls it too: the programs must stop when the game does, not when its children do.
 */
void programs_leave(void)
{
	if (telnet.control >= 0)
	{
		close(telnet.control);
		telnet.control = -1;
	}
}

/** @brief Write in the restart db what the next server needs to go on with the programs and their clients */
void programs_save(FILE *f)
{
	putstring(f, telnet.version);
	fprintf(f, "%d\n", telnet.control);

	if (telnet.control >= 0)
	{
		session_keep(telnet.control, true);
	}

	for (DESC *d = descriptor_list; d; d = d->next)
	{
		if (d->handler->terminal)
		{
			fprintf(f, "%d %lu %d %d %d %d ", d->descriptor, (unsigned long)ntohl(d->address.sin_addr.s_addr), d->width, d->height, d->terminal_colors, d->login_dark);
			putstring(f, ((PROGRAM_SESSION *)d->session_data)->start);
			putstring(f, d->terminal_name);
			putstring(f, d->login_name);
			session_keep(d->descriptor, true);
		}
	}
}

/**
 * @brief Read what programs_save() wrote, once the sessions exist
 *
 * After an upgrade, the programs are not those of this server: everybody has to connect again.
 */
void programs_load(FILE *f)
{
	char *version = program_version(), *saved = getstring(f, true);
	bool same = !strcmp(version, saved);
	int control = -1, descriptor = -1, width = 0, height = 0, colors = 0, dark = 0;
	unsigned long address = 0;
	struct stat info;

	telnet.version = version;

	/* A server that has Telnet inside, before v4.0.0.1258, writes other numbers here, or nothing */
	bool known = !strncmp(saved, TELNET_PROGRAM " ", sizeof(TELNET_PROGRAM));

	if (known && (fscanf(f, "%d\n", &control) != 1 || fstat(control, &info) < 0 || !S_ISSOCK(info.st_mode)))
	{
		control = -1;
	}

	/* The file of another version can have less numbers: its connections are closed below */
	while (known && fscanf(f, "%d %lu %d %d %d %d ", &descriptor, &address, &width, &height, &colors, &dark) == 6)
	{
		char *start = getstring(f, true), *terminal = getstring(f, true), *login = getstring(f, true);

		for (DESC *d = descriptor_list; d; d = d->next)
		{
			if (d->descriptor == descriptor)
			{
				d->address.sin_addr.s_addr = htonl((uint32_t)address);
				session_keep(descriptor, false);
				d->width = width;
				d->height = height;
				d->login_dark = dark != 0;
				set_terminal(d, colors, terminal);

				/* The next line is still a password: it must not become a command */
				if (*login)
				{
					d->login_name = XSTRDUP(login, "d->login_name");
				}

				if (*start)
				{
					((PROGRAM_SESSION *)d->session_data)->start = XSTRDUP(start, "session->start");
				}
			}
		}

		XFREE(start);
		XFREE(terminal);
		XFREE(login);
	}

	XFREE(saved);

	if (same && control >= 0)
	{
		telnet.control = control;
		telnet.started = time(NULL);
		session_keep(control, false);
		return;
	}

	/* The old programs stop when nothing holds this connection */
	if (control >= 0)
	{
		close(control);
	}

	while (!same && descriptor_list)
	{
		queue_rawstring(descriptor_list, NULL, "The server has a new version: please connect again.\r\n");
		bsd_conn_shutdown(descriptor_list, R_GOING_DOWN);
	}
}

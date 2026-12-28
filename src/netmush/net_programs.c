/**
 * @file net_programs.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Programs that the game starts: control connection, settings, and the sessions of the players
 * @version 4.0
 *
 * Each protocol of the players has its own program, in src/programs. The game starts it, gives it
 * the socket of the port, and starts it again if it stops. Two others do what takes time: the names of
 * the hosts, and the hashes of the passwords. See src/programs/messages.h.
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
#include "../programs/messages.h"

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

#define FREE_DESCRIPTORS 32	  /*!< Kept for the database, the logs, the backups... */
#define FIRST_FREE_CHILD 10	  /*!< Over the descriptors that a program inherits */
#define LAST_CHILD 65536	  /*!< Last descriptor to close one by one, on a system without close_range() */
#define CONTROL_BUFFER 262144 /*!< Size asked for the buffers of a control connection */
#define ANSWERS_AT_ONCE 16  /*!< Messages of a program without clients read at each turn */
#define SHORT_RUN 60		  /*!< A program that runs less than these seconds waits before the next start */
#define LONGEST_WAIT 60		  /*!< Seconds */

/** @brief A program, and its state */
typedef struct
{
	const char *name;
	const SESSION_HANDLER *handler; /*!< For its clients. NULL for a program without clients */
	void (*ready)(void);   /*!< It can take requests. Can be NULL */
	void (*stopped)(void); /*!< Its answers will never come. Can be NULL */
	bool missing;		   /*!< The log already has it */
	int listener;	/*!< Socket of its port, or -1. For Telnet, it is sock, which the server opens before its database */
	int port;		/*!< Its port. For Telnet, 0 */
	int control;	/*!< Control connection, or -1 */
	time_t started; /*!< Last start */
	time_t next;	/*!< Do not start before */
	int wait;		/*!< Seconds of the last wait */
	char *version;	/*!< The program that runs: see program_version() */
	VALUE value;	/*!< What it is sending */
} PROGRAM;

static const SESSION_HANDLER telnet_handler, ssh_handler;

static PROGRAM programs[PROGRAMS] = {
	{.name = "netmush-telnet", .handler = &telnet_handler, .listener = -1, .control = -1},
	{.name = "netmush-ssh", .handler = &ssh_handler, .listener = -1, .control = -1},
	{.name = "netmush-dns", .ready = dns_ready, .stopped = dns_stopped, .listener = -1, .control = -1},
	{.name = "netmush-password", .ready = passwords_ready, .stopped = passwords_stopped, .listener = -1, .control = -1},
};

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

	case LINE_LOGIN:
		if (d->handler->login && !(d->flags & DS_CONNECTED) && line[1])
		{
			XFREE(d->login_name);
			d->login_name = XSTRDUP(line + 1, "d->login_name");
			d->login_dark = false;
			d->login_asked = true;
		}
		break;

	case LINE_PASSWORD:
		/* It goes with the lines typed, so netmush-password and the limits are the same */
		if (d->login_asked && strlen(line + 1) < sizeof(((CBLK *)NULL)->cmd))
		{
			d->input_size += (int)strlen(line + 1) + 1;
			d->input_tot += (int)strlen(line + 1) + 1;
			save_command(d, line + 1);
		}
		break;

	case LINE_KEY:
		if (d->login_asked && line[1])
		{
			bool found = find_ssh_key(d->login_name, line + 2) != NOTHING;

			if (found && line[1] == '1')
			{
				/* The login is a command, as with a password */
				XFREE(d->login_key);
				d->login_key = XSTRDUP(line + 2, "d->login_key");
				d->input_size++;
				d->input_tot++;
				save_command(d, "");
				break;
			}

			/* A client tries all its keys: this is no error */
			XFREE(d->login_name);
			d->login_name = NULL;
			d->login_asked = false;
			d->handler->login(d, found);
		}
		break;

	case LINE_WELCOME:
		if (d->handler->login && !(d->flags & DS_CONNECTED))
		{
			welcome_user(d);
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

static void program_login(DESC *d, bool accepted)
{
	send_message(d, MESSAGE_LOGIN, accepted ? "1" : "0");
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

#define PROGRAM_FUNCTIONS                                                                                                                       \
	.input = program_input, .output = program_output, .closed = program_closed, .prompt = program_prompt, .charset = program_charset, .hide = program_hide, \
	.terminal = true

static const SESSION_HANDLER telnet_handler = {.name = "Telnet", PROGRAM_FUNCTIONS};
static const SESSION_HANDLER ssh_handler = {.name = "SSH", PROGRAM_FUNCTIONS, .login = program_login, .encrypted = true};

/** @brief Go on with a session that a restart kept */
void program_resume(DESC *d)
{
	d->handler = &telnet_handler; /* programs_load() knows better */
	d->session_data = XMALLOC(sizeof(PROGRAM_SESSION), "session_data");
}

/** @brief Open the session of a client that a program accepted */
static void open_client(const PROGRAM *p, int fd, const char *content)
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
	DESC *d = session_open_from(fd, &address, p->handler, session);

	if (!d)
	{
		XFREE(session);
		fcache_rawdump(fd, FC_CONN_SITE);
		close(fd);
		return;
	}

	/* The others ask for it, or log in without it */
	if (!p->handler->login)
	{
		welcome_user(d);
	}
}

/** @brief Path of a program: it is next to the server */
static char *program_path(const PROGRAM *p)
{
	const char *end = mushconf.game_exec ? strrchr(mushconf.game_exec, '/') : NULL;

	return XASPRINTF("path", "%.*s/%s", end ? (int)(end - mushconf.game_exec) : 1, end ? mushconf.game_exec : ".", p->name);
}

/** @brief Tell if the game can run the program that it needs. Writes the reason in the log if it cannot */
bool programs_exist(void)
{
	char *path = program_path(&programs[TELNET_PROGRAM]);
	bool found = !access(path, X_OK);

	if (!found)
	{
		log_write(LOG_ALWAYS, "NET", "PROG", "Cannot run %s, which carries the connections of the players", path);
	}

	XFREE(path);
	return found;
}

/**
 * @brief Describe a program that is installed
 *
 * An upgrade changes its file. The version of the server is not enough: without Git, it is always the same.
 */
static char *program_version(const PROGRAM *p)
{
	char *path = program_path(p);
	struct stat info = {0};

	/* Without libssh, the installation has no program for SSH */
	if (stat(path, &info) < 0 && (p->handler != &ssh_handler || errno != ENOENT))
	{
		log_perror("NET", "PROG", "stat", path);
	}

	XFREE(path);
	return XASPRINTF("version", "%s %s %lld %lld %llu", p->name, MESSAGES_VERSION, (long long)info.st_mtime, (long long)info.st_size, (unsigned long long)info.st_ino);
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

/** @brief Socket of the port of a program, or -1 */
static int program_listener(const PROGRAM *p)
{
	return (p == &programs[TELNET_PROGRAM]) ? sock : p->listener;
}

/** @brief The program stopped: start it again at once, or later if it runs for a short time */
static void program_stopped(PROGRAM *p)
{
	time_t now = time(NULL);

	if (p->control >= 0)
	{
		close(p->control);
		p->control = -1;
	}

	forget_value(&p->value);
	p->wait = (now - p->started >= SHORT_RUN) ? 0 : p->wait ? p->wait * 2 : 1;

	if (p->wait > LONGEST_WAIT)
	{
		p->wait = LONGEST_WAIT;
	}

	p->next = now + p->wait;
	log_write(LOG_ALWAYS, "NET", "PROG", "%s stopped. It starts again in %d seconds.", p->name, p->wait);

	if (p->stopped)
	{
		p->stopped();
	}
}

static void send_control(PROGRAM *p, const char message[CONTROL_SIZE])
{
	if (write(p->control, message, CONTROL_SIZE) != CONTROL_SIZE)
	{
		log_perror("NET", "PROG", "send_control", "write");
		program_stopped(p);
	}
}

/** @brief Send a value to a program. Returns false if it does not run, or no longer reads: programs_update() then starts it again */
static bool send_value(PROGRAM *p, const char *name, const char *value)
{
	char message[CONTROL_SIZE];

	while (p->control >= 0 && value)
	{
		value = write_value(message, name, value);
		send_control(p, message);
	}

	erase_secret(message, sizeof(message));
	return p->control >= 0;
}

/** @brief Character set of the texts */
static char *charset_setting(void)
{
	return XSTRDUP((mushconf.charset == CHARSET_UTF8) ? "utf-8" : "legacy", "setting");
}

/** @brief File with the key of the server for SSH */
static char *ssh_key_path(void)
{
	return XASPRINTF("path", "%s/ssh_host_key", mushconf.dbhome);
}

/** @brief Key of the server for SSH, or an empty value if there is no file */
static char *ssh_key_setting(void)
{
	char *path = ssh_key_path(), *key = XMALLOC(MAX_VALUE + 1, "key");
	int fd = open(path, O_RDONLY | O_CLOEXEC);
	ssize_t size = (fd >= 0) ? read(fd, key, MAX_VALUE) : -1;

	if (size <= 0 && (fd >= 0 || errno != ENOENT))
	{
		/* Do not replace it: the program refuses this value */
		log_write(LOG_ALWAYS, "NET", "PROG", "Cannot read %s: %s", path, size ? strerror(errno) : "it is empty");
		XSTRCPY(key, "?");
	}

	if (fd >= 0)
	{
		close(fd);
	}

	XFREE(path);
	return key;
}

/** @brief Keep the key that netmush-ssh made, only for the owner of the game. Never replaces one */
static void save_ssh_key(const char *name __attribute__((unused)), const char *key)
{
	char *path = ssh_key_path(), *temporary = XASPRINTF("temporary", "%s.new", path);
	size_t size = strlen(key);
	int fd = -1;

	if (size && access(path, F_OK) < 0 && errno == ENOENT)
	{
		unlink(temporary);

		if ((fd = open(temporary, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, S_IRUSR | S_IWUSR)) < 0 || write(fd, key, size) != (ssize_t)size || fsync(fd) < 0 || rename(temporary, path) < 0)
		{
			log_perror("NET", "PROG", "Cannot write the key of the server", path);
			unlink(temporary);
		}

		if (fd >= 0)
		{
			close(fd);
		}
	}

	XFREE(temporary);
	XFREE(path);
}

/** @brief What the programs can ask. To give them a new setting, add a line here and its name in messages.h */
static const struct
{
	const char *name;
	unsigned int readers;  /*!< Programs that can have it: a secret is only for the one that needs it */
	bool changes;		   /*!< A restart can change it: send it again */
	char *(*setting)(void); /*!< Its text, to release with XFREE() */
} settings[] = {
	{VALUE_CHARSET, ~0U, true, charset_setting},
	{VALUE_SSH_KEY, 1U << SSH_PROGRAM, false, ssh_key_setting},
};

/** @brief What the programs send. The same for a new value */
static const struct
{
	const char *name;
	int sender;
	void (*use)(const char *name, const char *value);
} answers[] = {
	{VALUE_SSH_KEY, SSH_PROGRAM, save_ssh_key},
	{VALUE_HOST, DNS_PROGRAM, dns_answer},
	{VALUE_HASH, PASSWORD_PROGRAM, passwords_answer},
	{VALUE_OLD_HASH, PASSWORD_PROGRAM, passwords_answer},
	{VALUE_NEW_HASH, PASSWORD_PROGRAM, passwords_answer},
	{VALUE_DONE, PASSWORD_PROGRAM, passwords_answer},
};

/** @brief Send settings to a program: the one that it asks, or without a name those that a restart can change */
static void send_settings(PROGRAM *p, const char *name)
{
	bool found = false;

	for (size_t i = 0; i < sizeof(settings) / sizeof(settings[0]); i++)
	{
		if ((settings[i].readers & (1U << (p - programs))) && (name ? !strcmp(name, settings[i].name) : settings[i].changes))
		{
			char *text = settings[i].setting();

			found = true;
			send_value(p, settings[i].name, text);
			erase_secret(text, strlen(text));
			XFREE(text);
		}
	}

	if (name && !found)
	{
		char message[CONTROL_SIZE] = {CONTROL_UNKNOWN};

		XSNPRINTF(message + 1, sizeof(message) - 1, "%s", name);
		send_control(p, message);
	}
}

/** @brief Start the program */
static void start_program(PROGRAM *p)
{
	int pair[2] = {-1, -1};
	char *path = program_path(p);
	int port = program_listener(p);
	pid_t child = -1;

	p->started = time(NULL);
	XFREE(p->version);
	p->version = program_version(p);

	if (socketpair(AF_UNIX, SOCK_STREAM, 0, pair) == 0)
	{
		/* The default of macOS has no room for a long value */
		for (int end = 0, room = CONTROL_BUFFER; end < 2; end++)
		{
			setsockopt(pair[end], SOL_SOCKET, SO_SNDBUF, &room, sizeof(room));
			setsockopt(pair[end], SOL_SOCKET, SO_RCVBUF, &room, sizeof(room));
		}

		child = fork();
	}

	if (child == 0)
	{
		/* A module can have threads, which do not exist here: only make calls that are safe in a signal handler */
		int control = fcntl(pair[1], F_DUPFD, FIRST_FREE_CHILD), listener = fcntl(port, F_DUPFD, FIRST_FREE_CHILD);

		close(STDIN_FILENO); /* The next one takes this number */
		open(DEV_NULL, O_RDONLY);
		dup2(control, CONTROL_DESCRIPTOR);

		if (listener >= 0)
		{
			dup2(listener, LISTENER_DESCRIPTOR);
		}

		/* A program without a port must not get another descriptor of the game in its place */
		close_from((listener >= 0) ? LISTENER_DESCRIPTOR + 1 : LISTENER_DESCRIPTOR);
		execl(path, path, MESSAGES_VERSION, (char *)NULL);
		_exit(EXIT_FAILURE);
	}

	if (child < 0)
	{
		log_perror("NET", "PROG", p->name, (pair[0] < 0) ? "socketpair" : "fork");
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
		p->control = pair[0];
		fcntl(p->control, F_SETFL, fcntl(p->control, F_GETFL) | O_NONBLOCK);
		session_keep(p->control, false);
		log_write(LOG_STARTUP | LOG_NET, "NET", "PROG", "%s started (Process ID : %d)", p->name, (int)child);

		if (p->ready)
		{
			p->ready();
		}
	}

	XFREE(path);
}

/** @brief Stop a program and close its port, or do nothing if it does not run */
static void close_program(PROGRAM *p)
{
	if (p->control >= 0)
	{
		close(p->control);
		p->control = -1;
	}

	if (p->listener >= 0)
	{
		close(p->listener);
		p->listener = -1;
	}
}

/**
 * @brief Open the port of SSH, if the configuration has one
 *
 * Without it, the game still has Telnet: a problem is only written in the log.
 */
static void open_ssh_port(PROGRAM *p)
{
	char *path = program_path(p);

	/* A restart can change the configuration */
	if (p->listener >= 0 && p->port != mushconf.ssh_port)
	{
		close_program(p);
	}

	if (p->listener < 0 && mushconf.ssh_port > 0)
	{
		if (access(path, X_OK))
		{
			log_write(LOG_ALWAYS, "NET", "PROG", "Cannot run %s: no SSH. The installation makes it when libssh is there.", path);
		}
		else if ((p->listener = bsd_socket_create(mushconf.ssh_port)) < 0 || listen(p->listener, SOMAXCONN) < 0)
		{
			log_write(LOG_ALWAYS, "NET", "PROG", "Cannot open port %d for SSH. Is another server using it?", mushconf.ssh_port);
			close_program(p);
		}
		else
		{
			p->port = mushconf.ssh_port;
			session_keep(p->listener, false);
		}
	}

	XFREE(path);
}

/** @brief Tell if a program has work: a port to serve, or for a program without clients, only its file */
static bool can_start(PROGRAM *p)
{
	if (p->handler)
	{
		return program_listener(p) >= 0;
	}

	char *path = program_path(p);
	bool found = !access(path, X_OK);

	if (!found)
	{
		if (!p->missing)
		{
			log_write(LOG_ALWAYS, "NET", "PROG", "Cannot run %s: the game goes on without it", path);
		}

		/* The next try */
		p->started = time(NULL);
		p->next = p->started + LONGEST_WAIT;
	}

	p->missing = !found;
	XFREE(path);
	return found;
}

/** @brief Tell if a program can take a request now */
bool program_runs(int which)
{
	return programs[which].control >= 0;
}

/** @brief Send a value to a program. Returns false if it does not run, or stopped */
bool program_send(int which, const char *name, const char *value)
{
	return send_value(&programs[which], name, value);
}

/** @brief Stop a program, and start a new one at once */
void program_restart(int which)
{
	PROGRAM *p = &programs[which];

	close_program(p);
	forget_value(&p->value);
	p->wait = 0;
	p->next = 0;
	p->missing = false;

	if (p->stopped)
	{
		p->stopped();
	}
}

/** @brief Start the programs, or go on with those that a restart kept */
void programs_start(void)
{
	open_ssh_port(&programs[SSH_PROGRAM]);

	for (PROGRAM *p = programs; p < programs + PROGRAMS; p++)
	{
		if (p->control >= 0)
		{
			send_settings(p, NULL);
		}
		else if (can_start(p))
		{
			start_program(p);
		}
	}
}

/** @brief Main loop: start again the programs that stopped */
void programs_update(void)
{
	for (PROGRAM *p = programs; p < programs + PROGRAMS; p++)
	{
		/* After a change of the clock too */
		if (p->control < 0 && (time(NULL) >= p->next || time(NULL) < p->started) && can_start(p))
		{
			start_program(p);

			if (p->control < 0)
			{
				program_stopped(p);
			}
		}
	}
}

/** @brief Main loop: watch the programs. New clients wait there when too many are connected */
void programs_prepare(fd_set *input_set)
{
	int most = getdtablesize();
	bool full = ndescriptors >= ((most < FD_SETSIZE) ? most : FD_SETSIZE) - FREE_DESCRIPTORS;

	for (PROGRAM *p = programs; p < programs + PROGRAMS; p++)
	{
		if (p->control >= 0 && !(full && p->handler))
		{
			FD_SET(p->control, input_set);

			if (p->control >= maxd)
			{
				maxd = p->control + 1;
			}
		}
	}
}

/** @brief Use a value that a program sent */
static void use_value(const PROGRAM *p, const char *name, const char *value)
{
	for (size_t i = 0; i < sizeof(answers) / sizeof(answers[0]); i++)
	{
		if (p == &programs[answers[i].sender] && !strcmp(name, answers[i].name))
		{
			answers[i].use(name, value);
		}
	}
}

/** @brief Read a message of a program. Returns false if there is none, or if the program stopped */
static bool read_program(PROGRAM *p)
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

	ssize_t size = recvmsg(p->control, &received, 0);

	if (size < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR))
	{
		return false;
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

		program_stopped(p);
		return false;
	}

	message[CONTROL_SIZE] = '\0';

	if (*message == CONTROL_OPEN && fd >= 0 && p->handler)
	{
		open_client(p, fd, message + 1);
		return true;
	}

	if (*message == CONTROL_LOG)
	{
		log_write(LOG_ALWAYS, "NET", "PROG", "%s: %s", p->name, message + 1);
	}
	else if (*message == CONTROL_ASK)
	{
		send_settings(p, message + 1);
	}
	else if (*message == CONTROL_PART || *message == CONTROL_VALUE)
	{
		const char *name = read_value(&p->value, message);

		if (name)
		{
			use_value(p, name, p->value.text);
			forget_value(&p->value);
		}

		erase_secret(message, sizeof(message));
	}

	if (fd >= 0)
	{
		close(fd);
	}

	return p->control >= 0;
}

/** @brief Main loop: read the messages of the programs. One at each turn for new clients, a few for an answer */
void programs_dispatch(fd_set *input_set)
{
	for (PROGRAM *p = programs; p < programs + PROGRAMS; p++)
	{
		if (p->control >= 0 && FD_ISSET(p->control, input_set))
		{
			/* A session can take the number of a descriptor that we close here */
			FD_CLR(p->control, input_set);

			for (int i = 0; read_program(p) && !p->handler && i < ANSWERS_AT_ONCE; i++)
			{
				continue;
			}
		}
	}
}

/**
 * @brief Close the control connections. The programs send the last texts to their clients, and stop
 *
 * A child of the game calls it too: the programs must stop when the game does, not when its children do.
 */
void programs_leave(void)
{
	for (PROGRAM *p = programs; p < programs + PROGRAMS; p++)
	{
		close_program(p);
	}
}

/** @brief Write in the restart db what the next server needs to go on with the connections. The other programs stop, and start again with it */
void programs_save(FILE *f)
{
	for (PROGRAM *p = programs; p < programs + CONNECTION_PROGRAMS; p++)
	{
		putstring(f, p->version);
		fprintf(f, "%d %d %d\n", p->control, p->listener, p->port);

		if (p->control >= 0)
		{
			session_keep(p->control, true);
		}

		if (p->listener >= 0)
		{
			session_keep(p->listener, true);
		}
	}

	for (DESC *d = descriptor_list; d; d = d->next)
	{
		if (d->handler->terminal)
		{
			fprintf(f, "%d %d %d %lu %d %d %d %d ", d->descriptor, d->handler == &ssh_handler, d->login_asked, (unsigned long)ntohl(d->address.sin_addr.s_addr), d->width, d->height, d->terminal_colors, d->login_dark);
			putstring(f, ((PROGRAM_SESSION *)d->session_data)->start);
			putstring(f, d->terminal_name);
			putstring(f, d->login_name);
			session_keep(d->descriptor, true);
		}
	}
}

/** @brief Take a descriptor of the restart db, if it is a socket. Otherwise -1 */
static int kept_socket(int fd)
{
	struct stat info;

	return (fd >= 0 && fstat(fd, &info) == 0 && S_ISSOCK(info.st_mode)) ? fd : -1;
}

/**
 * @brief Read what programs_save() wrote, once the sessions exist
 *
 * After an upgrade, the programs are not those of this server: everybody has to connect again.
 */
void programs_load(FILE *f)
{
	bool same = true, known = true;
	int descriptor = -1, ssh = 0, asked = 0, width = 0, height = 0, colors = 0, dark = 0;
	unsigned long address = 0;

	for (PROGRAM *p = programs; p < programs + CONNECTION_PROGRAMS; p++)
	{
		char *version = program_version(p), *saved = getstring(f, true);
		size_t length = strlen(p->name);

		/* Before v4.0.0.1258, a server writes other numbers here, or nothing. Before SSH, it only writes the first number */
		if (known && *saved && (strncmp(saved, p->name, length) || saved[length] != ' '))
		{
			known = false;
		}

		if (known)
		{
			char line[SBUF_SIZE] = "";

			known = fgets(line, sizeof(line), f) != NULL && sscanf(line, "%d %d %d", &p->control, &p->listener, &p->port) == 3;
		}

		p->control = kept_socket(p->control);
		p->listener = kept_socket(p->listener);

		/* A program that never ran has no version */
		if (!known || (*saved && strcmp(version, saved)))
		{
			same = false;
		}

		XFREE(saved);
		p->version = version;
	}

	/* The file of another version can have less numbers: its connections are closed below */
	while (known && fscanf(f, "%d %d %d %lu %d %d %d %d ", &descriptor, &ssh, &asked, &address, &width, &height, &colors, &dark) == 8)
	{
		char *start = getstring(f, true), *terminal = getstring(f, true), *login = getstring(f, true);

		for (DESC *d = descriptor_list; d; d = d->next)
		{
			if (d->descriptor == descriptor)
			{
				d->address.sin_addr.s_addr = htonl((uint32_t)address);
				d->handler = ssh ? &ssh_handler : &telnet_handler;
				session_keep(descriptor, false);
				d->width = width;
				d->height = height;
				d->login_dark = dark != 0;
				set_terminal(d, colors, terminal);

				if (asked)
				{
					/* The password that waited is lost: the player can type it again */
					d->handler->login(d, false);
				}
				else if (*login)
				{
					/* The next line is still a password: it must not become a command */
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

	for (PROGRAM *p = programs; p < programs + CONNECTION_PROGRAMS; p++)
	{
		if (!same)
		{
			/* The old programs stop when nothing holds these connections */
			close_program(p);
		}
		else if (p->control >= 0)
		{
			p->started = time(NULL);
			session_keep(p->control, false);
		}

		if (p->listener >= 0)
		{
			session_keep(p->listener, false);
		}
	}

	while (!same && descriptor_list)
	{
		queue_rawstring(descriptor_list, NULL, "The server has a new version: please connect again.\r\n");
		bsd_conn_shutdown(descriptor_list, R_GOING_DOWN);
	}
}

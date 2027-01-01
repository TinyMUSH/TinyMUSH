/**
 * @file net_slaves.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Slaves that the game starts: control connection, settings, and the sessions of the players
 * @ingroup net
 * @version 4.0
 *
 * Each protocol of the players has its own slave, in src/netmush/slaves. The game starts it, gives it
 * the socket of the port, and starts it again if it stops. Two others do what takes time: the names of
 * the hosts, and the hashes of the passwords. See src/netmush/slaves/messages.h.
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
#include "slaves/messages.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/uio.h>
#include <time.h>
#include <unistd.h>

#define FREE_DESCRIPTORS 32	  /*!< Kept for the database, the logs, the backups... */
#define FIRST_FREE_CHILD 10	  /*!< Over the descriptors that a slave inherits */
#define LAST_CHILD 65536	  /*!< Last descriptor to close one by one, on a system without close_range() */
#define CONTROL_BUFFER 262144 /*!< Size asked for the buffers of a control connection */
#define PING_INTERVAL 10	  /*!< Seconds between two questions to a slave, or less for a small slave_timeout */
#define ANSWERS_AT_ONCE 16  /*!< Messages of a slave without clients read at each turn */
#define SHORT_RUN 60		  /*!< A slave that runs less than these seconds waits before the next start */
#define LONGEST_WAIT 60		  /*!< Seconds */

#define CERTIFICATE_INTERVAL 5 /*!< Seconds between two looks at the files of the certificate */

/** @brief What tells that the files of the certificate changed: another program renews them */
typedef struct
{
	struct
	{
		long long changed; /*!< Seconds, then nanoseconds */
		long long part;
		long long size;
		unsigned long long number;
	} files[2];
} CERTIFICATE_FILES;

/** @brief A slave, and its state */
typedef struct
{
	const char *name;
	const SESSION_HANDLER *handler; /*!< For its clients. NULL for a slave without clients */
	void (*ready)(void);   /*!< It can take requests. Can be NULL */
	void (*stopped)(void); /*!< Its answers will never come. Can be NULL */
	const MODULE_SLAVE *module; /*!< The module that added it, or NULL */
	bool off;			   /*!< Its module does not want it now */
	bool missing;		   /*!< The log already has it */
	int (*work)(void);	   /*!< Number of requests that wait. For a slave with clients: NULL, it is their number */
	const char *unit;	   /*!< What this number counts */
	int pid;			   /*!< Process number, or 0 */
	int stops;			   /*!< Times that it stopped, since the game started or restarted */
	int hangs;			   /*!< Times, among them, that the game stopped it because it did not answer */
	unsigned int ping;	   /*!< Number of the last question */
	long asked;			   /*!< When, in milliseconds. 0 once it answered */
	int quiet;			   /*!< Seconds since the last question, without those when the game did not run */
	long delay;			   /*!< Time of its last answer in milliseconds, or -1 */
	int listener;	/*!< Socket of its port, or -1. For Telnet, it is sock, which the server opens before its database */
	int port;		/*!< Its port. For Telnet, 0 */
	int control;	/*!< Control connection, or -1 */
	time_t started; /*!< Last start */
	time_t next;	/*!< Do not start before */
	int wait;		/*!< Seconds of the last wait */
	bool local;		/*!< Only this computer can use the port */
	char *version;	/*!< The slave that runs: see slave_version() */
	VALUE value;	/*!< What it is sending */
	CERTIFICATE_FILES certificate; /*!< Files of the last certificate that it got */
} SLAVE_PROCESS;

static const SESSION_HANDLER telnet_handler, ssh_handler, tls_handler;

static SLAVE_PROCESS slaves[SLAVES + MODULE_SLAVES] = {
	{.name = "netmush-telnet", .handler = &telnet_handler, .unit = "clients", .listener = -1, .control = -1},
	{.name = "netmush-ssh", .handler = &ssh_handler, .unit = "clients", .listener = -1, .control = -1},
	{.name = "netmush-tls", .handler = &tls_handler, .unit = "clients", .listener = -1, .control = -1},
	{.name = "netmush-api", .handler = &api_network_handler, .unit = "clients", .listener = -1, .control = -1},
	{.name = "netmush-dns", .ready = dns_ready, .stopped = dns_stopped, .work = dns_waiting, .unit = "requests", .listener = -1, .control = -1},
	{.name = "netmush-password", .ready = passwords_ready, .stopped = passwords_stopped, .work = passwords_waiting, .unit = "requests", .listener = -1, .control = -1},
};

static int slave_count = SLAVES; /*!< With those of the modules */

/** @brief State of a session: what was read of a line that is not complete, or NULL */
typedef struct
{
	char *start;
} SLAVE_SESSION;

/**
 * @brief Keep the name of a client and what it can do. The softcode reads it: refuse a name with other characters
 *
 * @param d      Connection
 * @param colors How many colors it can show
 * @param name   Its name
 */
void set_terminal(DESC *d, int colors, const char *name)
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

/**
 * @brief Send data to a client that accepts them (GMCP): a name, then a space and a JSON text, or nothing
 *
 * @param d    Connection
 * @param data Data
 */
static void slave_data(DESC *d, const char *data)
{
	enum
	{
		PART = 200
	};
	size_t size = strlen(data);

	if (!(d->flags & DS_DATA) || !size)
	{
		return;
	}

	for (size_t sent = 0; sent < size; sent += PART)
	{
		char message[PART + SBUF_SIZE], start[SBUF_SIZE] = "";

		if (!sent)
		{
			XSNPRINTF(start, sizeof(start), "%zu ", size);
		}

		queue_raw(d, message, XSNPRINTF(message, sizeof(message), "%c%c%s%.*s\n", 0, sent ? MESSAGE_DATA_PART : MESSAGE_DATA, start, PART, data + sent));
	}
}

/**
 * @brief Read a line of a slave about a client
 *
 * @param d    Connection
 * @param line Line, without its end
 */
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

		/* The slave already did it. If it is wrong, the texts of the game must stay valid */
		if (mushconf.charset == CHARSET_UTF8 && !utf8_is_ascii(line) && !utf8_is_valid(line))
		{
			return;
		}

		d->input_tot += (long long)received;
		d->input_lost += (long long)lost;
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
			free_secret(d->login_name);
			d->login_name = XSTRDUP(line + 1, "d->login_name");
			d->login_kind = LOGIN_KIND_CONNECT;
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
			free_secret(d->login_name);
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

	case LINE_DATA_WANTED:
		d->flags = (d->flags & ~DS_DATA) | ((line[1] == '1') ? DS_DATA : 0);
		break;

	case LINE_DATA:
		read_client_data(d, line + 1);
		break;

	case LINE_LOG:
		log_write(LOG_NET, "NET", "TELNEG", "[%d] %.200s", d->descriptor, line + 1);
		break;
	}
}

/** @brief Read the lines of a slave about a client */
static bool slave_input(DESC *d)
{
	SLAVE_SESSION *session = (SLAVE_SESSION *)d->session_data;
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
		erase_secret(session->start, kept);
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

	/* The lines can have a password */
	erase_secret(data, kept + (size_t)got);
	XFREE(data);
	return true;
}

/**
 * @brief Send text to a client. The byte 0 starts a message: a text cannot have it
 *
 * @param d    Connection
 * @param data Data
 * @param len  Its length
 */
static void slave_output(DESC *d, const char *data, size_t len)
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

/**
 * @brief Send a message to the slave of a player, in the middle of their text
 *
 * @param d       Connection
 * @param type    MESSAGE_*
 * @param content Rest of the message
 */
static void send_message(DESC *d, char type, const char *content)
{
	char message[SBUF_SIZE];

	queue_raw(d, message, XSNPRINTF(message, sizeof(message), "%c%c%s\n", 0, type, content));
}

/**
 * @brief Send a prompt: a text without the end of a line
 *
 * @param d    Connection
 * @param text Text
 */
static void slave_prompt(DESC *d, const char *text)
{
	queue_write(d, text, (int)strlen(text));
	send_message(d, MESSAGE_PROMPT, "");
}

/**
 * @brief Ask the slave to hide what the player types, for a password, or to show it again
 *
 * @param d      Connection
 * @param hidden Hide it, or show it
 */
static void slave_hide(DESC *d, bool hidden)
{
	send_message(d, MESSAGE_HIDE, hidden ? "1" : "0");
}

/**
 * @brief Tell the slave if the login was accepted
 *
 * @param d        Connection
 * @param accepted The player is connected
 */
static void slave_login(DESC *d, bool accepted)
{
	send_message(d, MESSAGE_LOGIN, accepted ? "1" : "0");
}

/**
 * @brief Name of the character set of a client, once changed if there is a name
 *
 * @param d    Connection
 * @param name New character set, or NULL
 */
static const char *slave_charset(DESC *d, const char *name)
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

/**
 * @brief Forget what net_slaves.c keeps for a connection
 *
 * @param d      Connection
 * @param reason R_*
 */
static void slave_closed(DESC *d, int reason __attribute__((unused)))
{
	SLAVE_SESSION *session = (SLAVE_SESSION *)d->session_data;

	if (session)
	{
		XFREE(session->start);
		XFREE(session);
		d->session_data = NULL;
	}
}

#define SLAVE_FUNCTIONS                                                                                                                       \
	.input = slave_input, .output = slave_output, .closed = slave_closed, .prompt = slave_prompt, .charset = slave_charset, .hide = slave_hide, \
	.data = slave_data,                                                                                                                         \
	.terminal = true

static const SESSION_HANDLER telnet_handler = {.name = "Telnet", SLAVE_FUNCTIONS, .login_page = LOGIN_PAGE_TELNET};
static const SESSION_HANDLER ssh_handler = {.name = "SSH", SLAVE_FUNCTIONS, .login = slave_login, .encrypted = "ssh", .login_page = LOGIN_PAGE_SSH};
static const SESSION_HANDLER tls_handler = {.name = "TLS", SLAVE_FUNCTIONS, .encrypted = "ssl", .login_page = LOGIN_PAGE_TLS}; /* The word of PennMUSH */

/** @brief Go on with a session that a restart kept */
void slave_resume(DESC *d)
{
	d->handler = &telnet_handler; /* slaves_load() knows better */
	d->session_data = XMALLOC(sizeof(SLAVE_SESSION), "session_data");
}

/**
 * @brief Open the session of a client that a slave accepted
 *
 * @param p       Slave
 * @param fd      Descriptor
 * @param content Address and port of the client
 */
static void open_client(const SLAVE_PROCESS *p, int fd, const char *content)
{
	static const char received[] = {0, MESSAGE_RECEIVED, '\n'};
	struct in6_addr address;
	char name[INET6_ADDRSTRLEN] = "";
	unsigned int port = 0;

	if (write(fd, received, sizeof(received)) != sizeof(received) || sscanf(content, "%45s %5u", name, &port) != 2 || !address_read(name, &address))
	{
		close(fd);
		return;
	}

	if (p->handler == &api_network_handler)
	{
		if (!api_session_open_from(fd, &address, port))
		{
			close(fd);
		}

		return;
	}

	SLAVE_SESSION *session = XMALLOC(sizeof(SLAVE_SESSION), "session_data");
	DESC *d = session_open_from(fd, &address, port, p->handler, session);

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

/** @brief Path of a program that is next to the server, for XFREE() */
char *slave_file(const char *name)
{
	const char *end = mushconf.game_exec ? strrchr(mushconf.game_exec, '/') : NULL;

	return XASPRINTF("path", "%.*s/%s", end ? (int)(end - mushconf.game_exec) : 1, end ? mushconf.game_exec : ".", name);
}

/** @brief Path of a slave */
static char *slave_path(const SLAVE_PROCESS *p)
{
	return slave_file(p->name);
}

/** @brief Tell if the game can run the slave that it needs. Writes the reason in the log if it cannot */
bool slaves_exist(void)
{
	char *path = slave_path(&slaves[TELNET_SLAVE]);
	bool found = !access(path, X_OK);

	if (!found)
	{
		log_write(LOG_ALWAYS, "NET", "PROG", "Cannot run %s, which carries the connections of the players", path);
	}

	XFREE(path);
	return found;
}

/**
 * @brief Describe a slave that is installed
 *
 * An upgrade changes its file. The version of the server is not enough: without Git, it is always the same.
 */
static char *slave_version(const SLAVE_PROCESS *p)
{
	char *path = slave_path(p);
	struct stat info = {0};

	/* Without their libraries, the installation has no slave for SSH or TLS */
	if (stat(path, &info) < 0 && (p->handler == &telnet_handler || errno != ENOENT))
	{
		log_perror("NET", "PROG", "stat", path);
	}

	XFREE(path);
	return XASPRINTF("version", "%s %s %lld %lld %llu", p->name, MESSAGES_VERSION, (long long)info.st_mtime, (long long)info.st_size, (unsigned long long)info.st_ino);
}

/** @brief Close all the descriptors from a first one, in a child that runs a slave */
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

/** @brief Clock in milliseconds, which nobody can change. Never 0 */
static long clock_precise(void)
{
	struct timespec now;

	clock_gettime(CLOCK_MONOTONIC, &now);
	return (long)now.tv_sec * 1000 + now.tv_nsec / 1000000 + 1;
}

/** @brief Socket of the port of a slave, or -1 */
static int slave_listener(const SLAVE_PROCESS *p)
{
	return (p == &slaves[TELNET_SLAVE]) ? sock : p->listener;
}

/** @brief The slave stopped: start it again at once, or later if it runs for a short time */
static void slave_stopped(SLAVE_PROCESS *p)
{
	time_t now = time(NULL);

	p->stops++;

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

/**
 * @brief Send a message on the control connection of a slave. A slave that cannot get it is taken as stopped
 *
 * @param p       Slave
 * @param message Message
 */
static void send_control(SLAVE_PROCESS *p, const char message[CONTROL_SIZE])
{
	if (write(p->control, message, CONTROL_SIZE) != CONTROL_SIZE)
	{
		log_perror("NET", "PROG", "send_control", "write");
		slave_stopped(p);
	}
}

/**
 * @brief Send a value to a slave. Returns false if it does not run, or no longer reads: slaves_update() then starts it again
 *
 * @param p     Slave
 * @param name  Name
 * @param value Value
 */
static bool send_value(SLAVE_PROCESS *p, const char *name, const char *value)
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
char *ssh_key_path(void)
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
		/* Do not replace it: the slave refuses this value */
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

/** @brief Keep the key that netmush-ssh made, only for the owner of the game. link() never replaces one */
static void save_ssh_key(const char *name __attribute__((unused)), const char *key)
{
	char *path = ssh_key_path(), *temporary = XASPRINTF("temporary", "%s.new", path);
	size_t size = strlen(key);
	int fd = -1;

	if (size)
	{
		unlink(temporary);

		if ((fd = open(temporary, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, S_IRUSR | S_IWUSR)) < 0 || write(fd, key, size) != (ssize_t)size || fsync(fd) < 0 || (link(temporary, path) < 0 && errno != EEXIST))
		{
			log_perror("NET", "PROG", "Cannot write the key of the server", path);
		}

		unlink(temporary);

		if (fd >= 0)
		{
			close(fd);
		}
	}

	XFREE(temporary);
	XFREE(path);
}

/** @brief Identify the files of the TLS certificate, to know when they are replaced */
static CERTIFICATE_FILES certificate_files(void)
{
	const char *names[] = {mushconf.tls_certificate, mushconf.tls_key};
	CERTIFICATE_FILES found = {0};

	for (int i = 0; i < 2; i++)
	{
		struct stat info;

		if (*names[i] && stat(names[i], &info) == 0)
		{
#ifdef __APPLE__
			struct timespec changed = info.st_mtimespec;
#else
			struct timespec changed = info.st_mtim;
#endif

			found.files[i].changed = (long long)changed.tv_sec;
			found.files[i].part = (long long)changed.tv_nsec;
			found.files[i].size = (long long)info.st_size;
			found.files[i].number = (unsigned long long)info.st_ino;
		}
	}

	return found;
}

/** @brief Certificate for TLS and its key, or an empty value if they cannot be read */
static char *certificate_setting(void)
{
	const char *names[] = {mushconf.tls_certificate, mushconf.tls_key};
	char *text = XMALLOC(MAX_VALUE + 1, "text");
	size_t size = 0;

	for (int i = 0; i < 2; i++)
	{
		if (i == 1 && !*names[i])
		{
			break; /* The key is in the same file */
		}

		/* No waiting: a wrong name can be the one of a pipe */
		int fd = open(names[i], O_RDONLY | O_CLOEXEC | O_NONBLOCK);
		ssize_t got = (fd >= 0) ? read(fd, text + size, MAX_VALUE - size - 1) : -1;

		if (got <= 0)
		{
			log_write(LOG_ALWAYS, "NET", "PROG", "Cannot read %s '%s': %s", i ? "tls_key" : "tls_certificate", names[i], got ? strerror(errno) : "it is empty");
		}

		if (fd >= 0)
		{
			close(fd);
		}

		if (got <= 0)
		{
			erase_secret(text, size);
			*text = '\0';
			return text;
		}

		size += (size_t)got;
		text[size++] = '\n';
	}

	text[size] = '\0';
	return text;
}

/** @brief Tell if the API uses TLS */
static char *encrypted_setting(void)
{
	return XSTRDUP(*mushconf.tls_certificate ? "1" : "0", "setting");
}

/** @brief Address of the web server in front of the API */
static char *proxy_setting(void)
{
	return XSTRDUP(mushconf.api_proxy, "setting");
}

/** @brief Full path of the directory of the sounds, or an empty value if there is none */
static char *sounds_setting(void)
{
	char *path = *mushconf.api_sounds ? realpath(mushconf.api_sounds, NULL) : NULL;

	if (*mushconf.api_sounds && !path)
	{
		log_write(LOG_ALWAYS, "NET", "PROG", "Cannot use api_sounds '%s': %s", mushconf.api_sounds, strerror(errno));
	}

	char *setting = XSTRDUP(path ? path : "", "setting");

	free(path);
	return setting;
}

/** @brief What the slaves can ask. To give them a new setting, add a line here and its name in messages.h */
static const struct
{
	const char *name;
	unsigned int readers;  /*!< Slaves that can have it: a secret is only for the one that needs it */
	bool changes;		   /*!< A restart can change it: send it again */
	char *(*setting)(void); /*!< Its text, to release with XFREE() */
} settings[] = {
	{VALUE_CHARSET, ~0U, true, charset_setting},
	{VALUE_SSH_KEY, 1U << SSH_SLAVE, false, ssh_key_setting},
	{VALUE_CERTIFICATE, 1U << TLS_SLAVE | 1U << API_SLAVE, true, certificate_setting},
	{VALUE_ENCRYPTED, 1U << API_SLAVE, false, encrypted_setting},
	{VALUE_PROXY, 1U << API_SLAVE, true, proxy_setting},
	{VALUE_SOUNDS, 1U << API_SLAVE, true, sounds_setting},
	{VALUE_STATUS, 1U << TELNET_SLAVE | 1U << TLS_SLAVE, false, describe_game},
};

/** @brief What the slaves send. The same for a new value */
static const struct
{
	const char *name;
	int sender;
	void (*use)(const char *name, const char *value);
} answers[] = {
	{VALUE_SSH_KEY, SSH_SLAVE, save_ssh_key},
	{VALUE_HOST, DNS_SLAVE, dns_answer},
	{VALUE_HASH, PASSWORD_SLAVE, passwords_answer},
	{VALUE_OLD_HASH, PASSWORD_SLAVE, passwords_answer},
	{VALUE_NEW_HASH, PASSWORD_SLAVE, passwords_answer},
	{VALUE_DONE, PASSWORD_SLAVE, passwords_answer},
};

/**
 * @brief Send settings to a slave: the one that it asks, or without a name those that a restart can change
 *
 * @param p    Slave
 * @param name Name of a setting, or NULL
 */
static void send_settings(SLAVE_PROCESS *p, const char *name)
{
	bool found = false;

	for (size_t i = 0; i < sizeof(settings) / sizeof(settings[0]); i++)
	{
		if ((settings[i].readers & (1U << (p - slaves))) && (name ? !strcmp(name, settings[i].name) : settings[i].changes))
		{
			CERTIFICATE_FILES files = certificate_files(); /* Before they are read */
			char *text = settings[i].setting();

			found = true;

			if (!strcmp(settings[i].name, VALUE_CERTIFICATE))
			{
				p->certificate = files;
			}

			send_value(p, settings[i].name, text);
			erase_secret(text, strlen(text));
			XFREE(text);
		}
	}

	if (name && !found && p->module && p->module->setting)
	{
		char *text = p->module->setting(name);

		if (text)
		{
			found = true;
			send_value(p, name, text);
			erase_secret(text, strlen(text));
			XFREE(text);
		}
	}

	if (name && !found && p->control >= 0)
	{
		char message[CONTROL_SIZE] = {CONTROL_UNKNOWN};

		XSNPRINTF(message + 1, sizeof(message) - 1, "%s", name);
		send_control(p, message);
	}
}

/** @brief Start the slave */
static void start_slave(SLAVE_PROCESS *p)
{
	int pair[2] = {-1, -1};
	char *path = slave_path(p);
	int port = slave_listener(p);
	pid_t child = -1;

	p->started = time(NULL);
	XFREE(p->version);
	p->version = slave_version(p);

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

		/* A slave without a port must not get another descriptor of the game in its place */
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
		p->pid = (int)child;
		p->asked = 0;
		p->quiet = 0;
		p->delay = -1;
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

/** @brief Stop a slave and close its port, or do nothing if it does not run */
static void close_slave(SLAVE_PROCESS *p)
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
 * @brief Open the port of SSH, TLS or the API, if the configuration has one
 *
 * Without it, the game still has Telnet: a problem is only written in the log.
 *
 * @param p       Slave
 * @param port    Port
 * @param local   Only for this computer
 * @param library What the slave needs, or NULL
 */
static void open_port(SLAVE_PROCESS *p, int port, bool local, const char *library)
{
	char *path = slave_path(p);

	/* A restart can change the configuration */
	if (p->listener >= 0 && (p->port != port || p->local != local))
	{
		close_slave(p);
	}

	if (p->listener < 0 && port > 0)
	{
		if (access(path, X_OK))
		{
			log_write(LOG_ALWAYS, "NET", "PROG", "Cannot run %s: no %s. The installation makes it when %s is there.", path, p->handler->name, library);
		}
		else if ((p->listener = local ? bsd_socket_create_local(port) : bsd_socket_create(port)) < 0 || listen(p->listener, SOMAXCONN) < 0)
		{
			log_write(LOG_ALWAYS, "NET", "PROG", "Cannot open port %d for %s. Is another server using it?", port, p->handler->name);
			close_slave(p);
		}
		else
		{
			p->port = port;
			p->local = local;
			session_keep(p->listener, false);
		}
	}

	XFREE(path);
}

/** @brief Tell if a slave has work: a port to serve, or for a slave without clients, only its file */
static bool can_start(SLAVE_PROCESS *p)
{
	if (p->handler)
	{
		return slave_listener(p) >= 0;
	}

	if (p->off)
	{
		return false;
	}

	char *path = slave_path(p);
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

/** @brief Tell if a slave can take a request now */
bool slave_runs(int which)
{
	return slaves[which].control >= 0;
}

/**
 * @brief Send a value to a slave. Returns false if it does not run, or stopped
 *
 * @param which Place of the slave in the table
 * @param name  Name
 * @param value Value
 */
bool slave_send(int which, const char *name, const char *value)
{
	return send_value(&slaves[which], name, value);
}

/**
 * @brief Add the slave of a module. The main loop starts it, watches it, and starts it again if it stops
 *
 * @param module Its description, which must stay valid
 * @return Its number for the other functions, or -1 if it is refused
 */
int slave_add(const MODULE_SLAVE *module)
{
	static const char start[] = "netmush-";
	bool valid = module->name && !strncmp(module->name, start, sizeof(start) - 1) && module->name[sizeof(start) - 1] && !strchr(module->name, '/');

	for (const SLAVE_PROCESS *p = slaves; p < slaves + slave_count && valid; p++)
	{
		valid = strcasecmp(p->name, module->name) != 0;
	}

	if (!valid || slave_count == SLAVES + MODULE_SLAVES)
	{
		log_write(LOG_ALWAYS, "NET", "PROG", "Cannot add the slave %s of a module: %s", module->name ? module->name : "", valid ? "too many slaves" : "this name is not valid, or is taken");
		return -1;
	}

	slaves[slave_count] = (SLAVE_PROCESS){.name = module->name, .module = module, .ready = module->ready, .stopped = module->stopped, .work = module->work,
										  .unit = module->unit ? module->unit : "requests", .listener = -1, .control = -1};
	return slave_count++;
}

/** @brief Stop a slave. Its next start does not wait */
static void stop_slave(SLAVE_PROCESS *p)
{
	bool ran = p->control >= 0;

	/* Without its connection it stops, but not if it hangs */
	if (ran && p->pid > 0)
	{
		kill(p->pid, SIGKILL);
	}

	close_slave(p);
	forget_value(&p->value);
	p->wait = 0;
	p->next = 0;
	p->off = false;
	p->missing = false;

	if (ran && p->stopped)
	{
		p->stopped();
	}
}

/** @brief Stop a slave until slave_restart() */
void slave_stop(int which)
{
	stop_slave(&slaves[which]);
	slaves[which].off = true;
}

/** @brief Stop a slave, and start a new one at once */
void slave_restart(int which)
{
	SLAVE_PROCESS *p = &slaves[which];

	stop_slave(p);

	/* The main loop starts those of the game */
	if (p->module && can_start(p))
	{
		start_slave(p);
	}
}

/** @brief Start the slaves, or go on with those that a restart kept */
void slaves_start(void)
{
	open_port(&slaves[SSH_SLAVE], mushconf.ssh_port, false, "libssh");
	open_port(&slaves[TLS_SLAVE], mushconf.tls_port, false, "OpenSSL");

	/* Without encryption, the passwords must not go through a network */
	api_network_handler.encrypted = *mushconf.tls_certificate ? "ssl" : NULL;
	open_port(&slaves[API_SLAVE], mushconf.api_port, !*mushconf.tls_certificate, "OpenSSL");

	for (SLAVE_PROCESS *p = slaves; p < slaves + slave_count; p++)
	{
		if (p->control >= 0)
		{
			send_settings(p, NULL);
		}
		else if (can_start(p))
		{
			start_slave(p);
		}
	}
}

/** @brief Tell if the game has too many connections. It then reads no slave that can bring more */
static bool is_full(void)
{
	int most = getdtablesize();

	return ndescriptors >= ((most < FD_SETSIZE) ? most : FD_SETSIZE) - FREE_DESCRIPTORS;
}

/**
 * @brief Ask a slave if it is there, and stop it if it does not answer. Once each second
 *
 * It counts the turns of the main loop, not the time: a game that was busy or suspended accuses nobody.
 */
static void watch_slave(SLAVE_PROCESS *p)
{
	int limit = mushconf.slave_timeout;

	/* The answer would stay unread */
	if (limit <= 0 || (p->handler && is_full()))
	{
		p->asked = 0;
		p->quiet = 0;
		return;
	}

	p->quiet++;

	if (p->asked && p->quiet > limit)
	{
		log_write(LOG_ALWAYS, "NET", "PROG", "%s (Process ID : %d) does not answer since %d seconds: the game stops it", p->name, p->pid, limit);
		p->hangs++;

		if (p->pid > 0)
		{
			kill(p->pid, SIGKILL);
		}

		slave_stopped(p);
	}
	else if (!p->asked && p->quiet >= ((limit < PING_INTERVAL) ? 1 : PING_INTERVAL))
	{
		char number[SBUF_SIZE];

		XSNPRINTF(number, sizeof(number), "%u", ++p->ping);
		p->asked = clock_precise();
		p->quiet = 0;
		send_value(p, VALUE_PING, number);
	}
}

/**
 * @brief Send the certificate for TLS again when its files changed
 *
 * They are two, and are not written together: wait until nothing changes between two calls.
 */
static void watch_certificate(void)
{
	static CERTIFICATE_FILES last;
	CERTIFICATE_FILES found = certificate_files();

	for (SLAVE_PROCESS *p = slaves + TLS_SLAVE; p <= slaves + API_SLAVE; p++)
	{
		if (p->control >= 0 && memcmp(&found, &p->certificate, sizeof(found)) && !memcmp(&found, &last, sizeof(found)))
		{
			send_settings(p, VALUE_CERTIFICATE);
		}
	}

	last = found;
}

/** @brief Main loop: start again the slaves that stopped, and watch the others */
void slaves_update(void)
{
	static long last = 0;
	long second = clock_precise() / 1000;
	bool watch = second != last;

	last = second;

	if (watch && second % CERTIFICATE_INTERVAL == 0 && *mushconf.tls_certificate)
	{
		watch_certificate();
	}

	for (SLAVE_PROCESS *p = slaves; p < slaves + slave_count; p++)
	{
		/* After a change of the clock too */
		if (p->control < 0 && (time(NULL) >= p->next || time(NULL) < p->started) && can_start(p))
		{
			start_slave(p);

			if (p->control < 0)
			{
				slave_stopped(p);
			}
		}
		else if (p->control >= 0 && watch)
		{
			watch_slave(p);
		}
	}
}

/** @brief Main loop: watch the slaves. New clients wait there when too many are connected */
void slaves_prepare(fd_set *input_set)
{
	bool full = is_full();

	for (SLAVE_PROCESS *p = slaves; p < slaves + slave_count; p++)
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

/**
 * @brief Use a value that a slave sent
 *
 * @param p     Slave
 * @param name  Name
 * @param value Value
 */
static void use_value(SLAVE_PROCESS *p, const char *name, const char *value)
{
	if (!strcmp(name, VALUE_PONG))
	{
		if (p->asked && strtoul(value, NULL, 10) == p->ping)
		{
			p->delay = clock_precise() - p->asked;
			p->asked = 0;
		}

		return;
	}

	for (size_t i = 0; i < sizeof(answers) / sizeof(answers[0]); i++)
	{
		if (p == &slaves[answers[i].sender] && !strcmp(name, answers[i].name))
		{
			answers[i].use(name, value);
		}
	}

	if (p->module && p->module->answer)
	{
		p->module->answer(name, value);
	}
}

/** @brief Read a message of a slave. Returns false if there is none, or if the slave stopped */
static bool read_slave(SLAVE_PROCESS *p)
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

		slave_stopped(p);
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

/**
 * @brief Wait for a message of a slave, and use it. The whole game waits: only for an answer that comes at once
 *
 * The functions of the module get what comes, as in the main loop. They must not call this one.
 *
 * @param which        Slave
 * @param milliseconds Longest time
 * @return false if nothing came, or if the slave stopped
 */
bool slave_wait(int which, int milliseconds)
{
	SLAVE_PROCESS *p = &slaves[which];
	struct pollfd control = {.fd = p->control, .events = POLLIN};
	struct timespec start, now;
	int found = -1;
	long waited = 0;

	clock_gettime(CLOCK_MONOTONIC, &start);

	while (p->control >= 0 && waited / 1000 <= milliseconds)
	{
		found = poll(&control, 1, milliseconds - (int)(waited / 1000));
		clock_gettime(CLOCK_MONOTONIC, &now);
		waited = (long)(now.tv_sec - start.tv_sec) * 1000000 + (now.tv_nsec - start.tv_nsec) / 1000;

		if (found >= 0 || errno != EINTR)
		{
			break;
		}
	}

	/* A module can limit the sum of the waits of a command */
	mushstate.slave_waited += waited;

	if (found > 0)
	{
		read_slave(p);
	}

	return found > 0 && p->control >= 0;
}

/** @brief Main loop: read the messages of the slaves. One at each turn for new clients, a few for an answer */
void slaves_dispatch(fd_set *input_set)
{
	for (SLAVE_PROCESS *p = slaves; p < slaves + slave_count; p++)
	{
		if (p->control >= 0 && FD_ISSET(p->control, input_set))
		{
			/* A session can take the number of a descriptor that we close here */
			FD_CLR(p->control, input_set);

			for (int i = 0; read_slave(p) && !p->handler && i < ANSWERS_AT_ONCE; i++)
			{
				continue;
			}
		}
	}
}

/**
 * @brief Close the control connections. The slaves send the last texts to their clients, and stop
 *
 * A child of the game calls it too: the slaves must stop when the game does, not when its children do.
 */
void slaves_leave(void)
{
	for (SLAVE_PROCESS *p = slaves; p < slaves + slave_count; p++)
	{
		close_slave(p);
	}
}

/**
 * @brief First line that a player typed and that the next server has to run, or NULL
 *
 * After a crash, one of them could stop the game again. The answers for a program would become commands, and
 * before the login, the lines can have a password.
 */
static CBLK *waiting_commands(const DESC *d)
{
	return (mushstate.panicking || d->program_data || !(d->flags & DS_CONNECTED)) ? NULL : d->input_head;
}

/** @brief Number of the slave that has these sessions */
static int handler_number(const SESSION_HANDLER *handler)
{
	int number = CONNECTION_SLAVES - 1;

	while (number > TELNET_SLAVE && slaves[number].handler != handler)
	{
		number--;
	}

	return number;
}

/** @brief Write in the restart db what the next server needs to go on with the connections. The other slaves stop, and start again with it */
void slaves_save(FILE *f)
{
	for (SLAVE_PROCESS *p = slaves; p < slaves + CONNECTION_SLAVES; p++)
	{
		putstring(f, p->version);
		fprintf(f, "%d %d %d %d %ld %d\n", p->control, p->listener, p->port, p->pid, (long)p->started, p->local);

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
			char address[INET6_ADDRSTRLEN];
			int count = 0;

			for (CBLK *line = waiting_commands(d); line; line = line->hdr.nxt)
			{
				count++;
			}

			address_text(&d->address, address);
			fprintf(f, "%d %d %d %s %d %d %d %d %d ", d->descriptor, handler_number(d->handler), d->login_asked, address, d->width, d->height, d->terminal_colors, d->login_kind, count);
			putstring(f, ((SLAVE_SESSION *)d->session_data)->start);
			putstring(f, d->terminal_name);
			putstring(f, d->login_name);

			for (CBLK *line = waiting_commands(d); line; line = line->hdr.nxt)
			{
				putstring(f, line->cmd);
			}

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
 * @brief Read what slaves_save() wrote, once the sessions exist
 *
 * After an upgrade, the slaves are not those of this server: everybody has to connect again.
 */
void slaves_load(FILE *f)
{
	bool same = true, known = true;
	int descriptor = -1, number = 0, asked = 0, width = 0, height = 0, colors = 0, kind = 0, count = 0;
	char address[INET6_ADDRSTRLEN] = ""; /* Before v4.0.0.1294, a number */

	for (SLAVE_PROCESS *p = slaves; p < slaves + CONNECTION_SLAVES; p++)
	{
		char *version = slave_version(p), *saved = getstring(f, true);
		size_t length = strlen(p->name);

		/* Before v4.0.0.1258, a server writes other numbers here, or nothing. Before SSH, it only writes the first number */
		if (known && *saved && (strncmp(saved, p->name, length) || saved[length] != ' '))
		{
			known = false;
		}

		if (known)
		{
			char line[SBUF_SIZE] = "";

			long started = 0;
			int local = 0;

			/* Before v4.0.0.1285, a server writes three numbers */
			known = fgets(line, sizeof(line), f) != NULL && sscanf(line, "%d %d %d %d %ld %d", &p->control, &p->listener, &p->port, &p->pid, &started, &local) >= 3;
			p->started = (time_t)started;
			p->local = local != 0;
		}

		p->control = kept_socket(p->control);
		p->listener = kept_socket(p->listener);

		/* A slave that never ran has no version */
		if (!known || (*saved && strcmp(version, saved)))
		{
			same = false;
		}

		XFREE(saved);
		p->version = version;
	}

	/* The file of another version can have less numbers: its connections are closed below */
	while (known && fscanf(f, "%d %d %d %45s %d %d %d %d %d ", &descriptor, &number, &asked, address, &width, &height, &colors, &kind, &count) == 9)
	{
		char *start = getstring(f, true), *terminal = getstring(f, true), *login = getstring(f, true);
		DESC *typist = NULL;

		for (DESC *d = descriptor_list; d; d = d->next)
		{
			if (d->descriptor == descriptor)
			{
				address_read(address, &d->address);
				d->handler = slaves[(number > 0 && number < CONNECTION_SLAVES) ? number : TELNET_SLAVE].handler;
				session_keep(descriptor, false);
				d->width = width;
				d->height = height;
				d->login_kind = kind;
				set_terminal(d, colors, terminal);

				if (asked)
				{
					/* The password that waited is lost: the player can type it again */
					d->handler->login(d, false);
				}
				else if (*login)
				{
					/* The next line is still a password: it must not become a command. A new one is asked twice again: this file never has it */
					d->login_name = XSTRDUP(login, "d->login_name");
				}

				if (*start)
				{
					((SLAVE_SESSION *)d->session_data)->start = XSTRDUP(start, "session->start");
				}

				typist = d;
			}
		}

		/* What it typed before the restart, and that did not run */
		for (; count > 0 && !feof(f); count--)
		{
			char *line = getstring(f, true);

			if (typist && same)
			{
				typist->input_size += (int)strlen(line) + 1;
				save_command(typist, line);
			}

			erase_secret(line, strlen(line));
			XFREE(line);
		}

		XFREE(start);
		XFREE(terminal);
		XFREE(login);
	}

	for (SLAVE_PROCESS *p = slaves; p < slaves + CONNECTION_SLAVES; p++)
	{
		if (!same)
		{
			/* The old slaves stop when nothing holds these connections */
			close_slave(p);
		}
		else if (p->control >= 0)
		{
			p->delay = -1;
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

/** @brief What a slave does: "running", "waiting" for its next start, "missing" from the installation, or "off" if the game does not use it */
static const char *slave_state(const SLAVE_PROCESS *p)
{
	return (p->control >= 0) ? "running" : p->missing ? "missing" : (p->off || (p->handler && slave_listener(p) < 0)) ? "off" : "waiting";
}

/** @brief Number of its clients, or of its requests */
static int slave_work(const SLAVE_PROCESS *p)
{
	int count = p->work ? p->work() : 0;

	for (DESC *d = descriptor_list; d && !p->work; d = d->next)
	{
		count += d->handler == p->handler;
	}

	return count;
}

/** @brief Write the state of a slave. What slaves() can tell: to add something, add a function and a line */
static void write_state(const SLAVE_PROCESS *p, char *buff, char **bufc)
{
	XSAFELBSTR(slave_state(p), buff, bufc);
}

/** @brief Write the process number of a slave, 0 if it is stopped */
static void write_pid(const SLAVE_PROCESS *p, char *buff, char **bufc)
{
	XSAFELTOS(buff, bufc, (p->control >= 0) ? p->pid : 0, LBUF_SIZE);
}

/** @brief Write when a slave started, 0 if it is stopped */
static void write_started(const SLAVE_PROCESS *p, char *buff, char **bufc)
{
	XSAFELTOS(buff, bufc, (p->control >= 0) ? (long)p->started : 0, LBUF_SIZE);
}

/** @brief Write how many times a slave stopped */
static void write_stops(const SLAVE_PROCESS *p, char *buff, char **bufc)
{
	XSAFELTOS(buff, bufc, p->stops, LBUF_SIZE);
}

/** @brief Write how much work a slave has: players or requests */
static void write_work(const SLAVE_PROCESS *p, char *buff, char **bufc)
{
	XSAFELTOS(buff, bufc, slave_work(p), LBUF_SIZE);
}

/** @brief Write how many times a slave was replaced because it did not answer */
static void write_hangs(const SLAVE_PROCESS *p, char *buff, char **bufc)
{
	XSAFELTOS(buff, bufc, p->hangs, LBUF_SIZE);
}

/** @brief Write the time that a slave took for its last answer, -1 if it is stopped */
static void write_delay(const SLAVE_PROCESS *p, char *buff, char **bufc)
{
	XSAFELTOS(buff, bufc, (p->control >= 0) ? p->delay : -1, LBUF_SIZE);
}

static const struct
{
	const char *name;
	void (*write)(const SLAVE_PROCESS *p, char *buff, char **bufc);
} fields[] = {
	{"state", write_state},
	{"pid", write_pid},
	{"started", write_started},
	{"stops", write_stops},
	{"work", write_work},
	{"hangs", write_hangs},
	{"delay", write_delay},
};

/** @brief Softcode function slaves(): the names of the slaves, or what one of them does */
void fun_slaves(char *buff, char **bufc, dbref player __attribute__((unused)), dbref caller __attribute__((unused)), dbref cause __attribute__((unused)), char *fargs[], int nfargs, char *cargs[] __attribute__((unused)), int ncargs __attribute__((unused)))
{
	const char *separator = "";
	const SLAVE_PROCESS *found = NULL;

	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 0, 2, buff, bufc))
	{
		return;
	}

	for (const SLAVE_PROCESS *p = slaves; p < slaves + slave_count; p++)
	{
		if (nfargs == 0 || !*fargs[0])
		{
			XSAFELBSTR(separator, buff, bufc);
			XSAFELBSTR(p->name, buff, bufc);
			separator = " ";
		}
		else if (!strcasecmp(fargs[0], p->name) || !strcasecmp(fargs[0], strchr(p->name, '-') + 1))
		{
			found = p;
		}
	}

	if (nfargs == 0 || !*fargs[0])
	{
		return;
	}

	if (!found)
	{
		XSAFELBSTR("#-1 NO SUCH SLAVE", buff, bufc);
		return;
	}

	for (size_t i = 0; i < sizeof(fields) / sizeof(fields[0]); i++)
	{
		if (nfargs < 2 || !strcasecmp(fargs[1], fields[i].name))
		{
			XSAFELBSTR(separator, buff, bufc);
			fields[i].write(found, buff, bufc);
			separator = " ";
		}
	}

	if (!*separator)
	{
		XSAFELBSTR("#-1 NO SUCH FIELD", buff, bufc);
	}
}

/** @brief Show the slaves: "\@list slaves" */
void list_slaves(dbref player)
{
	raw_notify(player, "%-16s %-7s %8s %-11s %5s %5s %8s %s", "Slave", "State", "Process", "Started", "Stops", "Hangs", "Answer", "Work");

	for (const SLAVE_PROCESS *p = slaves; p < slaves + slave_count; p++)
	{
		char pid[SBUF_SIZE] = "-", started[SBUF_SIZE] = "-", delay[SBUF_SIZE] = "-";

		if (p->control >= 0)
		{
			XSNPRINTF(pid, sizeof(pid), "%d", p->pid);
			strftime(started, sizeof(started), "%m-%d %H:%M", localtime(&p->started));

			if (p->delay >= 0)
			{
				XSNPRINTF(delay, sizeof(delay), "%ld ms", p->delay);
			}
		}

		raw_notify(player, "%-16s %-7s %8s %-11s %5d %5d %8s %d %s", p->name, slave_state(p), pid, started, p->stops, p->hangs, delay, slave_work(p), p->unit);
	}
}

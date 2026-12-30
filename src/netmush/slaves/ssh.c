/**
 * @file ssh.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief SSH: encryption, login, and the line editor that a Telnet client has and an SSH one does not
 * @ingroup slaves
 * @version 4.0
 *
 * "ssh Name@game" logs in as this player: the game checks the password, with its usual limits, or knows
 * the public key of the client. This slave checks that the client has the private key.
 * The names "guest" and "new" lead to the login screen. A client only gets a session with the game:
 * no shell, no command, no file, no tunnel.
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#include "config.h"

#include "connection_terminal.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"
#include "messages.h"

#include <libssh/callbacks.h>
#include <libssh/libssh.h>
#include <libssh/server.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>

#define MAX_NAME 256	 /*!< Longest name of a player, with its end */
#define MAX_PASSWORD 1024 /*!< Longest password, with its end */
#define MAX_KEY 4096	 /*!< Longest public key in base64, with its end */
#define MAX_REQUESTS 32	 /*!< Requests of authentication for each client: many first try all their keys */
#define MAX_LAST_TEXT 256 /*!< Text that explains why the game closes the connection */
#define MAX_WRITE 16384

/* Keys of the line editor */
#define CTRL_C 0x03
#define CTRL_D 0x04
#define CTRL_U 0x15
#define CTRL_W 0x17
#define ESCAPE 0x1B
#define DELETE 0x7F

/** @brief What a client does */
typedef enum
{
	EXCHANGE_KEYS,
	LOGIN,
	OPEN /*!< The game accepted this client */
} STAGE;

/** @brief Escape sequence that a key sends */
typedef enum
{
	NO_SEQUENCE,
	SEQUENCE_START, /*!< After ESC */
	SEQUENCE_TEXT,	/*!< After ESC [ */
	SEQUENCE_LAST	/*!< After ESC O: one more byte */
} SEQUENCE;

/** @brief State of an SSH connection */
typedef struct
{
	TERMINAL terminal; /*!< What is common to all the protocols */
	ssh_session session;
	ssh_channel channel; /*!< Its only session, or NULL */
	STAGE stage;
	int requests;		  /*!< Requests of authentication */
	char name[MAX_NAME];  /*!< Name of the last request that had one: an answer to our question has none */
	ssh_message question; /*!< Password or key that the game checks, or NULL */
	bool only_known;	  /*!< The client only asks if the game knows its key: a yes is not a login */
	bool shell;			  /*!< The client is ready for the texts */
	bool pty;			  /*!< Somebody types: show it. Without it, a program sends lines */
	bool redraw;		  /*!< This terminal can erase its lines */
	bool after_cr;
	bool prompted; /*!< The cursor is after a question, which must stay */
	bool finished; /*!< The end of the session is sent */
	SEQUENCE sequence;
	char last_text[MAX_LAST_TEXT]; /*!< Last text before the login: SSH has no other place to show it */
	struct ssh_server_callbacks_struct server_callbacks;
	struct ssh_channel_callbacks_struct channel_callbacks;
} SSH;

static ssh_bind host = NULL; /*!< Only holds the key of the server */

/** @brief Stop: the game starts this slave again later */
static void give_up(const char *reason)
{
	log_text(reason);
	exit(EXIT_FAILURE);
}

/** @brief Make the key of the server, and give it to the game, which keeps it */
static void make_key(void)
{
	ssh_key key = NULL;
	char *text = NULL;
	bool sent = false;

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations" /* Its replacement only exists since libssh 0.12 */
	if (ssh_pki_generate(SSH_KEYTYPE_ED25519, 0, &key) == SSH_OK && ssh_pki_export_privkey_base64(key, NULL, NULL, NULL, &text) == SSH_OK)
#pragma GCC diagnostic pop
	{
		sent = control_send(VALUE_SSH_KEY, text);
		erase_secret(text, strlen(text));
	}

	ssh_string_free_char(text);
	ssh_key_free(key);

	if (!sent)
	{
		give_up("Cannot make the key of the server");
	}
}

/** @brief Start libssh, and ask the game for the key of the server */
static void ssh_start(void)
{
	if (ssh_init() != SSH_OK)
	{
		give_up("Cannot start libssh");
	}

	control_ask(VALUE_SSH_KEY);
}

/** @brief Use the key of the server, or make it at the first start. Returns true once there is one */
static bool ssh_value(const char *name, const char *value)
{
	static bool made = false;
	ssh_key key = NULL;
	char text[256];
	bool no = false;
	unsigned char *hash = NULL;
	size_t size = 0;

	if (strcmp(name, VALUE_SSH_KEY) || host)
	{
		return false;
	}

	if (value && !*value)
	{
		if (made)
		{
			/* With another key at each start, the clients would warn the players */
			give_up("The game cannot keep the key of the server");
		}

		made = true;
		make_key();
		control_ask(VALUE_SSH_KEY);
		return false;
	}

	if (!value || ssh_pki_import_privkey_base64(value, NULL, NULL, NULL, &key) != SSH_OK)
	{
		give_up("Cannot read the key of the server");
	}

	/* The players can compare it with the one that their client shows at the first connection */
	if (ssh_get_publickey_hash(key, SSH_PUBLICKEY_HASH_SHA256, &hash, &size) == SSH_OK)
	{
		char *print = ssh_get_fingerprint_hash(SSH_PUBLICKEY_HASH_SHA256, hash, size);

		snprintf(text, sizeof(text), "%s of the server: %s", made ? "New key" : "Key", print ? print : "");
		log_text(text);
		ssh_string_free_char(print);
		ssh_clean_pubkey_hash(&hash);
	}

	/* Not the settings that the system has for other servers */
	host = ssh_bind_new();

	if (!host || ssh_bind_options_set(host, SSH_BIND_OPTIONS_PROCESS_CONFIG, &no) < 0 || ssh_bind_options_set(host, SSH_BIND_OPTIONS_BANNER, "TinyMUSH") < 0 ||
		ssh_bind_options_set(host, SSH_BIND_OPTIONS_IMPORT_KEY, key) < 0)
	{
		give_up("Cannot prepare libssh");
	}

	return true;
}

/** @brief Tell if a name leads to the login screen */
static bool is_visitor(const char *name)
{
	return !strcasecmp(name, "guest") || !strcasecmp(name, "new");
}

/**
 * @brief Tell if the game can take a name or a password as a line
 *
 * @param text Text
 * @param room Room for it in the message
 */
static bool is_line(const char *text, size_t room)
{
	size_t size = strlen(text);

	if (size == 0 || size >= room || (utf8_mode ? !utf8_is_ascii(text) && !utf8_is_valid(text) : !utf8_is_ascii(text)))
	{
		return false;
	}

	for (; *text; text++)
	{
		if ((unsigned char)*text < ' ' || *text == DELETE)
		{
			return false;
		}
	}

	return true;
}

/**
 * @brief The client asks for the only thing that it can have: a session with the game
 *
 * @param session Session of libssh
 * @param data    Client
 */
static ssh_channel open_channel(ssh_session session, void *data)
{
	CLIENT *c = data;
	SSH *s = (SSH *)c->state;

	if (s->channel)
	{
		return NULL;
	}

	s->channel = ssh_channel_new(session);

	if (s->channel)
	{
		ssh_set_channel_callbacks(s->channel, &s->channel_callbacks);
	}

	return s->channel;
}

/**
 * @brief The window of the client changes its size. Called by libssh
 *
 * @param session      Session of libssh
 * @param channel      Channel of libssh
 * @param width        Columns
 * @param height       Lines
 * @param pixel_width  Not used
 * @param pixel_height Not used
 * @param data         Client
 */
static int resize_terminal(ssh_session session __attribute__((unused)), ssh_channel channel __attribute__((unused)), int width, int height, int pixel_width __attribute__((unused)),
						   int pixel_height __attribute__((unused)), void *data)
{
	CLIENT *c = data;

	/* The same limits as Telnet */
	set_screen(c, &((SSH *)c->state)->terminal, (width >= 0 && width <= 0xFFFF) ? width : 0, (height >= 0 && height <= 0xFFFF) ? height : 0);
	return SSH_OK;
}

/**
 * @brief The client asks for a terminal. Called by libssh
 *
 * @param session      Session of libssh
 * @param channel      Channel of libssh
 * @param term         Name of the terminal
 * @param width        Columns
 * @param height       Lines
 * @param pixel_width  Not used
 * @param pixel_height Not used
 * @param data         Client
 */
static int open_terminal(ssh_session session, ssh_channel channel, const char *term, int width, int height, int pixel_width, int pixel_height, void *data)
{
	CLIENT *c = data;
	SSH *s = (SSH *)c->state;
	char name[TERMINAL_NAME_SIZE];

	terminal_name(name, term ? term : "", term ? strlen(term) : 0);
	s->pty = true;
	s->redraw = *name && strcasecmp(name, "dumb");
	send_game(c, LINE_TERMINAL, "%d %s", terminal_colors(name), name);
	return resize_terminal(session, channel, width, height, pixel_width, pixel_height, data);
}

/**
 * @brief The client asks to start. Called by libssh
 *
 * @param session Session of libssh
 * @param channel Channel of libssh
 * @param data    Client
 */
static int open_shell(ssh_session session __attribute__((unused)), ssh_channel channel __attribute__((unused)), void *data)
{
	((SSH *)((CLIENT *)data)->state)->shell = true;
	return SSH_OK;
}

/** @brief The game accepts this client */
static void accept_login(CLIENT *c, ssh_message request)
{
	SSH *s = (SSH *)c->state;

	*s->last_text = '\0';
	s->stage = OPEN;
	s->server_callbacks.userdata = c;
	s->server_callbacks.channel_open_request_session_function = open_channel;
	ssh_callbacks_init(&s->server_callbacks);
	s->channel_callbacks.userdata = c;
	s->channel_callbacks.channel_pty_request_function = open_terminal;
	s->channel_callbacks.channel_pty_window_change_function = resize_terminal;
	s->channel_callbacks.channel_shell_request_function = open_shell;
	ssh_callbacks_init(&s->channel_callbacks);
	ssh_set_server_callbacks(s->session, &s->server_callbacks);
	ssh_message_auth_reply_success(request, 0);
}

/**
 * @brief Ask the game to check a password. Returns false if the answer is no at once
 *
 * @param c        Client
 * @param name     Player
 * @param password Password
 */
static bool ask_game(CLIENT *c, const char *name, const char *password)
{
	if (!is_line(name, MAX_NAME) || !password || !is_line(password, MAX_PASSWORD))
	{
		return false;
	}

	*((SSH *)c->state)->last_text = '\0';
	send_text_line(c, LINE_LOGIN, name);
	send_text_line(c, LINE_PASSWORD, password);
	return true;
}

/**
 * @brief Ask the game about a public key. Returns false if the answer is no at once
 *
 * @param c       Client
 * @param name    Player
 * @param request Request
 */
static bool ask_key(CLIENT *c, const char *name, ssh_message request)
{
	SSH *s = (SSH *)c->state;
	char *text = NULL, line[MAX_KEY + 1];
	bool asked = false;

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations" /* As for the password */
	enum ssh_publickey_state_e state = ssh_message_auth_publickey_state(request);
	ssh_key key = ssh_message_auth_pubkey(request);
#pragma GCC diagnostic pop

	if ((state != SSH_PUBLICKEY_STATE_NONE && state != SSH_PUBLICKEY_STATE_VALID) || !key || !is_line(name, MAX_NAME))
	{
		return false;
	}

	if (ssh_pki_export_pubkey_base64(key, &text) == SSH_OK && is_line(text, MAX_KEY))
	{
		s->only_known = state != SSH_PUBLICKEY_STATE_VALID;
		send_text_line(c, LINE_LOGIN, name);
		snprintf(line, sizeof(line), "%c%s", s->only_known ? '0' : '1', text);
		send_text_line(c, LINE_KEY, line);
		asked = true;
	}

	ssh_string_free_char(text);
	return asked;
}

/** @brief Answer a request before the login. Returns false to close the connection */
static bool answer_request(CLIENT *c, ssh_message request)
{
	SSH *s = (SSH *)c->state;
	int method = ssh_message_subtype(request);

	if (ssh_message_type(request) != SSH_REQUEST_AUTH)
	{
		ssh_message_reply_default(request);
		ssh_message_free(request);
		return true;
	}

	/* The client does not wait for the answer of the game, or tries for too long */
	if (s->question || ++s->requests > MAX_REQUESTS)
	{
		ssh_message_free(request);
		return false;
	}

	const char *name = ssh_message_auth_user(request), *password = NULL;
	bool asked = false;

	if (name && is_visitor(name))
	{
		accept_login(c, request);
		send_game(c, LINE_WELCOME, "%s", "");
		ssh_message_free(request);
		return true;
	}

	if (method == SSH_AUTH_METHOD_PASSWORD)
	{
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations" /* The callback that replaces it wants an answer at once: the game needs time */
		password = ssh_message_auth_password(request);
#pragma GCC diagnostic pop
		asked = name && ask_game(c, name, password);
	}
	else if (method == SSH_AUTH_METHOD_PUBLICKEY)
	{
		asked = name && ask_key(c, name, request);
	}
	else if (method == SSH_AUTH_METHOD_INTERACTIVE)
	{
		if (!ssh_message_auth_kbdint_is_response(request))
		{
			const char *question = "Password: ";
			char show = 0;

			snprintf(s->name, sizeof(s->name), "%s", name && strlen(name) < sizeof(s->name) ? name : "");

			ssh_message_auth_interactive_request(request, "", "", 1, &question, &show);
			ssh_message_free(request);
			return true;
		}

		if (ssh_userauth_kbdint_getnanswers(s->session) == 1)
		{
			password = ssh_userauth_kbdint_getanswer(s->session, 0);
			asked = ask_game(c, s->name, password);
		}
	}

	if (asked)
	{
		s->only_known = s->only_known && method == SSH_AUTH_METHOD_PUBLICKEY;
		s->question = request;
		return true;
	}

	ssh_message_reply_default(request);
	ssh_message_free(request);
	return true;
}

/** @brief Prepare a new client */
static bool ssh_opened(CLIENT *c)
{
	SSH *s = (SSH *)c->state;
	int fd = dup(c->client), on = 1; /* libssh closes its own */

	s->session = ssh_new();

	if (!s->session || fd < 0 || ssh_bind_accept_fd(host, s->session, fd) != SSH_OK)
	{
		if (fd >= 0 && (!s->session || ssh_get_fd(s->session) != fd))
		{
			close(fd);
		}

		return false;
	}

	/* What is typed comes back at once, before the answer of the game */
	setsockopt(c->client, IPPROTO_TCP, TCP_NODELAY, &on, sizeof(on));
	ssh_set_blocking(s->session, 0);
	ssh_options_set(s->session, SSH_OPTIONS_COMPRESSION, "no");
	ssh_set_auth_methods(s->session, SSH_AUTH_METHOD_PASSWORD | SSH_AUTH_METHOD_INTERACTIVE | SSH_AUTH_METHOD_PUBLICKEY);
	return true;
}

/** @brief Columns of the line that is typed */
static int line_width(const TERMINAL *t)
{
	int width = 0;

	if (t->line_end > t->line)
	{
		*t->line_end = '\0';

		for (const char *at = t->line; at < t->line_end;)
		{
			size_t size = (*at & 0x80) ? utf8_size(at) : 1;

			width += (*at & 0x80) ? utf8_width(at, size) : 1;
			at += size;
		}
	}

	return width;
}

/**
 * @brief Show what is typed
 *
 * @param c    Client
 * @param text Text
 * @param size Its size
 */
static void echo(CLIENT *c, const char *text, size_t size)
{
	SSH *s = (SSH *)c->state;

	if (s->pty && !s->terminal.hidden)
	{
		send_client(c, text, size);
	}
}

/**
 * @brief Erase characters of the line that the client types
 *
 * @param c     Client
 * @param width How many columns
 */
static void erase(CLIENT *c, int width)
{
	for (; width > 0; width--)
	{
		echo(c, "\b \b", 3);
	}
}

/**
 * @brief Read the byte of an escape sequence: the arrows and the other keys do nothing. Returns false if it is not one
 *
 * @param s  Terminal of SSH
 * @param ch Byte
 */
static bool read_sequence(SSH *s, unsigned char ch)
{
	switch (s->sequence)
	{
	case SEQUENCE_START:
		s->sequence = (ch == '[') ? SEQUENCE_TEXT : (ch == 'O') ? SEQUENCE_LAST : NO_SEQUENCE;
		return true;

	case SEQUENCE_TEXT:
		if (ch >= 0x40 && ch <= 0x7E)
		{
			s->sequence = NO_SEQUENCE;
		}

		return ch >= ' ';

	case SEQUENCE_LAST:
		s->sequence = NO_SEQUENCE;
		return ch >= ' ';

	default:
		return false;
	}
}

/**
 * @brief Read a key. Returns false if the player leaves
 *
 * @param c  Client
 * @param ch Byte
 */
static bool read_key(CLIENT *c, unsigned char ch)
{
	SSH *s = (SSH *)c->state;
	TERMINAL *t = &s->terminal;
	bool after_cr = s->after_cr;

	s->after_cr = false;

	if (s->pty && read_sequence(s, ch))
	{
		return true;
	}

	s->sequence = NO_SEQUENCE;

	if (ch == '\r' || ch == '\n')
	{
		if (ch == '\n' && after_cr)
		{
			return true;
		}

		s->after_cr = ch == '\r';

		if (s->pty)
		{
			send_client(c, "\r\n", 2); /* Even after a password */
		}

		s->prompted = false;
		finish_line(c, t);
	}
	else if (ch == '\b' || ch == DELETE)
	{
		if (t->line_end > t->line)
		{
			erase(c, erase_character(t));
		}
	}
	else if (s->pty && (ch == CTRL_U || ch == CTRL_C))
	{
		erase(c, line_width(t));
		forget_line(t);
	}
	else if (s->pty && ch == CTRL_W)
	{
		int width = line_width(t);

		while (t->line_end > t->line && t->line_end[-1] == ' ')
		{
			erase_character(t);
		}

		while (t->line_end > t->line && t->line_end[-1] != ' ')
		{
			erase_character(t);
		}

		erase(c, width - line_width(t));
	}
	else if (s->pty && ch == CTRL_D)
	{
		return t->line_end > t->line;
	}
	else if (s->pty && ch == ESCAPE)
	{
		s->sequence = SEQUENCE_START;
	}
	else if (is_text(ch) && !(s->pty && ch == '\a'))
	{
		char byte = (s->pty && ch == '\t') ? ' ' : (char)ch;
		unsigned int lost = c->lost;

		type_character(c, t, byte);

		if (c->lost == lost)
		{
			echo(c, &byte, 1);
		}
	}

	return true;
}

/** @brief Read what the client typed. Returns false if it leaves */
static bool read_channel(CLIENT *c)
{
	static char data[CLIENT_READ];
	SSH *s = (SSH *)c->state;
	int got = ssh_channel_read_nonblocking(s->channel, data, sizeof(data), 0);

	c->again = got == (int)sizeof(data);

	if (got <= 0)
	{
		return got != SSH_ERROR && got != SSH_EOF && !ssh_channel_is_eof(s->channel) && !ssh_channel_is_closed(s->channel);
	}

	c->received += (unsigned int)got;

	for (int i = 0; i < got; i++)
	{
		if (!read_key(c, (unsigned char)data[i]))
		{
			return false;
		}
	}

	return true;
}

/** @brief Send what waits, as much as the client accepts. Returns false after an error */
static bool write_channel(CLIENT *c)
{
	SSH *s = (SSH *)c->state;
	const char *data = NULL;
	size_t size = 0;

	/* What libssh keeps has no limit: give it more only when it is empty */
	while (!(ssh_get_poll_flags(s->session) & SSH_WRITE_PENDING) && (size = client_waiting(c, &data)) > 0)
	{
		size_t window = ssh_channel_window_size(s->channel);
		int written = 0;

		size = (size < window) ? size : window;
		size = (size < MAX_WRITE) ? size : MAX_WRITE;

		if (size == 0)
		{
			break;
		}

		written = ssh_channel_write(s->channel, data, (uint32_t)size);

		if (written < 0)
		{
			return false;
		}

		if (written == 0)
		{
			break;
		}

		client_sent(c, (size_t)written);
	}

	return true;
}

/** @brief Read and write for a client. Returns false if it is gone */
static bool ssh_exchange(CLIENT *c)
{
	SSH *s = (SSH *)c->state;

	if (s->stage == EXCHANGE_KEYS)
	{
		int state = ssh_handle_key_exchange(s->session);

		if (state == SSH_OK)
		{
			s->stage = LOGIN;
		}
		else if (state != SSH_AGAIN)
		{
			return false;
		}
	}

	if (s->stage != EXCHANGE_KEYS)
	{
		/* It also reads and writes on the network. After the login, the callbacks answer the requests */
		for (ssh_message request; s->stage == LOGIN && (request = ssh_message_get(s->session)) != NULL;)
		{
			if (!answer_request(c, request))
			{
				return false;
			}
		}

		if (s->stage == OPEN)
		{
			ssh_message_free(ssh_message_get(s->session));
		}
	}

	c->again = false;

	if (s->channel && !c->client_ended && !read_channel(c))
	{
		c->client_ended = true;
	}

	if (s->channel && s->shell && !write_channel(c))
	{
		return false;
	}

	c->writing = (ssh_get_poll_flags(s->session) & SSH_WRITE_PENDING) != 0;
	return ssh_is_connected(s->session) && !(ssh_get_status(s->session) & (SSH_CLOSED | SSH_CLOSED_ERROR));
}

/**
 * @brief Keep the start of a text of the game, on one line, for a client that has no screen yet
 *
 * @param s    Terminal of SSH
 * @param text Text
 */
static void keep_text(SSH *s, const char *text)
{
	size_t length = strlen(s->last_text);

	for (; *text && length < sizeof(s->last_text) - 1; text++)
	{
		char ch = (*text >= ' ' && *text <= '~') ? *text : ' ';

		if (ch != ' ' || (length > 0 && s->last_text[length - 1] != ' '))
		{
			s->last_text[length++] = ch;
		}
	}

	s->last_text[length] = '\0';
}

/**
 * @brief Send a text of the game. It must not cut the line that is typed: erase it, and write it again after
 *
 * @param c    Client
 * @param text Text
 */
static void ssh_text(CLIENT *c, const char *text)
{
	SSH *s = (SSH *)c->state;
	TERMINAL *t = &s->terminal;
	size_t length = strlen(text);
	int width = 0;

	if (s->stage != OPEN)
	{
		keep_text(s, text);
		return;
	}

	if (s->redraw && !t->hidden && !s->prompted && length && text[length - 1] == '\n')
	{
		width = line_width(t);
	}

	if (width > 0)
	{
		char up[32] = "";

		if (t->width > 0 && width > t->width)
		{
			snprintf(up, sizeof(up), "\033[%dA", (width - 1) / t->width);
			send_client(c, up, strlen(up));
		}

		send_client(c, "\r\033[J", 4);
	}

	send_text(c, t, text);

	if (width > 0)
	{
		send_client(c, t->line, (size_t)(t->line_end - t->line));
	}
}

/**
 * @brief Message of the game for the terminal of the client
 *
 * @param c       Client
 * @param type    MESSAGE_*
 * @param content Rest of the message
 */
static void ssh_message_of_game(CLIENT *c, char type, const char *content)
{
	SSH *s = (SSH *)c->state;

	if (type == MESSAGE_CHARSET)
	{
		read_charset(&s->terminal, content);
	}
	else if (type == MESSAGE_PROMPT)
	{
		s->prompted = true;
	}
	else if (type == MESSAGE_HIDE)
	{
		s->terminal.hidden = s->terminal.line_wanted = *content == '1';
	}
	else if (type == MESSAGE_LOGIN && s->question)
	{
		if (*content == '1' && s->only_known)
		{
			ssh_message_auth_reply_pk_ok_simple(s->question);
		}
		else if (*content == '1')
		{
			accept_login(c, s->question);
		}
		else
		{
			ssh_message_reply_default(s->question);
		}

		ssh_message_free(s->question);
		s->question = NULL;
	}
}

/**
 * @brief The game closed the connection, and its last text is sent
 *
 * A client that sees the end of its session closes the connection itself. If we do it before, it shows an error.
 *
 * @param c   Client
 * @param now Do not wait for the client
 */
static bool ssh_finish(CLIENT *c, bool now)
{
	SSH *s = (SSH *)c->state;

	if (s->channel && !now)
	{
		if (!s->finished && ssh_channel_is_open(s->channel))
		{
			ssh_channel_request_send_exit_status(s->channel, 0);
			ssh_channel_send_eof(s->channel);
			ssh_channel_close(s->channel);
		}

		s->finished = true;
		return false;
	}

	if (!s->channel && *s->last_text)
	{
		ssh_session_set_disconnect_message(s->session, s->last_text);
	}

	ssh_disconnect(s->session);
	s->channel = NULL;
	return true;
}

/** @brief Free what SSH kept for a client */
static void ssh_closed(CLIENT *c)
{
	SSH *s = (SSH *)c->state;

	ssh_message_free(s->question);
	ssh_free(s->session);
	forget_line(&s->terminal);
}

const PROTOCOL protocol = {
	.state_size = sizeof(SSH),
	.whole_lines = true,
	.start = ssh_start,
	.value = ssh_value,
	.opened = ssh_opened,
	.exchange = ssh_exchange,
	.text = ssh_text,
	.message = ssh_message_of_game,
	.finish = ssh_finish,
	.closed = ssh_closed,
};

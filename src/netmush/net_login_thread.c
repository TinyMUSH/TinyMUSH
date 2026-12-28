/**
 * @file net_login_thread.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Hash the passwords that are typed, without stopping the game
 * @version 4.0
 *
 * A good hash is slow on purpose: about 50 milliseconds. The "connect", "create" or "@password" command of
 * a connection stays the first of its queue while a thread works. The connection then runs it as usual, and
 * finds here the hashes that it needs. If they are not here, for example because "@password" comes from an
 * object, the main loop hashes the passwords itself.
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

#ifdef HAVE_CRYPT_H
#include <crypt.h>
#endif
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

/**
 * @brief Erase a secret. The compiler cannot skip it, and macOS has no explicit_bzero().
 */
void erase_secret(void *secret, size_t size)
{
	volatile unsigned char *byte = secret;

	while (size-- > 0)
	{
		*byte++ = 0;
	}
}

#ifdef HAVE_CRYPT_R
/* An address with more passwords than this loses those of the visitors who left */
#define LOGIN_MAX_WAITING 10

/**
 * @brief A password to hash, then its hash
 */
typedef struct login_check
{
	struct login_check *next;
	unsigned long id;	  /*!< Same number as login_id of the connection */
	in_addr_t address;	  /*!< Address of the visitor */
	unsigned long turn;	  /*!< When it can go */
	char *password;		  /*!< Password that was typed, NULL if there is only a new one */
	char *old_password;	  /*!< The same without its accents, or NULL: see old_password(). Only hashed if the other one is wrong */
	char *setting;		  /*!< Hash of the player, which has the settings to use */
	char *hash;			  /*!< Result, NULL if it failed */
	char *old_hash;		  /*!< Result for the password without its accents, NULL if it was not hashed */
	char *new_password;	  /*!< New password, or NULL. It is only hashed if the other one is right */
	char *new_setting;	  /*!< Settings to use */
	char *new_hash;		  /*!< Result, NULL if it failed */
} LOGIN_CHECK;

/* These lists are shared with the thread: use them with the lock, and never wait while you hold it.
 * The memory comes from malloc(), because XMALLOC() is only for the main thread. */
static pthread_mutex_t check_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t check_wakeup = PTHREAD_COND_INITIALIZER;
static LOGIN_CHECK *requests = NULL; /*!< In the order of their turns */
static unsigned long current_turn = 0;
static LOGIN_CHECK *answers = NULL;
static int answer_pipe[2] = {-1, -1}; /*!< Wakes up the select() of the main loop */
static bool started = false;

static void free_check(LOGIN_CHECK *check)
{
	if (check->password)
	{
		erase_secret(check->password, strlen(check->password));
	}

	if (check->new_password)
	{
		erase_secret(check->new_password, strlen(check->new_password));
	}

	if (check->old_password)
	{
		erase_secret(check->old_password, strlen(check->old_password));
	}

	free(check->password);
	free(check->old_password);
	free(check->old_hash);
	free(check->setting);
	free(check->hash);
	free(check->new_password);
	free(check->new_setting);
	free(check->new_hash);
	free(check);
}

/**
 * @brief Add a request. Each address gets one place in each turn, so that nobody can delay the others.
 */
static void add_request(LOGIN_CHECK *check)
{
	LOGIN_CHECK **place = &requests;

	check->turn = current_turn;

	for (LOGIN_CHECK *other = requests; other != NULL; other = other->next)
	{
		if (other->address == check->address)
		{
			check->turn = other->turn;
		}
	}

	check->turn++;

	while (*place != NULL && (*place)->turn <= check->turn)
	{
		place = &(*place)->next;
	}

	check->next = *place;
	*place = check;
}

/**
 * @brief Hash a password, in the thread
 *
 * @return Hash from malloc(), or NULL if it failed
 */
static char *hash_in_thread(const char *password, const char *setting)
{
	struct crypt_data *data = calloc(1, sizeof(struct crypt_data));
	char *result = NULL;

	if (data != NULL)
	{
		const char *hash = crypt_r(password, setting, data);

		result = (hash && *hash && *hash != '*') ? strdup(hash) : NULL;
		erase_secret(data, sizeof(struct crypt_data));
		free(data);
	}

	return result;
}

static void *login_thread(void *args)
{
	(void)args;

	while (true)
	{
		LOGIN_CHECK *check = NULL, **last = &answers;
		bool right = false;

		pthread_mutex_lock(&check_lock);

		while (requests == NULL)
		{
			pthread_cond_wait(&check_wakeup, &check_lock);
		}

		check = requests;
		requests = check->next;
		check->next = NULL;
		current_turn = check->turn;
		pthread_mutex_unlock(&check_lock);

		if (check->password != NULL)
		{
			check->hash = hash_in_thread(check->password, check->setting);
			right = check->hash != NULL && !strcmp(check->hash, check->setting);
		}

		if (!right && check->old_password != NULL)
		{
			check->old_hash = hash_in_thread(check->old_password, check->setting);
			right = check->old_hash != NULL && !strcmp(check->old_hash, check->setting);
		}

		if (check->new_password != NULL && (check->password == NULL || right))
		{
			check->new_hash = hash_in_thread(check->new_password, check->new_setting);
		}

		pthread_mutex_lock(&check_lock);

		while (*last != NULL)
		{
			last = &(*last)->next;
		}

		*last = check;
		pthread_mutex_unlock(&check_lock);

		/* If the pipe is full, the main loop already has to wake up */
		if (write(answer_pipe[1], "", 1) < 0)
		{
			continue;
		}
	}

	return NULL;
}

/**
 * @brief Did the visitor close the connection?
 */
static bool has_left(DESC *d)
{
	char byte = 0;
	struct pollfd state = {.fd = d->descriptor, .events = POLLIN};
	ssize_t got = 0;

#ifdef POLLRDHUP
	/* Sees it even behind text that nobody read yet */
	state.events |= POLLRDHUP;

	if (poll(&state, 1, 0) > 0 && (state.revents & POLLRDHUP))
	{
		return true;
	}
#else
	poll(&state, 1, 0);
#endif

	if (state.revents & (POLLHUP | POLLERR))
	{
		return true;
	}

	got = recv(d->descriptor, &byte, 1, MSG_PEEK | MSG_DONTWAIT);
	return got == 0;
}

/**
 * @brief Close the connections of the visitors who left, when their address has many passwords to check
 *
 * The main loop does not read a connection that has a command to run: it cannot see that they left.
 * The first ones stay, because a script can send its commands and close its side.
 */
static void drop_visitors_who_left(void)
{
	unsigned long turn = 0;
	DESC *next = NULL;

	pthread_mutex_lock(&check_lock);
	turn = current_turn;
	pthread_mutex_unlock(&check_lock);

	for (DESC *d = descriptor_list; d; d = next)
	{
		next = d->next;

		if (d->login_id != 0 && d->login_turn > turn + LOGIN_MAX_WAITING && has_left(d))
		{
			bsd_conn_shutdown(d, R_SOCKDIED);
		}
	}
}

/**
 * @brief Remove a request that the thread did not start yet
 */
static void cancel_request(unsigned long id)
{
	LOGIN_CHECK *check = NULL;

	pthread_mutex_lock(&check_lock);

	for (LOGIN_CHECK **place = &requests; *place != NULL; place = &(*place)->next)
	{
		if ((*place)->id == id)
		{
			check = *place;
			*place = check->next;
			break;
		}
	}

	pthread_mutex_unlock(&check_lock);

	if (check != NULL)
	{
		free_check(check);
	}
}

/**
 * @brief Give the answers to the connections that still wait for them
 */
static void take_answers(int fd, void *data)
{
	char buffer[64];
	LOGIN_CHECK *check = NULL, *next = NULL;

	(void)data;

	while (read(fd, buffer, sizeof(buffer)) > 0)
	{
		continue;
	}

	pthread_mutex_lock(&check_lock);
	check = answers;
	answers = NULL;
	pthread_mutex_unlock(&check_lock);

	for (; check != NULL; check = next)
	{
		next = check->next;

		for (DESC *d = descriptor_list; d; d = d->next)
		{
			if (d->login_id == check->id)
			{
				d->login_id = 0;
				d->login_ready = true;
				d->login_password = check->password ? XSTRDUP(check->password, "d->login_password") : NULL;
				d->login_setting = check->setting ? XSTRDUP(check->setting, "d->login_setting") : NULL;
				d->login_hash = check->hash ? XSTRDUP(check->hash, "d->login_hash") : NULL;
				d->login_old_password = check->old_hash ? XSTRDUP(check->old_password, "d->login_old_password") : NULL;
				d->login_old_hash = check->old_hash ? XSTRDUP(check->old_hash, "d->login_old_hash") : NULL;
				d->login_new_password = check->new_hash ? XSTRDUP(check->new_password, "d->login_new_password") : NULL;
				d->login_new_hash = check->new_hash ? XSTRDUP(check->new_hash, "d->login_new_hash") : NULL;
				break;
			}
		}

		free_check(check);
	}

	drop_visitors_who_left();
}

/**
 * @brief Start the thread. Without it, the main loop hashes the passwords itself.
 */
void login_thread_start(void)
{
	pthread_t thread;
	sigset_t blocked, previous;
	int err = 0;

	if (pipe(answer_pipe) < 0)
	{
		log_perror("CON", "FAIL", "login_thread_start", "pipe");
		return;
	}

	for (int i = 0; i < 2; i++)
	{
		fcntl(answer_pipe[i], F_SETFD, FD_CLOEXEC);
		fcntl(answer_pipe[i], F_SETFL, O_NONBLOCK);
	}

	if (!fd_watch_add(answer_pipe[0], take_answers, NULL))
	{
		log_write(LOG_ALWAYS, "CON", "FAIL", "Cannot watch the thread of the passwords");
		return;
	}

	/* As for the DNS thread: signals are for the main thread, but those of a crash */
	sigfillset(&blocked);
	sigdelset(&blocked, SIGSEGV);
	sigdelset(&blocked, SIGBUS);
	sigdelset(&blocked, SIGILL);
	sigdelset(&blocked, SIGFPE);
	sigdelset(&blocked, SIGABRT);
	pthread_sigmask(SIG_SETMASK, &blocked, &previous);
	err = pthread_create(&thread, NULL, login_thread, NULL);
	pthread_sigmask(SIG_SETMASK, &previous, NULL);

	if (err)
	{
		log_write(LOG_ALWAYS, "CON", "FAIL", "Cannot start the thread of the passwords: %s", strerror(err));
		return;
	}

	pthread_detach(thread);
	started = true;
}

/**
 * @brief Give passwords to the thread
 *
 * @param d			   Connection that has to wait
 * @param player	   Player whose password is checked, or NOTHING
 * @param password	   Password that was typed for this player
 * @param new_password New password to hash, or NULL
 */
static void send_request(DESC *d, dbref player, const char *password, const char *new_password)
{
	static unsigned long last_id = 0;
	char setting[64];
	LOGIN_CHECK *check = calloc(1, sizeof(LOGIN_CHECK));
	bool complete = check != NULL;

	if (complete && player != NOTHING)
	{
		dbref aowner = NOTHING;
		int aflags = 0, alen = 0;
		char *stored = atr_get(player, A_PASS, &aowner, &aflags, &alen);

		if (is_password_hash(stored))
		{
			char *old = old_password(password);

			complete = (check->password = strdup(password)) != NULL && (check->setting = strdup(stored)) != NULL &&
					   (old == NULL || (check->old_password = strdup(old)) != NULL);

			if (old)
			{
				erase_secret(old, strlen(old));
				XFREE(old);
			}
		}

		XFREE(stored);
	}

	if (complete && new_password != NULL && new_password_setting(setting, sizeof(setting)))
	{
		complete = (check->new_password = strdup(new_password)) != NULL && (check->new_setting = strdup(setting)) != NULL;
	}

	if (complete && (check->password != NULL || check->new_password != NULL))
	{
		check->id = d->login_id = ++last_id;
		check->address = d->address.sin_addr.s_addr;
		pthread_mutex_lock(&check_lock);
		add_request(check);
		d->login_turn = check->turn;
		pthread_cond_signal(&check_wakeup);
		pthread_mutex_unlock(&check_lock);
	}
	else if (check != NULL)
	{
		free_check(check);
	}
}

/**
 * @brief Find the passwords of a "connect" or "create" command, or the one that follows "cn"
 */
static void read_login_command(DESC *d, const char *command)
{
	char *word = XMALLOC(LBUF_SIZE, "word"), *user = XMALLOC(LBUF_SIZE, "user"), *password = XMALLOC(LBUF_SIZE, "password");
	dbref player = NOTHING;

	read_login(d, command, word, user, password);

	/* The same words as check_connect() */
	if (!strncmp(word, "co", 2) || !strncmp(word, "cd", 2))
	{
		/* It gives another name and another password to the guests */
		if (!(Good_obj(mushconf.guest_char) && string_prefix(user, mushconf.guest_basename)) && (player = lookup_player(NOTHING, user, 0)) != NOTHING)
		{
			send_request(d, player, password, NULL);
		}
	}
	else if (!strncmp(word, "cr", 2) && (mushconf.control_flags & CF_LOGIN) && !(d->host_info & H_REGISTRATION))
	{
		char *text = trim_spaces(password); /* As create_player() */

		if (lookup_player(NOTHING, user, 0) == NOTHING && ok_player_name(user) && badname_check(user) && ok_password(text, NOTHING))
		{
			send_request(d, NOTHING, NULL, text);
		}

		erase_secret(text, strlen(text));
		XFREE(text);
	}

	erase_secret(password, strlen(password));
	XFREE(word);
	XFREE(user);
	XFREE(password);
}

/**
 * @brief Find the passwords of a "@password" command, or the one of "@sshkey/add"
 */
static void read_password_command(DESC *d, const char *command)
{
	char *line = NULL, *text = NULL, *first = NULL, *second = NULL;
	size_t length = 0;
	CMDENT *entry = NULL;

	while (isspace((unsigned char)*command))
	{
		command++;
	}

	if (*command != '@')
	{
		return;
	}

	line = XSTRDUP(command, "line");
	length = strlen(line);

	for (text = line; *text && !isspace((unsigned char)*text); text++)
	{
		*text = tolower((unsigned char)*text);
	}

	if (*text)
	{
		*text++ = '\0';
		/* "@sshkey/add <password>=<key>" */
		char *option = strchr(line, '/');

		if (option && !strncmp(option, "/a", 2))
		{
			*option = '\0';
		}

		entry = (CMDENT *)hashfind(line, &mushstate.command_htab);
	}

	bool adds_key = entry && entry->info.handler == (void (*)())do_sshkey;

	if (entry && !(entry->callseq & CS_ADDED) && (entry->info.handler == (void (*)())do_password || adds_key))
	{
		while (isspace((unsigned char)*text))
		{
			text++;
		}

		/* Cut as in cmdent_two_args(). The first text is evaluated: leave what this could change */
		first = parse_to(&text, '=', EV_STRIP_TS);
		second = text ? parse_to(&text, '\0', EV_STRIP_LS | EV_STRIP_TS | EV_TOP) : NULL;

		if (first && second && !strpbrk(first, "%\\[]{}()\"") && (adds_key || ok_password(second, NOTHING)))
		{
			send_request(d, d->player, first, adds_key ? NULL : second);
		}
	}

	erase_secret(line, length);
	XFREE(line);
}

/**
 * @brief Must the next command of this connection wait for the hash of a password?
 *
 * @param d       Connection
 * @param command Its next command, still in its queue
 * @return false if the command can run now
 */
bool login_must_wait(DESC *d, const char *command)
{
	if (d->login_id != 0)
	{
		return true;
	}

	/* With a key, there is no password */
	if (!started || d->login_ready || d->login_key)
	{
		return false;
	}

	if (!(d->flags & DS_CONNECTED))
	{
		read_login_command(d, command);
	}
	else if (d->program_data == NULL)
	{
		read_password_command(d, command);
	}

	return d->login_id != 0;
}

#else
/* No crypt_r(): the thread and the main loop cannot use crypt() at the same time */
void login_thread_start(void)
{
}

bool login_must_wait(DESC *d, const char *command)
{
	(void)d;
	(void)command;
	return false;
}

static void cancel_request(unsigned long id)
{
	(void)id;
}
#endif

/* Connection whose command runs now */
static DESC *current = NULL;

/**
 * @brief The command that starts can use the hashes of this connection, until login_forget()
 */
void login_use(DESC *d)
{
	current = d;
}

/**
 * @brief Did the thread already check this password?
 *
 * @param password Password that was typed
 * @param setting  Hash of the player
 * @param hash     Hash of the password with this setting, NULL if it failed
 * @return false if the caller has to do it
 */
bool login_known_hash(const char *password, const char *setting, const char **hash)
{
	if (current == NULL || current->login_password == NULL || strcmp(current->login_setting, setting))
	{
		return false;
	}

	if (!strcmp(current->login_password, password))
	{
		*hash = current->login_hash;
		return true;
	}

	if (current->login_old_password != NULL && !strcmp(current->login_old_password, password))
	{
		*hash = current->login_old_hash;
		return true;
	}

	return false;
}

/**
 * @brief Hash that the thread made for a new password, or NULL
 */
const char *login_known_new_hash(const char *password)
{
	return (current != NULL && current->login_new_password != NULL && !strcmp(current->login_new_password, password)) ? current->login_new_hash : NULL;
}

/**
 * @brief Forget the answer of the thread, once the command used it or when the connection closes
 */
void login_forget(DESC *d)
{
	if (current == d)
	{
		current = NULL;
	}

	if (d->login_id != 0)
	{
		cancel_request(d->login_id);
		d->login_id = 0;
	}

	if (d->login_password)
	{
		erase_secret(d->login_password, strlen(d->login_password));
	}

	if (d->login_new_password)
	{
		erase_secret(d->login_new_password, strlen(d->login_new_password));
	}

	if (d->login_old_password)
	{
		erase_secret(d->login_old_password, strlen(d->login_old_password));
	}

	XFREE(d->login_old_password);
	XFREE(d->login_old_hash);
	XFREE(d->login_password);
	XFREE(d->login_setting);
	XFREE(d->login_hash);
	XFREE(d->login_new_password);
	XFREE(d->login_new_hash);
	d->login_password = NULL;
	d->login_old_password = NULL;
	d->login_old_hash = NULL;
	d->login_setting = NULL;
	d->login_hash = NULL;
	d->login_new_password = NULL;
	d->login_new_hash = NULL;
	d->login_ready = false;
}

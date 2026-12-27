/**
 * @file net_login_thread.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Hash the passwords of the players who log in, without stopping the game
 * @version 4.0
 *
 * A good hash is slow on purpose: about 50 milliseconds. The "connect" command of a visitor stays the
 * first of its queue while a thread works. The connection then runs it as usual, with the answer.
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
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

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
	char *password;		  /*!< Password that was typed */
	char *setting;		  /*!< Hash of the player, which has the settings to use */
	char *hash;			  /*!< Result, NULL if it failed */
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

/**
 * @brief Erase a secret. The compiler cannot skip it, and macOS has no explicit_bzero().
 */
static void erase(void *secret, size_t size)
{
	volatile unsigned char *byte = secret;

	while (size-- > 0)
	{
		*byte++ = 0;
	}
}

static void free_check(LOGIN_CHECK *check)
{
	if (check->password)
	{
		erase(check->password, strlen(check->password));
	}

	free(check->password);
	free(check->setting);
	free(check->hash);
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

static void *login_thread(void *args)
{
	(void)args;

	while (true)
	{
		LOGIN_CHECK *check = NULL, **last = &answers;
		struct crypt_data *data = NULL;
		const char *hash = NULL;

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

		if ((data = calloc(1, sizeof(struct crypt_data))) != NULL)
		{
			hash = crypt_r(check->password, check->setting, data);
			check->hash = (hash && *hash && *hash != '*') ? strdup(hash) : NULL;
			erase(data, sizeof(struct crypt_data));
			free(data);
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
				d->login_setting = XSTRDUP(check->setting, "d->login_setting");
				d->login_hash = check->hash ? XSTRDUP(check->hash, "d->login_hash") : NULL;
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
 * @brief Must the next command of this connection wait for the hash of a password?
 *
 * @param d       Connection
 * @param command Its next command, still in its queue
 * @return false if the command can run now
 */
bool login_must_wait(DESC *d, const char *command)
{
	static unsigned long last_id = 0;
	char *word = NULL, *user = NULL, *password = NULL, *stored = NULL;
	dbref player = NOTHING, aowner = NOTHING;
	int aflags = 0, alen = 0;

	if (d->login_id != 0)
	{
		return true;
	}

	if (!started || d->login_ready || (d->flags & DS_CONNECTED))
	{
		return false;
	}

	word = XMALLOC(LBUF_SIZE, "word");
	user = XMALLOC(LBUF_SIZE, "user");
	password = XMALLOC(LBUF_SIZE, "password");
	parse_connect(command, word, user, password);

	/* The same words as check_connect(). It gives another name and another password to the guests */
	if ((!strncmp(word, "co", 2) || !strncmp(word, "cd", 2)) && !(Good_obj(mushconf.guest_char) && string_prefix(user, mushconf.guest_basename)) && (player = lookup_player(NOTHING, user, 0)) != NOTHING)
	{
		stored = atr_get(player, A_PASS, &aowner, &aflags, &alen);

		if (is_password_hash(stored))
		{
			LOGIN_CHECK *check = calloc(1, sizeof(LOGIN_CHECK));

			if (check != NULL && (check->password = strdup(password)) != NULL && (check->setting = strdup(stored)) != NULL)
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

		XFREE(stored);
	}

	XFREE(word);
	XFREE(user);
	XFREE(password);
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

/**
 * @brief Forget the answer of the thread, once the command used it or when the connection closes
 */
void login_forget(DESC *d)
{
	if (d->login_id != 0)
	{
		cancel_request(d->login_id);
		d->login_id = 0;
	}

	XFREE(d->login_setting);
	XFREE(d->login_hash);
	d->login_setting = NULL;
	d->login_hash = NULL;
	d->login_ready = false;
}

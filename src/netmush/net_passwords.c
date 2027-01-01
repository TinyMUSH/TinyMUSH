/**
 * @file net_passwords.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Hash the passwords that are typed, without stopping the game
 * @ingroup net
 * @version 4.0
 *
 * A good hash is slow on purpose: about 50 milliseconds. The "connect", "create" or "\@password" command of
 * a connection stays the first of its queue while netmush-password works. The connection then runs it as usual, and
 * finds here the hashes that it needs. If they are not here, for example because "\@password" comes from an
 * object or because the slave does not run, the main loop hashes the passwords itself.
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

#include <ctype.h>
#include <poll.h>
#include <string.h>
#include <sys/socket.h>

/* An address with more passwords than this loses those of the visitors who left */
#define LOGIN_MAX_WAITING 10

/**
 * @brief A password to hash, then its hash
 */
typedef struct login_check
{
	struct login_check *next;
	unsigned long id;	  /*!< Same number as login_id of the connection */
	struct in6_addr address; /*!< Address of the visitor, or its network: see address_visitor() */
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

static LOGIN_CHECK *requests = NULL; /*!< In the order of their turns */
static LOGIN_CHECK *working = NULL;	 /*!< The one that netmush-password has: only one, so that the order stays here */
static unsigned long current_turn = 0;

/** @brief Erase a password, and free it */
void free_secret(char *secret)
{
	if (secret)
	{
		erase_secret(secret, strlen(secret));
	}

	XFREE(secret);
}

/** @brief Free a request, and erase its passwords */
static void free_check(LOGIN_CHECK *check)
{
	free_secret(check->password);
	free_secret(check->old_password);
	free_secret(check->new_password);
	XFREE(check->setting);
	XFREE(check->hash);
	XFREE(check->old_hash);
	XFREE(check->new_setting);
	XFREE(check->new_hash);
	XFREE(check);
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
		if (address_equal(&other->address, &check->address))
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

/** @brief Send a value of a request, if it has it. Returns false if the slave stopped */
static bool send_part(const char *name, const char *value)
{
	return value == NULL || slave_send(PASSWORD_SLAVE, name, value);
}

/** @brief Give the next request to the slave, if it does nothing */
static void send_next(void)
{
	LOGIN_CHECK *check = requests;

	if (working || !check || !slave_runs(PASSWORD_SLAVE))
	{
		return;
	}

	requests = check->next;
	current_turn = check->turn;
	working = check;

	/* If the slave stops, passwords_stopped() already released the request: the next parts are not read */
	if (send_part(VALUE_PASSWORD, check->password) && send_part(VALUE_OLD_PASSWORD, check->old_password) && send_part(VALUE_SETTING, check->setting) &&
		send_part(VALUE_NEW_PASSWORD, check->new_password) && send_part(VALUE_NEW_SETTING, check->new_setting))
	{
		slave_send(PASSWORD_SLAVE, VALUE_GO, "");
	}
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
	DESC *next = NULL;

	for (DESC *d = descriptor_list; d; d = next)
	{
		next = d->next;

		if (d->login_id != 0 && d->login_turn > current_turn + LOGIN_MAX_WAITING && has_left(d))
		{
			bsd_conn_shutdown(d, R_SOCKDIED);
		}
	}
}

/** @brief Remove a request that the slave does not have yet */
static void cancel_request(unsigned long id)
{
	for (LOGIN_CHECK **place = &requests; *place != NULL; place = &(*place)->next)
	{
		if ((*place)->id == id)
		{
			LOGIN_CHECK *check = *place;

			*place = check->next;
			free_check(check);
			return;
		}
	}
}

/** @brief Connection that waits for a request, or NULL if it is gone */
static DESC *find_connection(unsigned long id)
{
	DESC *d = descriptor_list;

	while (d && d->login_id != id)
	{
		d = d->next;
	}

	return d;
}

/** @brief Take a text: its owner has NULL after */
static char *take(char **text)
{
	char *taken = *text;

	*text = NULL;
	return taken;
}

/** @brief The answer is complete: the command of the connection can run */
static void finish_request(void)
{
	LOGIN_CHECK *check = working;
	DESC *d = find_connection(check->id);

	working = NULL;

	if (d)
	{
		d->login_id = 0;
		d->login_ready = true;
		d->login_password = take(&check->password);
		d->login_setting = take(&check->setting);
		d->login_hash = take(&check->hash);

		if (check->old_hash)
		{
			d->login_old_password = take(&check->old_password);
			d->login_old_hash = take(&check->old_hash);
		}

		if (check->new_hash)
		{
			d->login_new_password = take(&check->new_password);
			d->login_new_hash = take(&check->new_hash);
		}
	}

	free_check(check);
	send_next();
	drop_visitors_who_left();
}

/** @brief netmush-password sent a part of its answer */
void passwords_answer(const char *name, const char *value)
{
	if (!working)
	{
		return;
	}

	if (!strcmp(name, VALUE_DONE))
	{
		finish_request();
		return;
	}

	char **hash = !strcmp(name, VALUE_HASH) ? &working->hash : !strcmp(name, VALUE_OLD_HASH) ? &working->old_hash : &working->new_hash;

	/* An empty text: crypt() refused it */
	XFREE(*hash);
	*hash = *value ? XSTRDUP(value, "hash") : NULL;
}

/** @brief Number of requests that wait, with the one that netmush-password has */
int passwords_waiting(void)
{
	int count = working != NULL;

	for (LOGIN_CHECK *check = requests; check; check = check->next)
	{
		count++;
	}

	return count;
}

/** @brief netmush-password started */
void passwords_ready(void)
{
	send_next();
}

/** @brief netmush-password stopped. Nobody has to wait for the next one: the main loop hashes these passwords itself */
void passwords_stopped(void)
{
	if (working)
	{
		working->next = requests;
		requests = working;
		working = NULL;
	}

	while (requests)
	{
		LOGIN_CHECK *check = requests;
		DESC *d = find_connection(check->id);

		if (d)
		{
			d->login_id = 0;
			d->login_ready = true;
		}

		requests = check->next;
		free_check(check);
	}
}

/**
 * @brief Give passwords to netmush-password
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
	LOGIN_CHECK *check = XMALLOC(sizeof(LOGIN_CHECK), "check");

	if (player != NOTHING)
	{
		dbref aowner = NOTHING;
		int aflags = 0, alen = 0;
		char *stored = atr_get(player, A_PASS, &aowner, &aflags, &alen);

		if (is_password_hash(stored))
		{
			check->password = XSTRDUP(password, "check->password");
			check->old_password = old_password(password);
			check->setting = XSTRDUP(stored, "check->setting");
		}

		XFREE(stored);
	}

	if (new_password != NULL && new_password_setting(setting, sizeof(setting)))
	{
		check->new_password = XSTRDUP(new_password, "check->new_password");
		check->new_setting = XSTRDUP(setting, "check->new_setting");
	}

	if (check->password == NULL && check->new_password == NULL)
	{
		free_check(check);
		return;
	}

	check->id = d->login_id = ++last_id;
	check->address = address_visitor(&d->address);
	add_request(check);
	d->login_turn = check->turn;
	send_next();
}

/**
 * @brief Find the passwords of a "connect" or "create" command, or the one that follows "cn"
 *
 * @param d       Connection
 * @param command Line, or password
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
		if (!(Good_obj(mushconf.guest_char) && string_prefix(user, mushconf.guest_basename)) && !login_wait(&d->address) && (player = lookup_player(NOTHING, user, 0)) != NOTHING)
		{
			send_request(d, player, password, NULL);
		}
	}
	else if (!strncmp(word, "cr", 2) && (mushconf.control_flags & CF_LOGIN) && !(d->host_info & H_REGISTRATION) && !create_wait(&d->address))
	{
		char *text = trim_spaces(password); /* As create_player() */

		if (lookup_player(NOTHING, user, 0) == NOTHING && ok_player_name(user) && badname_check(user) && ok_password(text, NOTHING))
		{
			send_request(d, NOTHING, NULL, text);
		}

		free_secret(text);
	}

	/* The password can be in the name, when a quote is missing */
	free_secret(word);
	free_secret(user);
	free_secret(password);
}

/**
 * @brief Find the passwords of a "\@password" command, or the one of "\@sshkey/add"
 *
 * @param d       Connection
 * @param command Line, or password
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
	if (!slave_runs(PASSWORD_SLAVE) || d->login_ready || d->login_key)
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
 * @brief Did netmush-password already check this password?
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
 * @brief Hash that netmush-password made for a new password, or NULL
 */
const char *login_known_new_hash(const char *password)
{
	return (current != NULL && current->login_new_password != NULL && !strcmp(current->login_new_password, password)) ? current->login_new_hash : NULL;
}

/**
 * @brief Forget the password of a new character that was typed once
 */
void login_forget_first(DESC *d)
{
	free_secret(d->login_first);
	d->login_first = NULL;
}

/**
 * @brief Forget the answer of netmush-password, once the command used it or when the connection closes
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

	free_secret(d->login_password);
	free_secret(d->login_old_password);
	free_secret(d->login_new_password);
	XFREE(d->login_old_hash);
	XFREE(d->login_setting);
	XFREE(d->login_hash);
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

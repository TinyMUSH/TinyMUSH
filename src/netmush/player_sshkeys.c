/**
 * @file player_sshkeys.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Public keys of the players, to log in with SSH without a password
 * @ingroup player
 * @version 4.0
 *
 * The program for SSH checks that a client has the private key. The game only tells if the public key is
 * one of the player. A_SSHKEYS holds them as in their files, "type base64 comment", with '|' between two keys.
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

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#define MAX_KEYS 10		 /*!< Keys of a player: the client tries them one by one */
#define MAX_COMMENT 60	 /*!< Longest comment, in bytes */
#define MIN_RSA_SIZE 256 /*!< Bytes of the shortest RSA key: 2048 bits */
#define SHOWN_END 12	 /*!< Characters of a key that the lists show */

/** @brief One key, in the text of the attribute */
typedef struct
{
	const char *type, *data, *comment;
	int type_size, data_size, comment_size;
} SSH_KEY;

/** @brief Read the next key of a list. Returns what follows it, or NULL at the end */
static const char *next_key(const char *list, SSH_KEY *key)
{
	if (!*list)
	{
		return NULL;
	}

	const char *end = list + strcspn(list, "|");

	key->type = list;
	key->type_size = (int)strcspn(list, " |");
	key->data = key->type + key->type_size + (key->type[key->type_size] == ' ');
	key->data_size = (int)strcspn(key->data, " |");
	key->comment = key->data + key->data_size + (key->data[key->data_size] == ' ');
	key->comment_size = (int)(end - key->comment);
	return *end ? end + 1 : end;
}

/**
 * @brief Text of the attribute with the SSH keys of a player
 *
 * @return Text, to free with XFREE()
 */
static char *player_keys(dbref player)
{
	dbref aowner = NOTHING;
	int aflags = 0, alen = 0;

	return atr_get(player, A_SSHKEYS, &aowner, &aflags, &alen);
}

/** @brief Number of SSH keys of a player */
int count_ssh_keys(dbref player)
{
	SSH_KEY key = {0};
	int count = 0;
	char *list = player_keys(player);

	for (const char *next = list; (next = next_key(next, &key)) != NULL;)
	{
		count++;
	}

	XFREE(list);
	return count;
}

/**
 * @brief Does the player have this SSH key?
 *
 * @param player Player
 * @param data   Key, without its type nor its comment
 */
static bool has_key(dbref player, const char *data)
{
	SSH_KEY key = {0};
	int size = (int)strlen(data);
	bool found = false;
	char *list = player_keys(player);

	for (const char *next = list; !found && (next = next_key(next, &key)) != NULL;)
	{
		found = size && key.data_size == size && !memcmp(key.data, data, (size_t)size);
	}

	XFREE(list);
	return found;
}

/**
 * @brief Find the player of a public key
 *
 * @param name Name that the client gave
 * @param data Key in base64, without its type, which is also in it
 * @return NOTHING if there is no such player, or if it is not one of their keys
 */
dbref find_ssh_key(char *name, const char *data)
{
	dbref player = lookup_player(NOTHING, name, 0);

	return (player != NOTHING && has_key(player, data)) ? player : NOTHING;
}

/**
 * @brief Decode base64, in its only right form: a key is compared as text. Returns the size, or 0 if it is wrong
 *
 * @param text   Text
 * @param length Its length
 * @param data   Gets the bytes
 */
static size_t decode(const char *text, size_t length, unsigned char *data)
{
	static const char digits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	uint32_t bits = 0;
	int count = 0;
	size_t size = 0, padding = 0;

	while (padding < 2 && padding < length && text[length - padding - 1] == '=')
	{
		padding++;
	}

	if (!length || length % 4)
	{
		return 0;
	}

	for (size_t i = 0; i < length - padding; i++)
	{
		const char *digit = strchr(digits, text[i]);

		if (!digit)
		{
			return 0;
		}

		bits = (bits << 6 | (uint32_t)(digit - digits)) & 0xFFFF;
		count += 6;

		if (count >= 8)
		{
			count -= 8;
			data[size++] = (unsigned char)(bits >> count);
		}
	}

	/* What is left has no meaning, and must be zero */
	return (bits & ((1U << count) - 1)) ? 0 : size;
}

/**
 * @brief Check that a key is complete
 *
 * It is a list of texts, each after its length. The first one is the type.
 *
 * @param type   Type of the key
 * @param text   Text
 * @param length Its length
 */
static bool is_key(const char *type, const char *text, size_t length)
{
	static const struct
	{
		const char *name;
		int parts;
	} types[] = {
		{"ssh-ed25519", 2},
		{"ecdsa-sha2-nistp256", 3},
		{"ecdsa-sha2-nistp384", 3},
		{"ecdsa-sha2-nistp521", 3},
		{"ssh-rsa", 3},
		{"sk-ssh-ed25519@openssh.com", 3},
		{"sk-ecdsa-sha2-nistp256@openssh.com", 4},
	};
	unsigned char *data = XMALLOC(length + 1, "data");
	size_t size = decode(text, length, data), at = 0, last = 0;
	int expected = 0, parts = 0;
	bool right = true;

	for (size_t i = 0; i < sizeof(types) / sizeof(*types); i++)
	{
		if (!strcmp(type, types[i].name))
		{
			expected = types[i].parts;
		}
	}

	while (right && at < size)
	{
		if (size - at < 4)
		{
			right = false;
			break;
		}

		last = (size_t)data[at] << 24 | (size_t)data[at + 1] << 16 | (size_t)data[at + 2] << 8 | data[at + 3];
		at += 4;
		right = last > 0 && last <= size - at && (parts || (last == strlen(type) && !memcmp(data + at, type, last)));
		at += right ? last : 0;
		parts++;
	}

	XFREE(data);
	return right && expected && parts == expected && (strcmp(type, "ssh-rsa") || last >= MIN_RSA_SIZE);
}

/**
 * @brief Show a key. The end is enough to know it: the start is the same for all the keys of a type
 *
 * @param player Who does it
 * @param text   Text to write first
 * @param number Its number in the list
 * @param key    Switches
 */
static void show_key(dbref player, const char *text, int number, const SSH_KEY *key)
{
	int shown = (key->data_size < SHOWN_END) ? key->data_size : SHOWN_END;

	notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "%s%2d. %.*s ...%.*s %.*s", text, number, key->type_size, key->type, shown, key->data + key->data_size - shown,
				 key->comment_size, key->comment);
}

/** @brief Show the SSH keys of a player to them */
static void list_keys(dbref player)
{
	SSH_KEY key = {0};
	int count = 0;
	char *list = player_keys(player);

	for (const char *next = list; (next = next_key(next, &key)) != NULL;)
	{
		show_key(player, "", ++count, &key);
	}

	if (!count)
	{
		notify(player, "You have no SSH key.");
	}

	XFREE(list);
}

/**
 * @brief Add the line of a public key file
 *
 * @param player   Who does it
 * @param password Password of the player
 * @param line     Line of the file
 */
static void add_key(dbref player, char *password, const char *line)
{
	if (!is_password(player, password))
	{
		notify(player, "Sorry.");
		return;
	}

	char *type = trim_spaces((char *)line), *data = type + strcspn(type, " \t"), *comment = NULL, *end = NULL;

	if (*data)
	{
		*data++ = '\0';
		data += strspn(data, " \t");
	}

	comment = data + strcspn(data, " \t");

	if (*comment)
	{
		*comment++ = '\0';
	}

	/* On one line, without what separates the keys */
	end = comment;

	for (const char *from = comment; *from; from++)
	{
		if ((unsigned char)*from >= ' ' && *from != 0x7F && *from != '|' && (*from != ' ' || end > comment))
		{
			*end++ = *from;
		}
	}

	*end = '\0';

	if (end - comment > MAX_COMMENT)
	{
		end = comment + MAX_COMMENT;

		/* Not in the middle of a UTF-8 character */
		while (mushconf.charset == CHARSET_UTF8 && end > comment && ((unsigned char)*end & 0xC0) == 0x80)
		{
			end--;
		}

		*end = '\0';
	}

	char *list = player_keys(player), *added = NULL;

	if (!is_key(type, data, strlen(data)))
	{
		notify(player, "This is not a public key that the game accepts. Copy the whole line of a file such as id_ed25519.pub.");
	}
	else if (has_key(player, data))
	{
		notify(player, "You already have this key.");
	}
	else if (count_ssh_keys(player) >= MAX_KEYS || strlen(list) + strlen(type) + strlen(data) + strlen(comment) + 4 > LBUF_SIZE)
	{
		notify(player, "You have too many keys: remove one first.");
	}
	else
	{
		SSH_KEY key = {0};

		added = XASPRINTF("added", "%s%s%s %s %s", list, *list ? "|" : "", type, data, comment);
		atr_add_raw(player, A_SSHKEYS, added);
		next_key(strrchr(added, '|') ? strrchr(added, '|') + 1 : added, &key);
		show_key(player, "Key added: ", count_ssh_keys(player), &key);
	}

	XFREE(added);
	XFREE(list);
	XFREE(type);
}

/**
 * @brief Remove an SSH key of a player
 *
 * @param player Player
 * @param number Number of the key in the list
 */
static void remove_key(dbref player, const char *number)
{
	SSH_KEY key = {0};
	int count = 0, removed = is_integer((char *)number) ? (int)strtol(number, NULL, 10) : 0;
	char *list = player_keys(player), *left = XMALLOC(strlen(list) + 1, "left"), *end = left;
	const char *start = list, *next = list;

	for (; (next = next_key(start, &key)) != NULL; start = next)
	{
		if (++count == removed)
		{
			show_key(player, "Key removed: ", count, &key);
			continue;
		}

		size_t size = strcspn(start, "|");

		if (end > left)
		{
			*end++ = '|';
		}

		memcpy(end, start, size);
		end += size;
	}

	*end = '\0';

	if (removed < 1 || removed > count)
	{
		notify(player, "Which key? \"@sshkey\" shows their numbers.");
	}
	else if (*left)
	{
		atr_add_raw(player, A_SSHKEYS, left);
	}
	else
	{
		atr_clr(player, A_SSHKEYS);
	}

	XFREE(left);
	XFREE(list);
}

/**
 * @brief Command \@sshkey: show, add or remove the keys of the player
 *
 * @param player Who does it
 * @param cause  Object that started everything
 * @param key    Switches
 * @param first  Before the `=`
 * @param second After the `=`
 */
void do_sshkey(dbref player, dbref cause __attribute__((unused)), int key, char *first, char *second)
{
	if (key == SSHKEY_ADD)
	{
		add_key(player, first, second);
	}
	else if (key == SSHKEY_REMOVE)
	{
		remove_key(player, first);
	}
	else
	{
		list_keys(player);
	}
}

/**
 * @file api.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief netmush-api: the public API, by WebSocket, for programs and web pages
 * @ingroup slaves
 * @version 4.0
 *
 * It also gives a web page, which is a client for the players: see the directory client. This page is in
 * the program. The only files that it reads are the sounds of this page, in the directory api_sounds.
 *
 * It carries JSON texts between a client and net_api.c, and does not read them: one message of
 * WebSocket is one line for the game. See docs/API.md. The protocols are those of RFC 9112 (HTTP) and
 * RFC 6455 (WebSocket). tls.c encrypts, if the game has a certificate.
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#include "connection.h"
#include "messages.h"
#include "tls.h"
#include "api_client.h" /* Made by client.cmake, with the files of the directory client */

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <openssl/evp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

#define MAX_REQUEST 8192	   /*!< Longest request of HTTP, with its headers */
#define MAX_TEXT 65536		   /*!< Longest message of a client: the longest request of the game */
#define MAX_CONTROL 125		   /*!< Longest ping, pong or close: a rule of the protocol */
#define MAX_PONGS 4096		   /*!< No more answers to pings when these bytes wait for a client */
#define MAX_DROPPED 16777216   /*!< Bytes that a client can still send after the end, before its connection is cut */
#define MAX_LEAVING 100		   /*!< Clients that have time to leave: over this, the connection is cut at once */
#define MAX_SOUND 16777216	   /*!< Largest file of a sound */
#define MAX_SOUND_NAME 128	   /*!< Longest name of a sound, with its directories */
#define SOUND_PART 65536	   /*!< Bytes of a sound that wait for a client: the next ones stay in the file */
#define HANDSHAKE_KEY 24	   /*!< Length of the key of a client: 16 bytes in base64 */
#define HANDSHAKE_SHA 20	   /*!< Size of a SHA-1 */
#define HANDSHAKE_ID "258EAFA5-E914-47DA-95CA-C5AB0DC85B11" /*!< From RFC 6455 */

/* First byte of a frame */
#define FRAME_END 0x80 /*!< Last frame of its message */
#define FRAME_RESERVED 0x70
#define FRAME_MORE 0x0
#define FRAME_TEXT 0x1
#define FRAME_BINARY 0x2
#define FRAME_CLOSE 0x8
#define FRAME_PING 0x9
#define FRAME_PONG 0xA
#define FRAME_CONTROL 0x8 /*!< Those that are not a part of a message */

/* Second byte */
#define FRAME_MASKED 0x80
#define LENGTH_16 126
#define LENGTH_64 127

/** Why a connection ends */
enum
{
	CLOSE_NORMAL = 1000,
	CLOSE_PROTOCOL = 1002,
	CLOSE_KIND = 1003,
	CLOSE_NOTHING = 1005, /*!< The client gives no reason. Never sent */
	CLOSE_TEXT = 1007,
	CLOSE_LENGTH = 1009
};

/** @brief State of a client */
typedef struct
{
	bool open;				  /*!< The request of HTTP is accepted: only frames now */
	bool ended;				  /*!< Ignore what comes now */
	bool closing;			  /*!< The last frame is sent */
	size_t dropped;			  /*!< Bytes that came once the client is leaving */
	bool sending;			  /*!< The message for the client goes on */
	char *request;			  /*!< Request of HTTP that is not complete, or NULL */
	size_t request_size;
	unsigned char header[14]; /*!< Of a frame */
	size_t header_size;
	uint64_t left;			  /*!< Bytes to read in this frame */
	size_t masked;			  /*!< Bytes read in it */
	char control[MAX_CONTROL];
	size_t control_size;
	bool receiving;			  /*!< The message of the client goes on */
	char *text;				  /*!< This message, or NULL */
	size_t text_size;
	size_t text_room;
	int sound;				  /*!< File that goes to this client, if sound_left is not 0 */
	size_t sound_left;		  /*!< Bytes to read in it */
} STATE;

static bool encryption_known = false, encrypted = false, certificate_seen = false, proxy_known = false;
static bool has_proxy = false;
static int leaving = 0;		  /*!< Clients that have time to leave */
static int sounds = -1;		  /*!< Directory of the sounds, or -1 */
static struct in6_addr proxy; /*!< Web server that gives the address of its clients */

/**
 * @brief Send a WebSocket frame
 *
 * @param c     Client
 * @param first First byte: its type, and FRAME_END
 * @param data  Content
 * @param size  Its length
 */
static void send_frame(CLIENT *c, int first, const char *data, size_t size)
{
	unsigned char header[10] = {(unsigned char)first};
	size_t length = 2;

	if (size < LENGTH_16)
	{
		header[1] = (unsigned char)size;
	}
	else
	{
		length += (size <= UINT16_MAX) ? sizeof(uint16_t) : sizeof(uint64_t);
		header[1] = (size <= UINT16_MAX) ? LENGTH_16 : LENGTH_64;

		for (size_t i = length, rest = size; i > 2; rest >>= 8)
		{
			header[--i] = (unsigned char)(rest & 0xFF);
		}
	}

	send_client(c, (const char *)header, length);
	send_client(c, data, size);
}

/**
 * @brief Tell the client that the connection ends, once
 *
 * @param c      Client
 * @param reason CLOSE_*, or CLOSE_NOTHING for none
 */
static void send_close(CLIENT *c, int reason)
{
	const char data[2] = {(char)(reason >> 8), (char)(reason & 0xFF)};
	STATE *s = (STATE *)c->state;

	if (!s->closing)
	{
		send_frame(c, FRAME_END | FRAME_CLOSE, data, (reason == CLOSE_NOTHING) ? 0 : sizeof(data));
		s->closing = true;
	}
}

/**
 * @brief End the connection, and tell why
 *
 * @param c      Client
 * @param reason CLOSE_*
 */
static void end_with(CLIENT *c, int reason)
{
	send_close(c, reason);
	((STATE *)c->state)->ended = true;
	end_client(c);
}

/** @brief Free the message that the client is sending */
static void forget_text(STATE *s)
{
	free(s->text);
	s->text = NULL;
	s->text_size = s->text_room = 0;
}

/** @brief Tell if the header of a frame is complete */
static bool has_header(const STATE *s)
{
	size_t length = 2 + 4;

	if (s->header_size >= 2)
	{
		int size = s->header[1] & ~FRAME_MASKED;

		length += (size == LENGTH_16) ? sizeof(uint16_t) : (size == LENGTH_64) ? sizeof(uint64_t) : 0;
	}

	return s->header_size == length;
}

/** @brief Check the header of a frame. Returns 0, or the reason to end the connection */
static int read_header(STATE *s)
{
	int kind = s->header[0] & 0xF, size = s->header[1] & ~FRAME_MASKED;
	size_t end = 2 + ((size == LENGTH_16) ? sizeof(uint16_t) : (size == LENGTH_64) ? sizeof(uint64_t) : 0);

	s->left = (uint64_t)size;
	s->masked = 0;

	for (size_t i = 2; i < end; i++)
	{
		s->left = (i == 2) ? s->header[i] : s->left << 8 | s->header[i];
	}

	if (s->header[0] & FRAME_RESERVED)
	{
		return CLOSE_PROTOCOL;
	}

	if (kind & FRAME_CONTROL)
	{
		s->control_size = 0;
		return (kind > FRAME_PONG || !(s->header[0] & FRAME_END) || s->left > MAX_CONTROL) ? CLOSE_PROTOCOL : 0;
	}

	if (kind == FRAME_BINARY)
	{
		return CLOSE_KIND;
	}

	/* The first frame of a message has its kind, the next ones do not */
	if (kind > FRAME_BINARY || (kind == FRAME_MORE) != s->receiving)
	{
		return CLOSE_PROTOCOL;
	}

	s->receiving = true;
	return (s->left > MAX_TEXT - s->text_size) ? CLOSE_LENGTH : 0;
}

/**
 * @brief Use a part of the content of a frame
 *
 * @param s    State of the client
 * @param data Data
 * @param size Its size
 */
static void read_content(STATE *s, const char *data, size_t size)
{
	const unsigned char *mask = s->header + s->header_size - 4;
	bool is_control = (s->header[0] & FRAME_CONTROL) != 0;
	char *to = s->control + s->control_size;

	if (!is_control)
	{
		if (s->text_room < s->text_size + size + 1)
		{
			size_t room = s->text_room ? s->text_room : 256;

			while (room < s->text_size + size + 1)
			{
				room *= 2;
			}

			char *larger = allocate(room);

			if (s->text_size)
			{
				memcpy(larger, s->text, s->text_size);
			}

			free(s->text);
			s->text = larger;
			s->text_room = room;
		}

		to = s->text + s->text_size;
	}

	for (size_t i = 0; i < size; i++)
	{
		to[i] = (char)((unsigned char)data[i] ^ mask[(s->masked + i) % 4]);
	}

	s->masked += size;
	s->left -= size;
	*(is_control ? &s->control_size : &s->text_size) += size;
}

/** @brief Give a message to the game, as a line. Returns 0, or the reason to end the connection */
static int use_text_message(CLIENT *c, STATE *s)
{
	size_t size = s->text_size;
	char *text = s->text;

	s->receiving = false;

	if (!size)
	{
		return 0;
	}

	text[size] = '\0';

	/* JSON never has this byte. Between its parts, a line end is a space. Inside of a text, it is not allowed */
	if (strlen(text) != size || !is_utf8(text))
	{
		return CLOSE_TEXT;
	}

	for (char *at = text; (at = strpbrk(at, "\r\n")) != NULL;)
	{
		*at = ' ';
	}

	send_text_line(c, *text, text + 1);
	forget_text(s);
	return 0;
}

/** @brief Tell if a client can give this reason to end the connection */
static bool is_reason(int reason)
{
	return (reason >= 1000 && reason <= 1014 && reason != 1004 && reason != CLOSE_NOTHING && reason != 1006) || (reason >= 3000 && reason <= 4999);
}

/** @brief Use a complete frame. Returns 0, or the reason to end the connection */
static int use_frame(CLIENT *c, STATE *s)
{
	const char *waiting = NULL;
	int reason = CLOSE_NOTHING;

	switch (s->header[0] & 0xF)
	{
	case FRAME_CLOSE:
		if (s->control_size)
		{
			reason = (s->control_size < 2) ? 0 : (unsigned char)s->control[0] << 8 | (unsigned char)s->control[1];
			reason = is_reason(reason) ? reason : CLOSE_PROTOCOL;
		}

		return reason;

	case FRAME_PING:
		/* A client that sends them and reads nothing must not fill the memory */
		if (client_waiting(c, &waiting) < MAX_PONGS)
		{
			send_frame(c, FRAME_END | FRAME_PONG, s->control, s->control_size);
		}

		return 0;

	case FRAME_PONG:
		return 0;

	default:
		return (s->header[0] & FRAME_END) ? use_text_message(c, s) : 0;
	}
}

/**
 * @brief Read the WebSocket frames that came. One can come in several parts
 *
 * @param c    Client
 * @param s    Its state
 * @param data Bytes
 * @param size How many
 */
static void read_frames(CLIENT *c, STATE *s, const char *data, size_t size)
{
	int reason = 0;

	while (!s->ended && size)
	{
		if (!has_header(s))
		{
			s->header[s->header_size++] = (unsigned char)*data++;
			size--;

			if (s->header_size == 2 && !(s->header[1] & FRAME_MASKED))
			{
				reason = CLOSE_PROTOCOL; /* Without a mask, the rest of the header may never come */
			}
			else if (has_header(s))
			{
				reason = read_header(s);
			}
		}
		else if (s->left)
		{
			size_t part = (s->left < size) ? (size_t)s->left : size;

			read_content(s, data, part);
			data += part;
			size -= part;
		}

		if (!reason && has_header(s) && !s->left)
		{
			reason = use_frame(c, s);
			s->header_size = 0;
		}

		if (reason)
		{
			end_with(c, reason);
		}
	}
}

/* ---------------------------------------------------------------------------
 * Request of HTTP that starts the connection
 */

/**
 * @brief Send the start of an answer, and accept nothing more from this client
 *
 * @param c       Client
 * @param status  Status of HTTP
 * @param type    Type of the content
 * @param headers Other headers
 * @param size    Size of the content
 */
static void start_answer(CLIENT *c, const char *status, const char *type, const char *headers, size_t size)
{
	char start[1024];
	int length = snprintf(start, sizeof(start),
						  "HTTP/1.1 %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\nConnection: close\r\nX-Content-Type-Options: nosniff\r\n%s\r\n", status, type, size,
						  headers);

	send_client(c, start, (size_t)length);
	((STATE *)c->state)->ended = true;
	end_client(c);
}

/**
 * @brief Answer a request, and close the connection
 *
 * @param c       Client
 * @param status  Status of HTTP
 * @param type    Type of the content
 * @param headers Other headers
 * @param content Content
 * @param size    Its size
 */
static void answer_with(CLIENT *c, const char *status, const char *type, const char *headers, const char *content, size_t size)
{
	start_answer(c, status, type, headers, size);
	send_client(c, content, size);
}

/**
 * @brief Refuse a request
 *
 * @param c       Client
 * @param status  Status of HTTP
 * @param headers Other headers
 * @param text    Text
 */
static void refuse(CLIENT *c, const char *status, const char *headers, const char *text)
{
	answer_with(c, status, "text/plain; charset=utf-8", headers, text, strlen(text));
}

/** Only what this program gives can run in the page, and only this program gets what it sends. No other site can show it in a frame */
#define PAGE_HEADERS                                                                                                                                        \
	"Cache-Control: no-cache\r\nReferrer-Policy: no-referrer\r\nX-Frame-Options: DENY\r\n"                                                                    \
	"Content-Security-Policy: default-src 'none'; script-src 'self'; style-src 'self'; connect-src 'self'; img-src data:; base-uri 'none'; form-action 'none'; " \
	"frame-ancestors 'none'\r\n"

/** @brief Type of a sound, from the end of its name. NULL if it is not a sound */
static const char *sound_type(const char *name)
{
	static const struct
	{
		const char *end;
		const char *type;
	} types[] = {{".mp3", "audio/mpeg"}, {".ogg", "audio/ogg"}, {".opus", "audio/ogg"}, {".wav", "audio/wav"}, {".m4a", "audio/mp4"}, {".flac", "audio/flac"}};
	const char *end = strrchr(name, '.');

	for (size_t i = 0; end && i < sizeof(types) / sizeof(types[0]); i++)
	{
		if (!strcasecmp(end, types[i].end))
		{
			return types[i].type;
		}
	}

	return NULL;
}

/**
 * @brief Open a file of the directory of the sounds, or of a directory in it
 *
 * Nothing goes out of it: no name starts with a point, and a symbolic link is refused.
 */
static int open_sound(char *name)
{
	int directory = sounds, file = -1;

	for (char *part = name, *next = NULL; part; part = next)
	{
		size_t size = strcspn(part, "/");

		next = part[size] ? part + size + 1 : NULL;
		part[size] = '\0';

		if (*part && *part != '.' && strspn(part, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789._-") == size)
		{
			/* O_NONBLOCK: this name can be the one of a pipe */
			file = openat(directory, part, O_RDONLY | O_CLOEXEC | O_NONBLOCK | O_NOFOLLOW | (next ? O_DIRECTORY : 0));
		}

		if (directory != sounds)
		{
			close(directory);
		}

		if (file < 0 || !next)
		{
			return file;
		}

		directory = file;
		file = -1;
	}

	return -1;
}

/**
 * @brief Give a sound. path: its name, after the directory of the page
 *
 * @param c    Client
 * @param path Name of the sound, after the directory of the page
 */
static void send_sound(CLIENT *c, const char *path)
{
	STATE *s = (STATE *)c->state;
	size_t size = strcspn(path, " ?");
	char name[MAX_SOUND_NAME + 1] = "";
	const char *type = NULL;
	struct stat info;
	int file = -1;

	if (sounds >= 0 && size <= MAX_SOUND_NAME)
	{
		memcpy(name, path, size);
		name[size] = '\0';
		type = sound_type(name);
		file = type ? open_sound(name) : -1;
	}

	if (file < 0 || fstat(file, &info) < 0 || !S_ISREG(info.st_mode) || info.st_size <= 0 || info.st_size > MAX_SOUND)
	{
		if (file >= 0)
		{
			close(file);
		}

		refuse(c, "404 Not Found", "", "There is no such sound.\n");
		return;
	}

	start_answer(c, "200 OK", type, "Cache-Control: max-age=3600\r\n", (size_t)info.st_size);
	s->sound = file;
	s->sound_left = (size_t)info.st_size;
}

/** @brief Read the next part of a sound, once the client has the one before. Returns false if the file cannot be read */
static bool read_sound(CLIENT *c, STATE *s)
{
	static char data[SOUND_PART];
	const char *text = NULL;

	if (!s->sound_left || client_waiting(c, &text))
	{
		return true;
	}

	ssize_t got = read(s->sound, data, (s->sound_left < sizeof(data)) ? s->sound_left : sizeof(data));

	if (got <= 0)
	{
		return false; /* The file is shorter now: the client must see that a part is missing */
	}

	send_client(c, data, (size_t)got);
	give_time(c);
	c->again = true;
	s->sound_left -= (size_t)got;

	if (!s->sound_left)
	{
		close(s->sound);
	}

	return true;
}

/**
 * @brief Give a file of the web client. A web server in front of us can add directories to its name
 *
 * @param c    Client
 * @param path Address that the client asked for
 */
static void send_page(CLIENT *c, const char *path)
{
	static const struct
	{
		const char *name;
		const char *type;
		const unsigned char *content;
		size_t size;
	} files[] = {
		{"", "text/html; charset=utf-8", index_html, sizeof(index_html)},
		{"client.css", "text/css; charset=utf-8", client_css, sizeof(client_css)},
		{"client.js", "text/javascript; charset=utf-8", client_js, sizeof(client_js)},
		{"panels.js", "text/javascript; charset=utf-8", panels_js, sizeof(panels_js)},
		{"messages.js", "text/javascript; charset=utf-8", messages_js, sizeof(messages_js)},
		{"sounds.js", "text/javascript; charset=utf-8", sounds_js, sizeof(sounds_js)},
	};
	size_t length = strcspn(path, " ?"), start = length;
	const char *sound = strstr(path, "/sounds/");

	if (sound && sound < path + length)
	{
		send_sound(c, sound + strlen("/sounds/"));
		return;
	}

	while (start && path[start - 1] != '/')
	{
		start--;
	}

	for (size_t i = 0; start && i < sizeof(files) / sizeof(files[0]); i++)
	{
		if (length - start == strlen(files[i].name) && !strncmp(path + start, files[i].name, length - start))
		{
			answer_with(c, "200 OK", files[i].type, PAGE_HEADERS, (const char *)files[i].content, files[i].size);
			return;
		}
	}

	refuse(c, "404 Not Found", "", "There is nothing here.\n");
}

/**
 * @brief Value of a header: the last one with this name, without its spaces, or NULL. Changes nothing
 *
 * @param lines Headers
 * @param name  Name
 */
static char *find_header(char *lines, const char *name)
{
	size_t length = strlen(name);
	char *found = NULL;

	for (char *line = lines; line; line = strchr(line, '\n'))
	{
		line += *line == '\n';

		if (!strncasecmp(line, name, length) && line[length] == ':')
		{
			found = line + length + 1;
		}
	}

	if (!found)
	{
		return NULL;
	}

	found += strspn(found, " \t");

	size_t size = strcspn(found, "\r\n");

	while (size && strchr(" \t", found[size - 1]))
	{
		size--;
	}

	char *value = allocate(size + 1);

	memcpy(value, found, size);
	return value;
}

/**
 * @brief Tell if a list, with commas, has a word
 *
 * @param list Value of a header
 * @param word Word
 */
static bool list_has(const char *list, const char *word)
{
	while (list && *list)
	{
		list += strspn(list, ", \t");

		size_t size = strcspn(list, ", \t");

		if (size == strlen(word) && !strncasecmp(list, word, size))
		{
			return true;
		}

		list += size;
	}

	return false;
}

/**
 * @brief Read an address. An IPv4 address becomes ::ffff:1.2.3.4, as in the game
 *
 * @param text    Text
 * @param address Gets the address
 */
static bool read_address(const char *text, struct in6_addr *address)
{
	char mapped[INET6_ADDRSTRLEN + 8];

	snprintf(mapped, sizeof(mapped), "::ffff:%s", text);
	return inet_pton(AF_INET6, strchr(text, ':') ? text : mapped, address) == 1;
}

/**
 * @brief Find the address of a client: the web server in front of us adds it after those that the client can write. Returns false if it is not valid
 *
 * @param lines   Headers
 * @param address Gets the address, as a text
 * @param size    Size of this buffer
 */
static bool find_address(char *lines, char *address, size_t size)
{
	struct in6_addr found;
	char *list = NULL;
	bool good = true;

	if (has_proxy && read_address(address, &found) && !memcmp(&found, &proxy, sizeof(found)) && (list = find_header(lines, "X-Forwarded-For")) != NULL)
	{
		const char *last = strrchr(list, ',');

		last = last ? last + 1 : list;
		last += strspn(last, " \t");
		good = read_address(last, &found) && strlen(last) < size;

		if (good)
		{
			snprintf(address, size, "%s", last);
		}
	}

	free(list);
	return good;
}

/** @brief Answer to the key of a client: it proves that we know WebSocket */
static bool answer_key(const char *key, char answer[4 * ((HANDSHAKE_SHA + 2) / 3) + 1])
{
	unsigned char bytes[HANDSHAKE_KEY], hash[EVP_MAX_MD_SIZE];
	char text[HANDSHAKE_KEY + sizeof(HANDSHAKE_ID)];

	/* 16 bytes end with "==" */
	if (strlen(key) != HANDSHAKE_KEY || strcspn(key, "=") != HANDSHAKE_KEY - 2 || EVP_DecodeBlock(bytes, (const unsigned char *)key, HANDSHAKE_KEY) < 0)
	{
		return false;
	}

	snprintf(text, sizeof(text), "%s%s", key, HANDSHAKE_ID);
	return EVP_Digest(text, strlen(text), hash, NULL, EVP_sha1(), NULL) == 1 && EVP_EncodeBlock((unsigned char *)answer, hash, HANDSHAKE_SHA) > 0;
}

/** @brief Answer to a complete request */
static void use_request(CLIENT *c, STATE *s)
{
	char *lines = s->request, *upgrade = find_header(lines, "Upgrade"), *connection = find_header(lines, "Connection"), *key = find_header(lines, "Sec-WebSocket-Key"),
		 *version = find_header(lines, "Sec-WebSocket-Version");
	char accepted[4 * ((HANDSHAKE_SHA + 2) / 3) + 1] = "", answer[256];
	const char *end = strpbrk(lines, "\r\n");
	bool is_http = end && end - lines > 9 && !strncmp(end - 9, " HTTP/1.1", 9);

	if (!is_http)
	{
		refuse(c, "400 Bad Request", "", "This port is for WebSocket, with HTTP/1.1.\n");
	}
	else if (strncmp(lines, "GET ", 4))
	{
		refuse(c, "405 Method Not Allowed", "Allow: GET\r\n", "This port is for WebSocket.\n");
	}
	else if (!upgrade)
	{
		send_page(c, lines + 4);
	}
	else if (!list_has(upgrade, "websocket") || !list_has(connection, "upgrade"))
	{
		refuse(c, "426 Upgrade Required", "Upgrade: websocket\r\n", "This port is for WebSocket.\n");
	}
	else if (!version || strcmp(version, "13"))
	{
		refuse(c, "426 Upgrade Required", "Upgrade: websocket\r\nSec-WebSocket-Version: 13\r\n", "This port is for the version 13 of WebSocket.\n");
	}
	else if (!key || !answer_key(key, accepted) || !find_address(lines, c->address, sizeof(c->address)))
	{
		refuse(c, "400 Bad Request", "", "This request is not valid.\n");
	}
	else
	{
		send_client(c, answer,
					(size_t)snprintf(answer, sizeof(answer), "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: %s\r\n\r\n", accepted));
		s->open = true;
		open_game(c);
	}

	free(upgrade);
	free(connection);
	free(key);
	free(version);
}

/**
 * @brief Read a part of the request. Returns the number of bytes used
 *
 * @param c    Client
 * @param s    State of the client
 * @param data Data
 * @param size Its size
 */
static size_t read_request(CLIENT *c, STATE *s, const char *data, size_t size)
{
	size_t used = 0;

	if (!s->request)
	{
		s->request = allocate(MAX_REQUEST + 1);
	}

	while (used < size && s->request_size < MAX_REQUEST)
	{
		char byte = data[used++];

		if (!byte)
		{
			refuse(c, "400 Bad Request", "", "This request is not valid.\n");
			return size;
		}

		s->request[s->request_size++] = byte;

		if (byte == '\n' && s->request_size >= 4 && !memcmp(s->request + s->request_size - 4, "\r\n\r\n", 4))
		{
			use_request(c, s);
			free(s->request);
			s->request = NULL;
			return used;
		}
	}

	if (s->request_size == MAX_REQUEST)
	{
		refuse(c, "431 Request Header Fields Too Large", "", "This request is too long.\n");
	}

	return used;
}

/**
 * @brief Ask the game for the settings of the API. The functions from here to the end are those of the protocol,
 * called by connection.c
 */
static void api_start(void)
{
	control_ask(VALUE_ENCRYPTED);
	control_ask(VALUE_PROXY);
	control_ask(VALUE_SOUNDS);
}

/**
 * @brief Read a setting that the game sent
 *
 * @param name  Name
 * @param value Value, or NULL if there is none
 * @return true once everything needed is known
 */
static bool api_value(const char *name, const char *value)
{
	if (!strcmp(name, VALUE_ENCRYPTED) && !encryption_known)
	{
		encryption_known = true;
		encrypted = value && !strcmp(value, "1");

		if (encrypted)
		{
			tls_start();
		}
	}
	else if (!strcmp(name, VALUE_PROXY))
	{
		proxy_known = true;
		has_proxy = value && *value && read_address(value, &proxy);

		if (value && *value && !has_proxy)
		{
			log_text("api_proxy is not an address: it is ignored");
		}
	}
	else if (!strcmp(name, VALUE_SOUNDS))
	{
		if (sounds >= 0)
		{
			close(sounds);
		}

		sounds = (value && *value) ? open(value, O_RDONLY | O_CLOEXEC | O_DIRECTORY) : -1;
	}
	else if (tls_value(name, value))
	{
		certificate_seen = true;
	}

	return encryption_known && proxy_known && (!encrypted || certificate_seen);
}

/**
 * @brief A client is connected: start its encryption
 *
 * @return false after an error
 */
static bool api_opened(CLIENT *c)
{
	return !encrypted || tls_opened(c);
}

/**
 * @brief Read what the client sent: first an HTTP request, then WebSocket frames
 *
 * @param c    Client
 * @param data Data
 * @param size Its size
 */
static void api_input(CLIENT *c, const char *data, size_t size)
{
	STATE *s = (STATE *)c->state;

	if (!s->open && !s->ended)
	{
		size_t used = read_request(c, s, data, size);

		data += used;
		size -= used;
	}

	if (s->open)
	{
		read_frames(c, s, data, size);
	}
}

/** @brief Read and write without encryption. Returns false if the client is gone */
static bool plain_exchange(CLIENT *c)
{
	static char data[CLIENT_READ];
	const char *text = NULL;
	size_t size = 0;
	ssize_t done = 0;

	c->again = c->writing = false;
	done = recv(c->client, data, sizeof(data), 0);

	if (done > 0)
	{
		c->again = true; /* There can be more */

		if (!c->client_ended)
		{
			c->received += (unsigned int)done;
			protocol.input(c, data, (size_t)done);
		}
	}
	else if (!done || (done < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR))
	{
		return false;
	}

	while ((size = client_waiting(c, &text)) > 0)
	{
		if ((done = send(c->client, text, size, 0)) < 0)
		{
			c->writing = errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR;
			return c->writing;
		}

		client_sent(c, (size_t)done);
	}

	return true;
}

/**
 * @brief Read what a client still sends after the end, and use nothing of it
 *
 * To close a connection with unread bytes resets it: the client could lose the last text, and the reason of the end.
 *
 * @param c Client
 * @param s Its state
 * @return false if the client closed the connection, or sends too much
 */
static bool drop_input(CLIENT *c, STATE *s)
{
	static char data[CLIENT_READ];
	ssize_t got = recv(c->client, data, sizeof(data), 0);

	c->writing = false;
	c->again = got > 0; /* There can be more */

	if (got > 0)
	{
		s->dropped += (size_t)got;
		return s->dropped < MAX_DROPPED;
	}

	return got < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR);
}

/**
 * @brief Read from the client, and write to it
 *
 * @return false if the connection is closed
 */
static bool api_exchange(CLIENT *c)
{
	if (c->leaving)
	{
		return drop_input(c, (STATE *)c->state);
	}

	return (encrypted ? tls_exchange(c) : plain_exchange(c)) && read_sound(c, (STATE *)c->state);
}

/**
 * @brief Send a text of the game. A message is a line: it can come in several parts, which are as many frames
 *
 * @param c    Client
 * @param text Text
 */
static void api_text(CLIENT *c, const char *text)
{
	STATE *s = (STATE *)c->state;

	while (*text && !s->closing)
	{
		size_t size = strcspn(text, "\n");
		bool end = text[size] == '\n';

		send_frame(c, (end ? FRAME_END : 0) | (s->sending ? FRAME_MORE : FRAME_TEXT), text, size);
		s->sending = !end;
		text += size + end;
	}
}

/**
 * @brief Message of the game for the terminal of the client: the API has none, so nothing is done
 *
 * @param c       Client
 * @param type    MESSAGE_*
 * @param content Text of the message
 */
static void api_message(CLIENT *c, char type, const char *content)
{
	(void)c;
	(void)type;
	(void)content;
}

/**
 * @brief Say goodbye to the client before its connection closes
 *
 * @param c   Client
 * @param now Do not wait anymore
 * @return true once the connection can be closed
 */
static bool api_finish(CLIENT *c, bool now)
{
	STATE *s = (STATE *)c->state;

	if (s->open && !s->closing && !now)
	{
		send_close(c, CLOSE_NORMAL);
		c->again = true;
		return false;
	}

	if (!c->leaving)
	{
		if (encrypted)
		{
			tls_finish(c, now);
		}

		/* The client sees the end after the last text, and closes the connection */
		shutdown(c->client, SHUT_WR);
		c->leaving = true;
		c->again = true;
		leaving++;
		now |= leaving > MAX_LEAVING;
	}

	return now;
}

/** @brief Free what the API kept for a client */
static void api_closed(CLIENT *c)
{
	STATE *s = (STATE *)c->state;

	leaving -= c->leaving;
	free(s->request);
	forget_text(s);

	if (s->sound_left)
	{
		close(s->sound);
	}

	if (encrypted)
	{
		tls_closed(c);
	}
}

const PROTOCOL protocol = {
	.state_size = sizeof(STATE),
	.opens_later = true,
	.start = api_start,
	.value = api_value,
	.opened = api_opened,
	.input = api_input,
	.exchange = api_exchange,
	.text = api_text,
	.message = api_message,
	.finish = api_finish,
	.closed = api_closed,
};

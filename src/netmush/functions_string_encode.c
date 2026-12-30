/**
 * @file functions_string_encode.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Digests and base64, to exchange texts with other programs
 * @ingroup functions
 * @version 4.0
 *
 * The names and the results are those of TinyMUX.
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
#include "ansi.h"

#include <ctype.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static const char base64_digits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

/**
 * @brief Write a digest in hexadecimal, or an error if there is none
 *
 * @param buff   Buffer of the result
 * @param bufc   Where to write next in it
 * @param result Digest
 * @param size   Its length, 0 if its type is not known
 */
static void write_digest(char *buff, char **bufc, const unsigned char *result, size_t size)
{
	if (size == 0)
	{
		XSAFELBSTR("#-1 UNSUPPORTED DIGEST TYPE", buff, bufc);
	}

	for (size_t i = 0; i < size; i++)
	{
		XSAFELBCHR("0123456789ABCDEF"[result[i] >> 4], buff, bufc);
		XSAFELBCHR("0123456789ABCDEF"[result[i] & 15], buff, bufc);
	}
}

/**
 * @brief digest(&lt;algorithm&gt;[, &lt;string&gt;]): digest of a text, in hexadecimal
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player DBref of player
 * @param caller DBref of caller
 * @param cause DBref of cause
 * @param fargs Function's arguments
 * @param nfargs Number of function's arguments
 * @param cargs Command's arguments
 * @param ncargs Number of command's arguments
 */
void fun_digest(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	unsigned char result[MAX_DIGEST];

	if (fn_range_check(((FUN *)fargs[-1])->name, nfargs, 1, 2, buff, bufc))
	{
		write_digest(buff, bufc, result, digest_text(fargs[0], (nfargs > 1) ? fargs[1] : "", result));
	}
}

/**
 * @brief hmac(&lt;string&gt;, &lt;key&gt;[, &lt;algorithm&gt;]): digest of a text and a secret, in hexadecimal
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player DBref of player
 * @param caller DBref of caller
 * @param cause DBref of cause
 * @param fargs Function's arguments
 * @param nfargs Number of function's arguments
 * @param cargs Command's arguments
 * @param ncargs Number of command's arguments
 */
void fun_hmac(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	unsigned char result[MAX_DIGEST];

	if (fn_range_check(((FUN *)fargs[-1])->name, nfargs, 2, 3, buff, bufc))
	{
		write_digest(buff, bufc, result, digest_hmac((nfargs > 2 && *fargs[2]) ? fargs[2] : "sha256", fargs[0], fargs[1], result));
	}
}

/**
 * @brief crc32(&lt;string&gt;[, &lt;string&gt;...]): checksum of texts, as a number
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player DBref of player
 * @param caller DBref of caller
 * @param cause DBref of cause
 * @param fargs Function's arguments
 * @param nfargs Number of function's arguments
 * @param cargs Command's arguments
 * @param ncargs Number of command's arguments
 */
void fun_crc32(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	uint32_t crc = 0;

	for (int i = 0; i < nfargs; i++)
	{
		crc = digest_crc32(crc, fargs[i]);
	}

	XSAFELTOS(buff, bufc, (long)crc, LBUF_SIZE);
}

/**
 * @brief encode64(&lt;string&gt;): a text in base64
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player DBref of player
 * @param caller DBref of caller
 * @param cause DBref of cause
 * @param fargs Function's arguments
 * @param nfargs Number of function's arguments
 * @param cargs Command's arguments
 * @param ncargs Number of command's arguments
 */
void fun_encode64(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	const unsigned char *text = (const unsigned char *)fargs[0];
	size_t length = strlen(fargs[0]);

	/* A part of the answer would be another text */
	if ((length + 2) / 3 * 4 > (size_t)(LBUF_SIZE - 1 - (*bufc - buff)))
	{
		XSAFELBSTR("#-1 STRING TOO LONG", buff, bufc);
		return;
	}

	for (size_t i = 0; i < length; i += 3)
	{
		size_t left = length - i;
		uint32_t bits = (uint32_t)text[i] << 16 | (left > 1 ? (uint32_t)text[i + 1] << 8 : 0) | (left > 2 ? text[i + 2] : 0);

		XSAFELBCHR(base64_digits[bits >> 18], buff, bufc);
		XSAFELBCHR(base64_digits[bits >> 12 & 63], buff, bufc);
		XSAFELBCHR(left > 1 ? base64_digits[bits >> 6 & 63] : '=', buff, bufc);
		XSAFELBCHR(left > 2 ? base64_digits[bits & 63] : '=', buff, bufc);
	}
}

/**
 * @brief Tell if the bytes are a text that the game can have: colors, but no other command of a terminal
 *
 * @param text   Text
 * @param length Its length
 */
static bool is_game_text(const char *text, size_t length)
{
	if (strlen(text) != length || (!utf8_is_ascii(text) && (mushconf.charset != CHARSET_UTF8 || !utf8_is_allowed(text))))
	{
		return false;
	}

	for (const char *c = text; *c; c++)
	{
		if (*c == C_ANSI_ESC)
		{
			c++;

			if (*c++ != '[')
			{
				return false;
			}

			c += strspn(c, "0123456789;");

			if (*c != 'm')
			{
				return false;
			}
		}
		else if (((unsigned char)*c < ' ' && !strchr("\t\r\n", *c)) || *c == 0x7F)
		{
			return false;
		}
	}

	return true;
}

/**
 * @brief decode64(&lt;string&gt;): the text that encode64() or another program wrote in base64
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player DBref of player
 * @param caller DBref of caller
 * @param cause DBref of cause
 * @param fargs Function's arguments
 * @param nfargs Number of function's arguments
 * @param cargs Command's arguments
 * @param ncargs Number of command's arguments
 */
void fun_decode64(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	const char *code = fargs[0];
	size_t length = strlen(code), size = 0, padding = 0;
	char *text = NULL;
	uint32_t bits = 0;
	int count = 0;

	while (length > 0 && code[length - 1] == '=')
	{
		length--;
		padding++;
	}

	if (padding > 2 || length % 4 == 1 || strspn(code, base64_digits) != length)
	{
		XSAFELBSTR("#-1 INVALID BASE64", buff, bufc);
		return;
	}

	text = XMALLOC(LBUF_SIZE, "text");

	for (size_t i = 0; i < length; i++)
	{
		bits = bits << 6 | (uint32_t)(strchr(base64_digits, code[i]) - base64_digits);
		count += 6;

		if (count >= 8)
		{
			count -= 8;
			text[size++] = (char)(bits >> count & 0xFF);
		}
	}

	text[size] = '\0';

	if (is_game_text(text, size))
	{
		/* The same characters are always written in the same way */
		if (!utf8_is_ascii(text))
		{
			utf8_clean(text, LBUF_SIZE, false);
		}

		XSAFELBSTR(text, buff, bufc);
	}
	else
	{
		XSAFELBSTR("#-1 NOT A TEXT", buff, bufc);
	}

	XFREE(text);
}

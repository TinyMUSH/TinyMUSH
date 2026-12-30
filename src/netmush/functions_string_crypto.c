/**
 * @file functions_string_crypto.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Security and encoding functions
 * @ingroup functions
 * @version 4.0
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
#include <string.h>


/**
 * @brief Returns &lt;string&gt; after replacing the characters [](){};,%\$ with spaces.
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player Not used
 * @param caller Not used
 * @param cause Not used
 * @param fargs Function's arguments
 * @param nfargs Not used
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_secure(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	char *s = fargs[0], *escape_start = NULL;
	size_t size = 0;

	while (*s)
	{
		switch (*s)
		{
		case C_ANSI_ESC:
			escape_start = s;
			skip_esccode(&s);
			for (char *seq = escape_start; seq < s; ++seq)
			{
				XSAFELBCHR(*seq, buff, bufc);
			}
			continue;
		case '%':
		case '$':
		case '\\':
		case '[':
		case ']':
		case '(':
		case ')':
		case '{':
		case '}':
		case ',':
		case ';':
			XSAFELBCHR(' ', buff, bufc);
			break;

		default:
			size = utf8_size(s);
			XSAFESTRNCAT(buff, bufc, s, size, LBUF_SIZE);
			s += size;
			continue;
		}

		++s;
	}
}

/**
 * @brief Returns &lt;string&gt; after adding an escape character (\) at the start
 *        of the string and also before each of the characters %;[]{}\ that
 *        appear in the string.
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player Not used
 * @param caller Not used
 * @param cause Not used
 * @param fargs Function's arguments
 * @param nfargs Not used
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_escape(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	char *s = fargs[0], *d = NULL, *escape_start = NULL;
	size_t size = 0;

	if (!*s)
	{
		return;
	}

	XSAFELBCHR('\\', buff, bufc);
	d = *bufc;

	while (*s)
	{
		switch (*s)
		{
		case C_ANSI_ESC:
			escape_start = s;
			skip_esccode(&s);
			for (char *seq = escape_start; seq < s; ++seq)
			{
				XSAFELBCHR(*seq, buff, bufc);
			}
			continue;
		case '%':
		case '\\':
		case '[':
		case ']':
		case '{':
		case '}':
		case ';':
			if (*bufc != d)
			{
				XSAFELBCHR('\\', buff, bufc);
			}
			//[[fallthrough]];
			__attribute__((fallthrough));
		default:
			size = utf8_size(s);
			XSAFESTRNCAT(buff, bufc, s, size, LBUF_SIZE);
			s += size;
			continue;
		}

		++s;
	}
}

/**
 * @brief Less aggressive escape; it does not put a \ at the start of the
 *        string, and it only escapes %[]\ -- making it more suitable for
 *        strings that you simply don't want evaluated.
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player Not used
 * @param caller Not used
 * @param cause Not used
 * @param fargs Function's arguments
 * @param nfargs Not used
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_esc(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	char *s = fargs[0], *escape_start = NULL;
	size_t size = 0;

	if (!*s)
	{
		return;
	}

	while (*s)
	{
		switch (*s)
		{
		case C_ANSI_ESC:
			escape_start = s;
			skip_esccode(&s);
			for (char *seq = escape_start; seq < s; ++seq)
			{
				XSAFELBCHR(*seq, buff, bufc);
			}
			continue;
		case '%':
		case '\\':
		case '[':
		case ']':
			XSAFELBCHR('\\', buff, bufc);
			XSAFELBCHR(*s, buff, bufc);
			break;
		default:
			size = utf8_size(s);
			XSAFESTRNCAT(buff, bufc, s, size, LBUF_SIZE);
			s += size;
			continue;
		}

		++s;
	}
}

/**
 * @brief Remove all of a set of characters from a string.
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player DBref of player
 * @param caller DBref of caller
 * @param cause DBref of cause
 * @param fargs Function's arguments
 * @param nfargs Number of function's arguments
 * @param cargs Command's arguments
 * @param ncargs Nomber of command's arguments
 */
void fun_stripchars(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	char *s = NULL;
	size_t size = 0;
	Delim osep;

	if (!fargs[0] || !*fargs[0])
	{
		return;
	}

	/**
	 * Output delimiter should default to null, not a space
	 *
	 */
	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 2, 3, buff, bufc))
	{
		return;
	}

	if (!delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 3, &osep, DELIM_STRING | DELIM_NULL | DELIM_CRLF))
	{
		return;
	}

	if (nfargs < 3)
	{
		osep.str[0] = '\0';
	}

	/* Colors are not removed first: a color code is made of characters too */
	for (s = fargs[0]; *s; s += size)
	{
		size = utf8_size(s);

		if (!utf8_contains(fargs[1], s, size))
		{
			XSAFESTRNCAT(buff, bufc, s, size, LBUF_SIZE);
		}
		else if (nfargs > 2)
		{
			print_separator(&osep, buff, bufc);
		}
	}
}
/** @brief Only keep the characters of a key that can be used, in place */
static void crunch_code(char *code)
{
	char *in, *out;
	in = out = code;

	while (*in)
	{
		if ((*in >= CRYPTCODE_LO) && (*in <= CRYPTCODE_HI))
		{
			*out++ = *in++;
		}
		else if (*in == C_ANSI_ESC)
		{
			skip_esccode(&in);
		}
		else
		{
			++in;
		}
	}

	*out = '\0';
}

/**
 * @brief Encrypt or decrypt a text, in a simple way that protects nothing important
 *
 * @param buff Buffer of the result
 * @param bufc Where to write next in it
 * @param code Key, which is changed
 * @param text Text
 * @param type 1 to encrypt, 0 to decrypt
 */
static void crypt_code(char *buff, char **bufc, char *code, char *text, int type)
{
	char *p, *q;

	if (!*text)
	{
		return;
	}

	crunch_code(code);

	if (!*code)
	{
		XSAFELBSTR(text, buff, bufc);
		return;
	}

	q = code;
	p = *bufc;
	XSAFELBSTR(text, buff, bufc);

	/*
	 * Encryption: Simply go through each character of the text, get its
	 * ascii value, subtract LO, add the ascii value (less LO) of the
	 * code, mod the result, add LO. Continue
	 */
	while (*p)
	{
		if ((*p >= CRYPTCODE_LO) && (*p <= CRYPTCODE_HI))
		{
			if (type)
			{
				*p = (((*p - CRYPTCODE_LO) + (*q - CRYPTCODE_LO)) % CRYPTCODE_MOD) + CRYPTCODE_LO;
			}
			else
			{
				*p = (((*p - *q) + 2 * CRYPTCODE_MOD) % CRYPTCODE_MOD) + CRYPTCODE_LO;
			}

			++p, ++q;

			if (!*q)
			{
				q = code;
			}
		}
		else if (*p == C_ANSI_ESC)
		{
			skip_esccode(&p);
		}
		else
		{
			++p;
		}
	}
}

/** @brief encrypt(\<text>,\<key>) */
void fun_encrypt(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	crypt_code(buff, bufc, fargs[1], fargs[0], 1);
}

/** @brief decrypt(\<text>,\<key>) */
void fun_decrypt(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	crypt_code(buff, bufc, fargs[1], fargs[0], 0);
}

/*
 * ---------------------------------------------------------------------------
 * fun_scramble:  randomizes the letters in a string.
 */

/** @brief scramble(\<text>): its characters in a random order. From PennMUSH 1.50 */
void fun_scramble(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	ColorState *states = NULL;
	char *stripped = NULL;

	if (!fargs[0] || !*fargs[0])
	{
		return;
	}

	int len = ansi_map_states_colorstate(fargs[0], &states, &stripped);

	/* The starts of the characters, in the order to write them */
	int count = (int)utf8_count(stripped);
	int *starts = XCALLOC(count + 1, sizeof(int), "starts");

	for (int i = 0, start = 0; i < count; i++)
	{
		starts[i] = start;
		start += (int)utf8_size(stripped + start);
	}

	for (int i = 0; i < count; i++)
	{
		int j = random_range(i, count - 1);
		int start = starts[j];

		starts[j] = starts[i];
		starts[i] = start;
	}

	/* Each character moves with its color */
	ColorState *new_states = XCALLOC(len + 1, sizeof(ColorState), "new_states");
	char *text = XMALLOC(len + 1, "text");
	int end = 0;

	for (int i = 0; i < count; i++)
	{
		size_t size = utf8_size(stripped + starts[i]);

		XMEMCPY(text + end, stripped + starts[i], size);
		XMEMCPY(new_states + end, states + starts[i], size * sizeof(ColorState));
		end += (int)size;
	}

	text[end] = '\0';
	emit_colored_range(text, new_states, 0, end, color_normal, color_normal, ColorTypeTrueColor, buff, bufc);
	XFREE(starts);
	XFREE(new_states);
	XFREE(text);
	XFREE(states);
	XFREE(stripped);
}

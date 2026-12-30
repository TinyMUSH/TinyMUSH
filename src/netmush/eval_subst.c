/**
 * @file eval_subst.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Percent-substitution handler for the expression evaluator
 * @ingroup eval
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 * This module implements _eval_expand_percent(), the handler for the
 * case '%': branch inside eval_expression_string(). It processes all
 * %-substitution codes (%0-%9, %r, %t, %b, %x, %v, %q, pronouns,
 * %#, %!, %n, %l, %@, etc.) and writes the expanded text to buff.
 */

#include "config.h"

#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"
#include "ansi.h"

#include <stdbool.h>
#include <ctype.h>
#include <string.h>

/* eval_gender.c */
extern void _eval_gender_emit_pronoun(char code, int *gender, dbref cause, char *buff, char **bufc);

/**
 * @brief Read the name of a `%q<name>`, `%_<name>` or `%=<name>` code.
 *
 * On success, @p *dstr is left on the '>'. Without a '>', it stays on the '<',
 * so that the text that follows is not lost.
 *
 * @param dstr  Pointer to the input cursor, on the '<'
 * @param name  Buffer (SBUF_SIZE) that receives the name
 * @param namep Write cursor inside @p name, which may already hold a prefix
 * @param lower Convert the name to lower case
 * @return true if the name is complete
 */
static bool _percent_read_name(char **dstr, char *name, char **namep, bool lower)
{
	char *start = *dstr;

	for ((*dstr)++; **dstr && (**dstr != '>'); (*dstr)++)
	{
		XSAFESBCHR(lower ? tolower(**dstr) : **dstr, name, namep);
	}

	if (**dstr != '>')
	{
		*dstr = start;
		return false;
	}

	**namep = '\0';
	return true;
}

/** @brief Write a dbref: `%#`, `%!`, `%@`, `%l`. */
static void _percent_dbref(dbref thing, char *buff, char **bufc)
{
	XSAFELBCHR('#', buff, bufc);
	XSAFELTOS(buff, bufc, thing, LBUF_SIZE);
}

/**
 * @brief Color: `%x<code>`, and `%c<code>` when it is not the last command.
 *
 * @param dstr        Where we are in the text
 * @param buff        Buffer of the result
 * @param bufc        Where to write next in it
 * @param hilite_mode Becomes true for a bright color
 * @param ansi        Becomes 1 after a color, 0 after a reset
 */
static void _percent_color(char **dstr, char *buff, char **bufc, bool *hilite_mode, int *ansi)
{
	ColorState color = {0};

	(*dstr)++;

	if (!**dstr)
	{
		(*dstr)--;
		return;
	}

	if (ansi_parse_single_x_code(dstr, &color, hilite_mode) > 0)
	{
		/* Always write the best colors: they are converted to what the player can see at send time. */
		char ansi_buf[256];
		size_t ansi_offset = 0;
		ColorStatus result = to_ansi_escape_sequence(ansi_buf, sizeof(ansi_buf), &ansi_offset, &color, ColorTypeTrueColor);

		/* Without ANSI colors, the code is only skipped */
		if (mushconf.ansi_colors && (result != ColorStatusNone))
		{
			XSAFELBSTR(ansi_buf, buff, bufc);
			*ansi = (result == ColorStatusReset) ? 0 : 1;
		}

		/* The cursor is already after the code: the caller will advance it */
		(*dstr)--;
	}
	else if (mushconf.ansi_colors || (**dstr == '<'))
	{
		/* Not a color: copy the character */
		XSAFELBCHR(**dstr, buff, bufc);
	}
}

/**
 * @brief Attribute of the executor: `%=<name>`, the equivalent of v(name).
 *
 * @param dstr   Where we are in the text
 * @param buff   Buffer of the result
 * @param bufc   Where to write next in it
 * @param player Who does it
 * @param xtbuf  Buffer for the name
 */
static void _percent_attribute(char **dstr, char *buff, char **bufc, dbref player, char *xtbuf)
{
	char *xtp = xtbuf;
	dbref aowner = NOTHING;
	int aflags, alen;

	(*dstr)++;

	if (**dstr != '<')
	{
		(*dstr)--;
		return;
	}

	if (!_percent_read_name(dstr, xtbuf, &xtp, false))
	{
		return;
	}

	ATTR *ap = atr_str(xtbuf);

	if (!ap)
	{
		return;
	}

	atr_pget_info(player, ap->number, &aowner, &aflags);

	if (See_attr(player, player, ap, aowner, aflags))
	{
		char *text = atr_pget(player, ap->number, &aowner, &aflags, &alen);

		XSAFESTRNCAT(buff, bufc, text, alen, LBUF_SIZE);
		XFREE(text);
	}
}

/** @brief Attribute VA to VZ of the executor: `%va` to `%vz`. */
static void _percent_va(char **dstr, char *buff, char **bufc, dbref player)
{
	dbref aowner = NOTHING;
	int aflags, alen;

	(*dstr)++;
	char ch = toupper(**dstr);

	if (!**dstr)
	{
		(*dstr)--;
	}

	if ((ch < 'A') || (ch > 'Z'))
	{
		return;
	}

	char *text = atr_pget(player, A_VA + ch - 'A', &aowner, &aflags, &alen);

	XSAFESTRNCAT(buff, bufc, text, alen, LBUF_SIZE);
	XFREE(text);
}

/**
 * @brief Variable set by setx(): `%_a` or `%_<name>`.
 *
 * @param dstr   Where we are in the text
 * @param buff   Buffer of the result
 * @param bufc   Where to write next in it
 * @param player Who does it
 * @param xtbuf  Buffer for the name
 */
static void _percent_variable(char **dstr, char *buff, char **bufc, dbref player, char *xtbuf)
{
	char *xtp = xtbuf;

	/* The key of a variable is <dbref>.<name> */
	XSAFELTOS(xtbuf, &xtp, player, LBUF_SIZE);
	XSAFECOPYCHR('.', xtbuf, &xtp, SBUF_SIZE - 1);
	(*dstr)++;

	if (**dstr == '<')
	{
		if (!_percent_read_name(dstr, xtbuf, &xtp, true))
		{
			return;
		}
	}
	else
	{
		char ch = tolower(**dstr);

		if (!**dstr)
		{
			(*dstr)--;
		}

		if (!isalnum(ch))
		{
			return;
		}

		XSAFECOPYCHR(ch, xtbuf, &xtp, SBUF_SIZE - 1);
		*xtp = '\0';
	}

	if (!(mushstate.f_limitmask & FN_VARFX))
	{
		VARENT *xvar = (VARENT *)hashfind(xtbuf, &mushstate.vars_htab);

		if (xvar)
		{
			XSAFELBSTR(xvar->text, buff, bufc);
		}
	}
}

/**
 * @brief Register: `%q0` to `%qz`, or `%q<name>`.
 *
 * @param dstr  Where we are in the text
 * @param buff  Buffer of the result
 * @param bufc  Where to write next in it
 * @param xtbuf Buffer for the name
 */
static void _percent_register(char **dstr, char *buff, char **bufc, char *xtbuf)
{
	char *xtp = xtbuf;

	(*dstr)++;

	if (!**dstr)
	{
		(*dstr)--;
		return;
	}

	if (**dstr != '<')
	{
		int i = qidx_chartab((unsigned char)**dstr);

		if ((i >= 0) && (i < mushconf.max_global_regs) && mushstate.rdata && (mushstate.rdata->q_alloc > i))
		{
			XSAFESTRNCAT(buff, bufc, mushstate.rdata->q_regs[i], mushstate.rdata->q_lens[i], LBUF_SIZE);
		}

		return;
	}

	if (!_percent_read_name(dstr, xtbuf, &xtp, true) || !mushstate.rdata)
	{
		return;
	}

	for (int i = 0; i < mushstate.rdata->xr_alloc; i++)
	{
		if (mushstate.rdata->x_names[i] && !strcmp(xtbuf, mushstate.rdata->x_names[i]))
		{
			XSAFESTRNCAT(buff, bufc, mushstate.rdata->x_regs[i], mushstate.rdata->x_lens[i], LBUF_SIZE);
			break;
		}
	}
}

/**
 * @brief Text of a loop: `%i0` or `%j0` counts back from the current loop,
 * `%i-0` or `%j-0` counts from the first one.
 *
 * @param dstr   Where we are in the text
 * @param buff   Buffer of the result
 * @param bufc   Where to write next in it
 * @param tokens Texts of the loops
 */
static void _percent_loop_text(char **dstr, char *buff, char **bufc, char *tokens[])
{
	bool absolute = false;

	(*dstr)++;

	if (**dstr == '-')
	{
		absolute = true;
		(*dstr)++;
	}

	if (!**dstr)
	{
		(*dstr)--;
	}

	if (!isdigit(**dstr))
	{
		return;
	}

	int level = **dstr - '0';

	if (!absolute)
	{
		level = mushstate.in_loop - 1 - level;
	}

	if ((level >= 0) && (level < mushstate.in_loop))
	{
		XSAFELBSTR(tokens[level], buff, bufc);
	}
}

/**
 * @brief Expand a single %-substitution code into buff.
 *
 * Handles the entire body of the `case '%':` branch from
 * eval_expression_string(). On entry, @p *dstr points at the '%'. On return,
 * @p *dstr points at the last character of the substitution token (the
 * caller's `(*dstr)++` will advance past it).
 *
 * @param dstr      Pointer to the current input cursor (advanced in place)
 * @param buff      Start of the destination output buffer (LBUF-sized)
 * @param bufc      Pointer to the write cursor inside @p buff (updated in place)
 * @param player    DBref of the executor
 * @param caller    DBref of the immediate caller
 * @param cause     DBref of the enactor (used for pronouns, name, dbref)
 * @param eval      Evaluation flags (EV_NO_LOCATION, etc.)
 * @param cargs     Command argument array for %0-%9 substitutions
 * @param ncargs    Number of entries in @p cargs
 * @param hilite_mode Pointer to hilite/bright mode tracking state for %x codes
 * @param at_space  Pointer to the space-compression state flag (set to 0)
 * @param ansi      Pointer to the ANSI-active flag (set when a color code is emitted)
 * @param gender    Pointer to the cached gender value for pronoun substitutions
 * @param xtbuf     Scratch buffer (SBUF_SIZE) for intermediate string building
 */
void _eval_expand_percent(char **dstr, char *buff, char **bufc,
						  dbref player, dbref caller, dbref cause, int eval,
						  char *cargs[], int ncargs, bool *hilite_mode,
						  int *at_space, int *ansi, int *gender, char *xtbuf)
{
	*at_space = 0;
	(*dstr)++;
	char savec = **dstr;
	char *savepos = *bufc;

	switch (savec)
	{
	case '\0': /* Null - all done */
		(*dstr)--;
		break;

	case '0':
	case '1':
	case '2':
	case '3':
	case '4':
	case '5':
	case '6':
	case '7':
	case '8':
	case '9': /* Command argument number N */
		if ((savec - '0' < ncargs) && cargs[savec - '0'])
		{
			XSAFELBSTR(cargs[savec - '0'], buff, bufc);
		}

		break;

	case 'r':
	case 'R': /* Carriage return */
		XSAFECRLF(buff, bufc);
		break;

	case 't':
	case 'T': /* Tab */
		XSAFELBCHR('\t', buff, bufc);
		break;

	case 'B':
	case 'b': /* Blank */
		XSAFELBCHR(' ', buff, bufc);
		break;

	case 'C':
	case 'c': /* %c can be last command executed or legacy color (legacy color is deprecated) */
		if (mushconf.c_cmd_subst)
		{
			XSAFELBSTR(mushstate.curr_cmd, buff, bufc);
			break;
		}
		__attribute__((fallthrough)); /* Legacy color code */

	case 'x':
	case 'X': /* ANSI color */
		_percent_color(dstr, buff, bufc, hilite_mode, ansi);
		break;

	case '=': /* Equivalent of generic v() attr get */
		_percent_attribute(dstr, buff, bufc, player, xtbuf);
		break;

	case '_': /* x-variable */
		_percent_variable(dstr, buff, bufc, player, xtbuf);
		break;

	case 'V':
	case 'v': /* Variable attribute */
		_percent_va(dstr, buff, bufc, player);
		break;

	case 'Q':
	case 'q': /* Local registers */
		_percent_register(dstr, buff, bufc, xtbuf);
		break;

	case 'O':
	case 'o':
	case 'P':
	case 'p':
	case 'S':
	case 's':
	case 'A':
	case 'a': /* Objective pronoun / Possessive adjective / Subjective / Absolute possessive */
		_eval_gender_emit_pronoun(savec, gender, cause, buff, bufc);
		break;

	case '#': /* Invoker DB number */
		_percent_dbref(cause, buff, bufc);
		break;

	case '!': /* Executor DB number */
		_percent_dbref(player, buff, bufc);
		break;

	case 'N':
	case 'n': /* Invoker name */
		safe_name(cause, buff, bufc);
		break;

	case 'L':
	case 'l': /* Invoker location db# */
		if (!(eval & EV_NO_LOCATION))
		{
			_percent_dbref(where_is(cause), buff, bufc);
		}

		break;

	case '@': /* Caller dbref */
		_percent_dbref(caller, buff, bufc);
		break;

	case ':': /* Enactor's objID */
		_percent_dbref(cause, buff, bufc);
		XSAFELBCHR(':', buff, bufc);
		XSAFELTOS(buff, bufc, CreateTime(cause), LBUF_SIZE);
		break;

	case 'M':
	case 'm': /* Last command */
		XSAFELBSTR(mushstate.curr_cmd, buff, bufc);
		break;

	case 'I':
	case 'i': /* itext() equivalent */
		_percent_loop_text(dstr, buff, bufc, mushstate.loop_token);
		break;

	case 'J':
	case 'j': /* itext2() equivalent */
		_percent_loop_text(dstr, buff, bufc, mushstate.loop_token2);
		break;

	case '+': /* Arguments to function */
		XSAFELTOS(buff, bufc, ncargs, LBUF_SIZE);
		break;

	case '|': /* Piped command output */
		XSAFELBSTR(mushstate.pout, buff, bufc);
		break;

	case '%': /* Percent - a literal % */
		XSAFELBCHR('%', buff, bufc);
		break;

	default: /* Just copy */
		XSAFELBCHR(**dstr, buff, bufc);
	}

	if (isupper(savec))
	{
		utf8_capitalize(savepos, bufc, LBUF_SIZE - 1 - (*bufc - buff));
	}
}

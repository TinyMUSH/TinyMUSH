/**
 * @file db_boolexp.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Boolean expressions (locks) in the files: flatfile, and channels
 * @ingroup db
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

#include <stdbool.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <limits.h>

/**
 * @brief Tell if an expression is an object or an attribute, as needed after @, =, + and $
 *
 * @param b Expression
 * @return bool
 */
static bool is_simple(const BOOLEXP *b)
{
	return b && ((b->type == BOOLEXP_CONST) || (b->type == BOOLEXP_ATR) || (b->type == BOOLEXP_EVAL));
}

/**
 * @brief Get boolean subexpression from file.
 *
 * @param f			File
 * @param damaged	Set to true if the expression is wrong: what was read is then lost
 * @param depth		Number of expressions around this one
 * @return BOOLEXP*
 */
static BOOLEXP *read_boolexp(FILE *f, bool *damaged, int depth)
{
	BOOLEXP *b = NULL;
	char *buff = NULL, *s = NULL;
	int d = 0, anum = 0, c = getc(f);

	if (depth > LBUF_SIZE)
	{
		goto error;
	}

	switch (c)
	{
	case '\n':
		ungetc(c, f);
		return TRUE_BOOLEXP;
	case EOF:
		goto error;
	case '(':
		b = boolexp_alloc();
		switch (c = getc(f))
		{
		case NOT_TOKEN:
			b->type = BOOLEXP_NOT;
			b->sub1 = read_boolexp(f, damaged, depth + 1);
			if ((d = getc(f)) == '\n')
			{
				d = getc(f);
			}
			if (d != ')')
			{
				goto error;
			}
			return b;
		case INDIR_TOKEN:
			b->type = BOOLEXP_INDIR;
			b->sub1 = read_boolexp(f, damaged, depth + 1);
			if ((d = getc(f)) == '\n')
			{
				d = getc(f);
			}
			if ((d != ')') || !is_simple(b->sub1))
			{
				goto error;
			}
			return b;
		case IS_TOKEN:
			b->type = BOOLEXP_IS;
			b->sub1 = read_boolexp(f, damaged, depth + 1);
			if ((d = getc(f)) == '\n')
			{
				d = getc(f);
			}
			if ((d != ')') || !is_simple(b->sub1))
			{
				goto error;
			}
			return b;
		case CARRY_TOKEN:
			b->type = BOOLEXP_CARRY;
			b->sub1 = read_boolexp(f, damaged, depth + 1);
			if ((d = getc(f)) == '\n')
			{
				d = getc(f);
			}
			if ((d != ')') || !is_simple(b->sub1))
			{
				goto error;
			}
			return b;
		case OWNER_TOKEN:
			b->type = BOOLEXP_OWNER;
			b->sub1 = read_boolexp(f, damaged, depth + 1);
			if ((d = getc(f)) == '\n')
			{
				d = getc(f);
			}
			if ((d != ')') || !is_simple(b->sub1))
			{
				goto error;
			}
			return b;
		default:
			ungetc(c, f);
			b->sub1 = read_boolexp(f, damaged, depth + 1);
			if ((c = getc(f)) == '\n')
			{
				c = getc(f);
			}
			switch (c)
			{
			case AND_TOKEN:
				b->type = BOOLEXP_AND;
				break;
			case OR_TOKEN:
				b->type = BOOLEXP_OR;
				break;
			default:
				goto error;
			}
			b->sub2 = read_boolexp(f, damaged, depth + 1);
			if ((d = getc(f)) == '\n')
			{
				d = getc(f);
			}
			if (d != ')')
			{
				goto error;
			}
			return b;
		}
	case '-':
		/**
		 * obsolete NOTHING key, eat it
		 *
		 */
		while ((c = getc(f)) != '\n')
		{
			if (c == EOF)
			{
				goto error;
			}
		}
		ungetc(c, f);
		return TRUE_BOOLEXP;
	case '"':
		ungetc(c, f);
		buff = getstring(f, 1);
		c = fgetc(f);
		if (c == EOF)
		{
			XFREE(buff);
			return TRUE_BOOLEXP;
		}
		b = boolexp_alloc();
		anum = mkattr(buff);
		if (anum <= 0)
		{
			boolexp_free(b);
			XFREE(buff);
			goto error;
		}
		XFREE(buff);
		b->thing = anum;
		/**
		 * if last character is : then this is an attribute lock. A
		 * last character of / means an eval lock
		 *
		 */
		if ((c == ':') || (c == '/'))
		{
			if (c == '/')
			{
				b->type = BOOLEXP_EVAL;
			}
			else
			{
				b->type = BOOLEXP_ATR;
			}
			b->sub1 = (BOOLEXP *)getstring(f, 1);
		}
		return b;
	default:
		/**
		 * dbref or attribute
		 *
		 */
		ungetc(c, f);
		b = boolexp_alloc();
		b->type = BOOLEXP_CONST;
		b->thing = 0;
		/**
		 * This is either an attribute, eval, or constant lock.
		 * Constant locks are of the form &lt;num&gt;, while attribute and
		 * eval locks are of the form &lt;anam-or-anum&gt;:&lt;string&gt; or
		 * &lt;aname-or-anum&gt;/&lt;string&gt; respectively. The characters
		 * &lt;nl&gt;, |, and &amp; terminate the string.
		 *
		 */
		if (isdigit(c))
		{
			while (isdigit(c = getc(f)))
			{
				if (b->thing > (INT_MAX - 9) / 10)
				{
					goto error;
				}

				b->thing = b->thing * 10 + c - '0';
			}
		}
		else if (isalpha(c) || c == '_') /* As in ok_attr_name() */
		{
			buff = XMALLOC(LBUF_SIZE, "buff");
			for (s = buff; ((c = getc(f)) != EOF) && (c != '\n') && (c != ':') && (c != '/') && (s < buff + LBUF_SIZE - 1); *s++ = c)
				;
			if ((c == EOF) || (s == buff + LBUF_SIZE - 1))
			{
				XFREE(buff);
				boolexp_free(b);
				goto error;
			}
			*s = '\0';
			/**
			 * Look the name up as an attribute.  If not found,
			 * create a new attribute.
			 *
			 */
			anum = mkattr(buff);
			if (anum <= 0)
			{
				boolexp_free(b);
				XFREE(buff);
				goto error;
			}
			XFREE(buff);
			b->thing = anum;
		}
		else
		{
			boolexp_free(b);
			goto error;
		}
		/**
		 * if last character is : then this is an attribute lock. A
		 * last character of / means an eval lock
		 *
		 */
		if ((c == ':') || (c == '/'))
		{
			if (c == '/')
			{
				b->type = BOOLEXP_EVAL;
			}
			else
			{
				b->type = BOOLEXP_ATR;
			}
			buff = XMALLOC(LBUF_SIZE, "buff");
			for (s = buff; ((c = getc(f)) != EOF) && (c != '\n') && (c != ')') && (c != OR_TOKEN) && (c != AND_TOKEN) && (s < buff + LBUF_SIZE - 1); *s++ = c)
				;
			if ((c == EOF) || (s == buff + LBUF_SIZE - 1))
			{
				goto error;
			}
			*s++ = 0;
			b->sub1 = (BOOLEXP *)XSTRDUP(buff, "b->sub1");
			XFREE(buff);
		}
		ungetc(c, f);
		return b;
	}
error:
	*damaged = true;
	return TRUE_BOOLEXP;
}

/**
 * @brief Read a boolean expression, without the end of its line.
 *
 * @param f			File
 * @param lock		Receives the expression
 * @return false if the expression is wrong
 */
bool getboolexp1(FILE *f, BOOLEXP **lock)
{
	bool damaged = false;

	*lock = read_boolexp(f, &damaged, 0);
	return !damaged;
}

/**
 * @brief Read a boolean expression from the flat file.
 *
 * @param f			File
 * @param lock		Receives the expression
 * @return false if the expression is wrong
 */
bool getboolexp(FILE *f, BOOLEXP **lock)
{
	int c = 0;

	if (!getboolexp1(f, lock) || (getc(f) != '\n'))
	{
		return false;
	}

	if ((c = getc(f)) != '\n')
	{
		ungetc(c, f);
	}

	return true;
}

/**
 * @brief Write an attribute and the text that goes with it
 *
 * @param f         File
 * @param b         Expression: BOOLEXP_ATR or BOOLEXP_EVAL
 * @param separator ':' or '/'
 * @return true if the attribute is written as a number: an internal one, such as *Password, cannot be read by its name
 */
static bool put_attribute(FILE *f, const BOOLEXP *b, char separator)
{
	const ATTR *va = atr_num(b->thing);
	bool by_number = !va || (va->name[0] == '*');

	if (by_number)
	{
		fprintf(f, "%d%c%s", b->thing, separator, (char *)b->sub1);
	}
	else
	{
		fprintf(f, "%s%c%s", va->name, separator, (char *)b->sub1);
	}

	return by_number;
}

/**
 * @brief Write a boolean sub-expression to the flat file.
 *
 * @param f File
 * @param b Boolean sub-expression
 */
static void putbool_subexp(FILE *f, BOOLEXP *b)
{
	switch (b->type)
	{
	case BOOLEXP_IS:
		putc('(', f);
		putc(IS_TOKEN, f);
		putbool_subexp(f, b->sub1);
		putc(')', f);
		break;

	case BOOLEXP_CARRY:
		putc('(', f);
		putc(CARRY_TOKEN, f);
		putbool_subexp(f, b->sub1);
		putc(')', f);
		break;

	case BOOLEXP_INDIR:
		putc('(', f);
		putc(INDIR_TOKEN, f);
		putbool_subexp(f, b->sub1);
		putc(')', f);
		break;

	case BOOLEXP_OWNER:
		putc('(', f);
		putc(OWNER_TOKEN, f);
		putbool_subexp(f, b->sub1);
		putc(')', f);
		break;

	case BOOLEXP_AND:
		putc('(', f);
		putbool_subexp(f, b->sub1);
		putc(AND_TOKEN, f);
		putbool_subexp(f, b->sub2);
		putc(')', f);
		break;

	case BOOLEXP_OR:
		putc('(', f);
		putbool_subexp(f, b->sub1);
		putc(OR_TOKEN, f);
		putbool_subexp(f, b->sub2);
		putc(')', f);
		break;

	case BOOLEXP_NOT:
		putc('(', f);
		putc(NOT_TOKEN, f);
		putbool_subexp(f, b->sub1);
		putc(')', f);
		break;

	case BOOLEXP_CONST:
		fprintf(f, "%d", b->thing);
		break;

	case BOOLEXP_ATR:
		if (put_attribute(f, b, ':'))
		{
			putc('\n', f);
		}

		break;

	case BOOLEXP_EVAL:
		put_attribute(f, b, '/');
		putc('\n', f);
		break;

	default:
		log_write_raw(1, "Unknown boolean type in putbool_subexp: %d\n", b->type);
	}
}

/**
 * @brief Write boolean expression to the flat file.
 *
 * @param f File
 * @param b Boolean expression
 */
void putboolexp(FILE *f, BOOLEXP *b)
{
	if (b != TRUE_BOOLEXP)
	{
		putbool_subexp(f, b);
	}

	putc('\n', f);
}

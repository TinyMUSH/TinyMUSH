/**
 * @file db_boolexp.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Boolean expressions (locks) in the files: flatfile, and channels
 * @version 4.0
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

#include <stdbool.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>

/**
 * @brief Get boolean subexpression from file.
 *
 * @param f			File
 * @return BOOLEXP*
 */
BOOLEXP *getboolexp1(FILE *f)
{
	BOOLEXP *b = NULL;
	char *buff = NULL, *s = NULL;
	int d = 0, anum = 0, c = getc(f);

	switch (c)
	{
	case '\n':
		ungetc(c, f);
		return TRUE_BOOLEXP;
	case EOF:
		log_write_raw(1, "ABORT! db_rw.c, unexpected EOF in boolexp in getboolexp1().\n");
		abort();
		break;
	case '(':
		b = boolexp_alloc();
		switch (c = getc(f))
		{
		case NOT_TOKEN:
			b->type = BOOLEXP_NOT;
			b->sub1 = getboolexp1(f);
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
			b->sub1 = getboolexp1(f);
			if ((d = getc(f)) == '\n')
			{
				d = getc(f);
			}
			if (d != ')')
			{
				goto error;
			}
			return b;
		case IS_TOKEN:
			b->type = BOOLEXP_IS;
			b->sub1 = getboolexp1(f);
			if ((d = getc(f)) == '\n')
			{
				d = getc(f);
			}
			if (d != ')')
			{
				goto error;
			}
			return b;
		case CARRY_TOKEN:
			b->type = BOOLEXP_CARRY;
			b->sub1 = getboolexp1(f);
			if ((d = getc(f)) == '\n')
			{
				d = getc(f);
			}
			if (d != ')')
			{
				goto error;
			}
			return b;
		case OWNER_TOKEN:
			b->type = BOOLEXP_OWNER;
			b->sub1 = getboolexp1(f);
			if ((d = getc(f)) == '\n')
			{
				d = getc(f);
			}
			if (d != ')')
			{
				goto error;
			}
			return b;
		default:
			ungetc(c, f);
			b->sub1 = getboolexp1(f);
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
			b->sub2 = getboolexp1(f);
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
				log_write_raw(1, "ABORT! db_rw.c, unexpected EOF in getboolexp1().\n");
				abort();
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
				b->thing = b->thing * 10 + c - '0';
			}
		}
		else if (isalpha(c) || c == '_') /* As in ok_attr_name() */
		{
			buff = XMALLOC(LBUF_SIZE, "buff");
			for (s = buff; ((c = getc(f)) != EOF) && (c != '\n') && (c != ':') && (c != '/'); *s++ = c)
				;
			if (c == EOF)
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
			for (s = buff; ((c = getc(f)) != EOF) && (c != '\n') && (c != ')') && (c != OR_TOKEN) && (c != AND_TOKEN); *s++ = c)
				;
			if (c == EOF)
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
	log_write_raw(1, "ABORT! db_rw.c, reached error case in getboolexp1().\n");
	/**
	 * bomb out
	 *
	 */
	abort();
	return TRUE_BOOLEXP;
}

/**
 * @brief Read a boolean expression from the flat file.
 *
 * @param f			File
 * @return BOOLEXP*
 */
BOOLEXP *getboolexp(FILE *f)
{
	char c = 0;
	BOOLEXP *b = getboolexp1(f);

	if (getc(f) != '\n')
	{
		/**
		 * parse error, we lose
		 *
		 */
		log_write_raw(1, "ABORT! db_rw.c, parse error in getboolexp().\n");
		abort();
	}

	if ((c = getc(f)) != '\n')
	{
		ungetc(c, f);
	}

	return b;
}

/**
 * @brief Write a boolean sub-expression to the flat file.
 *
 * @param f File
 * @param b Boolean sub-expression
 */
void putbool_subexp(FILE *f, BOOLEXP *b)
{
	ATTR *va = NULL;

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
		va = atr_num(b->thing);

		if (va)
		{
			fprintf(f, "%s:%s", va->name, (char *)b->sub1);
		}
		else
		{
			fprintf(f, "%d:%s\n", b->thing, (char *)b->sub1);
		}

		break;

	case BOOLEXP_EVAL:
		va = atr_num(b->thing);

		if (va)
		{
			fprintf(f, "%s/%s\n", va->name, (char *)b->sub1);
		}
		else
		{
			fprintf(f, "%d/%s\n", b->thing, (char *)b->sub1);
		}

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

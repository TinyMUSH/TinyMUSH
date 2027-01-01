/**
 * @file db_flatfile_v4.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Flatfile of TinyMUSH 4: named fields, flags, powers and attributes, with a checksum
 * @ingroup db
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

/*
 * One item per line. Texts are between quotes, with \n, \r, \t, \e, \", \\ and
 * \xHH for the other control characters. The other bytes are written as they
 * are, in the character set of the header.
 *
 * +TINYMUSH-DATABASE 1
 * server TinyMUSH 4.0...
 * date 2026-12-27T10:00:00Z
 * charset legacy
 * objects 2				a hint: number of objects
 * next-attribute 300
 * record-players 5
 * +ATTRIBUTES
 * attribute 256 "NOTE" no_command,visual
 * +OBJECTS
 * object 0
 * type room
 * name "Limbo"
 * ...
 * &DESC "Text"
 * &NOTE owner=5 flags=visual "Text"
 * &#300 "Text"				an attribute without a name of its own
 * end
 * +END 1234 89abcdef		size and CRC-32 of all that precedes
 *
 * The copy of one object (object_copies.c) starts with +TINYMUSH-OBJECT 1, date,
 * and label for a snapshot or room-destroyed for an exit. Then the object and
 * +END, as above.
 *
 * A bit without a name is written as a number, such as 0x40. Who changes a
 * file by hand replaces its last line with +END alone: it is then not checked.
 */

#include "config.h"

#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>

#define FLAT4_MAGIC "+TINYMUSH-DATABASE "
#define FLAT4_FORMAT 1
#define FLAT4_OBJECT "+TINYMUSH-OBJECT 1"
#define FLAT4_LINE (LBUF_SIZE * 4 + MBUF_SIZE) /* Each character of a text can take 4 */
#define FLAT4_DATE "%Y-%m-%dT%H:%M:%SZ"

extern FLAGENT gen_flags[];
extern POWERENT gen_powers[];
extern int *used_attrs_table;

static const char *type_names[] = {"room", "thing", "exit", "player", "zone", "garbage", "type6", "type7"};

/* Flags of the attributes. AF_DIRTY only concerns the memory of the server */
static const struct
{
	const char *name;
	int value;
} attr_flags[] = {
	{"odark", AF_ODARK}, {"dark", AF_DARK}, {"wizard", AF_WIZARD}, {"hidden", AF_MDARK}, {"internal", AF_INTERNAL},
	{"ignore", AF_NOCMD}, {"locked", AF_LOCK}, {"deleted", AF_DELETED}, {"no_command", AF_NOPROG}, {"god", AF_GOD},
	{"is_lock", AF_IS_LOCK}, {"visual", AF_VISUAL}, {"no_inherit", AF_PRIVATE}, {"html", AF_HTML},
	{"no_parse", AF_NOPARSE}, {"regexp", AF_REGEXP}, {"no_clone", AF_NOCLONE}, {"const", AF_CONST}, {"case", AF_CASE},
	{"structure", AF_STRUCTURE}, {"default", AF_DEFAULT}, {"no_name", AF_NONAME}, {"rmatch", AF_RMATCH},
	{"now", AF_NOW}, {"trace", AF_TRACE}, {NULL, 0}};

/*
 * ---------------------------------------------------------------------------
 * Names
 */

/**
 * @brief Name of a flag in the file. The game can rename the markers: the file keeps their first name.
 */
static const char *flag_name(const FLAGENT *fp, char *buff)
{
	if (fp->flagflag & FLAG_WORD3 && fp->flagvalue & MARK_FLAGS)
	{
		XSPRINTF(buff, "MARKER%c", fp->flaglett);
		return buff;
	}

	return fp->flagname;
}

/**
 * @brief Order of two attributes by name, for qsort()
 *
 * @param a Place of an attribute
 * @param b Place of the other one
 */
static int compare_attrs(const void *a, const void *b)
{
	return strcasecmp((*(ATTR *const *)a)->name, (*(ATTR *const *)b)->name);
}

/**
 * @brief Find the name of an attribute
 *
 * Not atr_num(): dbconvert does not have the numbers of the attributes of the server.
 *
 * @return Name, or NULL
 */
static const char *attr_name(int number)
{
	static const char *names[A_USER_START];
	static bool ready = false;
	VATTR *vp = NULL;

	if (!ready)
	{
		for (const ATTR *a = attr; a->number; a++)
		{
			if (a->number > 0 && a->number < A_USER_START && !names[a->number])
			{
				names[a->number] = a->name;
			}
		}

		ready = true;
	}

	if (number < A_USER_START)
	{
		return names[number];
	}

	vp = (number <= anum_alc_top) ? (VATTR *)anum_get(number) : NULL;
	return vp ? vp->name : NULL;
}

/**
 * @brief Find the number of an attribute, from its exact name
 *
 * Not atr_str(): it accepts aliases and prefixes, which depend on the configuration.
 *
 * @return Number, or 0
 */
static int attr_number(const char *name)
{
	static ATTR **sorted = NULL;
	static size_t count = 0;
	char upper[VNAME_SIZE];
	size_t len = strlen(name);
	VATTR *vp = NULL;
	ATTR key = {.name = name}, *wanted = &key, **found = NULL;

	if (!sorted)
	{
		while (attr[count].number)
		{
			count++;
		}

		sorted = (ATTR **)XCALLOC(count + 1, sizeof(ATTR *), "sorted");

		for (size_t i = 0; i < count; i++)
		{
			sorted[i] = &attr[i];
		}

		qsort(sorted, count, sizeof(ATTR *), compare_attrs);
	}

	found = (ATTR **)bsearch(&wanted, sorted, count, sizeof(ATTR *), compare_attrs);

	if (found)
	{
		return (*found)->number;
	}

	if (len >= VNAME_SIZE)
	{
		return 0;
	}

	for (size_t i = 0; i <= len; i++)
	{
		upper[i] = toupper((unsigned char)name[i]);
	}

	vp = vattr_find(upper);
	return (vp && !(vp->flags & AF_DELETED)) ? vp->number : 0;
}

/*
 * ---------------------------------------------------------------------------
 * Writing
 */

typedef struct
{
	FILE *f;
	long long size;
	uint32_t crc;
	uint32_t crc_utf8; /*!< The same, if the header says UTF-8 */
	bool utf8;		   /*!< A line has other characters than those of ASCII */
	bool single;	   /*!< Copy of one object: only the attributes that have a name */
	bool internal;	   /*!< With the attributes that nobody sees, such as the password */
	char *line; /*!< Current line */
	size_t len;
	size_t room;
} WRITER;

/**
 * @brief Add bytes to the line, and make it bigger if needed
 *
 * @param w    File being written
 * @param text Bytes to add
 * @param len  How many
 */
static void put_bytes(WRITER *w, const char *text, size_t len)
{
	if (w->len + len > w->room)
	{
		w->room = (w->len + len) * 2;
		w->line = (char *)XREALLOC(w->line, w->room, "line");
	}

	XMEMCPY(w->line + w->len, text, len);
	w->len += len;
}

/**
 * @brief Add a text to the line, as it is
 *
 * @param w    Writer
 * @param text Text
 */
static void put_text(WRITER *w, const char *text)
{
	put_bytes(w, text, strlen(text));
}

/**
 * @brief Add a short text to the line
 *
 * @param w      Writer
 * @param format As printf()
 */
static void put_format(WRITER *w, const char *format, ...)
{
	char buff[MBUF_SIZE];
	va_list ap;

	va_start(ap, format);
	vsnprintf(buff, sizeof(buff), format, ap);
	va_end(ap);
	put_text(w, buff);
}

/**
 * @brief Add a text between quotes, with its special characters as `\\n`, `\\e`
 *
 * @param w    File being written
 * @param text Text, or NULL for an empty one
 */
static void put_quoted(WRITER *w, const char *text)
{
	put_text(w, "\"");

	for (const char *s = text; s && *s; s++)
	{
		unsigned char c = (unsigned char)*s;

		switch (c)
		{
		case '\n':
			put_text(w, "\\n");
			break;
		case '\r':
			put_text(w, "\\r");
			break;
		case '\t':
			put_text(w, "\\t");
			break;
		case C_ANSI_ESC:
			put_text(w, "\\e");
			break;
		case '"':
			put_text(w, "\\\"");
			break;
		case '\\':
			put_text(w, "\\\\");
			break;
		default:
			if (c < 0x20 || c == 0x7f)
			{
				put_format(w, "\\x%02x", c);
			}
			else
			{
				put_bytes(w, s, 1);
			}
		}
	}

	put_text(w, "\"");
}

/** @brief Write the line, and add it to the checksums */
static void end_line(WRITER *w)
{
	put_text(w, "\n");
	fwrite(w->line, 1, w->len, w->f);
	w->crc = crc32_add(w->crc, w->line, w->len);
	w->crc_utf8 = crc32_add(w->crc_utf8, w->line, w->len);
	w->utf8 = w->utf8 || !utf8_is_ascii(w->line);
	w->size += w->len;
	w->len = 0;
}

/**
 * @brief Write a line with a date, in UTC
 *
 * @param w     File being written
 * @param field Name of the field
 * @param date  Date. If its year does not have 4 digits, the number of seconds is written
 */
static void put_date(WRITER *w, const char *field, time_t date)
{
	char buff[64];
	struct tm utc;

	/* A year with 4 digits, or the number of seconds */
	if (date >= 0 && date < 253402300800LL && gmtime_r(&date, &utc))
	{
		strftime(buff, sizeof(buff), FLAT4_DATE, &utc);
		put_format(w, "%s %s", field, buff);
	}
	else
	{
		put_format(w, "%s %lld", field, (long long)date);
	}

	end_line(w);
}

/**
 * @brief Write a line with a number
 *
 * @param w      Writer
 * @param field  Name of the line
 * @param number Number
 */
static void put_number(WRITER *w, const char *field, int number)
{
	put_format(w, "%s %d", field, number);
	end_line(w);
}

/**
 * @brief Write the flags of an attribute, separated by commas
 *
 * @param w     Writer
 * @param flags AF_*
 */
static void put_attr_flags(WRITER *w, int flags)
{
	const char *separator = "";

	for (int i = 0; attr_flags[i].name; i++)
	{
		if (flags & attr_flags[i].value)
		{
			put_format(w, "%s%s", separator, attr_flags[i].name);
			separator = ",";
			flags &= ~attr_flags[i].value;
		}
	}

	if (flags)
	{
		put_format(w, "%s0x%x", separator, (unsigned int)flags);
	}
}

/**
 * @brief Write the names of the flags or powers of the modules of an object
 *
 * @param w      Writer
 * @param powers The powers, not the flags
 * @param i      Object
 */
static void put_module_names(WRITER *w, bool powers, dbref i)
{
	char name[MBUF_SIZE];
	int last = -1;

	while (module_bit_name(powers, i, &last, name))
	{
		put_format(w, " %s", name);
	}
}

/**
 * @brief Write the flags of an object, by name
 *
 * @param w File being written
 * @param i Object
 */
static void put_flags(WRITER *w, dbref i)
{
	/* The flags of the present time are not kept */
	int words[3] = {Flags(i) & ~TYPE_MASK, Flags2(i) & ~CONNECTED, Flags3(i) & ~DIRTY};
	char name[SBUF_SIZE];

	put_text(w, "flags");

	for (const FLAGENT *fp = gen_flags; fp->flagname; fp++)
	{
		int word = (fp->flagflag & FLAG_WORD3) ? 2 : (fp->flagflag & FLAG_WORD2) ? 1 : 0;

		if (words[word] & fp->flagvalue)
		{
			put_format(w, " %s", flag_name(fp, name));
			words[word] &= ~fp->flagvalue;
		}
	}

	put_module_names(w, false, i);

	for (int word = 0; word < 3; word++)
	{
		if (words[word])
		{
			put_format(w, " word%d:0x%x", word + 1, (unsigned int)words[word]);
		}
	}

	end_line(w);
}

/**
 * @brief Write the powers of an object, by name
 *
 * @param w File being written
 * @param i Object
 */
static void put_powers(WRITER *w, dbref i)
{
	int words[2] = {Powers(i), Powers2(i)};

	put_text(w, "powers");

	for (const POWERENT *pp = gen_powers; pp->powername; pp++)
	{
		int word = (pp->powerpower & POWER_EXT) ? 1 : 0;

		if (words[word] & pp->powervalue)
		{
			put_format(w, " %s", pp->powername);
			words[word] &= ~pp->powervalue;
		}
	}

	put_module_names(w, true, i);

	for (int word = 0; word < 2; word++)
	{
		if (words[word])
		{
			put_format(w, " word%d:0x%x", word + 1, (unsigned int)words[word]);
		}
	}

	end_line(w);
}

/**
 * @brief Read an owner or flags in the text of an attribute, as atr_encode() writes them
 *
 * @param text   Where we are in the text
 * @param number Gets the number
 */
static bool read_info(const char **text, int *number)
{
	char *end = NULL;
	long value = 0;

	errno = 0;
	value = strtol(*text, &end, 10);

	if (end == *text || *end != ':' || errno || value < INT_MIN || value > INT_MAX)
	{
		return false;
	}

	*text = end + 1;
	*number = (int)value;
	return true;
}

/**
 * @brief Write an attribute: its name, owner, flags and text
 *
 * @param w      File being written
 * @param i      Object
 * @param number Attribute
 */
static void put_attribute(WRITER *w, dbref i, int number)
{
	const char *name = attr_name(number);
	char *raw = atr_get_raw(i, number);
	const char *text = raw ? raw : "", *after = text + 1;
	int owner = NOTHING, flags = 0;

	/* Its number if it was deleted, or if another attribute has this name */
	if (name && attr_number(name) == number)
	{
		put_format(w, "&%s ", name);
	}
	else
	{
		put_format(w, "&#%d ", used_attrs_table ? used_attrs_table[number] : number);
	}

	if (*text == ATR_INFO_CHAR && read_info(&after, &owner) && read_info(&after, &flags))
	{
		put_format(w, "owner=%d ", owner);

		if (flags)
		{
			put_text(w, "flags=");
			put_attr_flags(w, flags);
			put_text(w, " ");
		}

		text = after;
	}

	put_quoted(w, text);
	end_line(w);

	if (raw)
	{
		XFREE(raw);
	}
}

/**
 * @brief Write an object and its attributes
 *
 * @param w File being written
 * @param i Object
 */
static void put_object(WRITER *w, dbref i)
{
	char *list = NULL;

	put_number(w, "object", i);
	put_format(w, "type %s", type_names[Typeof(i)]);
	end_line(w);
	put_text(w, "name ");
	put_quoted(w, Name(i));
	end_line(w);
	put_number(w, "location", Location(i));
	put_number(w, "zone", Zone(i));
	put_number(w, "contents", Contents(i));
	put_number(w, "exits", Exits(i));
	put_number(w, "link", Link(i));
	put_number(w, "next", Next(i));
	put_number(w, "owner", Owner(i));
	put_number(w, "parent", Parent(i));
	put_number(w, "money", Pennies(i));
	put_flags(w, i);
	put_powers(w, i);
	put_date(w, "accessed", AccessTime(i));
	put_date(w, "modified", ModTime(i));
	put_date(w, "created", CreateTime(i));

	atr_push();

	for (int number = atr_head(i, &list); number; number = atr_next(&list))
	{
		/* The name and the money are fields. The server ignores an attribute that it does not know */
		if (w->single)
		{
			const char *name = attr_name(number);
			const ATTR *ap = atr_num(number);

			if (!name || attr_number(name) != number || !ap || (!w->internal && (ap->flags & AF_INTERNAL)))
			{
				continue;
			}
		}

		if (number > 0 && number != A_NAME && number != A_MONEY && number != A_LIST && (mushstate.standalone ? number < mushstate.attr_next : (number <= anum_alc_top && atr_num(number))))
		{
			put_attribute(w, i, number);
		}
	}

	atr_pop();
	put_text(w, "end");
	end_line(w);
}

/**
 * @brief Write the database as a flatfile of TinyMUSH 4
 *
 * @param f			File
 * @param next		Next free number of attribute
 * @param old_table	If the attributes are cleaned: number in the database for each number in the file, or NULL
 */
void flat4_write(FILE *f, int next, const int *old_table)
{
	WRITER w = {.f = f, .room = LBUF_SIZE, .internal = true};

	w.line = (char *)XMALLOC(w.room, "line");
	put_format(&w, "%s%d", FLAT4_MAGIC, FLAT4_FORMAT);
	end_line(&w);
	put_format(&w, "server %s", mushstate.version.versioninfo);
	end_line(&w);
	put_date(&w, "date", time(NULL));
	put_format(&w, "charset %s", FLAT_LEGACY);

	/* The end of the file tells if this name has to change. Not possible in a pipe, or if all is written at the end */
	const long line_at = (fcntl(fileno(f), F_GETFL) & O_APPEND) ? -1 : ftell(f);
	const uint32_t crc = w.crc;

	end_line(&w);
	w.crc_utf8 = crc32_add(crc, "charset " FLAT_UTF8 "\n", strlen("charset " FLAT_UTF8 "\n"));
	put_number(&w, "objects", mushstate.db_top);
	put_number(&w, "next-attribute", next);
	put_number(&w, "record-players", mushstate.record_players);
	put_text(&w, "+ATTRIBUTES");
	end_line(&w);

	for (int i = A_USER_START; i < next; i++)
	{
		int number = old_table ? old_table[i] : i;
		VATTR *vp = (number >= A_USER_START && number <= anum_alc_top && !(old_table && !used_attrs_table[i])) ? (VATTR *)anum_get(number) : NULL;

		if (vp && !(vp->flags & AF_DELETED))
		{
			put_format(&w, "attribute %d ", i);
			put_quoted(&w, vp->name);

			if (vp->flags & ~AF_DIRTY)
			{
				put_text(&w, " ");
				put_attr_flags(&w, vp->flags & ~AF_DIRTY);
			}

			end_line(&w);
		}
	}

	put_text(&w, "+OBJECTS");
	end_line(&w);

	for (dbref i = 0; i < mushstate.db_top; i++)
	{
		if (mushstate.standalone && !(i % 100))
		{
			log_write_raw(1, ".");
		}

		if (!Going(i))
		{
			put_object(&w, i);
		}
	}

	/* An older server must refuse this file: it would cut the characters */
	const bool utf8 = w.utf8 && line_at >= 0 && fseek(f, line_at + (long)strlen("charset "), SEEK_SET) == 0;

	if (utf8)
	{
		fputs(FLAT_UTF8, f);
		fseek(f, 0, SEEK_END);
	}

	fprintf(f, "+END %lld %08x\n", w.size, (unsigned int)(utf8 ? w.crc_utf8 : w.crc));

	XFREE(w.line);
}

/*
 * ---------------------------------------------------------------------------
 * Reading
 */

typedef struct
{
	FILE *f;
	char *line;
	int number; /*!< Number of the line, for the messages */
	long long size;
	uint32_t crc;
	bool quiet;
	bool single;					/*!< Copy of one object: ignore what this server does not know any more */
	OBJECT_COPY_ATTRIBUTE attribute; /*!< What to do with the attributes, or NULL to give them to the object */
	void *data;						/*!< For this function */
} READER;

/**
 * @brief Say why a file is refused
 *
 * @param r      Reader
 * @param format As printf()
 * @return false
 */
static bool refuse(const READER *r, const char *format, ...)
{
	char buff[MBUF_SIZE];
	va_list ap;

	if (!r->quiet)
	{
		va_start(ap, format);
		vsnprintf(buff, sizeof(buff), format, ap);
		va_end(ap);
		log_write_raw(1, "\nFlatfile refused, line %d: %s\n", r->number, buff);
	}

	return false;
}

/**
 * @brief Read the next line, without its end. The line with +END is not counted in the checksum.
 */
static bool next_line(READER *r)
{
	size_t len = 0;
	int c = 0;

	r->number++;

	while ((c = getc(r->f)) != EOF && c != '\n')
	{
		if (c == '\0')
		{
			return refuse(r, "this is not a text");
		}

		if (len >= FLAT4_LINE - 2)
		{
			return refuse(r, "the line is too long");
		}

		r->line[len++] = (char)c;
	}

	r->line[len] = '\0';

	if (c == EOF)
	{
		/* Only the last line can have no end */
		return (strncmp(r->line, "+END", 4) == 0) || refuse(r, "the file is not complete");
	}

	if (strncmp(r->line, "+END", 4))
	{
		r->line[len] = '\n';
		r->crc = crc32_add(r->crc, r->line, len + 1);
		r->size += len + 1;
		r->line[len] = '\0';
	}

	/* Some editors write this before the end of a line. In a text, it is \r */
	if (len > 0 && r->line[len - 1] == '\r')
	{
		r->line[len - 1] = '\0';
	}

	return true;
}

/**
 * @brief Check the line with +END, that was just read
 */
static bool check_end(READER *r)
{
	long long size = 0;
	unsigned int crc = 0;
	char extra = 0;

	if (!strcmp(r->line, "+END"))
	{
		if (!r->quiet)
		{
			log_write_raw(1, "\nThis flatfile has no checksum: it is not checked.\n");
		}
	}
	else if (sscanf(r->line, "+END %lld %8x%c", &size, &crc, &extra) != 2)
	{
		return refuse(r, "the end is not valid");
	}
	else if (size != r->size || crc != r->crc)
	{
		return refuse(r, "the content was changed or damaged. If you changed it, replace this line with +END");
	}

	return getc(r->f) == EOF || refuse(r, "there is something after the end");
}

/**
 * @brief Tell if a file is a flatfile of TinyMUSH 4. The next read starts at the beginning.
 */
bool flat4_detect(FILE *f)
{
	char start[sizeof(FLAT4_MAGIC)] = "";
	size_t got = 0;

	rewind(f);
	got = fread(start, 1, sizeof(FLAT4_MAGIC) - 1, f);
	rewind(f);
	return got == sizeof(FLAT4_MAGIC) - 1 && !memcmp(start, FLAT4_MAGIC, got);
}

/**
 * @brief Tell if a flatfile of TinyMUSH 4 is complete, and is not damaged
 */
bool flat4_check(FILE *f)
{
	READER r = {.f = f, .quiet = true, .line = (char *)XMALLOC(FLAT4_LINE, "line")};
	bool ok = true;

	rewind(f);

	do
	{
		ok = next_line(&r);
	} while (ok && strncmp(r.line, "+END", 4));

	ok = ok && check_end(&r);
	XFREE(r.line);
	rewind(f);
	return ok;
}

/**
 * @brief Read a whole number, without anything else around it
 *
 * @param text   Text to read
 * @param first  Smallest number accepted
 * @param number Result
 * @return false if this is not such a number
 */
static bool read_number(const char *text, int first, int *number)
{
	char *end = NULL;
	long value = 0;

	errno = 0;
	value = strtol(text, &end, 10);

	if (errno || end == text || *end || isspace((unsigned char)*text) || value < first || value > INT_MAX)
	{
		return false;
	}

	*number = (int)value;
	return true;
}

/**
 * @brief Read the unknown bits of a word of flags, `0x...`, and add them to the others
 *
 * @param text  Text to read
 * @param value Where the bits are added
 * @return false if this is not such a number
 */
static bool read_hex(const char *text, int *value)
{
	unsigned int bits = 0;
	char extra = 0;

	if (strncmp(text, "0x", 2) || !isxdigit((unsigned char)text[2]) || strlen(text) > 10 || sscanf(text + 2, "%8x%c", &bits, &extra) != 1)
	{
		return false;
	}

	*value |= (int)bits;
	return true;
}

/**
 * @brief Read a date written by put_date()
 *
 * @param text Text to read
 * @param date Result
 * @return false if it is not a date
 */
static bool read_date(const char *text, time_t *date)
{
	struct tm utc = {0};
	int used = 0;
	char *end = NULL;
	long long value = 0;

	if (sscanf(text, "%4d-%2d-%2dT%2d:%2d:%2dZ%n", &utc.tm_year, &utc.tm_mon, &utc.tm_mday, &utc.tm_hour, &utc.tm_min, &utc.tm_sec, &used) == 6 && used == (int)strlen(text))
	{
		if (utc.tm_mon < 1 || utc.tm_mon > 12 || utc.tm_mday < 1 || utc.tm_mday > 31)
		{
			return false;
		}

		utc.tm_year -= 1900;
		utc.tm_mon--;
		*date = timegm(&utc);
		return true;
	}

	errno = 0;
	value = strtoll(text, &end, 10);
	*date = (time_t)value;
	return !errno && end != text && !*end;
}

/**
 * @brief Read a text between quotes, in place
 *
 * @param text	Start of the text. Receives the text without its quotes.
 * @param after	Receives what follows the last quote
 */
static bool read_quoted(char **text, char **after)
{
	char *from = *text, *to = *text;
	unsigned int code = 0;

	if (*from++ != '"')
	{
		return false;
	}

	while (*from != '"')
	{
		char c = *from++;

		if (c == '\0')
		{
			return false;
		}

		if (c == '\\')
		{
			switch (c = *from++)
			{
			case 'n':
				c = '\n';
				break;
			case 'r':
				c = '\r';
				break;
			case 't':
				c = '\t';
				break;
			case 'e':
				c = C_ANSI_ESC;
				break;
			case '"':
			case '\\':
				break;
			case 'x':
				if (!isxdigit((unsigned char)from[0]) || !isxdigit((unsigned char)from[1]))
				{
					return false;
				}

				sscanf(from, "%2x", &code);

				if (code == 0)
				{
					return false;
				}

				c = (char)code;
				from += 2;
				break;
			default:
				return false;
			}
		}

		*to++ = c;
	}

	*to = '\0';
	*after = from + 1;
	return true;
}

/**
 * @brief Read the flags of an attribute, separated by commas
 *
 * @param text  List of names. It is cut into words
 * @param flags Result
 * @return false if a name is not known
 */
static bool read_attr_flags(char *text, int *flags)
{
	char *next = NULL;

	*flags = 0;

	for (char *name = strtok_r(text, ",", &next); name; name = strtok_r(NULL, ",", &next))
	{
		int i = 0;

		while (attr_flags[i].name && strcmp(attr_flags[i].name, name))
		{
			i++;
		}

		if (attr_flags[i].name)
		{
			*flags |= attr_flags[i].value;
		}
		else if (!read_hex(name, flags))
		{
			return false;
		}
	}

	return true;
}

/**
 * @brief Read bits without a name, such as word2:0x40
 *
 * @param text  Word
 * @param words Bits to complete
 * @param count How many words of bits
 */
static bool read_word(const char *text, int *words, int count)
{
	int word = 0;

	if (strncmp(text, "word", 4) || text[4] < '1' || text[4] >= '1' + count || text[5] != ':')
	{
		return false;
	}

	word = text[4] - '1';
	return read_hex(text + 6, &words[word]);
}

/**
 * @brief Read the flags of an object
 *
 * @param r    File being read
 * @param text List of names. It is cut into words
 * @param i    Object
 * @return false after an error
 */
static bool read_flags(READER *r, char *text, dbref i)
{
	int words[3] = {0, 0, 0};
	char *next = NULL, buff[SBUF_SIZE];

	for (char *name = strtok_r(text, " ", &next); name; name = strtok_r(NULL, " ", &next))
	{
		const FLAGENT *fp = gen_flags;

		while (fp->flagname && strcasecmp(flag_name(fp, buff), name))
		{
			fp++;
		}

		if (fp->flagname)
		{
			words[(fp->flagflag & FLAG_WORD3) ? 2 : (fp->flagflag & FLAG_WORD2) ? 1 : 0] |= fp->flagvalue;
		}
		else if (!read_word(name, words, 3) && !set_module_bit_name(false, i, name))
		{
			if (r->single)
			{
				continue;
			}

			return refuse(r, "unknown flag %.40s", name);
		}
		else if (words[0] & TYPE_MASK)
		{
			/* The bits of the type */
			return refuse(r, "unknown flag %.40s", name);
		}
	}

	/* An attribute such as Startup, if it comes first, already set its flag */
	s_Flags(i, Flags(i) | words[0]);
	s_Flags2(i, Flags2(i) | words[1]);
	s_Flags3(i, Flags3(i) | words[2]);
	move_old_module_bits(i);
	return true;
}

/**
 * @brief Read the powers of an object
 *
 * @param r    File being read
 * @param text List of names. It is cut into words
 * @param i    Object
 * @return false after an error
 */
static bool read_powers(READER *r, char *text, dbref i)
{
	int words[2] = {0, 0};
	char *next = NULL;

	for (char *name = strtok_r(text, " ", &next); name; name = strtok_r(NULL, " ", &next))
	{
		const POWERENT *pp = gen_powers;

		while (pp->powername && strcasecmp(pp->powername, name))
		{
			pp++;
		}

		if (pp->powername)
		{
			words[(pp->powerpower & POWER_EXT) ? 1 : 0] |= pp->powervalue;
		}
		else if (!read_word(name, words, 2) && !set_module_bit_name(true, i, name))
		{
			if (r->single)
			{
				continue;
			}

			return refuse(r, "unknown power %.40s", name);
		}
	}

	s_Powers(i, words[0]);
	s_Powers2(i, words[1]);
	move_old_module_bits(i);
	return true;
}

/**
 * @brief Read an attribute of an object, after its &
 *
 * @param r    Reader
 * @param name Name, with its owner and its flags
 * @param i    Object
 */
static bool read_attribute(READER *r, char *name, dbref i)
{
	char *text = strchr(name, ' '), *after = NULL, *raw = NULL;
	int number = 0, owner = NOTHING, flags = 0;
	bool info = false;

	if (!text)
	{
		return refuse(r, "an attribute has no text");
	}

	*text++ = '\0';

	if (*name == '#')
	{
		if (!read_number(name + 1, 1, &number) || !valid_attribute(number))
		{
			return refuse(r, "Invalid attribute number %.40s", name);
		}
	}
	else if (!(number = attr_number(name)) && !(r->single && (number = mkattr(name)) > 0))
	{
		return refuse(r, "attribute %.40s is not defined", name);
	}

	if (!strncmp(text, "owner=", 6))
	{
		char *value = text + 6;

		if (!(after = strchr(value, ' ')))
		{
			return refuse(r, "the owner of an attribute is not valid");
		}

		*after = '\0';
		text = after + 1;

		if (!read_number(value, INT_MIN, &owner))
		{
			return refuse(r, "the owner of an attribute is not valid");
		}

		if (!strncmp(text, "flags=", 6))
		{
			value = text + 6;

			if (!(after = strchr(value, ' ')))
			{
				return refuse(r, "the flags of an attribute are not valid");
			}

			*after = '\0';
			text = after + 1;

			if (!read_attr_flags(value, &flags))
			{
				return refuse(r, "unknown flag of an attribute in %.80s", value);
			}
		}

		info = true;
	}

	if (!read_quoted(&text, &after) || *after)
	{
		return refuse(r, "the text of an attribute is not valid");
	}

	if (strlen(text) >= LBUF_SIZE)
	{
		text[utf8_cut(text, LBUF_SIZE - 1)] = '\0';
		log_write_raw(1, "\nLine %d: the text is too long, its end is lost.\n", r->number);
	}

	if (number == A_NAME || number == A_LIST || number == A_MONEY)
	{
		return refuse(r, "%.40s is not an attribute", name);
	}

	if (r->attribute)
	{
		(*r->attribute)(r->data, number, flags, text);
		return true;
	}

	raw = info ? XASPRINTF("raw", "%c%d:%d:%s", ATR_INFO_CHAR, owner, flags, text) : NULL;
	atr_add_raw(i, number, raw ? raw : text);

	if (raw)
	{
		XFREE(raw);
	}

	return true;
}

/**
 * @brief Give their first values to the fields of an object
 */
static void clear_object(dbref i)
{
	if (mushconf.lag_check_clk)
	{
		db[i].cpu_time_used.tv_sec = db[i].cpu_time_used.tv_usec = 0;
	}

	s_StackCount(i, 0);
	s_VarsCount(i, 0);
	s_StructCount(i, 0);
	s_InstanceCount(i, 0);
	s_Location(i, NOTHING);
	s_Zone(i, NOTHING);
	s_Contents(i, NOTHING);
	s_Exits(i, NOTHING);
	s_Link(i, NOTHING);
	s_Next(i, NOTHING);
	s_Owner(i, GOD);
	s_Parent(i, NOTHING);
	s_Flags(i, 0);
	s_Flags2(i, 0);
	s_Flags3(i, 0);
	s_Powers(i, 0);
	s_Powers2(i, 0);
	s_Module_flags(i, 0);
	s_Module_powers(i, 0);
	db[i].last_access = db[i].last_mod = db[i].create_time = time(NULL);
}

/**
 * @brief Read an object, until its end
 *
 * @param r Reader
 * @param i Object
 */
static bool read_object(READER *r, dbref i)
{
	bool type = false, name = false;

	db_grow(i + 1);
	clear_object(i);

	while (next_line(r))
	{
		char *value = strchr(r->line, ' '), *after = NULL;
		const char *field = r->line;
		int number = 0;
		time_t date = 0;

		if (*field == '&')
		{
			if (!type || !name)
			{
				return refuse(r, "object #%d has no type or no name", i);
			}

			if (!read_attribute(r, r->line + 1, i))
			{
				return false;
			}

			continue;
		}

		if (!*field)
		{
			continue;
		}

		if (!strcmp(field, "end"))
		{
			if (!type || !name)
			{
				return refuse(r, "object #%d has no type or no name", i);
			}

			if (Typeof(i) == TYPE_PLAYER)
			{
				c_Connected(i);
			}

			return true;
		}

		if (value)
		{
			*value++ = '\0';
		}
		else
		{
			value = r->line + strlen(r->line);
		}

		if (!strcmp(field, "type"))
		{
			while (number <= TYPE_MASK && strcmp(type_names[number], value))
			{
				number++;
			}

			if (number > TYPE_MASK)
			{
				return refuse(r, "unknown type %.40s", value);
			}

			s_Flags(i, (Flags(i) & ~TYPE_MASK) | number);
			type = true;
		}
		else if (!strcmp(field, "name"))
		{
			if (!read_quoted(&value, &after) || *after || strlen(value) >= LBUF_SIZE)
			{
				return refuse(r, "the name is not valid");
			}

			s_Name(i, value);
			name = true;
		}
		else if (!strcmp(field, "flags"))
		{
			if (!read_flags(r, value, i))
			{
				return false;
			}
		}
		else if (!strcmp(field, "powers"))
		{
			if (!read_powers(r, value, i))
			{
				return false;
			}
		}
		else if (!strcmp(field, "accessed") || !strcmp(field, "modified") || !strcmp(field, "created"))
		{
			if (!read_date(value, &date))
			{
				return refuse(r, "the date is not valid");
			}

			*(*field == 'a' ? &db[i].last_access : *field == 'm' ? &db[i].last_mod : &db[i].create_time) = date;
		}
		else
		{
			static const char *names[] = {"location", "zone", "contents", "exits", "link", "next", "owner", "parent", "money", NULL};
			int which = 0;

			while (names[which] && strcmp(names[which], field))
			{
				which++;
			}

			if (!names[which])
			{
				return refuse(r, "unknown field %.40s", field);
			}

			if (!read_number(value, INT_MIN, &number))
			{
				return refuse(r, "the number is not valid");
			}

			switch (which)
			{
			case 0:
				s_Location(i, number);
				break;
			case 1:
				s_Zone(i, number);
				break;
			case 2:
				s_Contents(i, number);
				break;
			case 3:
				s_Exits(i, number);
				break;
			case 4:
				s_Link(i, number);
				break;
			case 5:
				s_Next(i, number);
				break;
			case 6:
				s_Owner(i, number);
				break;
			case 7:
				s_Parent(i, number);
				break;
			default:
				s_Pennies(i, number);
			}
		}
	}

	return false;
}

/**
 * @brief Read the definition of an attribute, after its first word
 *
 * @param r    Reader
 * @param text Rest of the line
 */
static bool read_definition(READER *r, char *text)
{
	char *name = strchr(text, ' '), *after = NULL;
	int number = 0, flags = 0;
	VATTR *vp = NULL;

	if (!name)
	{
		return refuse(r, "the attribute is not valid");
	}

	*name++ = '\0';

	if (!read_number(text, A_USER_START, &number) || !valid_attribute(number))
	{
		return refuse(r, "Invalid attribute number %.40s", text);
	}

	if (!read_quoted(&name, &after) || (*after && *after != ' ') || !read_attr_flags(*after ? after + 1 : after, &flags) || !ok_attr_name(name) || strlen(name) >= VNAME_SIZE)
	{
		return refuse(r, "the attribute is not valid");
	}

	vp = (number <= anum_alc_top) ? (VATTR *)anum_get(number) : NULL;

	if (vp && strcasecmp(vp->name, name))
	{
		return refuse(r, "attributes %.40s and %.40s have the same number", vp->name, name);
	}

	vattr_define(name, number, flags);
	return true;
}

/**
 * @brief Read the lines before the attributes. What only informs the reader is ignored.
 */
static bool read_header(READER *r)
{
	bool charset = false;
	int number = 0;

	if (!next_line(r))
	{
		return false;
	}

	if (!read_number(r->line + strlen(FLAT4_MAGIC), 1, &number) || number != FLAT4_FORMAT)
	{
		return refuse(r, "this server does not know this version of the format");
	}

	while (next_line(r))
	{
		if (!strcmp(r->line, "+ATTRIBUTES"))
		{
			return charset || refuse(r, "the character set is missing");
		}

		if (*r->line == '+')
		{
			return refuse(r, "the attributes are missing");
		}

		if (!strncmp(r->line, "charset ", 8))
		{
			if (!flat_charset_known(r->line + 8))
			{
				return refuse(r, "this server does not know the character set %.40s", r->line + 8);
			}

			charset = true;
		}
		else if (!strncmp(r->line, "objects ", 8))
		{
			if (read_number(r->line + 8, 0, &number) && valid_number(number, 0, 0))
			{
				mushstate.min_size = number;
			}
		}
		else if (!strncmp(r->line, "next-attribute ", 15))
		{
			if (read_number(r->line + 15, 0, &number) && valid_number(number, mushstate.attr_next, mushstate.attr_next))
			{
				set_next_attribute(number);
			}
		}
		else if (!strncmp(r->line, "record-players ", 15))
		{
			if (read_number(r->line + 15, 0, &number))
			{
				mushstate.record_players = number;
			}
		}
	}

	return false;
}

/**
 * @brief Read the whole file, after its first line
 *
 * @param r File being read
 * @return false if a part of it is wrong: nothing must be kept
 */
static bool read_all(READER *r)
{
	dbref i = NOTHING, last = NOTHING;

	if (!read_header(r))
	{
		return false;
	}

	while (true)
	{
		if (!next_line(r))
		{
			return false;
		}

		if (!strcmp(r->line, "+OBJECTS"))
		{
			break;
		}

		if (!*r->line)
		{
			continue;
		}

		if (strncmp(r->line, "attribute ", 10))
		{
			return refuse(r, "this is not the definition of an attribute");
		}

		if (!read_definition(r, r->line + 10))
		{
			return false;
		}
	}

	while (next_line(r))
	{
		if (!strncmp(r->line, "+END", 4))
		{
			return check_end(r) && (last >= 0 || refuse(r, "there is no object"));
		}

		if (!*r->line)
		{
			continue;
		}

		/* In order, so that no object is there twice */
		if (strncmp(r->line, "object ", 7) || !read_number(r->line + 7, 0, &i) || i <= last || !valid_number(i, 0, mushstate.db_top))
		{
			return refuse(r, "Invalid object number");
		}

		if (mushstate.standalone && (i / 100 != last / 100))
		{
			log_write_raw(1, ".");
		}

		if (!read_object(r, i))
		{
			return false;
		}

		last = i;
	}

	return false;
}

/**
 * @brief Read a flatfile of TinyMUSH 4
 *
 * @param f File, from its beginning
 * @return Number of objects, or -1 if the file must be refused
 */
dbref flat4_read(FILE *f)
{
	READER r = {.f = f, .line = (char *)XMALLOC(FLAT4_LINE, "line")};
	bool ok = read_all(&r);

	XFREE(r.line);
	return ok ? mushstate.db_top : -1;
}

/*
 * ---------------------------------------------------------------------------
 * Copy of one object
 */

/**
 * @brief Write the copy of an object
 *
 * @param f        File
 * @param copy     What to write before the object
 * @param internal Also the attributes that nobody sees, such as the password
 * @return false if the file is not complete
 */
bool flat4_write_object(FILE *f, const OBJECT_COPY *copy, bool internal)
{
	WRITER w = {.f = f, .room = LBUF_SIZE, .single = true, .internal = internal};

	w.line = (char *)XMALLOC(w.room, "line");
	put_text(&w, FLAT4_OBJECT);
	end_line(&w);
	put_date(&w, "date", copy->date);

	if (copy->label)
	{
		put_text(&w, "label ");
		put_quoted(&w, copy->label);
		end_line(&w);
	}

	if (copy->room_date)
	{
		put_date(&w, "room-destroyed", copy->room_date);
	}

	put_object(&w, copy->object);
	fprintf(f, "+END %lld %08x\n", w.size, (unsigned int)w.crc);
	XFREE(w.line);
	return !ferror(f);
}

/**
 * @brief Read what a copy is, without the rest
 *
 * @param f    File
 * @param copy Gets it. The caller frees its name and its label
 * @return false if this is not a copy
 */
bool flat4_read_head(FILE *f, OBJECT_COPY *copy)
{
	READER r = {.f = f, .quiet = true, .single = true, .line = (char *)XMALLOC(FLAT4_LINE, "line")};
	bool ok = next_line(&r) && !strcmp(r.line, FLAT4_OBJECT);
	int source = NOTHING;

	copy->object = copy->place = copy->owner = NOTHING;
	copy->type = -1;

	while (ok && next_line(&r) && *r.line != '&' && *r.line != '+' && strcmp(r.line, "end"))
	{
		char *value = strchr(r.line, ' '), *after = NULL;

		if (!value)
		{
			continue;
		}

		*value++ = '\0';

		if (!strcmp(r.line, "name") || !strcmp(r.line, "label"))
		{
			char **text = (*r.line == 'n') ? &copy->name : &copy->label;

			ok = !*text && read_quoted(&value, &after);
			*text = ok ? XSTRDUP(value, "text") : *text;
		}
		else if (!strcmp(r.line, "type"))
		{
			for (int type = 0; type <= TYPE_MASK; type++)
			{
				copy->type = strcmp(type_names[type], value) ? copy->type : type;
			}
		}
		else if (!strcmp(r.line, "date") || !strcmp(r.line, "room-destroyed") || !strcmp(r.line, "created"))
		{
			ok = read_date(value, (*r.line == 'd') ? &copy->date : (*r.line == 'r') ? &copy->room_date : &copy->created);
		}
		else if (!strcmp(r.line, "object") || !strcmp(r.line, "owner") || !strcmp(r.line, "location") || !strcmp(r.line, "exits"))
		{
			ok = read_number(value, INT_MIN, (*r.line == 'l') ? &copy->place : (*r.line == 'e') ? &source : (r.line[1] == 'b') ? &copy->object : &copy->owner);
		}
	}

	/* An exit is in the room of its field exits, and its location is where it goes */
	copy->place = (copy->type == TYPE_EXIT) ? source : copy->place;
	XFREE(r.line);
	return ok && copy->object >= 0 && copy->type >= 0 && copy->type < GOODTYPE && copy->name;
}

/**
 * @brief Read the object of a copy
 *
 * @param f         File
 * @param target    Object to replace. NOTHING: only the attributes, for the function
 * @param attribute What to do with each attribute, or NULL to give it to the object
 * @param data      For this function
 * @return false if the file is damaged. The object is then not complete
 */
bool flat4_read_copy(FILE *f, dbref target, OBJECT_COPY_ATTRIBUTE attribute, void *data)
{
	READER r = {.f = f, .single = true, .attribute = attribute, .data = data};
	bool ok = flat4_check(f);

	r.line = (char *)XMALLOC(FLAT4_LINE, "line");

	while (ok)
	{
		ok = next_line(&r);

		if (ok && target != NOTHING && !strncmp(r.line, "object ", 7))
		{
			ok = read_object(&r, target);
			break;
		}

		if (!ok || !strcmp(r.line, "end") || !strncmp(r.line, "+END", 4))
		{
			break;
		}

		if (target == NOTHING && *r.line == '&')
		{
			ok = read_attribute(&r, r.line + 1, NOTHING);
		}
	}

	XFREE(r.line);
	return ok;
}

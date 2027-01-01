/**
 * @file db_values.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Object numbers in a text, and values in the flatfiles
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

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

/**
 * @brief Enforce completely numeric dbrefs
 *
 * @param s         String to check
 * @return dbref
 */
dbref parse_dbref_only(const char *s)
{
    int x;

    for (const char *p = s; *p; p++)
    {
        if (!isdigit(*p))
        {
            return NOTHING;
        }
    }

    char *endptr = NULL;
    long val = 0;

    errno = 0;
    val = strtol(s, &endptr, 10);

    if (errno == ERANGE || val > INT_MAX || val < INT_MIN || endptr == s || *endptr != '\0')
    {
        return NOTHING;
    }

    x = (int)val;
    return ((x >= 0) ? x : NOTHING);
}

/**
 * @brief Parse an object id
 *
 * @param s String
 * @param p Pointer to ':' in string
 * @return dbref
 */
dbref parse_objid(const char *s, const char *p)
{
    dbref it = NOTHING;
    time_t tt = 0L;
    const char *r = NULL;
    char *tbuf = XMALLOC(LBUF_SIZE, "tbuf");
    ;

    /**
     * We're passed two parameters: the start of the string, and the
     * pointer to where the ':' in the string is. If the latter is NULL,
     * go find it.
     *
     */
    if (p == NULL)
    {
        if ((p = strchr(s, ':')) == NULL)
        {
            XFREE(tbuf);
            return parse_dbref_only(s);
        }
    }

    /**
     * ObjID takes the format &lt;dbref&gt;:&lt;timestamp as long int&gt;
     * If we match the dbref but its creation time doesn't match the
     * timestamp, we don't have a match.
     */
    XSTRNCPY(tbuf, s, p - s);
    it = parse_dbref_only(tbuf);

    if (Good_obj(it))
    {
        p++;

        for (r = p; *r; r++)
        {
            if (!isdigit(*r))
            {
                XFREE(tbuf);
                return NOTHING;
            }
        }

        char *endptr = NULL;
        errno = 0;
        tt = (time_t)strtol(p, &endptr, 10);

        if (errno == ERANGE || endptr == p || *endptr != '\0')
        {
            XFREE(tbuf);
            return NOTHING;
        }
        XFREE(tbuf);
        return ((CreateTime(it) == tt) ? it : NOTHING);
    }

    XFREE(tbuf);
    return NOTHING;
}

/**
 * @brief Parse string for dbref
 *
 * @param s String
 * @return dbref
 */
dbref parse_dbref(const char *s)
{
    long val = 0;

    /**
     * Either pure dbrefs or objids are okay
     *
     */
    for (const char *p = s; *p; p++)
    {
        if (!isdigit(*p))
        {
            if (*p == ':')
            {
                return parse_objid(s, p);
            }
            else
            {
                return NOTHING;
            }
        }
    }

    errno = 0;
    val = strtol(s, (char **)NULL, 10);

    if (errno == ERANGE || val > INT_MAX)
    {
        return NOTHING;
    }

    return (dbref)val;
}

/**
 * @brief Write string to file, escaping char as needed
 *
 * @param f File
 * @param s String
 */
void putstring(FILE *f, const char *s)
{
    putc('"', f);

    while (s && *s)
    {
        switch (*s)
        {
        case '\n':
            fprintf(f, "\\n");
            break;

        case '\r':
            fprintf(f, "\\r");
            break;

        case '\t':
            fprintf(f, "\\t");
            break;

        case C_ANSI_ESC:
            fprintf(f, "\\e");
            break;
        case '\\':
        case '"':
            fprintf(f, "\\%c", *s);
            break;
        default:
            putc(*s, f);
            break;
        }

        s++;
    }

    fprintf(f, "\"\n");
}

/**
 * @brief Write a number on a line of a flatfile
 *
 * @param f File
 * @param d Number
 */
void putref(FILE *f, int d)
{
    fprintf(f, "%d\n", d);
}

/**
 * @brief Write a long number on a line of a flatfile
 *
 * @param f File
 * @param l Number
 */
void putlong(FILE *f, long l)
{
    fprintf(f, "%ld\n", l);
}

/**
 * @brief Read a string from file, unescaping char as needed
 *
 * @param f File
 * @param new_strings
 * @return char*
 */
char *getstring(FILE *f, bool new_strings)
{
    /* Room for the owner and flags that atr_encode() puts before a text */
    char *buf = XMALLOC(LBUF_SIZE + ATR_INFO_SIZE, "buf");
    char *p = buf, *ret = NULL;
    int lastc = 0, c = fgetc(f);

    if (!new_strings || (c != '"'))
    {
        ungetc(c, f);
        c = '\0';

        while (true)
        {
            lastc = c;
            c = fgetc(f);

            /**
             * If EOF or null, return
             *
             */
            if (!c || (c == EOF))
            {
                *p = '\0';
                ret = XSTRDUP(buf, "getstring");
                XFREE(buf);
                return ret;
            }

            /**
             * If a newline, return if prior char is not a cr. Otherwise keep on truckin'
             *
             */
            if ((c == '\n') && (lastc != '\r'))
            {
                *p = '\0';
                ret = XSTRDUP(buf, "getstring");
                XFREE(buf);
                return ret;
            }

            XSAFELBCHR(c, buf, &p);
        }
    }
    else
    {
        while (true)
        {
            c = fgetc(f);

            if (c == '"')
            {
                if ((c = fgetc(f)) != '\n')
                {
                    ungetc(c, f);
                }

                *p = '\0';
                ret = XSTRDUP(buf, "getstring");
                XFREE(buf);
                return ret;
            }
            else if (c == '\\')
            {
                c = fgetc(f);

                switch (c)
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
                }
            }

            if ((c == '\0') || (c == EOF))
            {
                *p = '\0';
                ret = XSTRDUP(buf, "getstring");
                XFREE(buf);
                return ret;
            }

            XSAFELBCHR(c, buf, &p);
        }
    }
}

/**
 * @brief Get dbref from file
 *
 * @param f         File
 * @return dbref
 */
dbref getref(FILE *f)
{
    dbref d = NOTHING;
    char *buf = XMALLOC(SBUF_SIZE, "buf");

    if (fgets(buf, SBUF_SIZE, f) != NULL)
    {
        char *endptr = NULL;
        long val = 0;

        errno = 0;
        val = strtol(buf, &endptr, 10);

        if (errno == ERANGE || val > INT_MAX || val < INT_MIN || endptr == buf || (*endptr != '\0' && *endptr != '\n'))
        {
            XFREE(buf);
            return NOTHING;
        }

        d = (dbref)val;
    }

    XFREE(buf);
    return (d);
}

/**
 * @brief Get long int from file
 *
 * @param f     File
 * @return long
 */
long getlong(FILE *f)
{
    long d = 0;
    char *buf = XMALLOC(SBUF_SIZE, "buf");

    if (fgets(buf, SBUF_SIZE, f) != NULL)
    {
        char *endptr = NULL;
        long val = 0;

        errno = 0;
        val = strtol(buf, &endptr, 10);

        if (errno == ERANGE || endptr == buf || (*endptr != '\0' && *endptr != '\n'))
        {
            XFREE(buf);
            return 0;
        }

        d = val;
    }

    XFREE(buf);
    return (d);
}

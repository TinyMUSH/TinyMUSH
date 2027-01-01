/**
 * @file object_names.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Rules for the names of objects, players, exits and attributes, and for passwords
 * @ingroup object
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
#include <string.h>

/**
 * @brief Can this be the name of an object?
 *
 * @return 1 or 0
 */
int ok_name(const char *name)
{
	const char *cp;
	char *purename = ansi_strip_ansi(name);
	int i;

	/*
	 * Disallow pure ANSI names
	 */

	if (strlen(purename) == 0)
	{
		XFREE(purename);
		return (0);
	}

	/*
	 * Disallow leading spaces
	 */

	if (isspace(*purename))
	{
		XFREE(purename);
		return (0);
	}

	/*
	 * Only printable characters outside of escape codes
	 */

	for (cp = purename; *cp; ++cp)
	{
		if (!isprint((unsigned char)*cp) && !(*cp & 0x80))
		{
			XFREE(purename);
			return (0);
		}
	}

	if (!utf8_is_ascii(purename) && (mushconf.charset != CHARSET_UTF8 || !utf8_is_clean(purename) || !utf8_is_visible(purename)))
	{
		XFREE(purename);
		return (0);
	}

	/*
	 * Disallow trailing spaces
	 */
	if (cp > purename)
	{
		cp--;

		if (isspace(*cp))
		{
			XFREE(purename);
			return (0);
		}
	}

	/*
	 * Exclude names that start with or contain certain magic cookies
	 */
	i = (*purename != LOOKUP_TOKEN && *purename != NUMBER_TOKEN && *purename != NOT_TOKEN && !strchr(name, ARG_DELIMITER) && !strchr(name, AND_TOKEN) && !strchr(name, OR_TOKEN) && string_compare(purename, "me") && string_compare(purename, "home") && string_compare(purename, "here"));
	XFREE(purename);
	return (i);
}

/**
 * @brief Can this be the name of a player? The forbidden names are not checked here
 *
 * @return 1 or 0
 */
int ok_player_name(const char *name)
{
	const char *cp, *good_chars;

	/*
	 * Good name for a thing, not too long, and we either don't have a
	 * * minimum player name length, or we're sufficiently long.
	 */

	size_t length = utf8_count(name);

	if (!ok_name(name) || (length > (size_t)mushconf.player_name_length) || ((mushconf.player_name_min > 0) && (length < (size_t)mushconf.player_name_min)))
	{
		return 0;
	}

	/* Some commands only have this room for a name */
	if (!utf8_is_ascii(name) && (strlen(name) >= SBUF_SIZE || !utf8_one_alphabet(name)))
	{
		return 0;
	}

	if (mushconf.name_spaces || mushstate.standalone)
	{
		good_chars = " `$_-.,'";
	}
	else
	{
		good_chars = "`$_-.,'";
	}

	/*
	 * Make sure name only contains legal characters
	 */

	for (cp = name; cp && *cp; cp++)
	{
		if (isalnum((unsigned char)*cp) || (*cp & 0x80))
		{
			continue;
		}

		if (!strchr(good_chars, *cp))
		{
			return 0;
		}
	}

	return 1;
}

/**
 * @brief Can this be the name of an attribute?
 *
 * @return 1 or 0
 */
int ok_attr_name(const char *attrname)
{
	const char *scan;

	if (!isalpha(*attrname) && (*attrname != '_'))
	{
		return 0;
	}

	for (scan = attrname; *scan; scan++)
	{
		if (isalnum(*scan))
		{
			continue;
		}

		if (!strchr("'?!`/-_.@#$^&~=+<>()%", *scan))
		{
			return 0;
		}
	}

	return 1;
}

/**
 * @brief Is this password good enough? If not, tell why
 *
 * @param password Password
 * @param player   Who gets the message
 * @return 1 or 0
 */
int ok_password(const char *password, dbref player)
{
	const char *scan;
	int num_upper = 0;
	int num_special = 0;
	int num_lower = 0;

	if (*password == '\0')
	{
		if (!mushstate.standalone)
			notify_quiet(player, "Null passwords are not allowed.");

		return 0;
	}

	if (!utf8_is_ascii(password) && (mushconf.charset != CHARSET_UTF8 || !utf8_is_clean(password) || !utf8_is_visible(password)))
	{
		if (!mushstate.standalone)
			notify_quiet(player, "Illegal character in password.");

		return 0;
	}

	for (scan = password; *scan; scan += utf8_code_size(scan))
	{
		if (!(*scan & 0x80) && !(isprint(*scan) && !isspace(*scan)))
		{
			if (!mushstate.standalone)
				notify_quiet(player, "Illegal character in password.");

			return 0;
		}

		if (utf8_is_upper(scan))
		{
			num_upper++;
		}
		else if (utf8_is_lower(scan))
		{
			num_lower++;
		}
		else if ((*scan != '\'') && (*scan != '-'))
		{
			num_special++;
		}
	}

	/*
	 * Needed.  Change it if you like, but be sure yours is the same.
	 */
	if ((strlen(password) == 13) && (password[0] == 'X') && (password[1] == 'X'))
	{
		if (!mushstate.standalone)
			notify_quiet(player, "Please choose another password.");

		return 0;
	}

	if (!mushstate.standalone && mushconf.safer_passwords)
	{
		if (num_upper < 1)
		{
			notify_quiet(player, "The password must contain at least one capital letter.");
			return 0;
		}

		if (num_lower < 1)
		{
			notify_quiet(player, "The password must contain at least one lowercase letter.");
			return 0;
		}

		if (num_special < 1)
		{
			notify_quiet(player, "The password must contain at least one number or a symbol other than the apostrophe or dash.");
			return 0;
		}
	}

	return 1;
}

/** @brief Make sure an exit name contains no blank components */
int ok_exit_name(const char *name)
{
	char *p, *lastp, *s;
	char *buff = ansi_strip_ansi(name); /* munchable buffer. The code of a color can have a semicolon too */

	/*
	 * walk down the string, checking lengths. skip leading spaces.
	 */

	for (p = buff, lastp = buff; (p = strchr(lastp, ';')) != NULL; lastp = p)
	{
		*p++ = '\0';
		s = lastp;

		while (isspace(*s))
		{
			s++;
		}

		if (strlen(s) < 1)
		{
			XFREE(buff);
			return 0;
		}
	}

	/*
	 * check last component
	 */

	while (isspace(*lastp))
	{
		lastp++;
	}

	if (strlen(lastp) < 1)
	{
		XFREE(buff);
		return 0;
	}

	XFREE(buff);
	return 1;
}

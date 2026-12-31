/**
 * @file functions_misc_time.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Time and date functions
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

#include <stdbool.h>
#include <ctype.h>
#include <string.h>
#include <limits.h>
#include <math.h>
#include <sys/time.h>

static MONTHDAYS mdtab[] = {
	{(char *)"Jan", 31},
	{(char *)"Feb", 29},
	{(char *)"Mar", 31},
	{(char *)"Apr", 30},
	{(char *)"May", 31},
	{(char *)"Jun", 30},
	{(char *)"Jul", 31},
	{(char *)"Aug", 31},
	{(char *)"Sep", 30},
	{(char *)"Oct", 31},
	{(char *)"Nov", 30},
	{(char *)"Dec", 31}};


/**
 * @brief Write a time as a clock, `1:02:03`
 *
 * @param buff     Buffer of the result
 * @param bufc     Where to write next in it
 * @param width    Width of each number
 * @param cdays    Days
 * @param chours   Hours
 * @param cmins    Minutes
 * @param csecs    Seconds
 * @param zero_pad Fill with zeros, not with spaces
 * @param hidezero Leave out the first numbers that are zero
 */
static void emit_clock_time(char *buff, char **bufc, int width, int cdays, int chours, int cmins, int csecs, bool zero_pad, bool hidezero)
{
	if (!hidezero || (cdays != 0))
	{
		XSAFESPRINTF(buff, bufc, zero_pad ? "%0*d:%0*d:%0*d:%0*d" : "%*d:%*d:%*d:%*d", width, cdays, width, chours, width, cmins, width, csecs);
		return;
	}

	if (chours != 0)
	{
		XSAFESPRINTF(buff, bufc, zero_pad ? "%0*d:%0*d:%0*d" : "%*d:%*d:%*d", width, chours, width, cmins, width, csecs);
		return;
	}

	if (cmins != 0)
	{
		XSAFESPRINTF(buff, bufc, zero_pad ? "%0*d:%0*d" : "%*d:%*d", width, cmins, width, csecs);
		return;
	}

	XSAFESPRINTF(buff, bufc, zero_pad ? "%0*d" : "%*d", width, csecs);
}

/**
 * @brief Read what comes between `$` and the letter in a format of etimefmt()
 *
 * @param p          Format. It goes to the letter
 * @param width      Gets the width
 * @param hidezero   Leave out a number that is zero
 * @param hideearly  Leave out the first numbers that are zero
 * @param showsuffix Show the unit
 * @param clockfmt   As a clock
 * @param usecap     Use the total, not the rest of the larger unit
 * @return The letter
 */
static char parse_etimefmt_flags(char **p, int *width, int *hidezero, int *hideearly, int *showsuffix, int *clockfmt, int *usecap)
{
	char *s = *p;

	*hidezero = *hideearly = *showsuffix = *clockfmt = *usecap = 0;

	*width = 0;

	for (; *s && isdigit((unsigned char)*s); s++)
	{
		*width = (*width * 10) + (*s - '0');

		if (*width > LBUF_SIZE)
		{
			*width = LBUF_SIZE;
		}
	}

	for (; (*s == 'z') || (*s == 'Z') || (*s == 'x') || (*s == 'X') || (*s == 'c') || (*s == 'C'); s++)
	{
		if (*s == 'z')
		{
			*hidezero = 1;
		}
		else if (*s == 'Z')
		{
			*hideearly = 1;
		}
		else if ((*s == 'x') || (*s == 'X'))
		{
			*showsuffix = 1;
		}
		else if (*s == 'c')
		{
			*clockfmt = 1;
		}
		else if (*s == 'C')
		{
			*usecap = 1;
		}
	}

	*p = s;
	return *s;
}

/**
 * @brief Write a date, as in "Wed Jun 24 10:22:54 1992".
 *
 * @param date Seconds since 1970
 * @param text Buffer for the date. The text is empty if the date is too far away.
 * @param size Size of the buffer
 * @return true if the date was written
 */
bool format_date(time_t date, char *text, size_t size)
{
	struct tm tm;

	if (!localtime_r(&date, &tm) || !strftime(text, size, "%a %b %e %H:%M:%S %Y", &tm))
	{
		*text = '\0';
		return false;
	}

	return true;
}

/**
 * @brief Returns nicely-formatted time.
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player DBref of player
 * @param caller Not used
 * @param cause Not used
 * @param fargs Time zone
 * @param nfargs Number of function's arguments
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_time(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	char text[SBUF_SIZE];

	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 0, 1, buff, bufc))
	{
		return;
	}

	if (!zone_use(player, nfargs ? fargs[0] : NULL))
	{
		XSAFELBSTR("#-1 INVALID TIME ZONE", buff, bufc);
		return;
	}

	format_date(mushstate.now, text, sizeof(text));
	zone_restore();
	XSAFELBSTR(text, buff, bufc);
}

/**
 * @brief Seconds since 0:00 1/1/70
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player Not used
 * @param caller Not used
 * @param cause Not used
 * @param fargs Not used
 * @param nfargs Not used
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_secs(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	XSAFELTOS(buff, bufc, mushstate.now, LBUF_SIZE);
}

/**
 * @brief Converts seconds to time string, based off 0:00 1/1/70
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player DBref of player
 * @param caller Not used
 * @param cause Not used
 * @param fargs Function's arguments
 * @param nfargs Number of function's arguments
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_convsecs(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	char temp[SBUF_SIZE];

	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 0, 2, buff, bufc))
	{
		return;
	}

	time_t tt = strtol(nfargs ? fargs[0] : "", (char **)NULL, 10);

	if (!zone_use(player, (nfargs > 1) ? fargs[1] : NULL))
	{
		XSAFELBSTR("#-1 INVALID TIME ZONE", buff, bufc);
		return;
	}

	const char *text = format_date(tt, temp, sizeof(temp)) ? temp : "#-1 INVALID TIME";
	zone_restore();
	XSAFELBSTR(text, buff, bufc);
}

/**
 * @brief Converts time string to a struct tm.
 *
 * @note Time string format is always 24 characters long,
 *       in format Ddd Mmm DD HH:MM:SS YYYY
 *
 * @param str Time string
 * @param ttm Pointer to a tm struct
 * @return true Converted
 * @return false Something went wrong
 */

bool do_convtime(char *str, struct tm *ttm)
{
	char *buf = NULL, *p = NULL, *q = NULL;
	int i = 0;

	if (!str || !ttm)
	{
		return false;
	}

	while (*str == ' ')
	{
		str++;
	}

	buf = p = XMALLOC(SBUF_SIZE, "p");
	XSAFESBSTR(str, buf, &p);
	*p = '\0';

	/**
	 * day-of-week or month
	 *
	 */
	p = strchr(buf, ' ');
	if (p)
	{
		*p++ = '\0';
		while (*p == ' ')
			p++;
	}

	if (!p || strlen(buf) != 3)
	{
		XFREE(buf);
		return false;
	}

	for (i = 0; (i < 12) && string_compare(mdtab[i].month, p); i++)
		;

	if (i == 12)
	{
		/**
		 * month
		 *
		 */
		q = strchr(p, ' ');
		if (q)
		{
			*q++ = '\0';
			while (*q == ' ')
				q++;
		}

		if (!q || strlen(p) != 3)
		{
			XFREE(buf);
			return false;
		}

		for (i = 0; (i < 12) && string_compare(mdtab[i].month, p); i++)
			;

		if (i == 12)
		{
			XFREE(buf);
			return false;
		}

		p = q;
	}

	ttm->tm_mon = i;

	/**
	 * day of month
	 *
	 */
	q = strchr(p, ' ');
	if (q)
	{
		*q++ = '\0';
		while (*q == ' ')
			q++;
	}

	if (!q || (ttm->tm_mday = (int)strtol(p, (char **)NULL, 10)) < 1 || ttm->tm_mday > mdtab[i].day)
	{
		XFREE(buf);
		return false;
	}

	/**
	 * hours
	 *
	 */
	p = strchr(q, ':');

	if (!p)
	{
		XFREE(buf);
		return false;
	}

	*p++ = '\0';

	if ((ttm->tm_hour = (int)strtol(q, (char **)NULL, 10)) > 23 || ttm->tm_hour < 0)
	{
		XFREE(buf);
		return false;
	}

	if (ttm->tm_hour == 0)
	{
		while (isspace(*q))
		{
			q++;
		}

		if (*q != '0')
		{
			XFREE(buf);
			return false;
		}
	}

	/**
	 * minutes
	 *
	 */
	q = strchr(p, ':');

	if (!q)
	{
		XFREE(buf);
		return false;
	}

	*q++ = '\0';

	if ((ttm->tm_min = (int)strtol(p, (char **)NULL, 10)) > 59 || ttm->tm_min < 0)
	{
		XFREE(buf);
		return false;
	}

	if (ttm->tm_min == 0)
	{
		while (isspace(*p))
		{
			p++;
		}

		if (*p != '0')
		{
			XFREE(buf);
			return false;
		}
	}

	/**
	 * seconds
	 *
	 */
	p = strchr(q, ' ');
	if (p)
	{
		*p++ = '\0';
		while (*p == ' ')
			p++;
	}

	if (!p || (ttm->tm_sec = (int)strtol(q, (char **)NULL, 10)) > 59 || ttm->tm_sec < 0)
	{
		XFREE(buf);
		return false;
	}

	if (ttm->tm_sec == 0)
	{
		while (isspace(*q))
		{
			q++;
		}

		if (*q != '0')
		{
			XFREE(buf);
			return false;
		}
	}

	/**
	 * year
	 *
	 */
	q = strchr(p, ' ');
	if (q)
	{
		*q++ = '\0';
		while (*q == ' ')
			q++;
	}

	if ((ttm->tm_year = (int)strtol(p, (char **)NULL, 10)) == 0)
	{
		while (isspace(*p))
		{
			p++;
		}

		if (*p != '0')
		{
			XFREE(buf);
			return false;
		}
	}

	XFREE(buf);

	if (ttm->tm_year > 100)
	{
		ttm->tm_year -= 1900;
	}

	if (ttm->tm_year < 0)
	{
		return false;
	}

	/**
	 * We don't whether or not it's daylight savings time.
	 *
	 */
	ttm->tm_isdst = -1;
	return (ttm->tm_mday != 29 || i != 1 || ((ttm->tm_year) % 400 == 100 || ((ttm->tm_year) % 100 != 0 && (ttm->tm_year) % 4 == 0))) ? true : false;
}

/**
 * @brief converts time string to seconds, based off 0:00 1/1/70
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player DBref of player
 * @param caller Not used
 * @param cause Not used
 * @param fargs Function's arguments
 * @param nfargs Number of function's arguments
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_convtime(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	struct tm ttm;

	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 0, 2, buff, bufc))
	{
		return;
	}

	if (!zone_use(player, (nfargs > 1) ? fargs[1] : NULL))
	{
		XSAFELBSTR("#-1 INVALID TIME ZONE", buff, bufc);
		return;
	}

	localtime_r(&mushstate.now, &ttm);

	if (nfargs && do_convtime(fargs[0], &ttm))
	{
		XSAFELTOS(buff, bufc, mktime(&ttm), LBUF_SIZE);
	}
	else
	{
		XSAFESTRNCAT(buff, bufc, "-1", 2, LBUF_SIZE);
	}

	zone_restore();
}

/**
 * @brief Interface to strftime().
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player DBref of player
 * @param caller Not used
 * @param cause Not used
 * @param fargs Function's arguments
 * @param nfargs Number of function's arguments
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_timefmt(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	time_t tt = 0L;
	char *str = XMALLOC(LBUF_SIZE, "str");
	char *tbuf = XMALLOC(LBUF_SIZE, "tbuf");
	char *tp = NULL, *p = NULL;

	/**
	 * Check number of arguments.
	 *
	 */
	if ((nfargs < 1) || !fargs[0] || !*fargs[0])
	{
		XFREE(str);
		XFREE(tbuf);
		return;
	}

	if (nfargs == 1)
	{
		tt = mushstate.now;
	}
	else if (nfargs <= 3)
	{
		tt = *fargs[1] ? (time_t)strtol(fargs[1], (char **)NULL, 10) : ((nfargs == 3) ? mushstate.now : 0);

		if (tt < 0)
		{
			XSAFELBSTR("#-1 INVALID TIME", buff, bufc);
			XFREE(str);
			XFREE(tbuf);
			return;
		}
	}
	else
	{
		XSAFESPRINTF(buff, bufc, "#-1 FUNCTION (TIMEFMT) EXPECTS 1 TO 3 ARGUMENTS BUT GOT %d", nfargs);
		XFREE(str);
		XFREE(tbuf);
		return;
	}
	/**
	 * Construct the format string. We need to convert instances of '$'
	 * into percent signs for strftime(), unless we get a '$$', which we
	 * treat as a literal '$'. Step on '$n' as invalid (output literal
	 * '%n'), because some strftime()s use it to insert a newline.
	 *
	 */
	for (tp = tbuf, p = fargs[0]; *p && (tp - tbuf < LBUF_SIZE - 4); tp++, p++)
	{
		if (*p == '%')
		{
			*tp++ = '%';
			*tp = '%';
		}
		else if (*p == '$')
		{
			if (*(p + 1) == '$')
			{
				*tp = '$';
				p++;
			}
			else if (*(p + 1) == 'n')
			{
				*tp++ = '%';
				*tp++ = '%';
				*tp = 'n';
				p++;
			}
			else
			{
				*tp = '%';
			}
		}
		else
		{
			*tp = *p;
		}
	}

	*tp = '\0';

	/**
	 * Get the time and format it. We do this using the timezone of the
	 * server, unless there is another one.
	 *
	 */
	struct tm time_tm;

	if (!zone_use(player, (nfargs == 3) ? fargs[2] : NULL))
	{
		XSAFELBSTR("#-1 INVALID TIME ZONE", buff, bufc);
	}
	else if (localtime_r(&tt, &time_tm))
	{
		/* The content of the buffer is undefined when the text is too long */
		if (!strftime(str, LBUF_SIZE - 1, tbuf, &time_tm))
		{
			*str = '\0';
		}

		XSAFELBSTR(str, buff, bufc);
	}
	else
	{
		XSAFELBSTR("#-1 INVALID TIME", buff, bufc);
	}

	zone_restore();
	XFREE(str);
	XFREE(tbuf);
}

/**
 * @brief Format a number of seconds into a human-readable time.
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
void fun_etimefmt(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	char *p = NULL, *mark = NULL, padc = 0, timec = 0;
	int raw_secs = 0, secs = 0, mins = 0, hours = 0, days = 0, csecs = 0, cmins = 0, chours = 0, cdays = 0;
	int max = 0, n = 0, x = 0, width = 0, hidezero = 0, hideearly = 0, showsuffix = 0, clockfmt = 0, usecap = 0;

	/**
	 * Figure out time values
	 *
	 */
	raw_secs = secs = (int)strtol(fargs[1], (char **)NULL, 10);

	if (secs < 0)
	{
		/**
		 * Try to be semi-useful. Keep value of secs; zero out the
		 * rest
		 *
		 */
		mins = hours = days = 0;
	}
	else
	{
		days = secs / 86400;
		secs %= 86400;
		hours = secs / 3600;
		secs %= 3600;
		mins = secs / 60;
		secs %= 60;
	}

	/**
	 * Parse and print format string
	 *
	 */
	p = fargs[0];

	while (*p)
	{
		if (*p == '$')
		{
			/**
			 * save place in case we need to go back
			 *
			 */
			mark = p;

			p++;

			if (!*p)
			{
				XSAFELBCHR('$', buff, bufc);
				break;
			}
			else if (*p == '$')
			{
				XSAFELBCHR('$', buff, bufc);
				p++;
			}
			else
			{
				char spec = parse_etimefmt_flags(&p, &width, &hidezero, &hideearly, &showsuffix, &clockfmt, &usecap);

				if (spec && clockfmt && (raw_secs < 0))
				{
					cdays = chours = cmins = 0;
					csecs = raw_secs;
					emit_clock_time(buff, bufc, width, cdays, chours, cmins, csecs, isupper(spec), hidezero);
					p++;
					continue;
				}

				switch (spec)
				{
				case 's':
				case 'S':
					if (usecap)
					{
						n = raw_secs;
					}
					else
					{
						n = secs;
					}

					timec = 's';
					break;

				case 'm':
				case 'M':
					if (usecap)
						n = mins + (hours * 60) + (days * 24 * 60);
					else
					{
						n = mins;
					}

					timec = 'm';
					break;

				case 'h':
				case 'H':
					if (usecap)
					{
						n = hours + (days * 24);
					}
					else
					{
						n = hours;
					}

					timec = 'h';
					break;

				case 'd':
				case 'D':
					n = days;
					timec = 'd';
					break;

				case 'a':
				case 'A':
					/**
					 * Show the first non-zero thing
					 *
					 */
					if (days > 0)
					{
						n = days;
						timec = 'd';
					}
					else if (hours > 0)
					{
						n = hours;
						timec = 'h';
					}
					else if (mins > 0)
					{
						n = mins;
						timec = 'm';
					}
					else
					{
						n = secs;
						timec = 's';
					}

					break;

				default:
					timec = ' ';
				}

				if (timec == ' ')
				{
					while (*p && (*p != '$'))
					{
						p++;
					}

					XSAFESTRNCAT(buff, bufc, mark, p - mark, LBUF_SIZE);
				}
				else if (!clockfmt)
				{
					/**
					 * If it's 0 and we're hidezero, just
					 * hide it. If it's 0 and we're
					 * hideearly, we only hide it if we
					 * haven't got some bigger increment
					 * that's non-zero.
					 *
					 */
					if ((n == 0) && (hidezero || (hideearly && !(((timec == 's') && (raw_secs > 0)) || ((timec == 'm') && (raw_secs >= 60)) || ((timec == 'h') && (raw_secs >= 3600))))))
					{
						if (width > 0)
						{
							padc = isupper(spec) ? '0' : ' ';

							if (showsuffix)
							{
								x = width + 1;

								if (x > 0)
								{
									max = LBUF_SIZE - 1 - (*bufc - buff);
									x = (x > max) ? max : x;
									XMEMSET(*bufc, padc, x);
									*bufc += x;
									**bufc = '\0';
								}
							}
							else
							{
								if (width > 0)
								{
									max = LBUF_SIZE - 1 - (*bufc - buff);
									width = (width > max) ? max : width;
									XMEMSET(*bufc, padc, width);
									*bufc += width;
									**bufc = '\0';
								}
							}
						}
					}
					else if (width > 0)
					{
						if (isupper(spec))
						{
							XSAFESPRINTF(buff, bufc, "%0*d", width, n);
						}
						else
						{
							XSAFESPRINTF(buff, bufc, "%*d", width, n);
						}

						if (showsuffix)
						{
							XSAFELBCHR(timec, buff, bufc);
						}
					}
					else
					{
						XSAFELTOS(buff, bufc, n, LBUF_SIZE);

						if (showsuffix)
						{
							XSAFELBCHR(timec, buff, bufc);
						}
					}

					p++;
				}
				else
				{
					/*
					 * In clock format, we show
					 * <d>:<h>:<m>:<s>. The field
					 * specifier tells us where our
					 * division stops.
					 *
					 */
					if (timec == 'd')
					{
						cdays = days;
						chours = hours;
						cmins = mins;
						csecs = secs;
					}
					else if (timec == 'h')
					{
						cdays = 0;
						chours = hours + (days * 24);
						cmins = mins;
						csecs = secs;
					}
					else if (timec == 'm')
					{
						cdays = 0;
						chours = 0;
						cmins = mins + (hours * 60) + (days * 1440);
						csecs = secs;
					}
					else if (timec == 's')
					{
						cdays = 0;
						chours = 0;
						cmins = 0;
						csecs = raw_secs;
					}

					emit_clock_time(buff, bufc, width, cdays, chours, cmins, csecs, isupper(spec), hidezero);
					p++;
				}
			}
		}
		else
		{
			mark = p;

			while (*p && (*p != '$'))
			{
				p++;
			}

			XSAFESTRNCAT(buff, bufc, mark, p - mark, LBUF_SIZE);
		}
	}
}

/**
 * @brief What time did this system last reboot?
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player Not used
 * @param caller Not used
 * @param cause Not used
 * @param fargs Not used
 * @param nfargs Not used
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_starttime(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	char temp[26];
	struct tm tm_buf;
	localtime_r(&mushstate.start_time, &tm_buf);
	strftime(temp, sizeof(temp), "%a %b %e %H:%M:%S %Y", &tm_buf);
	XSAFELBSTR(temp, buff, bufc);
}

/**
 * @brief How many times have we restarted?
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player Not used
 * @param caller Not used
 * @param cause Not used
 * @param fargs Not used
 * @param nfargs Not used
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_restarts(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	XSAFELTOS(buff, bufc, mushstate.reboot_nums, LBUF_SIZE);
}

/**
 * @brief When did we last restart?
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player Not used
 * @param caller Not used
 * @param cause Not used
 * @param fargs Not used
 * @param nfargs Not used
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_restarttime(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	char temp[26];
	struct tm tm_buf;
	localtime_r(&mushstate.restart_time, &tm_buf);
	strftime(temp, sizeof(temp), "%a %b %e %H:%M:%S %Y", &tm_buf);
	XSAFELBSTR(temp, buff, bufc);
}

/** @brief ctime([&lt;object&gt;]) and mtime([&lt;object&gt;]): when an object was made or changed, as time() writes it */
void handle_object_time(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	char text[SBUF_SIZE];

	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 0, 1, buff, bufc))
	{
		return;
	}

	const dbref thing = nfargs ? match_thing(player, fargs[0]) : player;

	if (!Good_obj(thing))
	{
		XSAFENOMATCH(buff, bufc);
	}
	else if (!Examinable(player, thing))
	{
		XSAFENOPERM(buff, bufc);
	}
	else
	{
		XSAFELBSTR(format_date(Is_Func(TIMESTAMP_MOD) ? ModTime(thing) : CreateTime(thing), text, sizeof(text)) ? text : "#-1 INVALID TIME", buff, bufc);
	}
}

/** @brief exptime(&lt;seconds&gt;) and writetime(&lt;seconds&gt;): a duration, with the first letter of the units or their names */
void handle_duration(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	static const struct
	{
		long seconds;
		char letter;
		const char *name;
	} units[] = {{31556926, 'y', "year"}, {2629743, 'M', "month"}, {604800, 'w', "week"}, {86400, 'd', "day"}, {3600, 'h', "hour"}, {60, 'm', "minute"}, {1, 's', "second"}};
	const size_t count = sizeof(units) / sizeof(units[0]);
	const long wanted = strtol(fargs[0], NULL, 10);
	long rest = (wanted < 0) ? 0 : wanted;
	bool first = true;

	for (size_t i = 0; i < count; i++)
	{
		const long number = rest / units[i].seconds;

		rest %= units[i].seconds;

		if (!number && i < count - 1)
		{
			continue;
		}

		/* A null number of seconds is only there when it is alone */
		if (!number && !first)
		{
			break;
		}

		if (!first)
		{
			XSAFELBCHR(' ', buff, bufc);
		}

		if (Is_Func(DURATION_NAMES))
		{
			XSAFESPRINTF(buff, bufc, "%ld %s%s", number, units[i].name, (number == 1) ? "" : "s");
		}
		else
		{
			XSAFESPRINTF(buff, bufc, "%ld%c", number, units[i].letter);
		}

		first = false;

		if (Is_Func(DURATION_SINGLE))
		{
			break;
		}
	}
}

/** @brief timestring(\<seconds>[, \<pad>]): a duration in days, hours, minutes and seconds, in columns */
void fun_timestring(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 1, 2, buff, bufc))
	{
		return;
	}

	const long long wanted = is_integer(fargs[0]) ? strtoll(fargs[0], NULL, 10) : -1;
	const long pad = (nfargs > 1) ? strtol(fargs[1], NULL, 10) : 0;

	(void)player;
	(void)caller;
	(void)cause;
	(void)cargs;
	(void)ncargs;

	if (wanted < 0)
	{
		XSAFELBSTR("#-1 ARGUMENT MUST BE POSITIVE INTEGER", buff, bufc);
		return;
	}

	const long long days = wanted / 86400;
	const int hours = (int)(wanted / 3600 % 24), minutes = (int)(wanted / 60 % 60), seconds = (int)(wanted % 60);

	if (pad == 2)
	{
		XSAFESPRINTF(buff, bufc, "%02lldd %02dh %02dm %02ds", days, hours, minutes, seconds);
	}
	else if (pad || days)
	{
		XSAFESPRINTF(buff, bufc, "%lldd %2dh %2dm %2ds", days, hours, minutes, seconds);
	}
	else if (hours)
	{
		XSAFESPRINTF(buff, bufc, "%2dh %2dm %2ds", hours, minutes, seconds);
	}
	else if (minutes)
	{
		XSAFESPRINTF(buff, bufc, "%2dm %2ds", minutes, seconds);
	}
	else
	{
		XSAFESPRINTF(buff, bufc, "%2ds", seconds);
	}
}

/** @brief stringsecs(\<duration>): the seconds of a duration such as 1d 2h 5m 10s */
void fun_stringsecs(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	static const char letters[] = "ywdhms";
	static const long long seconds[] = {31536000, 604800, 86400, 3600, 60, 1};
	const char *text = fargs[0] + strspn(fargs[0], " ");
	long long total = 0;
	bool good = *text;

	(void)player;
	(void)caller;
	(void)cause;
	(void)nfargs;
	(void)cargs;
	(void)ncargs;

	while (good && *text)
	{
		char *end = NULL;
		const long long number = isdigit((unsigned char)*text) ? strtoll(text, &end, 10) : -1;

		/* strtoll() gives its largest number when there are too many digits */
		if (number < 0 || number == LLONG_MAX)
		{
			good = false;
			break;
		}

		/* The M of exptime() is a month: it has no fixed duration. A number alone is in seconds */
		const char *letter = (*end && *end != ' ') ? strchr(letters, (*end == 'M') ? '?' : tolower((unsigned char)*end)) : letters + 5;
		long long part = 0;

		good = letter && !__builtin_mul_overflow(number, seconds[letter ? letter - letters : 0], &part) && !__builtin_add_overflow(total, part, &total);
		text = end + (*end && *end != ' ');
		text += strspn(text, " ");
	}

	if (good)
	{
		XSAFESPRINTF(buff, bufc, "%lld", total);
	}
	else
	{
		XSAFELBSTR("#-1 INVALID TIMESTRING", buff, bufc);
	}
}

#define DAY_MS 86400000LL
#define EPOCH_JULIAN 2440587.5 /*!< January 1, 1970 in Julian days */

/** @brief A date of timecalc(). The month can go out of 1 to 12, and the day out of the month: civil_to_ms() accepts them */
typedef struct
{
	long long year;
	long long month;
	long long day;
	long long ms; /*!< In the day */
} CIVIL;

/**
 * @brief Divide, and round down also when the number is negative
 *
 * @param number Number
 * @param by     Divisor, more than 0
 */
static long long divide_down(long long number, long long by)
{
	return number / by - (number % by < 0);
}

/** @brief Milliseconds since January 1, 1970, in the Gregorian calendar */
static long long civil_to_ms(CIVIL civil)
{
	/* The year starts in March, so that a leap day is at its end */
	const long long months = civil.year * 12 + civil.month - 3, year = divide_down(months, 12), month = months - year * 12;
	const long long days = year * 365 + divide_down(year, 4) - divide_down(year, 100) + divide_down(year, 400) + (153 * month + 2) / 5 + civil.day - 1;

	/* 719468 days from March 1 of the year 0 */
	return (days - 719468) * DAY_MS + civil.ms;
}

/** @brief The opposite of civil_to_ms() */
static CIVIL ms_to_civil(long long ms)
{
	const long long days = divide_down(ms, DAY_MS), shifted = days + 719468, era = divide_down(shifted, 146097), day = shifted - era * 146097;
	const long long year = (day - day / 1460 + day / 36524 - day / 146096) / 365, rest = day - (365 * year + year / 4 - year / 100), month = (5 * rest + 2) / 153;

	return (CIVIL){year + era * 400 + (month >= 10), (month < 10) ? month + 3 : month - 9, rest - (153 * month + 2) / 5 + 1, ms - days * DAY_MS};
}

/**
 * @brief Read exactly some digits, and the separator before them if there is one
 *
 * @param text      Where we are in the text
 * @param separator Character, or 0
 * @param count     How many digits
 * @param value     Gets the number
 */
static bool read_digits(const char **text, char separator, int count, long long *value)
{
	const char *at = *text;

	if (separator && *at++ != separator)
	{
		return false;
	}

	*value = 0;

	for (int i = 0; i < count; i++, at++)
	{
		if (!isdigit((unsigned char)*at))
		{
			return false;
		}

		*value = *value * 10 + *at - '0';
	}

	*text = at;
	return true;
}

/**
 * @brief Read HH:MM, HH:MM:SS or HH:MM:SS.SSS until the end of the text
 *
 * @param text Text
 * @param ms   Gets the milliseconds
 */
static bool read_clock(const char *text, long long *ms)
{
	long long hours = 0, minutes = 0, seconds = 0;
	double fraction = 0;

	if (!read_digits(&text, 0, 2, &hours) || !read_digits(&text, ':', 2, &minutes) || hours > 24 || minutes > 59)
	{
		return false;
	}

	if (*text == ':')
	{
		if (!read_digits(&text, ':', 2, &seconds) || seconds > 59)
		{
			return false;
		}

		if (*text == '.' && isdigit((unsigned char)text[1]))
		{
			const size_t digits = strspn(text + 1, "0123456789");

			fraction = strtod(text, NULL);
			text += digits + 1;
		}
	}

	*ms = ((hours * 60 + minutes) * 60 + seconds) * 1000 + (long long)(fraction * 1000 + 0.5);
	return !text[strspn(text, " ")];
}

/**
 * @brief Read YYYY-MM-DD, alone or before an hour. The month and the day are not checked
 *
 * @param text  Text
 * @param civil Gets the date
 */
static bool read_civil(const char *text, CIVIL *civil)
{
	*civil = (CIVIL){0};

	if (!read_digits(&text, 0, 4, &civil->year) || !read_digits(&text, '-', 2, &civil->month) || !read_digits(&text, '-', 2, &civil->day))
	{
		return false;
	}

	const size_t spaces = (*text == 'T') ? 1 : strspn(text, " ");

	return !text[spaces] || (spaces && read_clock(text + spaces, &civil->ms));
}

/**
 * @brief Apply one modifier of timecalc() to a date. Those of SQLite, that PennMUSH uses
 *
 * @param ms   Date in milliseconds, which is changed
 * @param text Modifier
 */
static bool modify_time(long long *ms, const char *text)
{
	static const struct
	{
		const char *name;
		double most; /*!< Limit of the number: nothing useful is over it */
		double seconds;
		int months;
	} units[] = {{"second", 464269060800.0, 1, 0}, {"minute", 7737817680.0, 60, 0}, {"hour", 128963628.0, 3600, 0}, {"day", 5373485.0, 86400, 0}, {"month", 176546.0, 2592000, 1}, {"year", 14713.0, 31536000, 12}};
	CIVIL civil = ms_to_civil(*ms), shift = {0};
	const time_t seconds = (time_t)divide_down(*ms, 1000);
	struct tm tm;

	if (!strcasecmp(text, "localtime"))
	{
		if (!localtime_r(&seconds, &tm))
		{
			return false;
		}

		*ms = civil_to_ms((CIVIL){tm.tm_year + 1900LL, tm.tm_mon + 1, tm.tm_mday, ((tm.tm_hour * 60LL + tm.tm_min) * 60 + tm.tm_sec) * 1000 + civil.ms % 1000});
		return true;
	}

	if (!strcasecmp(text, "utc"))
	{
		const int clock = (int)(civil.ms / 1000);

		tm = (struct tm){.tm_year = (int)civil.year - 1900, .tm_mon = (int)civil.month - 1, .tm_mday = (int)civil.day, .tm_hour = clock / 3600, .tm_min = clock / 60 % 60, .tm_sec = clock % 60, .tm_isdst = -1};
		*ms = (long long)mktime(&tm) * 1000 + civil.ms % 1000;
		return true;
	}

	if (!strncasecmp(text, "start of ", 9))
	{
		const char *what = text + 9;
		const bool year = !strcasecmp(what, "year"), month = year || !strcasecmp(what, "month");

		civil = (CIVIL){civil.year, year ? 1 : civil.month, month ? 1 : civil.day, 0};
		*ms = civil_to_ms(civil);
		return month || !strcasecmp(what, "day");
	}

	if (!strncasecmp(text, "weekday ", 8))
	{
		const char *what = text + 8 + strspn(text + 8, " ");
		const long long today = ((divide_down(*ms, DAY_MS) + 4) % 7 + 7) % 7;

		if (*what < '0' || *what > '6' || what[1])
		{
			return false;
		}

		*ms += ((*what - '0' - today + 7) % 7) * DAY_MS;
		return true;
	}

	const int sign = (*text == '-') ? -1 : 1;
	const char *number = text + (*text == '+' || *text == '-');

	/* HH:MM, +HH:MM, +YYYY-MM-DD, +YYYY-MM-DD HH:MM */
	if (read_clock(number, &shift.ms))
	{
		*ms += sign * shift.ms;
		return true;
	}

	if (number != text && read_civil(number, &shift))
	{
		if (shift.month > 11 || shift.day > 30)
		{
			return false;
		}

		civil.year += sign * shift.year;
		civil.month += sign * shift.month;
		*ms = civil_to_ms(civil) + sign * (shift.day * DAY_MS + shift.ms);
		return true;
	}

	/* 3 days, -1.5 hours */
	const size_t length = strspn(number, "0123456789.");
	const char *unit = number + length + strspn(number + length, " ");

	if (!length || !strpbrk(number, "0123456789") || strspn(number + strcspn(number, "."), ".") > 1)
	{
		return false;
	}

	for (size_t i = 0; i < sizeof(units) / sizeof(units[0]); i++)
	{
		const size_t name = strlen(units[i].name);
		double value = sign * strtod(number, NULL);

		if (strncasecmp(unit, units[i].name, name) || (unit[name] && strcasecmp(unit + name, "s")))
		{
			continue;
		}

		if (value > units[i].most || value < -units[i].most)
		{
			return false;
		}

		/* A month or a year is on the calendar. What is after the point is in days */
		if (units[i].months)
		{
			civil.month += (long long)value * units[i].months;
			*ms = civil_to_ms(civil);
			value -= (double)(long long)value;
		}

		*ms += (long long)(value * 1000 * units[i].seconds + ((value < 0) ? -0.5 : 0.5));
		return true;
	}

	return false;
}

/**
 * @brief timecalc(\<date>[, \<modifier>...]) and secscalc(): a date after some changes
 *
 * PennMUSH gives this work to SQLite. Here it is in a program apart, so these are its rules without it.
 */
void handle_timecalc(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	static const char *const days[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
	static const char *const months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
	const long long first = civil_to_ms((CIVIL){0, 1, 1, 0}), last = civil_to_ms((CIVIL){10000, 1, 1, 0});
	const long long day_zero = -(long long)(EPOCH_JULIAN * (double)DAY_MS); /* The date can be before the year 0 between two modifiers */
	CIVIL civil = {0};
	long long ms = 0;
	int next = 1;
	bool good = true;

	(void)player;
	(void)caller;
	(void)cause;
	(void)cargs;
	(void)ncargs;

	if (nfargs < 1)
	{
		XSAFELBSTR("#-1 TOO FEW ARGUMENTS", buff, bufc);
		return;
	}

	const char *text = fargs[0] + strspn(fargs[0], " ");

	if (!strcasecmp(text, "now"))
	{
		ms = (long long)mushstate.now * 1000;
	}
	else if (read_clock(text, &ms))
	{
		ms += civil_to_ms((CIVIL){2000, 1, 1, 0});
	}
	else if (read_civil(text, &civil))
	{
		good = civil.month >= 1 && civil.month <= 12 && civil.day >= 1 && civil.day <= 31;
		ms = civil_to_ms(civil);
	}
	else if (*text && is_number((char *)text))
	{
		const double number = strtod(text, NULL);

		if (nfargs > 1 && !strcasecmp(fargs[1], "unixepoch"))
		{
			next = 2;
			good = number > -1e11 && number < 1e12;
			ms = good ? (long long)floor(number * 1000 + 0.5) : 0;
		}
		else
		{
			good = number >= 0 && number < 5373484.5;
			ms = good ? (long long)(number * (double)DAY_MS + 0.5) + day_zero : 0;
		}
	}
	else
	{
		good = false;
	}

	for (; good && next < nfargs; next++)
	{
		good = ms >= day_zero && ms < last && modify_time(&ms, fargs[next]);
	}

	if (!good || ms < first || ms >= last)
	{
		XSAFELBSTR("#-1 DATE ERROR", buff, bufc);
		return;
	}

	if (!Is_Func(TIMECALC_DATE))
	{
		XSAFESPRINTF(buff, bufc, "%lld", divide_down(ms, 1000));
		return;
	}

	const int day = (int)(((divide_down(ms, DAY_MS) + 4) % 7 + 7) % 7);

	civil = ms_to_civil(ms);
	const int clock = (int)(civil.ms / 1000);

	XSAFESPRINTF(buff, bufc, "%s %s %2d %02d:%02d:%02d %04d", days[day], months[civil.month - 1], (int)civil.day, clock / 3600, clock / 60 % 60, clock % 60, (int)civil.year);
}

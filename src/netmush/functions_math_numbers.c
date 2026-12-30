/**
 * @file functions_math_numbers.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Small functions on numbers: lists, ranges, other ways to write a number, and the moon
 * @ingroup functions
 * @version 4.0
 *
 * These functions come from TinyMUX.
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
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define MAX_POINTS 1000000 /*!< Points that distribute() can share. Its time grows with this */
#define MAX_BINS 2000
#define DEFAULT_RADIX 64
#define NEW_MOON 947182440.0L			   /*!< A new moon: January 6, 2000, 18:14 UTC */
#define LUNAR_MONTH (29.53059L * 86400.0L) /*!< Seconds between two new moons */

/** @brief between(&lt;low&gt;, &lt;high&gt;, &lt;number&gt;[, &lt;inclusive&gt;]): tell if a number is between two others */
void fun_between(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 3, 4, buff, bufc))
	{
		return;
	}

	const long double low = strtold(fargs[0], NULL), high = strtold(fargs[1], NULL), number = strtold(fargs[2], NULL);

	XSAFEBOOL(buff, bufc, (nfargs > 3 && xlate(fargs[3])) ? (low <= number && number <= high) : (low < number && number < high));
}

/** @brief fmod(&lt;number&gt;, &lt;divisor&gt;): what remains of a division, with its decimals */
void fun_fmod(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	const long double divisor = strtold(fargs[1], NULL);

	if (divisor == 0)
	{
		XSAFELBSTR("#-1 DIVIDE BY ZERO", buff, bufc);
		return;
	}

	fval(buff, bufc, fmodl(strtold(fargs[0], NULL), divisor), FPTS_DIG);
}

/** @brief atan2(&lt;y&gt;, &lt;x&gt;[, &lt;units&gt;]): the angle of a point, in radians, degrees or gradians */
void fun_atan2(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 2, 3, buff, bufc))
	{
		return;
	}

	const long double angle = atan2l(strtold(fargs[0], NULL), strtold(fargs[1], NULL)), half_turn = acosl(-1.0L);
	const int unit = (nfargs > 2) ? tolower((unsigned char)*fargs[2]) : 'r';

	fval(buff, bufc, (unit == 'd') ? angle / half_turn * 180 : (unit == 'g') ? angle / half_turn * 200 : angle, FPTS_DIG);
}

/**
 * @brief Order of two numbers, for qsort()
 *
 * @param a Number
 * @param b The other one
 */
static int compare_numbers(const void *a, const void *b)
{
	const long double x = *(const long double *)a, y = *(const long double *)b;

	return (x > y) - (x < y);
}

/**
 * @brief Sum of numbers
 *
 * @param numbers Numbers
 * @param count   How many
 */
static long double add_numbers(const long double *numbers, int count)
{
	long double sum = 0;

	for (int i = 0; i < count; i++)
	{
		sum += numbers[i];
	}

	return sum;
}

/**
 * @brief Do an operation on some numbers
 *
 * @param name Name of the operation
 * @param numbers Numbers, one at least. They can be sorted
 * @param count How many
 * @param result Receives the result
 * @return Text of the error, or NULL
 */
static const char *do_operation(const char *name, long double *numbers, int count, long double *result)
{
	static const char *const names[] = {"add", "sum", "mean", "avg", "median", "stddev", "sub", "mul", "div", "mod", "min", "max"};
	enum { ADD, SUM, MEAN, AVG, MEDIAN, STDDEV, SUB, MUL, DIV, MOD, MIN, MAX, UNKNOWN };
	int operation = ADD;

	while (operation < UNKNOWN && strcasecmp(name, names[operation]))
	{
		operation++;
	}

	*result = numbers[0];

	switch (operation)
	{
	case ADD:
	case SUM:
		*result = add_numbers(numbers, count);
		return NULL;

	case MEAN:
	case AVG:
		*result = add_numbers(numbers, count) / count;
		return NULL;

	case MEDIAN:
		qsort(numbers, (size_t)count, sizeof(*numbers), compare_numbers);
		*result = (numbers[(count - 1) / 2] + numbers[count / 2]) / 2;
		return NULL;

	case STDDEV:
	{
		const long double mean = add_numbers(numbers, count) / count;
		long double sum = 0;

		for (int i = 0; i < count; i++)
		{
			sum += (numbers[i] - mean) * (numbers[i] - mean);
		}

		*result = sqrtl(sum / count);
		return NULL;
	}

	case UNKNOWN:
		return "#-1 UNKNOWN OPERATION";

	default:
		break;
	}

	/* The others go from left to right */
	if (operation == MOD)
	{
		*result = truncl(*result);
	}

	for (int i = 1; i < count; i++)
	{
		const long double number = (operation == MOD) ? truncl(numbers[i]) : numbers[i];

		if (number == 0 && (operation == DIV || operation == MOD))
		{
			return "#-1 DIVIDE BY ZERO";
		}

		switch (operation)
		{
		case SUB:
			*result -= number;
			break;

		case MUL:
			*result *= number;
			break;

		case DIV:
			*result /= number;
			break;

		case MOD:
			*result = fmodl(*result, number);
			break;

		case MIN:
			*result = (number < *result) ? number : *result;
			break;

		default:
			*result = (number > *result) ? number : *result;
			break;
		}
	}

	return NULL;
}

/** @brief lmath(&lt;operation&gt;, &lt;list&gt;[, &lt;delim&gt;]): do an operation on the numbers of a list */
void fun_lmath(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	Delim isep;
	char **words = NULL;

	if (!validate_list_args(((FUN *)fargs[-1])->name, buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 2, 3, 3, DELIM_STRING, &isep))
	{
		return;
	}

	const int count = list2arr(&words, LBUF_SIZE, fargs[1], &isep);

	if (count)
	{
		long double *numbers = XMALLOC((size_t)count * sizeof(long double), "numbers"), result = 0;

		for (int i = 0; i < count; i++)
		{
			numbers[i] = strtold(words[i], NULL);
		}

		const char *error = do_operation(fargs[0], numbers, count, &result);

		if (error)
		{
			XSAFELBSTR(error, buff, bufc);
		}
		else
		{
			fval(buff, bufc, result, FPTS_DIG);
		}

		XFREE(numbers);
	}
	else
	{
		XSAFELBCHR('0', buff, bufc);
	}

	XFREE(words);
}

/** @brief distribute(&lt;points&gt;, &lt;bins&gt;[, &lt;delim&gt;]): share some points at random */
void fun_distribute(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	Delim osep;
	int counts[MAX_BINS] = {0};

	if (!validate_list_args(((FUN *)fargs[-1])->name, buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 2, 3, 3, DELIM_STRING | DELIM_NULL | DELIM_CRLF, &osep))
	{
		return;
	}

	if (!is_integer(fargs[0]) || !is_integer(fargs[1]))
	{
		XSAFELBSTR("#-1 ARGUMENTS MUST BE INTEGERS", buff, bufc);
		return;
	}

	const long points = strtol(fargs[0], NULL, 10), bins = strtol(fargs[1], NULL, 10);

	if (points < 0 || points > MAX_POINTS || bins < 1 || bins > MAX_BINS)
	{
		XSAFELBSTR("#-1 ARGUMENT OUT OF RANGE", buff, bufc);
		return;
	}

	for (long i = 0; i < points; i++)
	{
		counts[random_range(0, (uint64_t)bins - 1)]++;
	}

	for (long i = 0; i < bins; i++)
	{
		if (i)
		{
			print_separator(&osep, buff, bufc);
		}

		XSAFELTOS(buff, bufc, counts[i], LBUF_SIZE);
	}
}

/** @brief roman(&lt;number&gt;): a number with the digits of the Romans */
void fun_roman(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	static const struct
	{
		int value;
		const char *digits;
	} parts[] = {{1000, "M"}, {900, "CM"}, {500, "D"}, {400, "CD"}, {100, "C"}, {90, "XC"}, {50, "L"}, {40, "XL"}, {10, "X"}, {9, "IX"}, {5, "V"}, {4, "IV"}, {1, "I"}};
	long number = strtol(fargs[0], NULL, 10);

	if (!is_integer(fargs[0]) || number < 1)
	{
		XSAFELBSTR("#-1 ARGUMENT MUST BE A POSITIVE NUMBER", buff, bufc);
		return;
	}

	if (number > 3999)
	{
		XSAFELBSTR("#-1 ARGUMENT OUT OF RANGE", buff, bufc);
		return;
	}

	for (size_t i = 0; number; i++)
	{
		for (; number >= parts[i].value; number -= parts[i].value)
		{
			XSAFELBSTR(parts[i].digits, buff, bufc);
		}
	}
}

/**
 * @brief Digits of pack() and unpack()
 *
 * @param radix Number of digits
 * @param as_baseconv Use the digits of baseconv()
 */
static const char *radix_digits(int radix, bool as_baseconv)
{
	if (as_baseconv && radix > 36)
	{
		return "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
	}

	/* The codes of the bulletin board of Myrddin */
	return "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz@$";
}

/** @brief Read the radix of pack() and unpack(). Returns 0 and writes an error if it is not valid */
static int read_radix(char *fargs[], int nfargs, char *buff, char **bufc)
{
	const long radix = (nfargs < 2 || !*fargs[1]) ? DEFAULT_RADIX : is_integer(fargs[1]) ? strtol(fargs[1], NULL, 10) : 0;

	if (radix < 2 || radix > 64)
	{
		XSAFELBSTR("#-1 RADIX MUST BE A NUMBER BETWEEN 2 and 64", buff, bufc);
		return 0;
	}

	return (int)radix;
}

/** @brief pack(&lt;number&gt;[, &lt;radix&gt;[, &lt;baseconv&gt;]]): write a number with more digits than 10, to make it shorter */
void fun_pack(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	char text[sizeof(long long) * CHAR_BIT + 2], *at = text + sizeof(text) - 1;

	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 1, 3, buff, bufc))
	{
		return;
	}

	if (!is_integer(fargs[0]))
	{
		XSAFELBSTR("#-1 ARGUMENT MUST BE A NUMBER", buff, bufc);
		return;
	}

	const int radix = read_radix(fargs, nfargs, buff, bufc);
	const bool as_baseconv = nfargs > 2 && xlate(fargs[2]);

	if (!radix)
	{
		return;
	}

	const char *digits = radix_digits(radix, as_baseconv);
	const long long number = strtoll(fargs[0], NULL, 10);
	unsigned long long rest = (number < 0) ? -(unsigned long long)number : (unsigned long long)number;

	/* The minus sign is one of these digits */
	if (number < 0 && as_baseconv && radix > 62)
	{
		XSAFELBSTR("#-1 NEGATIVE NUMBER IS NOT REPRESENTABLE IN OUTPUT RADIX", buff, bufc);
		return;
	}

	*at = '\0';

	do
	{
		*--at = digits[rest % (unsigned int)radix];
		rest /= (unsigned int)radix;
	} while (rest);

	if (number < 0)
	{
		*--at = '-';
	}

	XSAFELBSTR(at, buff, bufc);
}

/** @brief unpack(&lt;text&gt;[, &lt;radix&gt;[, &lt;baseconv&gt;]]): read a number that pack() wrote */
void fun_unpack(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 1, 3, buff, bufc))
	{
		return;
	}

	const int radix = read_radix(fargs, nfargs, buff, bufc);
	const bool as_baseconv = nfargs > 2 && xlate(fargs[2]);

	if (!radix)
	{
		return;
	}

	const char *digits = radix_digits(radix, as_baseconv), *at = fargs[0] + strspn(fargs[0], " ");
	const bool has_sign = (*at == '-' || *at == '+') && !(as_baseconv && radix > 62), negative = has_sign && *at == '-';
	unsigned long long number = 0;
	const unsigned long long limit = (unsigned long long)LLONG_MAX + negative;

	for (at += has_sign; *at && *at != ' '; at++)
	{
		/* baseconv() also reads the digits of the usual base 64 */
		const char wanted = (as_baseconv && radix == 64 && *at == '+') ? '-' : (as_baseconv && radix == 64 && *at == '/') ? '_' : *at;
		const char *found = memchr(digits, wanted, (size_t)radix);

		if (!found)
		{
			XSAFELBSTR("#-1 NUMBER IS NOT VALID FOR INPUT RADIX", buff, bufc);
			return;
		}

		const unsigned long long digit = (unsigned long long)(found - digits);

		if (number > (limit - digit) / (unsigned int)radix)
		{
			XSAFELBSTR("#-1 NUMBER TOO LARGE", buff, bufc);
			return;
		}

		number = number * (unsigned int)radix + digit;
	}

	if (at[strspn(at, " ")])
	{
		XSAFELBSTR("#-1 NUMBER IS NOT VALID FOR INPUT RADIX", buff, bufc);
		return;
	}

	XSAFESPRINTF(buff, bufc, "%s%llu", (negative && number) ? "-" : "", number);
}

/** @brief moon([&lt;secs&gt;[, &lt;numeric&gt;]]): the phase of the moon */
void fun_moon(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
	if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 0, 2, buff, bufc))
	{
		return;
	}

	const long double secs = (nfargs > 0 && *fargs[0]) ? strtold(fargs[0], NULL) : (long double)time(NULL);

	if (!isfinite(secs))
	{
		XSAFELBSTR("#-1 ARGUMENT OUT OF RANGE", buff, bufc);
		return;
	}

	/* From 0, a new moon, to 1, the next one */
	long double phase = fmodl(secs - NEW_MOON, LUNAR_MONTH) / LUNAR_MONTH;

	phase += (phase < 0) ? 1 : 0;

	const int percent = (int)lroundl((1 - cosl(2 * acosl(-1.0L) * phase)) * 50);
	const bool waxing = phase < 0.5L;

	if (nfargs > 1 && xlate(fargs[1]))
	{
		XSAFELTOS(buff, bufc, waxing ? percent : -percent, LBUF_SIZE);
	}
	else if (percent <= 0 || percent >= 100)
	{
		XSAFELBSTR(percent <= 0 ? "The Moon is New" : "The Moon is Full", buff, bufc);
	}
	else
	{
		XSAFESPRINTF(buff, bufc, "The Moon is %s %s (%d%% of Full)", waxing ? "Waxing" : "Waning", (percent > 51) ? "Gibbous" : (percent < 49) ? "Crescent" : "Half", percent);
	}
}

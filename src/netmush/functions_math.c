/**
 * @file functions_math.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Numeric and logic built-ins: arithmetic, trig, bitwise, and statistics helpers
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

#include <limits.h>
#include <stdbool.h>
#include <string.h>
#include <math.h>
#include <ctype.h>

/**
 * @brief Validate math function arguments (range check only, no delimiter)
 * @return int 1 if valid, 0 if error (already printed to buff)
 */
static inline int
validate_math_args(const char *func_name, int nfargs, int min_args, int max_args, char *buff, char **bufc)
{
    return fn_range_check(func_name, nfargs, min_args, max_args, buff, bufc);
}

/**
 * @brief Write what is not a number, in the same way on all systems
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param result Value to check
 * @return true if something was written
 */
static bool write_weird_number(char *buff, char **bufc, long double result)
{
    if (isfinite(result))
    {
        return false;
    }

    if (signbit(result))
    {
        XSAFELBCHR('-', buff, bufc);
    }

    XSAFELBSTR(isnan(result) ? "NaN" : "Inf", buff, bufc);
    return true;
}

/**
 * @brief Copy the floating point value into a buffer and make it presentable
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param result Result to present
 * @param precision Precision
 */
void fval(char *buff, char **bufc, long double result, int precision)
{
    char *p = NULL, *buf1 = NULL;

    if (write_weird_number(buff, bufc, result))
    {
        return;
    }

    if (!isnormal(result))
    {
        /* Also -0, and what is too small for a normal number */
        result = 0.0;
    }

    if (precision > LBUF_SIZE)
    {
        precision = LBUF_SIZE;
    }

    buf1 = *bufc;
    XSAFESPRINTF(buff, bufc, "%0.*Lf", precision, result);
    **bufc = '\0';

    /**
     * If integer, we're done.
     *
     */
    p = strrchr(buf1, '.');
    if (p == NULL)
    {
        return;
    }

    /**
     * Remove useless zeroes
     *
     */
    p = strrchr(buf1, '0');
    if (p == NULL)
    {
        return;
    }
    else if (*(p + 1) == '\0')
    {
        while (*p == '0')
        {
            *p-- = '\0';
        }

        *bufc = p + 1;
    }

    /**
     * take care of dangling '.'
     *
     */
    p = strrchr(buf1, '.');

    if ((p != NULL) && (*(p + 1) == '\0'))
    {
        *p = '\0';
        *bufc = p;
    }

    /**
     * Handle bogus result of "-0" from sprintf.  Yay, cclib.
     *
     */
    if (!strcmp(buf1, "-0"))
    {
        *buf1 = '0';
        *bufc = buf1 + 1;
    }
}

/**
 * @brief Return the PI constant.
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
void fun_pi(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    fval(buff, bufc, PI_LONG, (fargs[0] && *fargs[0]) ? (int)strtol(fargs[0], (char **)NULL, 10) : FPTS_DIG);
}

/**
 * @brief Return the E constant.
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
void fun_e(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    fval(buff, bufc, E_LONG, (fargs[0] && *fargs[0]) ? (int)strtol(fargs[0], (char **)NULL, 10) : FPTS_DIG);
}

/**
 * @brief Returns -1, 0, or 1 depending on whether its argument is negative,
 *        zero, or positive (respectively).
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
void fun_sign(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    long double num = strtold(fargs[0], (char **)NULL);

    if (num < 0)
    {
        XSAFESTRNCAT(buff, bufc, "-1", 2, LBUF_SIZE);
    }
    else
    {
        XSAFEBOOL(buff, bufc, (num > 0));
    }
}

/**
 * @brief Returns the absolute value of its argument.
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
void fun_abs(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    long double num = strtold(fargs[0], (char **)NULL);

    if (num == 0)
    {
        XSAFELBCHR('0', buff, bufc);
    }
    else if (num < 0)
    {
        fval(buff, bufc, -num, FPTS_DIG);
    }
    else
    {
        fval(buff, bufc, num, FPTS_DIG);
    }
}

/**
 * @brief   Returns the integer quotient from dividing &lt;number1&gt; by &lt;number2&gt;,
 *          rounded down (towards zero if positive, away from zero if negative).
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
void fun_floor(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    fval(buff, bufc, floorl(strtold(fargs[0], (char **)NULL)), FPTS_DIG);
}

/**
 * @brief Returns the smallest integer greater than or equal to &lt;number&gt;.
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
void fun_ceil(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    fval(buff, bufc, ceill(strtold(fargs[0], (char **)NULL)), FPTS_DIG);
}

/**
 * @brief Rounds &lt;number&gt; to &lt;places&gt; decimal places.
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
void fun_round(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    long double number = strtold(fargs[0], (char **)NULL);
    long places = strtol(fargs[1], (char **)NULL, 10);

    /* A number that ends with a 5 is not exact: round it from a double, as TinyMUSH 3, unless this loses digits */
    if (places <= 6 && fabsl(number) < 1e9L)
    {
        number = (double)number;
    }

    fval(buff, bufc, number, places);
}

/**
 * @brief Returns the value of &lt;number&gt; after truncating off any fractional value.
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
void fun_trunc(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    long double x;

    x = strtold(fargs[0], (char **)NULL);
    fval(buff, bufc, truncl(x), FPTS_DIG);
}

/**
 * @brief Returns &lt;number&gt;, incremented by 1 (the &lt;number&gt;, plus 1).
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
void fun_inc(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    fval(buff, bufc, strtold(fargs[0], (char **)NULL) + 1.0, FPTS_DIG);
}

/**
 * @brief Returns &lt;number&gt;, decremented by 1 (the &lt;number&gt;, minus 1).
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
void fun_dec(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    fval(buff, bufc, strtold(fargs[0], (char **)NULL) - 1.0, FPTS_DIG);
}

/**
 * @brief Return a random number from 0 to arg1 - 1
 */
void fun_rand(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    long long num = strtoll(fargs[0], (char **)NULL, 10);

    if (num < 1)
    {
        XSAFELBCHR('0', buff, bufc);
    }
    else
    {
        XSAFESPRINTF(buff, bufc, "%llu", (unsigned long long)random_range(0, num - 1));
    }
}

/**
 * @brief Roll XdY dice
 */
void fun_die(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    long long die;
    int n, count;
    long total = 0;

    if (!fargs[0] || !fargs[1])
    {
        XSAFELBCHR('0', buff, bufc);
        return;
    }

    n = (int)strtol(fargs[0], (char **)NULL, 10);
    die = strtoll(fargs[1], (char **)NULL, 10);

    if ((n == 0) || (die <= 0))
    {
        XSAFELBCHR('0', buff, bufc);
        return;
    }

    if ((n < 1) || (n > 100) || (die > INT_MAX))
    {
        XSAFELBSTR("#-1 NUMBER OUT OF RANGE", buff, bufc);
        return;
    }

    for (count = 0; count < n; count++)
    {
        total += random_range(1, die);
    }

    XSAFELTOS(buff, bufc, total, LBUF_SIZE);
}


/**
 * @brief Returns the result of adding its arguments together.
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
void fun_add(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    if (nfargs < 2)
    {
        XSAFESTRNCAT(buff, bufc, "#-1 TOO FEW ARGUMENTS", 21, LBUF_SIZE);
    }
    else
    {
        long double sum = strtold(fargs[0], (char **)NULL);

        for (int i = 1; i < nfargs; i++)
        {
            sum += strtold(fargs[i], (char **)NULL);
        }

        fval(buff, bufc, sum, FPTS_DIG);
    }

    return;
}

/**
 * @brief Returns the result of multiplying its arguments together.
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player Not used
 * @param caller Not used
 * @param cause Not used
 * @param fargs Function's arguments
 * @param nfargs Number of function's arguments
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_mul(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    if (nfargs < 2)
    {
        XSAFESTRNCAT(buff, bufc, "#-1 TOO FEW ARGUMENTS", 21, LBUF_SIZE);
    }
    else
    {
        long double prod = strtold(fargs[0], (char **)NULL);

        for (int i = 1; i < nfargs; i++)
        {
            prod *= strtold(fargs[i], (char **)NULL);
        }

        fval(buff, bufc, prod, FPTS_DIG);
    }

    return;
}

/**
 * @brief Returns the largest number from among its arguments.
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player Not used
 * @param caller Not used
 * @param cause Not used
 * @param fargs Function's arguments
 * @param nfargs Number of function's arguments
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_max(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    if (nfargs < 1)
    {
        XSAFESTRNCAT(buff, bufc, "#-1 TOO FEW ARGUMENTS", 21, LBUF_SIZE);
    }
    else
    {
        long double max = strtold(fargs[0], (char **)NULL);
        long double val = 0.0;

        for (int i = 1; i < nfargs; i++)
        {
            val = strtold(fargs[i], (char **)NULL);
            max = (max < val) ? val : max;
        }

        fval(buff, bufc, max, FPTS_DIG);
    }
}

/**
 * @brief Returns the smallest number from among its arguments.
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player Not used
 * @param caller Not used
 * @param cause Not used
 * @param fargs Function's arguments
 * @param nfargs Number of function's arguments
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_min(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    if (nfargs < 1)
    {
        XSAFESTRNCAT(buff, bufc, "#-1 TOO FEW ARGUMENTS", 21, LBUF_SIZE);
    }
    else
    {
        long double min = strtold(fargs[0], (char **)NULL);
        long double val = 0.0;

        for (int i = 1; i < nfargs; i++)
        {
            val = strtold(fargs[i], (char **)NULL);
            min = (min > val) ? val : min;
        }

        fval(buff, bufc, min, FPTS_DIG);
    }
}

/**
 * @brief Force a number to conform to specified bounds.
 *
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 * @param player Not used
 * @param caller Not used
 * @param cause Not used
 * @param fargs Function's arguments
 * @param nfargs Number of function's arguments
 * @param cargs Not used
 * @param ncargs Not used
 */
void fun_bound(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    long double min = 0.0, max = 0.0, val = 0.0;
    char *cp = NULL;

    if (!validate_math_args(((FUN *)fargs[-1])->name, nfargs, 1, 3, buff, bufc))
    {
        return;
    }
    val = strtold(fargs[0], (char **)NULL);

    if (nfargs < 2)
    {
        /**
         * just the number; no bounds enforced
         *
         */
        fval(buff, bufc, val, FPTS_DIG);
        return;
    }

    if (nfargs > 1)
    {
        for (cp = fargs[1]; *cp && isspace(*cp); cp++)
        {
            /**
             * if empty, don't check the minimum
             *
             */
        }

        if (*cp)
        {
            min = strtold(fargs[1], (char **)NULL);
            val = (val < min) ? min : val;
        }
    }

    if (nfargs > 2)
    {
        for (cp = fargs[2]; *cp && isspace(*cp); cp++)
        {
            /**
             * if empty, don't check the maximum
             *
             */
        }

        if (*cp)
        {
            max = strtold(fargs[2], (char **)NULL);
            val = (val > max) ? max : val;
        }
    }

    fval(buff, bufc, val, FPTS_DIG);
}

/**
 * @brief Adds a list of numbers together.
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
void fun_ladd(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    long double sum = 0.0;
    char *cp = NULL, *curr = NULL;
    Delim isep;

    if (nfargs == 0)
    {
        XSAFELBCHR('0', buff, bufc);
        return;
    }

    if (!validate_list_args(((FUN *)fargs[-1])->name, buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 1, 2, 2, DELIM_STRING, &isep))
    {
        return;
    }

    sum = 0.0;
    cp = trim_space_sep(fargs[0], &isep);

    while (cp)
    {
        curr = split_token(&cp, &isep);
        sum += strtold(curr, (char **)NULL);
    }

    fval(buff, bufc, sum, FPTS_DIG);
}

/**
 * @brief Obtains the largest number out of a list of numbers (i.e., the maximum).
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
void fun_lmax(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    long double max = 0.0, val = 0.0;
    char *cp = NULL, *curr = NULL;
    Delim isep;

    if (!validate_list_args(((FUN *)fargs[-1])->name, buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 1, 2, 2, DELIM_STRING, &isep))
    {
        return;
    }

    cp = trim_space_sep(fargs[0], &isep);

    if (cp)
    {
        curr = split_token(&cp, &isep);
        max = strtold(curr, (char **)NULL);

        while (cp)
        {
            curr = split_token(&cp, &isep);
            val = strtold(curr, (char **)NULL);

            if (max < val)
            {
                max = val;
            }
        }

        fval(buff, bufc, max, FPTS_DIG);
    }
}

/**
 * @brief Obtains the smallest number out of a list of numbers (i.e., the minimum).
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
void fun_lmin(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    long double min = 0.0, val = 0.0;
    char *cp = NULL, *curr = NULL;
    Delim isep;

    if (!validate_list_args(((FUN *)fargs[-1])->name, buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 1, 2, 2, DELIM_STRING, &isep))
    {
        return;
    }

    cp = trim_space_sep(fargs[0], &isep);

    if (cp)
    {
        curr = split_token(&cp, &isep);
        min = strtold(curr, (char **)NULL);

        while (cp)
        {
            curr = split_token(&cp, &isep);
            val = strtold(curr, (char **)NULL);

            if (min > val)
            {
                min = val;
            }
        }

        fval(buff, bufc, min, FPTS_DIG);
    }
}

/**
 * @brief mean(&lt;number&gt;[, &lt;number&gt;...]): average of numbers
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
void fun_mean(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    long double sum = 0.0;

    for (int i = 0; i < nfargs; i++)
    {
        sum += strtold(fargs[i], (char **)NULL);
    }

    if (nfargs < 1)
    {
        XSAFELBSTR("#-1 TOO FEW ARGUMENTS", buff, bufc);
        return;
    }

    fval(buff, bufc, sum / nfargs, FPTS_DIG);
}

/**
 * @brief Order of two numbers, for qsort()
 *
 * @param first  Number
 * @param second The other one
 */
static int number_comp(const void *first, const void *second)
{
    long double number1 = *(const long double *)first, number2 = *(const long double *)second;

    return (number1 > number2) - (number1 < number2);
}

/**
 * @brief median(&lt;number&gt;[, &lt;number&gt;...]): number in the middle, or the average of the two in the middle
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
void fun_median(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    if (nfargs < 1)
    {
        XSAFELBSTR("#-1 TOO FEW ARGUMENTS", buff, bufc);
        return;
    }

    long double *numbers = XCALLOC(nfargs, sizeof(long double), "numbers");

    for (int i = 0; i < nfargs; i++)
    {
        numbers[i] = strtold(fargs[i], (char **)NULL);
    }

    qsort(numbers, nfargs, sizeof(long double), number_comp);
    fval(buff, bufc, (nfargs % 2) ? numbers[nfargs / 2] : (numbers[nfargs / 2 - 1] + numbers[nfargs / 2]) / 2, FPTS_DIG);
    XFREE(numbers);
}

/**
 * @brief stddev(&lt;number&gt;[, &lt;number&gt;...]): standard deviation of a sample (Welford), 0 for less than two numbers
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
void fun_stddev(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    long double mean = 0.0, squares = 0.0;

    for (int i = 0; i < nfargs; i++)
    {
        long double number = strtold(fargs[i], (char **)NULL), before = number - mean;

        mean += before / (i + 1);
        squares += before * (number - mean);
    }

    fval(buff, bufc, (nfargs < 2) ? 0.0 : sqrtl(squares / (nfargs - 1)), FPTS_DIG);
}

/**
 * @brief fraction(\<number>[, \<whole>]): the simplest fraction that is this number, or very near
 *
 * It is a continued fraction, which stops at a ten-billionth of the number.
 */
void fun_fraction(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    long double before = 1, denominator_before = 0, denominator = 1, whole = 0;

    if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 1, 2, buff, bufc))
    {
        return;
    }

    if (!is_number(fargs[0]))
    {
        XSAFELBSTR("#-1 ARGUMENT MUST BE NUMBER", buff, bufc);
        return;
    }

    const long double value = strtold(fargs[0], NULL);
    long double number = fabsl(value), numerator = 0, rest = 0;

    /* Too large to have a fraction, or not a number */
    if (!(number < 1e15L))
    {
        fval(buff, bufc, value, 0);
        return;
    }

    if (nfargs > 1 && xlate(fargs[1]))
    {
        whole = floorl(number);
        number -= whole;
    }

    numerator = floorl(number);
    rest = number - numerator;

    for (int i = 0; i < 64 && fabsl(number - numerator / denominator) > 1e-10L && rest > 0; i++)
    {
        const long double inverse = 1 / rest, part = floorl(inverse), numerator_next = part * numerator + before, denominator_next = part * denominator + denominator_before;

        before = numerator;
        denominator_before = denominator;
        numerator = numerator_next;
        denominator = denominator_next;
        rest = inverse - part;
    }

    /* A rest such as 0.99999999999 is one more */
    if (denominator == 1)
    {
        whole += numerator;
        numerator = 0;
    }

    if (value < 0 && (whole > 0 || numerator > 0))
    {
        XSAFELBCHR('-', buff, bufc);
    }

    if (whole > 0 || numerator == 0)
    {
        XSAFESPRINTF(buff, bufc, "%.0Lf%s", whole, (numerator > 0) ? " " : "");
    }

    if (numerator > 0)
    {
        XSAFESPRINTF(buff, bufc, "%.0Lf/%.0Lf", numerator, denominator);
    }
}

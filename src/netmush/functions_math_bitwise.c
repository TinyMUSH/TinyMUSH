/**
 * @file functions_math_bitwise.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Bitwise integer built-ins: shl, shr, band, bor, bnand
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
#include <string.h>
#include <math.h>
#include <ctype.h>

/**
 * @brief Shift a number to the right, for any count
 *
 * C does not define a shift by a negative count or by 64 bits and more: the
 * result depended on the processor. A negative count shifts to the left.
 *
 * @param number	Number
 * @param count		Number of bits
 * @return Shifted number
 */
static long long shift_right(long long number, long long count);

/**
 * @brief Shift a number to the left, for any count
 *
 * @param number	Number
 * @param count		Number of bits, to the right when it is negative
 * @return Shifted number
 */
static long long shift_left(long long number, long long count)
{
    if (count < 0)
    {
        return shift_right(number, (count < -63) ? 64 : -count);
    }

    return (count > 63) ? 0 : (long long)((unsigned long long)number << count);
}

/**
 * @brief Move the bits of a number to the right, or to the left if the count is negative
 *
 * @param number Number
 * @param count  How many places
 */
static long long shift_right(long long number, long long count)
{
    if (count < 0)
    {
        return shift_left(number, (count < -63) ? 64 : -count);
    }

    return number >> ((count > 63) ? 63 : count);
}

/**
 * @brief This function returns the result of leftwards bit-shifting &lt;number&gt;
 *        by &lt;count&gt; times.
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
void fun_shl(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    fval(buff, bufc, shift_left(strtoll(fargs[0], (char **)NULL, 10), strtoll(fargs[1], (char **)NULL, 10)), 0);
}

/**
 * @brief This function returns the result of rightwards bit-shifting &lt;number&gt;
 *        by &lt;count&gt; times.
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
void fun_shr(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    fval(buff, bufc, shift_right(strtoll(fargs[0], (char **)NULL, 10), strtoll(fargs[1], (char **)NULL, 10)), 0);
}

/**
 * @brief Intended for use on a bitfield, this function performs a binary AND
 *        between two numbers.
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
void fun_band(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    fval(buff, bufc, strtoll(fargs[0], (char **)NULL, 10) & strtoll(fargs[1], (char **)NULL, 10), 0);
}

/**
 * @brief Intended for use on a bitfield, this function performs a binary OR
 *        between two numbers. It is most useful for "turning on" bits in a
 *        bitfield.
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
void fun_bor(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    fval(buff, bufc, strtoll(fargs[0], (char **)NULL, 10) | strtoll(fargs[1], (char **)NULL, 10), 0);
}

/**
 * @brief Intended for use on a bitfield, this function performs a binary AND
 *        between a number and the complement of another number.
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
void fun_bnand(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    fval(buff, bufc, strtoll(fargs[0], (char **)NULL, 10) & ~(strtoll(fargs[1], (char **)NULL, 10)), 0);
}

/** @brief bxor(&lt;number&gt;[, &lt;number&gt;...]): exclusive OR between the bits of some numbers */
void fun_bxor(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    long long result = 0;

    for (int i = 0; i < nfargs; i++)
    {
        result ^= strtoll(fargs[i], (char **)NULL, 10);
    }

    fval(buff, bufc, result, 0);
}

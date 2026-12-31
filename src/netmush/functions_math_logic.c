/**
 * @file functions_math_logic.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Logical and boolean operations: not, and, or, xor, list boolean evaluation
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
 * @brief If the input is a non-zero number, returns 0. If it is 0 or the
 *        equivalent (such as a non-numeric string), returns 1.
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
void fun_not(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    XSAFEBOOL(buff, bufc, strtoll(fargs[0], (char **)NULL, 10) != 0 ? false : true);
}

/**
 * @brief Takes a boolean value, and returns its inverse.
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
void fun_notbool(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    XSAFEBOOL(buff, bufc, !xlate(fargs[0]));
}

/**
 * @brief Takes a boolean value, and returns 0 if it is false, and 1 if true.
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
void fun_t(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    XSAFEBOOL(buff, bufc, xlate(fargs[0]));
}

/**
 * @brief Convert different values to Boolean.
 *
 * @param flag Calling function flags
 * @param str String to parse
 * @return true
 * @return false
 */
static bool cvtfun(int flag, char *str)
{
    if (flag & LOGIC_BOOL)
    {
        return (xlate(str));
    }
    /* Nobody reads this text after its value */
    remove_color_codes(str);
    return strtoll(str, (char **)NULL, 10) != 0 ? true : false;
}

/**
 * @brief Handle multi-argument boolean funcs, various combinations of
 * [L,C][AND,OR,XOR][BOOL]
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
void handle_logic(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    Delim isep;
    bool val = false;
    char *str = NULL, *tbuf = NULL, *bp = NULL;
    int flag = Func_Flags(fargs);
    int oper = (flag & LOGIC_OPER);

    /**
     * most logic operations on an empty string should be false
     *
     */
    val = 0;

    if (flag & LOGIC_LIST)
    {
        if (nfargs == 0)
        {
            XSAFELBCHR('0', buff, bufc);
            return;
        }

        /**
         * the arguments come in a pre-evaluated list
         *
         */
        if (!validate_list_args(((FUN *)fargs[-1])->name, buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 1, 2, 2, DELIM_STRING, &isep))
        {
            return;
        }

        bp = trim_space_sep(fargs[0], &isep);

        while (bp)
        {
            tbuf = split_token(&bp, &isep);
            val = ((oper == LOGIC_XOR) && val) ? !cvtfun(flag, tbuf) : cvtfun(flag, tbuf);

            if (((oper == LOGIC_AND) && !val) || ((oper == LOGIC_OR) && val))
            {
                break;
            }
        }
    }
    else if (nfargs < 2)
    {
        /**
         * separate arguments, but not enough of them
         *
         */
        XSAFESTRNCAT(buff, bufc, "#-1 TOO FEW ARGUMENTS", 21, LBUF_SIZE);
        return;
    }
    else if (flag & FN_NO_EVAL)
    {
        /**
         * separate, unevaluated arguments
         *
         */
        tbuf = XMALLOC(LBUF_SIZE, "tbuf");

        for (int i = 0; i < nfargs; i++)
        {
            str = fargs[i];
            bp = tbuf;
            eval_expression_string(tbuf, &bp, player, caller, cause, EV_EVAL | EV_STRIP | EV_FCHECK, &str, cargs, ncargs);
            val = ((oper == LOGIC_XOR) && val) ? !cvtfun(flag, tbuf) : cvtfun(flag, tbuf);

            if (((oper == LOGIC_AND) && !val) || ((oper == LOGIC_OR) && val))
            {
                break;
            }
        }

        XFREE(tbuf);
    }
    else
    {
        /**
         * separate, pre-evaluated arguments
         *
         */
        for (int i = 0; i < nfargs; i++)
        {
            val = ((oper == LOGIC_XOR) && val) ? !cvtfun(flag, fargs[i]) : cvtfun(flag, fargs[i]);

            if (((oper == LOGIC_AND) && !val) || ((oper == LOGIC_OR) && val))
            {
                break;
            }
        }
    }

    XSAFEBOOL(buff, bufc, val);
}

/**
 * @brief Handle boolean values for an entire list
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
void handle_listbool(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    Delim isep, osep;
    bool n = false;
    char *tbuf = NULL, *bp = NULL, *bb_p = NULL;
    int flag = Func_Flags(fargs);

    if (!validate_list_args(((FUN *)fargs[-1])->name, buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 1, 3, 2, DELIM_STRING, &isep))
    {
        return;
    }
    if (nfargs < 3)
    {
        XMEMCPY(&osep, &isep, sizeof(Delim) - MAX_DELIM_LEN + 1 + (&isep)->len);
    }
    else
    {
        if (!delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 3, &osep, DELIM_STRING | DELIM_NULL | DELIM_CRLF))
        {
            return;
        }
    }

    if (!fargs[0] || !*fargs[0])
    {
        return;
    }

    bb_p = *bufc;
    bp = trim_space_sep(fargs[0], &isep);

    while (bp)
    {
        tbuf = split_token(&bp, &isep);

        if (*bufc != bb_p)
        {
            print_separator(&osep, buff, bufc);
        }

        if (flag & IFELSE_BOOL)
        {
            n = xlate(tbuf);
        }
        else
        {
            n = (strtoll(tbuf, (char **)NULL, 10) != 0) && is_number(tbuf) ? true : false;
        }

        if (flag & IFELSE_FALSE)
        {
            n = !n;
        }

        XSAFEBOOL(buff, bufc, n);
    }
}

/**
 * @brief   firstof(), allof(), strfirstof() and strallof(): the first argument, or all those, that are true, or not empty
 *
 * firstof() and strfirstof() stop there, and give the last argument if there is none. The last argument of the
 * others is the separator.
 *
 * @note This functions expect that its arguments has not been evaluated.
 *
 * @brief x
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
void handle_firstof(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    const int flag = Func_Flags(fargs);
    const bool all = flag & FIRSTOF_ALL;
    const int count = (all && nfargs > 1) ? nfargs - 1 : nfargs;
    bool written = false;

    if (nfargs < 1)
    {
        XSAFELBSTR("#-1 TOO FEW ARGUMENTS", buff, bufc);
        return;
    }

    char *text = XMALLOC(LBUF_SIZE, "text"), *separator = XSTRDUP(" ", "separator");

    for (int i = all ? count - nfargs : 0; i < count; i++)
    {
        /* The separator first */
        char *code = fargs[(i < 0) ? nfargs - 1 : i], *end = text;

        eval_expression_string(text, &end, player, caller, cause, EV_EVAL | EV_STRIP | EV_FCHECK, &code, cargs, ncargs);
        *end = '\0';

        if (i < 0)
        {
            XFREE(separator);
            separator = XSTRDUP(text, "separator");
            continue;
        }

        bool good = (flag & FIRSTOF_TEXT) ? *text != '\0' : xlate(text);

        if (good || (!all && i == count - 1))
        {
            if (written)
            {
                XSAFELBSTR(separator, buff, bufc);
            }

            XSAFELBSTR(text, buff, bufc);
            written = true;

            if (!all)
            {
                break;
            }
        }
    }

    XFREE(text);
    XFREE(separator);
}

/**
 * @brief cond(\<condition>, \<result>[, ...][, \<default>]): the result of the first condition that is true
 *
 * condall() gives all of them. ncond() and ncondall() want conditions that are false. From PennMUSH.
 */
void handle_cond(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    const int flag = Func_Flags(fargs);
    bool found = false;
    char *code = NULL;
    int i = 0;

    if (nfargs < 2)
    {
        XSAFELBSTR("#-1 TOO FEW ARGUMENTS", buff, bufc);
        return;
    }

    for (; i + 1 < nfargs && !Too_Much_CPU(); i += 2)
    {
        char *text = XTEXT(LBUF_SIZE, "text"), *end = text;

        code = fargs[i];
        eval_expression_string(text, &end, player, caller, cause, EV_EVAL | EV_STRIP | EV_FCHECK, &code, cargs, ncargs);

        const bool good = (*text && xlate(text)) == !(flag & COND_FALSE);

        XFREE(text);

        if (good)
        {
            found = true;
            code = fargs[i + 1];
            eval_expression_string(buff, bufc, player, caller, cause, EV_EVAL | EV_STRIP | EV_FCHECK, &code, cargs, ncargs);

            if (!(flag & COND_ALL))
            {
                return;
            }
        }
    }

    if (!found && i < nfargs)
    {
        code = fargs[i];
        eval_expression_string(buff, bufc, player, caller, cause, EV_EVAL | EV_STRIP | EV_FCHECK, &code, cargs, ncargs);
    }
}

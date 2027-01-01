/**
 * @file functions_vars_regex.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Regular expression and grep functions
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

#include <ctype.h>
#include <limits.h>
#include <string.h>
#include <pcre2.h>

/**
 * @brief Place after the code that starts here. At the end of the text, it is after this end
 *
 * @param text   Text
 * @param offset Place in the text
 */
static int after_code(const char *text, int offset)
{
    return offset + (text[offset] ? (int)utf8_code_size(text + offset) : 1);
}

/**
 * @brief Write what a parenthesis of a regular expression found, with its colors
 *
 * @param match   Result of the search in colored->text
 * @param number  Number of the parenthesis, or 0 for the whole
 * @param colored Text
 * @param text    Buffer of LBUF_SIZE for the answer
 * @return false if there is nothing with this number
 */
static bool colored_capture(pcre2_match_data *match, int number, const COLORED_TEXT *colored, char *text)
{
    PCRE2_SIZE size = LBUF_SIZE;
    const PCRE2_SIZE *place = pcre2_get_ovector_pointer(match);

    if (number < 0 || pcre2_substring_length_bynumber(match, number, &size) < 0)
    {
        return false;
    }

    *text = '\0';
    print_colored_part(colored, colored->text + place[number * 2], size, text, &text);
    *text = '\0';
    return true;
}

/**
 * @brief Find the next text that regeditall() replaces
 *
 * After an empty match, it is the next one that is not empty, or else what fits after the next character.
 *
 * @param re         Regular expression
 * @param pattern    Its text
 * @param colored    Text to search
 * @param len        Its size
 * @param offset     Where the search starts. Gets the place where it really started
 * @param empty      Was the last match empty?
 * @param only_empty Nothing but empty matches is left: to look for another one at each character would take very long
 * @param match      Gets the result
 * @return As regex_search()
 */
static int next_match(const pcre2_code *re, const char *pattern, const COLORED_TEXT *colored, int len, int *offset, bool empty, bool *only_empty, pcre2_match_data *match)
{
    if (empty)
    {
        const int found = *only_empty ? PCRE2_ERROR_NOMATCH : regex_search(re, colored->text, len, *offset, PCRE2_NOTEMPTY, match, REGEX_LIMIT);

        if (found != PCRE2_ERROR_NOMATCH)
        {
            return found;
        }

        /* With \G, or a verb such as (*COMMIT), the place where the search starts changes what it finds */
        *only_empty = !strstr(pattern, "\\G") && !strstr(pattern, "(*");
        *offset = after_code(colored->text, *offset);
    }

    return (*offset <= len) ? regex_search(re, colored->text, len, *offset, 0, match, REGEX_LIMIT) : PCRE2_ERROR_NOMATCH;
}

/** @brief regedit(), regeditall() and those without case: replace what a regular expression finds */
void perform_regedit(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    pcre2_code *re;
    pcre2_match_data *match_data;
    int case_option, all_option;
    int errorcode;
    PCRE2_SIZE erroroffset;
    int subpatterns, len;
    PCRE2_SIZE *ovector;
    char *r, *start, *tbuf, *written;
    int match_offset = 0;
    bool only_empty = false;
    COLORED_TEXT colored;
    case_option = Func_Mask(REG_CASELESS);
    all_option = Func_Mask(REG_MATCH_ALL);

    remove_color_codes(fargs[1]);
    re = pcre2_compile((PCRE2_SPTR)fargs[1], PCRE2_ZERO_TERMINATED, case_option | regex_options(fargs[1], fargs[0]), &errorcode, &erroroffset, NULL);
    if (re == NULL)
    {
        /*
         * Matching error. Note that this returns a null string
         * rather than '#-1 REGEXP ERROR: <error>', as PennMUSH does,
         * in order to remain consistent with our other regexp
         * functions.
         */
        PCRE2_UCHAR buffer[256];
        pcre2_get_error_message(errorcode, buffer, sizeof(buffer));
        notify_quiet(player, (char *)buffer);
        return;
    }

    /*
     * JIT compile for optimization
     */
    pcre2_jit_compile(re, PCRE2_JIT_COMPLETE);

    match_data = pcre2_match_data_create_from_pattern(re, NULL);

    read_colored_text(&colored, fargs[0]);
    len = strlen(colored.text);
    start = colored.text;
    subpatterns = regex_search(re, colored.text, len, 0, 0, match_data, REGEX_LIMIT);

    /*
     * If there's no match, just return the original.
     */

    if (subpatterns < 0)
    {
        pcre2_match_data_free(match_data);
        pcre2_code_free(re);

        XSAFELBSTR(fargs[0], buff, bufc);
        free_colored_text(&colored);
        return;
    }

    ovector = pcre2_get_ovector_pointer(match_data);

    do
    {
        /*
         * If we had too many subpatterns for the offsets vector, set
         * the number to 1/3rd of the size of the offsets vector.
         */
        if (subpatterns == 0)
        {
            subpatterns = PCRE_MAX_OFFSETS / 3;
        }

        /*
         * Copy up to the start of the matched area.
         */
        if (colored.text + ovector[0] > start)
        {
            continue_colored_text(&colored, start, colored.text + ovector[0] - start, buff, bufc);
        }

        /* What replaces a text takes its color */
        change_text_color(&colored, colored.text + ovector[0], buff, bufc);
        written = *bufc;

        /*
         * Copy in the replacement, putting in captured
         * sub-expressions.
         */

        for (r = fargs[2]; *r; r++)
        {
            int offset, have_brace = 0;
            char *endsub;

            if (*r != '$')
            {
                XSAFELBCHR(*r, buff, bufc);
                continue;
            }

            r++;

            if (*r == '{')
            {
                have_brace = 1;
                r++;
            }

            /* A number that does not fit is not the one of another group: -1 has none */
            unsigned long group = strtoul(r, &endsub, 10);

            offset = (group <= INT_MAX) ? (int)group : -1;

            if (r == endsub || (have_brace && *endsub != '}'))
            {
                /*
                 * Not a valid number.
                 */
                XSAFELBCHR('$', buff, bufc);

                if (have_brace)
                {
                    XSAFELBCHR('{', buff, bufc);
                }

                r--;
                continue;
            }

            r = endsub - 1;

            if (have_brace)
            {
                r++;
            }

            tbuf = XMALLOC(LBUF_SIZE, "tbuf");

            if (colored.states)
            {
                /* It keeps its own colors */
                PCRE2_SIZE size = 0;

                if (offset >= 0 && pcre2_substring_length_bynumber(match_data, offset, &size) >= 0 && size > 0)
                {
                    **bufc = '\0';
                    follow_text_color(&colored, written);
                    continue_colored_text(&colored, colored.text + ovector[offset * 2], size, buff, bufc);
                    change_text_color(&colored, colored.text + ovector[0], buff, bufc);
                    written = *bufc;
                }
            }
            else
            {
                PCRE2_SIZE tbuflen = LBUF_SIZE;

                if (pcre2_substring_copy_bynumber(match_data, offset, (PCRE2_UCHAR *)tbuf, &tbuflen) >= 0)
                {
                    XSAFELBSTR(tbuf, buff, bufc);
                }
            }

            XFREE(tbuf);
        }

        **bufc = '\0';
        follow_text_color(&colored, written);
        start = colored.text + ovector[1];
        match_offset = ovector[1];
    } while (all_option && !Too_Much_CPU() && (subpatterns = next_match(re, fargs[1], &colored, len, &match_offset, ovector[0] == ovector[1], &only_empty, match_data)) >= 0);

    /*
     * Copy everything after the matched bit.
     */
    continue_colored_text(&colored, start, strlen(start), buff, bufc);
    change_text_color(&colored, NULL, buff, bufc);
    free_colored_text(&colored);
    pcre2_match_data_free(match_data);
    pcre2_code_free(re);
}

/**
 * @brief Set the results of a wildcard match into named variables. wildparse(\<string>,\<pattern>,\<list of variable
 * names>)
 */
void fun_wildparse(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    int i, nqregs;
    char *t_args[NUM_ENV_VARS], **qregs;

    if (!wild_colored(fargs[1], fargs[0], t_args, NUM_ENV_VARS))
    {
        return;
    }

    nqregs = list2arr(&qregs, NUM_ENV_VARS, fargs[2], &SPACE_DELIM);

    for (i = 0; i < nqregs; i++)
    {
        if (qregs[i] && *qregs[i])
        {
            set_xvar(player, qregs[i], t_args[i]);
        }
    }

    /*
     * Need to free up allocated memory from the match.
     */

    for (i = 0; i < NUM_ENV_VARS; i++)
    {
        if (t_args[i])
        {
            XFREE(t_args[i]);
        }
    }

    XFREE(qregs);
}

/**
 * @brief Slurp a string into up to ten named variables ($0 - $9). REGPARSE, REGPARSEI
 *
 * Unlike regmatch(), this returns no value. regparse(string, pattern, named vars)
 */
void perform_regparse(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    int i, nqregs;
    int case_option;
    char **qregs;
    COLORED_TEXT colored;
    char *matchbuf = XMALLOC(LBUF_SIZE, "matchbuf");
    pcre2_code *re;
    pcre2_match_data *match_data;
    int errorcode;
    PCRE2_SIZE erroroffset;
    int subpatterns;
    case_option = Func_Mask(REG_CASELESS);

    remove_color_codes(fargs[1]);
    re = pcre2_compile((PCRE2_SPTR)fargs[1], PCRE2_ZERO_TERMINATED, case_option | regex_options(fargs[1], fargs[0]), &errorcode, &erroroffset, NULL);
    if (re == NULL)
    {
        /*
         * Matching error.
         */
        PCRE2_UCHAR buffer[256];
        pcre2_get_error_message(errorcode, buffer, sizeof(buffer));
        notify_quiet(player, (char *)buffer);
        XFREE(matchbuf);
        return;
    }

    match_data = pcre2_match_data_create_from_pattern(re, NULL);
    read_colored_text(&colored, fargs[0]);
    subpatterns = regex_search(re, colored.text, strlen(colored.text), 0, 0, match_data, REGEX_LIMIT);

    /*
     * If we had too many subpatterns for the offsets vector, set the
     * number to 1/3rd of the size of the offsets vector.
     */
    if (subpatterns == 0)
    {
        subpatterns = PCRE_MAX_OFFSETS / 3;
    }

    nqregs = list2arr(&qregs, NUM_ENV_VARS, fargs[2], &SPACE_DELIM);

    for (i = 0; i < nqregs; i++)
    {
        if (qregs[i] && *qregs[i])
        {
            if (subpatterns < 0 || !colored_capture(match_data, i, &colored, matchbuf))
            {
                set_xvar(player, qregs[i], NULL);
            }
            else
            {
                set_xvar(player, qregs[i], matchbuf);
            }
        }
    }

    free_colored_text(&colored);
    pcre2_match_data_free(match_data);
    pcre2_code_free(re);
    XFREE(qregs);
    XFREE(matchbuf);
}

/**
 * @brief Like grab() and graball(), but with a regexp pattern
 *
 * REGRAB, REGRABI. Derived from PennMUSH.
 */
void perform_regrab(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    COLORED_TEXT colored;
    Delim isep, osep;
    int case_option, all_option;
    char *r, *s, *bb_p;
    pcre2_code *re;
    pcre2_match_data *match_data;
    int errorcode;
    PCRE2_SIZE erroroffset;
    case_option = Func_Mask(REG_CASELESS);
    all_option = Func_Mask(REG_MATCH_ALL);

    if (all_option)
    {
        if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 2, 4, buff, bufc))
        {
            return;
        }

        if (!delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 3, &isep, DELIM_STRING))
        {
            return;
        }

        if (nfargs < 4)
        {
            XMEMCPY((&osep), (&isep), sizeof(Delim) - MAX_DELIM_LEN + 1 + (&isep)->len);
        }
        else
        {
            if (!delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 4, &osep, DELIM_STRING | DELIM_NULL | DELIM_CRLF))
            {
                return;
            }
        }
    }
    else
    {
        if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 2, 3, buff, bufc))
        {
            return;
        }

        if (!delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 3, &isep, DELIM_STRING))
        {
            return;
        }
    }

    bb_p = *bufc;

    remove_color_codes(fargs[1]);
    re = pcre2_compile((PCRE2_SPTR)fargs[1], PCRE2_ZERO_TERMINATED, case_option | regex_options(fargs[1], fargs[0]), &errorcode, &erroroffset, NULL);
    if (re == NULL)
    {
        /*
         * Matching error. Note difference from PennMUSH behavior:
         * Regular expression errors return 0, not #-1 with an error
         * message.
         */
        PCRE2_UCHAR buffer[256];
        pcre2_get_error_message(errorcode, buffer, sizeof(buffer));
        notify_quiet(player, (char *)buffer);
        return;
    }

    pcre2_jit_compile(re, PCRE2_JIT_COMPLETE);
    match_data = pcre2_match_data_create_from_pattern(re, NULL);

    read_colored_text(&colored, fargs[0]);
    s = trim_space_sep(colored.text, &isep);

    do
    {
        r = split_token(&s, &isep);

        if (regex_search(re, r, strlen(r), 0, 0, match_data, REGEX_LIMIT) >= 0)
        {
            if (*bufc != bb_p)
            {
                /*
                 * if true, all_option also
                 * * true
                 */
                print_separator(&osep, buff, bufc);
            }

            print_colored_part(&colored, r, strlen(r), buff, bufc);

            if (!all_option)
            {
                break;
            }
        }
    } while (s && !Too_Much_CPU());

    free_colored_text(&colored);
    pcre2_match_data_free(match_data);
    pcre2_code_free(re);
}

/**
 * @brief Return 0 or 1 depending on whether or not a regular expression matches a string
 *
 * If a third argument is specified, dump the results of a regexp pattern match into a set of arbitrary r()-registers.
 * REGMATCH, REGMATCHI regmatch(string, pattern, list of registers) If the number of matches exceeds the registers,
 * those bits are tossed out. If -1 is specified as a register number, the matching bit is tossed. Therefore, if the
 * list is "-1 0 3 5", the regexp $0 is tossed, and the regexp $1, $2, and $3 become r(0), r(3), and r(5),
 * respectively. PCRE modifications adapted from PennMUSH.
 */
void perform_regmatch(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    int case_option;
    int i, nqregs;
    char **qregs;
    COLORED_TEXT colored;
    pcre2_code *re;
    pcre2_match_data *match_data;
    int errorcode;
    PCRE2_SIZE erroroffset;
    int subpatterns;
    char tbuf[LBUF_SIZE];
    case_option = Func_Mask(REG_CASELESS);

    if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 2, 3, buff, bufc))
    {
        return;
    }

    remove_color_codes(fargs[1]);
    re = pcre2_compile((PCRE2_SPTR)fargs[1], PCRE2_ZERO_TERMINATED, case_option | regex_options(fargs[1], fargs[0]), &errorcode, &erroroffset, NULL);
    if (re == NULL)
    {
        /*
         * Matching error. Note difference from PennMUSH behavior:
         * Regular expression errors return 0, not #-1 with an error
         * message.
         */
        PCRE2_UCHAR buffer[256];
        pcre2_get_error_message(errorcode, buffer, sizeof(buffer));
        notify_quiet(player, (char *)buffer);
        XSAFELBCHR('0', buff, bufc);
        return;
    }

    match_data = pcre2_match_data_create_from_pattern(re, NULL);
    read_colored_text(&colored, fargs[0]);
    subpatterns = regex_search(re, colored.text, strlen(colored.text), 0, 0, match_data, REGEX_LIMIT);
    XSAFEBOOL(buff, bufc, (subpatterns >= 0));

    /*
     * If we had too many subpatterns for the offsets vector, set the
     * number to 1/3rd of the size of the offsets vector.
     */
    if (subpatterns == 0)
    {
        subpatterns = PCRE_MAX_OFFSETS / 3;
    }

    /*
     * If we don't have a third argument, we're done.
     */
    if (nfargs != 3)
    {
        free_colored_text(&colored);
        pcre2_match_data_free(match_data);
        pcre2_code_free(re);
        return;
    }

    /*
     * We need to parse the list of registers. Anything that we don't get
     * is assumed to be -1. If we didn't match, or the match went wonky,
     * then set the register to empty. Otherwise, fill the register with
     * the subexpression.
     */
    nqregs = list2arr(&qregs, NUM_ENV_VARS, fargs[2], &SPACE_DELIM);

    for (i = 0; i < nqregs; i++)
    {
        if (subpatterns < 0 || !colored_capture(match_data, i, &colored, tbuf))
        {
            set_register("perform_regmatch", qregs[i], NULL);
        }
        else
        {
            set_register("perform_regmatch", qregs[i], tbuf);
        }
    }

    free_colored_text(&colored);
    pcre2_match_data_free(match_data);
    pcre2_code_free(re);
    XFREE(qregs);
}

/**
 * @brief Much like while(), but operates on multiple lists ala mix().
 * until(eval_fn,cond_fn,list1,list2,compare_str,delim,output delim) The delimiter terminators are MANDATORY
 *
 * The termination condition is a REGEXP match (thus allowing this to be also used as 'eval until a termination
 * condition is NOT met').
 */
void fun_until(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    Delim isep, osep;
    dbref aowner1 = NOTHING, thing1 = NOTHING, aowner2 = NOTHING, thing2 = NOTHING;
    int aflags1 = 0, aflags2 = 0, anum1 = 0, anum2 = 0, alen1 = 0, alen2 = 0;
    ATTR *ap = NULL, *ap2 = NULL;
    char *atext1 = NULL, *atext2 = NULL, *atextbuf = NULL, *condbuf = NULL;
    char *cp[NUM_ENV_VARS], *os[NUM_ENV_VARS];
    int count[LBUF_SIZE / 2];
    int i = 0, is_exact_same = 0, is_same = 0, nwords = 0, lastn = 0, wc = 0;
    char *str = NULL, *dp = NULL, *savep = NULL, *bb_p = NULL;
    pcre2_code *re = NULL;
    pcre2_match_data *match_data = NULL;
    int errorcode;
    PCRE2_SIZE erroroffset;
    int subpatterns = 0;
    /*
     * We need at least 6 arguments. The last 2 args must be delimiters.
     */
    if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 6, 12, buff, bufc))
    {
        return;
    }

    if (!delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, nfargs - 1, &isep, DELIM_STRING))
    {
        return;
    }

    if (!delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, nfargs, &osep, DELIM_STRING | DELIM_NULL | DELIM_CRLF))
    {
        return;
    }

    lastn = nfargs - 4;

    /*
     * Our first and second args can be <obj>/<attr> or just <attr>. Use
     * them if we can access them, otherwise return an empty string.
     *
     * Note that for user-defined attributes, atr_str() returns a pointer to
     * a static, and that therefore we have to be careful about what
     * we're doing.
     */
    if (parse_attrib(player, fargs[0], &thing1, &anum1, 0))
    {
        if ((anum1 == NOTHING) || !(Good_obj(thing1)))
            ap = NULL;
        else
            ap = atr_num(anum1);
    }
    else
    {
        thing1 = player;
        ap = atr_str(fargs[0]);
    }

    if (!ap)
    {
        return;
    }

    /* The next call of atr_str() can change what ap points to */
    anum1 = ap->number;
    atext1 = atr_pget(thing1, anum1, &aowner1, &aflags1, &alen1);
    if (!*atext1 || !(See_attr(player, thing1, ap, aowner1, aflags1)))
    {
        XFREE(atext1);
        return;
    }

    if (parse_attrib(player, fargs[1], &thing2, &anum2, 0))
    {
        if ((anum2 == NOTHING) || !(Good_obj(thing2)))
            ap2 = NULL;
        else
            ap2 = atr_num(anum2);
    }
    else
    {
        thing2 = player;
        ap2 = atr_str(fargs[1]);
    }

    if (!ap2)
    {
        XFREE(atext1); /* we allocated this, remember? */
        return;
    }

    /*
     * If our evaluation and condition are the same, we can save
     * ourselves some time later. There are two possibilities: we have
     * the exact same obj/attr pair, or the attributes contain identical
     * text.
     */

    if ((thing1 == thing2) && (anum1 == ap2->number))
    {
        is_same = 1;
        is_exact_same = 1;
    }
    else
    {
        is_exact_same = 0;
        atext2 = atr_pget(thing2, ap2->number, &aowner2, &aflags2, &alen2);

        if (!*atext2 || !See_attr(player, thing2, ap2, aowner2, aflags2))
        {
            XFREE(atext1);
            XFREE(atext2);
            return;
        }

        if (!strcmp(atext1, atext2))
        {
            is_same = 1;
        }
        else
        {
            is_same = 0;
        }
    }

    /*
     * Make sure we have a valid regular expression.
     */

    re = pcre2_compile((PCRE2_SPTR)fargs[lastn + 1], PCRE2_ZERO_TERMINATED, regex_options(fargs[lastn + 1], NULL), &errorcode, &erroroffset, NULL);
    if (re == NULL)
    {
        /*
         * Return nothing on a bad match.
         */
        PCRE2_UCHAR buffer[256];
        pcre2_get_error_message(errorcode, buffer, sizeof(buffer));
        notify_quiet(player, (char *)buffer);
        XFREE(atext1);

        if (!is_exact_same)
        {
            XFREE(atext2);
        }

        return;
    }

    pcre2_jit_compile(re, PCRE2_JIT_COMPLETE);
    match_data = pcre2_match_data_create_from_pattern(re, NULL);

    atextbuf = XMALLOC(LBUF_SIZE, "atextbuf");

    if (!is_same)
    {
        condbuf = XMALLOC(LBUF_SIZE, "condbuf");
    }

    bb_p = *bufc;

    /*
     * Process the list one element at a time. We need to find out what
     * the longest list is; assume null-padding for shorter lists.
     */

    for (i = 0; i < NUM_ENV_VARS; i++)
    {
        cp[i] = NULL;
    }

    cp[2] = trim_space_sep(fargs[2], &isep);
    nwords = count[2] = countwords(cp[2], &isep);

    for (i = 3; i <= lastn; i++)
    {
        cp[i] = trim_space_sep(fargs[i], &isep);
        count[i] = countwords(cp[i], &isep);

        if (count[i] > nwords)
        {
            nwords = count[i];
        }
    }

    for (wc = 0; (wc < nwords) && (mushstate.func_invk_ctr < mushconf.func_invk_lim) && !Too_Much_CPU(); wc++)
    {
        for (i = 2; i <= lastn; i++)
        {
            if (count[i])
            {
                os[i - 2] = split_token(&cp[i], &isep);
            }
            else
            {
                os[i - 2] = 0;
            }
        }

        if (*bufc != bb_p)
        {
            print_separator(&osep, buff, bufc);
        }

        XMEMCPY(atextbuf, atext1, alen1);
        atextbuf[alen1] = 0;
        str = atextbuf;
        savep = *bufc;
        eval_expression_string(buff, bufc, player, caller, cause, EV_STRIP | EV_FCHECK | EV_EVAL, &str, &(os[0]), lastn - 1);

        if (!is_same)
        {
            XMEMCPY(atextbuf, atext2, alen2);
            atextbuf[alen2] = '\0';
            dp = savep = condbuf;
            str = atextbuf;
            eval_expression_string(condbuf, &dp, player, caller, cause, EV_STRIP | EV_FCHECK | EV_EVAL, &str, &(os[0]), lastn - 1);
        }

        char *plain = ansi_strip_ansi(savep);

        subpatterns = regex_search(re, plain, strlen(plain), 0, 0, match_data, REGEX_LIMIT);
        XFREE(plain);

        if (subpatterns >= 0)
        {
            break;
        }
    }

    pcre2_match_data_free(match_data);
    pcre2_code_free(re);
    XFREE(atext1);

    if (!is_exact_same)
    {
        XFREE(atext2);
    }

    XFREE(atextbuf);

    if (!is_same)
    {
        XFREE(condbuf);
    }
}

/**
 * @brief Grep (exact match), wildgrep (wildcard match), regrep (regexp match), and case-insensitive versions. (There
 * is no case-insensitive wildgrep, since all wildcard matches are caseless.)
 */
void perform_grep(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    int grep_type, caseless;
    pcre2_code *re = NULL;
    pcre2_match_data *match_data = NULL;
    int errorcode;
    PCRE2_SIZE erroroffset;
    char *patbuf, *patc, *attrib, *bb_p, *folded = NULL, *folded_pattern = NULL;
    int ca, aflags, alen;
    dbref thing, aowner, it;
    Delim osep;

    if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 3, 4, buff, bufc))
    {
        return;
    };

    if (!delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 4, &osep, DELIM_STRING | DELIM_NULL | DELIM_CRLF))
    {
        return;
    }

    grep_type = Func_Mask(REG_TYPE);
    caseless = Func_Mask(REG_CASELESS);
    const bool parents = Func_Mask(GREP_PARENT) != 0;
    it = match_thing(player, fargs[0]);

    if (!Good_obj(it))
    {
        XSAFENOMATCH(buff, bufc);
        return;
    }
    else if (!(Examinable(player, it)))
    {
        XSAFENOPERM(buff, bufc);
        return;
    }

    /*
     * Make sure there's an attribute and a pattern
     */

    if (!fargs[1] || !*fargs[1])
    {
        XSAFELBSTR("#-1 NO SUCH ATTRIBUTE", buff, bufc);
        return;
    }

    if (!fargs[2] || !*fargs[2])
    {
        XSAFELBSTR("#-1 INVALID GREP PATTERN", buff, bufc);
        return;
    }

    switch (grep_type)
    {
    case GREP_EXACT:
        if (caseless)
        {
            folded_pattern = XMALLOC(LBUF_SIZE * 2, "folded_pattern");
            folded = XMALLOC(LBUF_SIZE * 2, "folded");
            utf8_fold(fargs[2], folded_pattern, LBUF_SIZE * 2);
        }

        break;

    case GREP_REGEXP:
        re = pcre2_compile((PCRE2_SPTR)fargs[2], PCRE2_ZERO_TERMINATED, caseless | regex_options(fargs[2], NULL), &errorcode, &erroroffset, NULL);
        if (re == NULL)
        {
            PCRE2_UCHAR buffer[256];
            pcre2_get_error_message(errorcode, buffer, sizeof(buffer));
            notify_quiet(player, (char *)buffer);
            return;
        }

        pcre2_jit_compile(re, PCRE2_JIT_COMPLETE);
        match_data = pcre2_match_data_create_from_pattern(re, NULL);

        break;

    default:
        /*
         * No special set-up steps.
         */
        break;
    }

    bb_p = *bufc;
    patc = patbuf = XMALLOC(LBUF_SIZE, "patbuf");
    XSAFESPRINTF(patbuf, &patc, "#%d/%s", it, fargs[1]);
    olist_push();

    if (parse_attrib_wild(player, patbuf, &thing, parents, 0, 1, 1))
    {
        for (ca = olist_first(); (ca != NOTHING) && !Too_Much_CPU(); ca = olist_next())
        {
            attrib = parents ? atr_pget(thing, ca, &aowner, &aflags, &alen) : atr_get(thing, ca, &aowner, &aflags, &alen);

            /* The value can be that of another parent than the one that the player can read */
            if (parents && !See_attr(player, thing, atr_num(ca), aowner, aflags))
            {
                XFREE(attrib);
                continue;
            }

            if (folded)
            {
                utf8_fold(attrib, folded, LBUF_SIZE * 2);
            }

            if (((grep_type == GREP_EXACT) && (folded ? strstr(folded, folded_pattern) : strstr(attrib, fargs[2]))) || ((grep_type == GREP_WILD) && quick_wild(fargs[2], attrib)) || ((grep_type == GREP_REGEXP) && (regex_search(re, attrib, alen, 0, 0, match_data, REGEX_LIMIT) >= 0)))
            {
                if (*bufc != bb_p)
                {
                    print_separator(&osep, buff, bufc);
                }

                XSAFELBSTR((char *)(atr_num(ca))->name, buff, bufc);
            }

            XFREE(attrib);
        }
    }

    XFREE(patbuf);
    olist_pop();

    if (folded)
    {
        XFREE(folded);
        XFREE(folded_pattern);
    }

    if (re)
    {
        pcre2_match_data_free(match_data);
        pcre2_code_free(re);
    }
}

/*
 * ---------------------------------------------------------------------------
 * Grids.
 * gridmake(<rows>, <columns>[,<grid text>][,<col odelim>][,<row odelim>])
 * gridload(<grid text>[,<odelim for row elems>][,<odelim between rows>])
 * gridset(<y range>,<x range>,<value>[,<input sep for ranges>])
 * gridsize() - returns rows cols grid( , [,<odelim for row elems>][,<odelim
 * between rows>]) - whole grid grid(<y>,<x>) - show particular coordinate
 * grid(<y range>,<x range>[,<odelim for row elems>][,<odelim between rows>])
 */

/**
 * @brief Compile a regular expression. If it is wrong, tell the player why and return NULL, as regmatch()
 *
 * @param player  Who does it
 * @param pattern Pattern
 * @param options PCRE2_*
 * @param text    Text that will be compared
 */
static pcre2_code *compile_regexp(dbref player, const char *pattern, uint32_t options, const char *text)
{
    int error = 0;
    PCRE2_SIZE offset = 0;
    pcre2_code *re = pcre2_compile((PCRE2_SPTR)pattern, PCRE2_ZERO_TERMINATED, options | regex_options(pattern, text), &error, &offset, NULL);

    if (!re)
    {
        PCRE2_UCHAR message[SBUF_SIZE * 4];

        pcre2_get_error_message(error, message, sizeof(message));
        notify_quiet(player, (char *)message);
    }

    return re;
}

/** @brief isregexp(\<text>): is it a valid regular expression? */
void fun_isregexp(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    int error = 0;
    PCRE2_SIZE offset = 0;
    pcre2_code *re = pcre2_compile((PCRE2_SPTR)fargs[0], PCRE2_ZERO_TERMINATED, regex_options(fargs[0], NULL), &error, &offset, NULL);

    (void)player;
    (void)caller;
    (void)cause;
    (void)nfargs;
    (void)cargs;
    (void)ncargs;

    XSAFEBOOL(buff, bufc, re != NULL);
    pcre2_code_free(re);
}

/** @brief reglmatch(\<list>, \<regexp>[, \<delim>]): the place of the first word that matches. reglmatchall(): all of them */
void perform_reglmatch(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    const int flag = Func_Flags(fargs);
    const bool all = flag & REG_MATCH_ALL;
    Delim isep, osep;
    char *start = *bufc;
    int place = 1;

    if (!validate_list_args(((FUN *)fargs[-1])->name, buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 2, all ? 4 : 3, 3, DELIM_STRING, &isep))
    {
        return;
    }

    /* As matchall(): a space, and not the delimiter of the list */
    if (nfargs < 4)
    {
        osep = SPACE_DELIM;
    }
    else if (!delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 4, &osep, DELIM_STRING | DELIM_NULL | DELIM_CRLF))
    {
        return;
    }

    pcre2_code *re = compile_regexp(player, fargs[1], flag & REG_CASELESS, fargs[0]);

    if (re)
    {
        pcre2_jit_compile(re, PCRE2_JIT_COMPLETE);

        pcre2_match_data *match = pcre2_match_data_create_from_pattern(re, NULL);
        char *list = trim_space_sep(fargs[0], &isep);

        for (; list && !Too_Much_CPU(); place++)
        {
            char *word = split_token(&list, &isep);

            if (regex_search(re, word, strlen(word), 0, 0, match, REGEX_LIMIT) < 0)
            {
                continue;
            }

            if (*bufc != start)
            {
                print_separator(&osep, buff, bufc);
            }

            XSAFELTOS(buff, bufc, place, LBUF_SIZE);

            if (!all)
            {
                break;
            }
        }

        pcre2_match_data_free(match);
        pcre2_code_free(re);
    }

    if (!all && *bufc == start)
    {
        XSAFELBCHR('0', buff, bufc);
    }
}

/**
 * @brief reswitch(\<text>, \<regexp>, \<result>[, ...][, \<default>]): switch() with regular expressions. From PennMUSH
 *
 * The evaluator replaces `$0` to `$9` and `$<name>` in the result, as `#$`: what they give is not evaluated.
 */
void perform_reswitch(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    const int flag = Func_Flags(fargs);
    char *text = NULL, *end = NULL, *code = NULL, *save_token = mushstate.switch_token;
    REGEXP_TOKENS *save_regexp = mushstate.regexp_tokens;
    bool found = false;
    int i = 1;

    if (nfargs < 2)
    {
        return;
    }

    text = end = XTEXT(LBUF_SIZE, "text");
    code = fargs[0];
    eval_expression_string(text, &end, player, caller, cause, EV_STRIP | EV_FCHECK | EV_EVAL, &code, cargs, ncargs);
    mushstate.in_switch++;

    for (; i + 1 < nfargs && !Too_Much_CPU() && (!found || (flag & REG_MATCH_ALL)); i += 2)
    {
        char *pattern = XTEXT(LBUF_SIZE, "pattern");

        end = pattern;
        code = fargs[i];
        eval_expression_string(pattern, &end, player, caller, cause, EV_STRIP | EV_FCHECK | EV_EVAL, &code, cargs, ncargs);

        pcre2_code *re = compile_regexp(player, pattern, flag & REG_CASELESS, text);

        XFREE(pattern);

        if (!re)
        {
            continue;
        }

        pcre2_match_data *match = pcre2_match_data_create_from_pattern(re, NULL);

        if (regex_search(re, text, strlen(text), 0, 0, match, REGEX_LIMIT) >= 0)
        {
            REGEXP_TOKENS tokens = {match, player, cargs};

            found = true;
            mushstate.switch_token = text;
            set_regexp_tokens(&tokens);
            code = fargs[i + 1];
            eval_expression_string(buff, bufc, player, caller, cause, EV_STRIP | EV_FCHECK | EV_EVAL, &code, cargs, ncargs);
            set_regexp_tokens(save_regexp);
            mushstate.switch_token = save_token;
        }

        pcre2_match_data_free(match);
        pcre2_code_free(re);
    }

    if (!found && i < nfargs)
    {
        mushstate.switch_token = text;
        code = fargs[i];
        eval_expression_string(buff, bufc, player, caller, cause, EV_STRIP | EV_FCHECK | EV_EVAL, &code, cargs, ncargs);
        mushstate.switch_token = save_token;
    }

    mushstate.in_switch--;
    XFREE(text);
}

/**
 * @brief Replace $0 to $9 and $\<name> in the result of reswitch()
 *
 * Only in the text of this reswitch(): an attribute that it calls has its own arguments.
 *
 * @param dstr Text, on the $. Left on the last character of the token
 * @param buff   Buffer of the result
 * @param bufc   Where to write next in it
 * @param player Object that runs it
 * @param cargs  `%0` to `%9`
 * @return true if there was a token here
 */
bool eval_regexp_token(char *buff, char **bufc, dbref player, char *cargs[], char **dstr)
{
    const REGEXP_TOKENS *tokens = mushstate.regexp_tokens;
    char *name = *dstr + 1, *end = name;
    PCRE2_UCHAR *value = NULL;
    PCRE2_SIZE size = 0;

    if (!tokens || tokens->player != player || tokens->cargs != cargs)
    {
        return false;
    }

    if (isdigit((unsigned char)*name))
    {
        pcre2_substring_get_bynumber(tokens->match, (uint32_t)(*name - '0'), &value, &size);
    }
    else if (*name == '<' && (end = strchr(name, '>')) && end - name - 1 > 0 && end - name - 1 < SBUF_SIZE)
    {
        char group[SBUF_SIZE];

        XMEMCPY(group, name + 1, (size_t)(end - name - 1));
        group[end - name - 1] = '\0';
        pcre2_substring_get_byname(tokens->match, (PCRE2_SPTR)group, &value, &size);
    }
    else
    {
        return false;
    }

    /* A group that is not there gives nothing */
    if (value)
    {
        XSAFELBSTR((char *)value, buff, bufc);
        pcre2_substring_free(value);
    }

    *dstr = end;
    return true;
}

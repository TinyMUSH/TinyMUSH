/**
 * @file functions_vars_registers.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Q-register management functions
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
#include <string.h>
#include <pcre2.h>

/**
 * @brief Note that the registers changed
 *
 * restore_global_regs() does nothing if this number is the same as before. It must
 * never be used twice, even when the registers were replaced by new ones.
 */
static void registers_changed(void)
{
    static unsigned int changes = 0;
    mushstate.rdata->dirty = (int)++changes;
}

/**
 * @brief Set a global register
 *
 * @param funcname Name of the caller, for the memory tracking
 * @param name     Name of the register, one character or more
 * @param data     Value. An empty one removes a register with a long name
 * @return Length of the value, -1 if the name is not valid, -2 if there are too many registers
 */
int set_register(const char *funcname, char *name, char *data)
{
    /*
     * Return number of characters set. -1 indicates a name error. -2
     * indicates that a limit was exceeded.
     */
    int i, regnum, len, a_size, *tmp_lens;
    char *p, **tmp_regs;

    if (!name || !*name)
    {
        return -1;
    }

    if (name[1] == '\0')
    {
        /*
         * Single-letter q-register. We allocate these either as a
         * block of 10 or a block of 36. (Most code won't go beyond
         * %q0-%q9, especially legacy code which predates the larger
         * number of global registers.)
         */
        regnum = qidx_chartab((unsigned char)*name);

        if ((regnum < 0) || (regnum >= mushconf.max_global_regs))
        {
            return -1;
        }

        /*
         * Check to see if we're just clearing. If we're clearing a
         * register that doesn't exist, then we do nothing. Otherwise
         * we wipe out the data.
         */

        if (!data || !*data)
        {
            if (!mushstate.rdata || !mushstate.rdata->q_alloc || (regnum >= mushstate.rdata->q_alloc))
            {
                return 0;
            }

            if (mushstate.rdata->q_regs[regnum])
            {
                XFREE(mushstate.rdata->q_regs[regnum]);
                mushstate.rdata->q_regs[regnum] = NULL;
                mushstate.rdata->q_lens[regnum] = 0;
                registers_changed();
            }

            return 0;
        }

        /*
         * We're actually setting a register. Take care of allocating
         * space first.
         */

        if (!mushstate.rdata)
        {
            mushstate.rdata = (GDATA *)XMALLOC(sizeof(GDATA), funcname);
            mushstate.rdata->q_alloc = mushstate.rdata->xr_alloc = 0;
            mushstate.rdata->q_regs = mushstate.rdata->x_names = mushstate.rdata->x_regs = NULL;
            mushstate.rdata->q_lens = mushstate.rdata->x_lens = NULL;
            mushstate.rdata->dirty = 0;
        }

        if (!mushstate.rdata->q_alloc)
        {
            a_size = (regnum < 10) ? 10 : mushconf.max_global_regs;
            mushstate.rdata->q_alloc = a_size;
            mushstate.rdata->q_regs = XCALLOC(a_size, sizeof(char *), "mushstate.rdata->q_regs");
            mushstate.rdata->q_lens = XCALLOC(a_size, sizeof(int), "mushstate.rdata->q_lens");
            mushstate.rdata->q_alloc = a_size;
        }
        else if (regnum >= mushstate.rdata->q_alloc)
        {
            a_size = mushconf.max_global_regs;
            tmp_regs = XREALLOC(mushstate.rdata->q_regs, a_size * sizeof(char *), "tmp_regs");
            tmp_lens = XREALLOC(mushstate.rdata->q_lens, a_size * sizeof(int), "tmp_lens");
            XMEMSET(&tmp_regs[mushstate.rdata->q_alloc], (int)0, (a_size - mushstate.rdata->q_alloc) * sizeof(char *));
            XMEMSET(&tmp_lens[mushstate.rdata->q_alloc], (int)0, (a_size - mushstate.rdata->q_alloc) * sizeof(int));
            mushstate.rdata->q_regs = tmp_regs;
            mushstate.rdata->q_lens = tmp_lens;
            mushstate.rdata->q_alloc = a_size;
        }

        /*
         * Set it.
         */

        if (!mushstate.rdata->q_regs[regnum])
        {
            mushstate.rdata->q_regs[regnum] = XMALLOC(LBUF_SIZE, "mushstate.rdata->q_regs[regnum]");
        }

        len = strlen(data);
        XMEMCPY(mushstate.rdata->q_regs[regnum], data, len + 1);
        mushstate.rdata->q_lens[regnum] = len;
        registers_changed();
        return len;
    }

    /*
     * We have an arbitrarily-named register. Check for data-clearing
     * first, since that's easier.
     */

    if (!data || !*data)
    {
        if (!mushstate.rdata || !mushstate.rdata->xr_alloc)
        {
            return 0;
        }

        for (p = name; *p; p++)
        {
            *p = tolower(*p);
        }

        for (i = 0; i < mushstate.rdata->xr_alloc; i++)
        {
            if (mushstate.rdata->x_names[i] && !strcmp(name, mushstate.rdata->x_names[i]))
            {
                if (mushstate.rdata->x_regs[i])
                {
                    XFREE(mushstate.rdata->x_names[i]);
                    mushstate.rdata->x_names[i] = NULL;
                    XFREE(mushstate.rdata->x_regs[i]);
                    mushstate.rdata->x_regs[i] = NULL;
                    mushstate.rdata->x_lens[i] = 0;
                    registers_changed();
                    return 0;
                }
                else
                {
                    return 0;
                }
            }
        }

        return 0; /* register unset, so just return */
    }

    /*
     * Check for a valid name. We enforce names beginning with a letter,
     * in case we want to do something special with naming conventions at
     * some later date. We also limit the characters than can go into a
     * name.
     */

    if (strlen(name) >= SBUF_SIZE)
    {
        return -1;
    }

    if (!isalpha(*name))
    {
        return -1;
    }

    for (p = name; *p; p++)
    {
        if (isalnum(*p) || (*p == '_') || (*p == '-') || (*p == '.') || (*p == '#'))
        {
            *p = tolower(*p);
        }
        else
        {
            return -1;
        }
    }

    len = strlen(data);

    /*
     * If we have no existing data, life is easy; just set it.
     */

    if (!mushstate.rdata)
    {
        mushstate.rdata = (GDATA *)XMALLOC(sizeof(GDATA), (funcname));
        mushstate.rdata->q_alloc = mushstate.rdata->xr_alloc = 0;
        mushstate.rdata->q_regs = mushstate.rdata->x_names = mushstate.rdata->x_regs = NULL;
        mushstate.rdata->q_lens = mushstate.rdata->x_lens = NULL;
        mushstate.rdata->dirty = 0;
    }

    if (!mushstate.rdata->xr_alloc)
    {
        a_size = NUM_ENV_VARS;
        mushstate.rdata->x_names = XCALLOC(a_size, sizeof(char *), "mushstate.rdata->x_names");
        mushstate.rdata->x_regs = XCALLOC(a_size, sizeof(char *), "mushstate.rdata->x_regs");
        mushstate.rdata->x_lens = XCALLOC(a_size, sizeof(int), "mushstate.rdata->x_lens");
        mushstate.rdata->xr_alloc = a_size;
        mushstate.rdata->x_names[0] = XMALLOC(SBUF_SIZE, "mushstate.rdata->x_names[0]");
        XSTRCPY(mushstate.rdata->x_names[0], name);
        mushstate.rdata->x_regs[0] = XMALLOC(LBUF_SIZE, "mushstate.rdata->x_regs[0]");
        XMEMCPY(mushstate.rdata->x_regs[0], data, len + 1);
        mushstate.rdata->x_lens[0] = len;
        registers_changed();
        return len;
    }

    /*
     * Search for an existing entry to replace.
     */

    for (i = 0; i < mushstate.rdata->xr_alloc; i++)
    {
        if (mushstate.rdata->x_names[i] && !strcmp(name, mushstate.rdata->x_names[i]))
        {
            XMEMCPY(mushstate.rdata->x_regs[i], data, len + 1);
            mushstate.rdata->x_lens[i] = len;
            registers_changed();
            return len;
        }
    }

    /*
     * Check for an empty cell to insert into.
     */

    for (i = 0; i < mushstate.rdata->xr_alloc; i++)
    {
        if (mushstate.rdata->x_names[i] == NULL)
        {
            mushstate.rdata->x_names[i] = XMALLOC(SBUF_SIZE, "mushstate.rdata->x_names[i]");
            XSTRCPY(mushstate.rdata->x_names[i], name);

            if (!mushstate.rdata->x_regs[i]) /* should never happen */
                mushstate.rdata->x_regs[i] = XMALLOC(LBUF_SIZE, "mushstate.rdata->x_regs[i]");

            XMEMCPY(mushstate.rdata->x_regs[i], data, len + 1);
            mushstate.rdata->x_lens[i] = len;
            registers_changed();
            return len;
        }
    }

    /*
     * Oops. We're out of room in our existing array. Go allocate more
     * space, unless we're at our limit.
     */
    regnum = mushstate.rdata->xr_alloc;
    a_size = regnum + NUM_ENV_VARS;

    if (a_size > mushconf.register_limit)
    {
        a_size = mushconf.register_limit;

        if (a_size <= regnum)
        {
            return -2;
        }
    }

    tmp_regs = (char **)XREALLOC(mushstate.rdata->x_names, a_size * sizeof(char *), "tmp_regs");
    mushstate.rdata->x_names = tmp_regs;
    tmp_regs = (char **)XREALLOC(mushstate.rdata->x_regs, a_size * sizeof(char *), "tmp_regs");
    mushstate.rdata->x_regs = tmp_regs;
    tmp_lens = (int *)XREALLOC(mushstate.rdata->x_lens, a_size * sizeof(int), "tmp_lens");
    mushstate.rdata->x_lens = tmp_lens;
    XMEMSET(&mushstate.rdata->x_names[mushstate.rdata->xr_alloc], (int)0, (a_size - mushstate.rdata->xr_alloc) * sizeof(char *));
    XMEMSET(&mushstate.rdata->x_regs[mushstate.rdata->xr_alloc], (int)0, (a_size - mushstate.rdata->xr_alloc) * sizeof(char *));
    XMEMSET(&mushstate.rdata->x_lens[mushstate.rdata->xr_alloc], (int)0, (a_size - mushstate.rdata->xr_alloc) * sizeof(int));
    mushstate.rdata->xr_alloc = a_size;
    /*
     * Now we know we can insert into the first empty.
     */
    mushstate.rdata->x_names[regnum] = XMALLOC(SBUF_SIZE, "mushstate.rdata->x_names[regnum]");
    XSTRCPY(mushstate.rdata->x_names[regnum], name);
    mushstate.rdata->x_regs[regnum] = XMALLOC(LBUF_SIZE, "mushstate.rdata->x_regs[regnum]");
    XMEMCPY(mushstate.rdata->x_regs[regnum], data, len + 1);
    mushstate.rdata->x_lens[regnum] = len;
    registers_changed();
    return len;
}

/**
 * @brief Value of a register
 *
 * @param g Registers
 * @param r Name of the register. It can be changed to lower case
 * @return The value, or NULL
 */
static char *get_register(GDATA *g, char *r)
{
    /*
     * Given a pointer to a register data structure, and the name of a
     * register, return a pointer to the string value of that register.
     * This may modify r, turning it lowercase.
     */
    int regnum;
    char *p;

    if (!g || !r || !*r)
    {
        return NULL;
    }

    if (r[1] == '\0')
    {
        regnum = qidx_chartab((unsigned char)r[0]);

        if ((regnum < 0) || (regnum >= mushconf.max_global_regs))
        {
            return NULL;
        }
        else if ((g->q_alloc > regnum) && g->q_regs[regnum])
        {
            return g->q_regs[regnum];
        }

        return NULL;
    }

    if (!g->xr_alloc)
    {
        return NULL;
    }

    for (p = r; *p; p++)
    {
        *p = tolower(*p);
    }

    for (regnum = 0; regnum < g->xr_alloc; regnum++)
    {
        if (g->x_names[regnum] && !strcmp(r, g->x_names[regnum]))
        {
            if (g->x_regs[regnum])
            {
                return g->x_regs[regnum];
            }

            return NULL;
        }
    }

    return NULL;
}

/** @brief setq(\<register>,\<value>[,...]): set registers */
void fun_setq(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    int result, count, i;

    if (nfargs < 2)
    {
        XSAFESPRINTF(buff, bufc, "#-1 FUNCTION (SETQ) EXPECTS AT LEAST 2 ARGUMENTS BUT GOT %d", nfargs);
        return;
    }

    if (nfargs % 2 != 0)
    {
        XSAFESPRINTF(buff, bufc, "#-1 FUNCTION (SETQ) EXPECTS AN EVEN NUMBER OF ARGUMENTS BUT GOT %d", nfargs);
        return;
    }

    if (nfargs > MAX_NFARGS - 2)
    {
        /*
         * Prevent people from doing something dumb by providing this
         * too many arguments and thus having the fifteenth register
         * contain the remaining args. Cut them off at the
         * fourteenth.
         */
        XSAFESPRINTF(buff, bufc, "#-1 FUNCTION (SETQ) EXPECTS NO MORE THAN %d ARGUMENTS BUT GOT %d", MAX_NFARGS - 2, nfargs);
        return;
    }

    if (nfargs == 2)
    {
        result = set_register("fun_setq", fargs[0], fargs[1]);

        if (result == -1)
        {
            XSAFELBSTR("#-1 INVALID GLOBAL REGISTER", buff, bufc);
        }
        else if (result == -2)
        {
            XSAFELBSTR("#-1 REGISTER LIMIT EXCEEDED", buff, bufc);
        }

        return;
    }

    count = 0;

    for (i = 0; i < nfargs; i += 2)
    {
        result = set_register("fun_setq", fargs[i], fargs[i + 1]);

        if (result < 0)
        {
            count++;
        }
    }

    if (count > 0)
    {
        XSAFESPRINTF(buff, bufc, "#-1 ENCOUNTERED %d ERRORS", count);
    }
}

/** @brief setr(\<register>,\<value>): set a register, and return the value */
void fun_setr(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    int result;
    result = set_register("fun_setr", fargs[0], fargs[1]);

    if (result == -1)
    {
        XSAFELBSTR("#-1 INVALID GLOBAL REGISTER", buff, bufc);
    }
    else if (result == -2)
    {
        XSAFELBSTR("#-1 REGISTER LIMIT EXCEEDED", buff, bufc);
    }
    else if (result > 0)
    {
        XSAFESTRNCAT(buff, bufc, fargs[1], result, LBUF_SIZE);
    }
}

/** @brief unsetq([&lt;register&gt;...]): clear some registers, or all of them */
void fun_unsetq(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    const bool all = !nfargs || (nfargs == 1 && !*fargs[0]);

    for (int i = 0; !all && i < nfargs; i++)
    {
        set_register("fun_unsetq", fargs[i], "");
    }

    if (!all || !mushstate.rdata)
    {
        return;
    }

    for (int i = 0; i < mushstate.rdata->q_alloc; i++)
    {
        XFREE(mushstate.rdata->q_regs[i]);
        mushstate.rdata->q_regs[i] = NULL;
        mushstate.rdata->q_lens[i] = 0;
    }

    for (int i = 0; i < mushstate.rdata->xr_alloc; i++)
    {
        XFREE(mushstate.rdata->x_names[i]);
        XFREE(mushstate.rdata->x_regs[i]);
        mushstate.rdata->x_names[i] = mushstate.rdata->x_regs[i] = NULL;
        mushstate.rdata->x_lens[i] = 0;
    }

    registers_changed();
}

/**
 * @brief Write the value of a global register
 *
 * @param regname Name of the register
 * @param buff    Buffer of the result
 * @param bufc    Where to write next in it
 */
static void read_register(char *regname, char *buff, char **bufc)
{
    int regnum;
    char *p;

    if (regname[1] == '\0')
    {
        regnum = qidx_chartab((unsigned char)*regname);

        if ((regnum < 0) || (regnum >= mushconf.max_global_regs))
        {
            XSAFELBSTR("#-1 INVALID GLOBAL REGISTER", buff, bufc);
        }
        else
        {
            if (mushstate.rdata && (mushstate.rdata->q_alloc > regnum) && mushstate.rdata->q_regs[regnum])
            {
                XSAFESTRNCAT(buff, bufc, mushstate.rdata->q_regs[regnum], mushstate.rdata->q_lens[regnum], LBUF_SIZE);
            }
        }

        return;
    }

    if (!mushstate.rdata || !mushstate.rdata->xr_alloc)
    {
        return;
    }

    for (p = regname; *p; p++)
    {
        *p = tolower(*p);
    }

    for (regnum = 0; regnum < mushstate.rdata->xr_alloc; regnum++)
    {
        if (mushstate.rdata->x_names[regnum] && !strcmp(regname, mushstate.rdata->x_names[regnum]))
        {
            if (mushstate.rdata->x_regs[regnum])
            {
                XSAFESTRNCAT(buff, bufc, mushstate.rdata->x_regs[regnum], mushstate.rdata->x_lens[regnum], LBUF_SIZE);
                return;
            }
        }
    }
}

/** @brief r(\<register>): value of a register */
void fun_r(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    read_register(fargs[0], buff, bufc);
}

/** @brief List all the non-empty q-registers */
void fun_lregs(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    int i;
    GDATA *g;
    char *bb_p;

    if (!mushstate.rdata)
    {
        return;
    }

    bb_p = *bufc;
    g = mushstate.rdata;

    for (i = 0; i < g->q_alloc; i++)
    {
        if (g->q_regs[i] && *(g->q_regs[i]))
        {
            if (*bufc != bb_p)
            {
                print_separator(&SPACE_DELIM, buff, bufc);
            }

            XSAFELBCHR(qidx_str(i), buff, bufc);
        }
    }

    for (i = 0; i < g->xr_alloc; i++)
    {
        if (g->x_names[i] && *(g->x_names[i]) && g->x_regs[i] && *(g->x_regs[i]))
        {
            if (*bufc != bb_p)
            {
                print_separator(&SPACE_DELIM, buff, bufc);
            }

            XSAFELBSTR(g->x_names[i], buff, bufc);
        }
    }
}

/**
 * @brief Set the results of a wildcard match into the global registers. wildmatch(\<string>,\<wildcard
 * pattern>,\<register list>)
 */
void fun_wildmatch(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    int i, nqregs;
    char *t_args[NUM_ENV_VARS], **qregs; /* %0-%9 is limiting */

    if (!wild_colored(fargs[1], fargs[0], t_args, NUM_ENV_VARS))
    {
        XSAFELBCHR('0', buff, bufc);
        return;
    }

    XSAFELBCHR('1', buff, bufc);
    /*
     * Parse the list of registers. Anything that we don't get is assumed
     * to be -1. Fill them in.
     */
    nqregs = list2arr(&qregs, NUM_ENV_VARS, fargs[2], &SPACE_DELIM);

    for (i = 0; i < nqregs; i++)
    {
        set_register("fun_wildmatch", qregs[i], t_args[i]);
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
 * @brief Set the contents of a list into a named list of global registers qvars(\<register list>,\<list of
 * elements>[,\<input delim>])
 */
void fun_qvars(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    int i, nqregs, n_elems;
    char **qreg_names, **elems;
    char *varlist, *elemlist;
    Delim isep;

    if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 2, 3, buff, bufc))
    {
        return;
    }

    if (!delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 3, &isep, DELIM_STRING))
    {
        return;
    }

    if (!fargs[0] || !*fargs[0] || !fargs[1] || !*fargs[1])
    {
        return;
    }

    varlist = XMALLOC(LBUF_SIZE, "varlist");
    XSTRCPY(varlist, fargs[0]);
    nqregs = list2arr(&qreg_names, LBUF_SIZE / 2, varlist, &SPACE_DELIM);

    if (nqregs == 0)
    {
        XFREE(varlist);
        XFREE(qreg_names);
        return;
    }

    elemlist = XMALLOC(LBUF_SIZE, "elemlist");
    XSTRCPY(elemlist, fargs[1]);
    n_elems = list2arr(&elems, LBUF_SIZE / 2, elemlist, &isep);

    if (n_elems != nqregs)
    {
        XSAFELBSTR("#-1 LISTS MUST BE OF EQUAL SIZE", buff, bufc);
        XFREE(varlist);
        XFREE(elemlist);
        XFREE(qreg_names);
        XFREE(elems);
        return;
    }

    for (i = 0; i < n_elems; i++)
    {
        set_register("fun_qvars", qreg_names[i], elems[i]);
    }

    XFREE(varlist);
    XFREE(elemlist);
    XFREE(qreg_names);
    XFREE(elems);
}

/**
 * @brief "Safe" substitution using $name$ dollar-variables
 *
 * Can specify beginning and ending variable markers.
 */
void fun_qsub(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    char *nextp, *strp;
    Delim bdelim, edelim;

    if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 0, 3, buff, bufc))
    {
        return;
    }

    if (!fargs[0] || !*fargs[0])
    {
        return;
    }

    if (!delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 2, &bdelim, DELIM_STRING))
    {
        return;
    }

    if (!delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 3, &edelim, DELIM_STRING))
    {
        return;
    }

    /*
     * Defaulted space delims are actually $
     */
    if ((bdelim.len == 1) && (bdelim.str[0] == ' '))
    {
        bdelim.str[0] = '$';
    }

    if ((edelim.len == 1) && (edelim.str[0] == ' '))
    {
        edelim.str[0] = '$';
    }

    nextp = fargs[0];

    while (nextp && ((strp = split_token(&nextp, &bdelim)) != NULL))
    {
        XSAFELBSTR(strp, buff, bufc);

        if (nextp)
        {
            strp = split_token(&nextp, &edelim);

            if (*strp)
            {
                read_register(strp, buff, bufc);
            }
        }
    }
}

/**
 * @brief Read the first argument of nofx()
 *
 * @param lstr Letters, one for each type of side effect
 * @return FN_* bits, or -1 if a letter is not known
 */
static int calc_limitmask(char *lstr)
{
    char *p;
    int lmask = 0;

    for (p = lstr; *p; p++)
    {
        switch (*p)
        {
        case 'd':
        case 'D':
            lmask |= FN_DBFX;
            break;

        case 'q':
        case 'Q':
            lmask |= FN_QFX;
            break;

        case 'o':
        case 'O':
            lmask |= FN_OUTFX;
            break;

        case 'v':
        case 'V':
            lmask |= FN_VARFX;
            break;

        case 's':
        case 'S':
            lmask |= FN_STACKFX;
            break;

        case ' ':
            /*
             * ignore spaces
             */
            /*
             * EMPTY
             */
            break;

        default:
            return -1;
        }
    }

    return lmask;
}

/** @brief nofx(\<types>,\<text>): evaluate a text without some side effects */
void fun_nofx(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    int save_state, lmask;
    char *str;
    lmask = calc_limitmask(fargs[0]);

    if (lmask == -1)
    {
        XSAFESTRNCAT(buff, bufc, "#-1 INVALID LIMIT", 17, LBUF_SIZE);
        return;
    }

    save_state = mushstate.f_limitmask;
    mushstate.f_limitmask |= lmask;
    str = fargs[1];
    eval_expression_string(buff, bufc, player, caller, cause, EV_FCHECK | EV_STRIP | EV_EVAL, &str, cargs, ncargs);
    mushstate.f_limitmask = save_state;
}

/**
 * @brief Is this word in the list? Upper and lower case are the same
 *
 * @param word        Word
 * @param list        List
 * @param list_length How many words it has
 * @return 1 or 0
 */
static char is_in_array(char *word, char **list, int list_length)
{
    int n;

    for (n = 0; n < list_length; n++)
        if (!strcasecmp(word, list[n]))
        {
            return 1;
        }

    return 0;
}

/**
 * @brief Give registers the value they have in another set
 *
 * @param from  Set of registers, NULL to clear the registers
 * @param names Names of the registers, separated by spaces
 */
static void copy_registers(GDATA *from, char *names)
{
    char *list = XMALLOC(LBUF_SIZE, "call_list");
    char **regs = NULL;
    int nregs = 0;

    XSTRCPY(list, names);
    nregs = list2arr(&regs, LBUF_SIZE / 2, list, &SPACE_DELIM);

    for (int i = 0; i < nregs; i++)
    {
        set_register("fun_ucall", regs[i], get_register(from, regs[i]));
    }

    XFREE(list);
    XFREE(regs);
}

/**
 * @brief Keep only the registers to pass to the called code
 *
 * @param preserve Registers of the caller
 * @param which    Empty for none, "\@_" for all, "\@_ names" for all but these, or the names
 */
static void ucall_pass_registers(GDATA *preserve, char *which)
{
    if (!strcmp(which, "@_"))
    {
        return;
    }

    if (!strncmp(which, "@_ ", 3) && which[3])
    {
        copy_registers(NULL, which + 3);
        return;
    }

    free_gdata(mushstate.rdata);
    mushstate.rdata = NULL;

    if (*which)
    {
        copy_registers(preserve, which);
    }
}

/**
 * @brief Find the code to call
 *
 * @param player Object that calls
 * @param what   `[<object>/]<attribute>`, or `#lambda/<code>`
 * @param thing  Receives the object that has the code
 * @param aflags Receives the flags of the attribute
 * @return char* Code, to be freed, or NULL if there is none or it is not visible
 */
static char *ucall_find_text(dbref player, char *what, dbref *thing, int *aflags)
{
    dbref aowner = NOTHING;
    ATTR *ap = NULL;
    char *atext = NULL;
    int anum = 0, alen = 0;

    *aflags = 0;

    if (string_prefix(what, "#lambda/"))
    {
        *thing = player;
        atext = XMALLOC(LBUF_SIZE, "lambda.atext");
        XSTRCPY(atext, what + 8);
        return atext;
    }

    if (!parse_attrib(player, what, thing, &anum, 0))
    {
        *thing = player;
        ap = atr_str(what);
    }
    else if ((anum != NOTHING) && Good_obj(*thing))
    {
        ap = atr_num(anum);
    }

    if (!ap)
    {
        return NULL;
    }

    atext = atr_pget(*thing, ap->number, &aowner, aflags, &alen);

    if (!*atext || !See_attr(player, *thing, ap, aowner, *aflags))
    {
        XFREE(atext);
        return NULL;
    }

    return atext;
}

/**
 * @brief Put back the registers that had a value, except some of them
 *
 * The registers that had no value keep the one they have now.
 *
 * @param preserve Registers of the caller
 * @param except   Names of the registers to leave, NULL for none
 */
static void ucall_restore_except(GDATA *preserve, char *except)
{
    char *list = NULL, **regs = NULL;
    char qname[2] = "";
    int nregs = 0;

    if (!preserve)
    {
        return;
    }

    if (except)
    {
        list = XMALLOC(LBUF_SIZE, "call_list");
        XSTRCPY(list, except);
        nregs = list2arr(&regs, LBUF_SIZE / 2, list, &SPACE_DELIM);
    }

    for (int i = 0; i < preserve->q_alloc; i++)
    {
        qname[0] = qidx_str(i);

        if (preserve->q_regs[i] && *preserve->q_regs[i] && !(except && is_in_array(qname, regs, nregs)))
        {
            set_register("fun_ucall", qname, preserve->q_regs[i]);
        }
    }

    for (int i = 0; i < preserve->xr_alloc; i++)
    {
        char *name = preserve->x_names[i], *value = preserve->x_regs[i];

        if (name && *name && value && *value && !(except && is_in_array(name, regs, nregs)))
        {
            set_register("fun_ucall", name, value);
        }
    }

    if (except)
    {
        XFREE(list);
        XFREE(regs);
    }
}

/**
 * @brief Restore the registers of the caller after the call
 *
 * @param preserve Registers of the caller, freed here
 * @param which    Empty for none, "\@_" for those that had a value, "\@_ names" for the
 *                 same but these, "\@_!" for all, "\@_! names" for all but these, or the names
 */
static void ucall_restore_registers(GDATA *preserve, char *which)
{
    if (!strcmp(which, "@_!"))
    {
        restore_global_regs("fun_ucall.restore", preserve);
        return;
    }

    if (!strncmp(which, "@_! ", 4))
    {
        /*
         * Go back to the original registers, then add the new values of those named
         */
        GDATA *changed = mushstate.rdata;

        mushstate.rdata = preserve;
        copy_registers(changed, which + 4);
        free_gdata(changed);
        return;
    }

    if (!strcmp(which, "@_"))
    {
        ucall_restore_except(preserve, NULL);
    }
    else if (!strncmp(which, "@_ ", 3))
    {
        ucall_restore_except(preserve, which + 3);
    }
    else if (*which)
    {
        copy_registers(preserve, which);
    }

    free_gdata(preserve);
}

/**
 * @brief Evaluate the code, with the trace of its attribute
 *
 * @param obj    Object that runs the code
 * @param aflags Flags of the attribute
 * @param args   Arguments of the code
 * @param nargs  Number of arguments
 * @param buff   Buffer of the result
 * @param bufc   Where to write next in it
 * @param player Object that runs it
 * @param cause  Object that started everything
 * @param atext  Text to evaluate
 */
static void ucall_run(char *buff, char **bufc, dbref obj, dbref player, dbref cause, char *atext, int aflags, char *args[], int nargs)
{
    bool trace = !Trace(obj) && (aflags & AF_TRACE);
    char *str = atext;

    if (trace)
    {
        s_Trace(obj);
    }

    eval_expression_string(buff, bufc, obj, player, cause, EV_FCHECK | EV_EVAL, &str, (nargs > 0) ? args : NULL, nargs);

    if (trace)
    {
        c_Trace(obj);
    }
}

/**
 * @brief ucall() and sandbox(): call an attribute with a choice of registers
 *
 * ucall(\<pass>, \<restore>, \<what>[, \<args>])
 * sandbox(\<object>, \<limits>, \<pass>, \<restore>, \<what>[, \<args>])
 */
void handle_ucall(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    /*
     * sandbox() has two more arguments, before those of ucall(): the object and the limits
     */
    bool sandbox = Is_Func(UCALL_SANDBOX);
    int first = sandbox ? 2 : 0;
    char **args = fargs + first;
    int nargs = nfargs - first;
    int save_state = mushstate.f_limitmask, aflags = 0;
    dbref thing = NOTHING, obj = NOTHING;
    GDATA *preserve = NULL;
    char *atext = NULL;

    if (nargs < 3)
    {
        XSAFESTRNCAT(buff, bufc, "#-1 TOO FEW ARGUMENTS", 21, LBUF_SIZE);
        return;
    }

    if (sandbox)
    {
        int lmask = calc_limitmask(fargs[1]);

        if (lmask == -1)
        {
            XSAFESTRNCAT(buff, bufc, "#-1 INVALID LIMIT", 17, LBUF_SIZE);
            return;
        }

        mushstate.f_limitmask |= lmask;
    }

    preserve = save_global_regs("fun_ucall.save");
    ucall_pass_registers(preserve, Eat_Spaces(args[0]));
    atext = ucall_find_text(player, args[2], &thing, &aflags);

    if (atext)
    {
        obj = sandbox ? match_thing(player, fargs[0]) : thing;

        if (sandbox && Cannot_Objeval(player, obj))
        {
            obj = player;
        }

        ucall_run(buff, bufc, obj, player, cause, atext, aflags, args + 3, nargs - 3);
        XFREE(atext);
        ucall_restore_registers(preserve, Eat_Spaces(args[1]));
    }
    else
    {
        /*
         * Nothing to call: leave everything as it was
         */
        restore_global_regs("fun_ucall.restore", preserve);
    }

    mushstate.f_limitmask = save_state;
}


/**
 * @file functions_vars_grids.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Grid data structure functions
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

/**
 * @brief Read the number of a row or of a column
 *
 * @param text	Number, from 1
 * @return Index from 0, -1 if it cannot be the number of a row
 */
static int grid_index(const char *text)
{
    long number = strtol(text, (char **)NULL, 10);

    return ((number < 1) || (number > INT_MAX)) ? -1 : (int)(number - 1);
}

/**
 * @brief Put a text in a cell of a grid. An empty text empties the cell.
 *
 * @param ogp  Grid
 * @param row  Row, from 0
 * @param col  Column, from 0
 * @param text Text
 */
static void grid_put(OBJGRID *ogp, int row, int col, const char *text)
{
    XFREE(ogp->data[row][col]);
    ogp->data[row][col] = (text && *text) ? XSTRDUP(text, "gp->data[gr][gc]") : NULL;
}

/**
 * @brief Free the grid of an object
 *
 * @param thing Object
 * @param ogp   Its grid, or NULL
 */
static void grid_free(dbref thing, OBJGRID *ogp)
{
    int r, c;

    if (ogp)
    {
        for (r = 0; r < ogp->rows; r++)
        {
            for (c = 0; c < ogp->cols; c++)
            {
                if (ogp->data[r][c] != NULL)
                {
                    XFREE(ogp->data[r][c]);
                }
            }

            XFREE(ogp->data[r]);
        }

        nhashdelete(thing, &mushstate.objgrid_htab);
        XFREE(ogp->data);
        XFREE(ogp);
    }
}

/**
 * @brief gridmake(\<rows>,\<columns>[,\<text>[,\<column separator>[,\<row separator>]]]): create the grid of the
 * object
 */
void fun_gridmake(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    OBJGRID *ogp;
    int rows, cols, r, c, status, data_rows, data_elems;
    char *rbuf, *pname;
    char **row_text, **elem_text;
    Delim csep, rsep;

    if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 2, 5, buff, bufc))
    {
        return;
    }

    if (!delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 4, &(csep), DELIM_STRING))
    {
        return;
    }

    if (!delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 5, &(rsep), DELIM_STRING))
    {
        return;
    }

    rows = (int)strtol(fargs[0], (char **)NULL, 10);
    cols = (int)strtol(fargs[1], (char **)NULL, 10);

    /*
     * Check without a multiplication that may overflow.
     */
    if ((rows < 0) || (cols < 0) || (rows && (cols > mushconf.max_grid_size / rows)))
    {
        XSAFELBSTR("#-1 INVALID GRID SIZE", buff, bufc);
        return;
    }

    ogp = ((OBJGRID *)nhashfind(player, &mushstate.objgrid_htab));

    if (ogp)
    {
        grid_free(player, ogp);
    }

    if ((rows == 0) || (cols == 0))
    {
        return;
    }

    /*
     * We store the grid on a row-by-row basis, i.e., the first index is
     * the y-coord and the second is the x-coord.
     */
    ogp = (OBJGRID *)XMALLOC(sizeof(OBJGRID), "ogp");
    ogp->rows = rows;
    ogp->cols = cols;
    ogp->data = (char ***)XCALLOC(rows, sizeof(char ***), "ogp->data");

    for (r = 0; r < rows; r++)
    {
        ogp->data[r] = (char **)XCALLOC(cols, sizeof(char *), "ogp->data[r]");
    }

    status = nhashadd(player, (int *)ogp, &mushstate.objgrid_htab);

    if (status < 0)
    {
        pname = log_getname(player);
        log_write(LOG_BUGS, "GRD", "MAKE", "%s Failure", pname);
        XFREE(pname);
        grid_free(player, ogp);
        XSAFELBSTR("#-1 FAILURE", buff, bufc);
        return;
    }

    /*
     * Populate data if we have any
     */

    if (!fargs[2] || !*fargs[2])
    {
        return;
    }

    rbuf = XMALLOC(LBUF_SIZE, "rbuf");
    XSTRCPY(rbuf, fargs[2]);
    data_rows = list2arr(&row_text, LBUF_SIZE / 2, rbuf, &rsep);

    if (data_rows > rows)
    {
        XSAFELBSTR("#-1 TOO MANY DATA ROWS", buff, bufc);
        XFREE(row_text);
        XFREE(rbuf);
        grid_free(player, ogp);
        return;
    }

    for (r = 0; r < data_rows; r++)
    {
        data_elems = list2arr(&elem_text, LBUF_SIZE / 2, row_text[r], &csep);

        if (data_elems > cols)
        {
            XSAFESPRINTF(buff, bufc, "#-1 ROW %d HAS TOO MANY ELEMS", r);
            XFREE(elem_text);
            XFREE(row_text);
            XFREE(rbuf);
            grid_free(player, ogp);
            return;
        }

        for (c = 0; c < data_elems; c++)
        {
            grid_put(ogp, r, c, elem_text[c]);
        }

        XFREE(elem_text);
    }

    XFREE(row_text);
    XFREE(rbuf);
}

/** @brief gridsize(): number of rows and columns */
void fun_gridsize(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    OBJGRID *ogp = ((OBJGRID *)nhashfind(player, &mushstate.objgrid_htab));

    if (!ogp)
    {
        XSAFELBSTR("0 0", buff, bufc);
    }
    else
    {
        XSAFESPRINTF(buff, bufc, "%d %d", ogp->rows, ogp->cols);
    }
}

/**
 * @brief Read a list of rows, or of columns
 *
 * @param text List of numbers from 1, or nothing for all of them
 * @param sep Separator of the list
 * @param limit Number of rows, or of columns, of the grid
 * @param count Number of different positions that are in the grid
 * @param good Number of words of the list that are in the grid
 * @param bad Number of words of the list that are not in the grid
 * @return Positions from 0, to free
 */
static int *grid_positions(const char *text, const Delim *sep, int limit, int *count, int *good, int *bad)
{
    int *positions = (int *)XCALLOC(limit, sizeof(int), "positions");
    bool *seen = (bool *)XCALLOC(limit, sizeof(bool), "seen");
    char *list = XMALLOC(LBUF_SIZE, "list"), **words = NULL;

    XSTRCPY(list, text ? text : "");
    int n_words = list2arr(&words, LBUF_SIZE / 2, list, sep);

    *count = *good = *bad = 0;

    if (n_words == 1 && !*words[0])
    {
        for (; *count < limit; ++*count)
        {
            positions[*count] = *count;
        }

        *good = limit;
        n_words = 0;
    }

    for (int i = 0; i < n_words; i++)
    {
        long position = strtol(words[i], (char **)NULL, 10) - 1;

        if (position < 0 || position >= limit)
        {
            ++*bad;
            continue;
        }

        ++*good;

        if (!seen[position])
        {
            seen[position] = true;
            positions[(*count)++] = position;
        }
    }

    XFREE(words);
    XFREE(list);
    XFREE(seen);
    return positions;
}

/** @brief gridset(\<rows>,\<columns>,\<value>[,\<separator>]): set some places of the grid */
void fun_gridset(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    OBJGRID *ogp;
    int *rows, *cols;
    int n_rows, n_cols, good_rows, good_cols, bad_cols, r, c, errs = 0;
    Delim isep;

    if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 3, 4, buff, bufc))
    {
        return;
    }

    if (!delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 4, &isep, DELIM_STRING))
    {
        return;
    }

    ogp = ((OBJGRID *)nhashfind(player, &mushstate.objgrid_htab));

    if (!ogp)
    {
        XSAFELBSTR("#-1 NO GRID", buff, bufc);
        return;
    }

    /*
     * Handle the common case of just one position and a simple
     * separator, first.
     */

    if ((isep.len == 1) && *fargs[0] && !strchr(fargs[0], isep.str[0]) && *fargs[1] && !strchr(fargs[1], isep.str[0]))
    {
        r = grid_index(fargs[0]);
        c = grid_index(fargs[1]);

        if ((r < 0) || (c < 0) || (r >= ogp->rows) || (c >= ogp->cols))
        {
            errs++;
        }
        else
        {
            grid_put(ogp, r, c, fargs[2]);
        }

        if (errs)
        {
            XSAFESPRINTF(buff, bufc, "#-1 GOT %d OUT OF RANGE ERRORS", errs);
        }

        return;
    }

    /*
     * Complex case: lists of rows and columns. The same position twice has no effect.
     */
    rows = grid_positions(fargs[0], &isep, ogp->rows, &n_rows, &good_rows, &errs);
    cols = grid_positions(fargs[1], &isep, ogp->cols, &n_cols, &good_cols, &bad_cols);
    errs += good_rows * bad_cols;

    for (r = 0; r < n_rows; r++)
    {
        for (c = 0; c < n_cols; c++)
        {
            grid_put(ogp, rows[r], cols[c], fargs[2]);
        }
    }

    XFREE(rows);
    XFREE(cols);

    if (errs)
    {
        XSAFESPRINTF(buff, bufc, "#-1 GOT %d OUT OF RANGE ERRORS", errs);
    }
}

/** @brief grid([\<rows>[,\<columns>[,\<column separator>[,\<row separator>]]]]): read the grid, or a part of it */
void fun_grid(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    Delim csep, rsep;
    OBJGRID *ogp;
    char *xlist, *ylist;
    int n_x, n_y, r, c, i, j;
    char **x_elems, **y_elems;

    if (!fn_range_check(((FUN *)fargs[-1])->name, nfargs, 0, 4, buff, bufc))
    {
        return;
    }

    if (!delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 3, &(csep), DELIM_STRING | DELIM_NULL | DELIM_CRLF))
    {
        return;
    }

    if (!delim_check(buff, bufc, player, caller, cause, fargs, nfargs, cargs, ncargs, 4, &(rsep), DELIM_STRING | DELIM_NULL | DELIM_CRLF))
    {
        return;
    }

    ogp = ((OBJGRID *)nhashfind(player, &mushstate.objgrid_htab));

    if (!ogp)
    {
        XSAFELBSTR("#-1 NO GRID", buff, bufc);
        return;
    }

    /*
     * Handle the common case of just one position, first
     */

    if (fargs[0] && *fargs[0] && !strchr(fargs[0], ' ') && fargs[1] && *fargs[1] && !strchr(fargs[1], ' '))
    {
        r = grid_index(fargs[0]);
        c = grid_index(fargs[1]);

        if (!((r < 0) || (c < 0) || (r >= ogp->rows) || (c >= ogp->cols) || (ogp->data[r][c] == NULL)))
        {
            XSAFELBSTR((ogp)->data[(r)][(c)], buff, bufc);
        }

        return;
    }

    /*
     * Complex ranges
     */

    if (!fargs[0] || !*fargs[0])
    {
        n_y = -1;
    }
    else
    {
        ylist = XMALLOC(LBUF_SIZE, "ylist");
        XSTRCPY(ylist, fargs[0]);
        n_y = list2arr(&y_elems, LBUF_SIZE / 2, ylist, &SPACE_DELIM);

        if ((n_y == 1) && !*y_elems[0])
        {
            XFREE(y_elems);
            XFREE(ylist);
            n_y = -1;
        }
    }

    if (!fargs[1] || !*fargs[1])
    {
        n_x = -1;
    }
    else
    {
        xlist = XMALLOC(LBUF_SIZE, "xlist");
        XSTRCPY(xlist, fargs[1]);
        n_x = list2arr(&x_elems, LBUF_SIZE / 2, xlist, &SPACE_DELIM);

        if ((n_x == 1) && !*x_elems[0])
        {
            XFREE(x_elems);
            XFREE(xlist);
            n_x = -1;
        }
    }

    if (n_y == -1)
    {
        for (r = 0; r < ogp->rows && *bufc - buff < LBUF_SIZE - 1; r++)
        {
            if (r != 0)
            {
                print_separator(&rsep, buff, bufc);
            }

            if (n_x == -1)
            {
                for (c = 0; c < ogp->cols && *bufc - buff < LBUF_SIZE - 1; c++)
                {
                    if (c != 0)
                    {
                        print_separator(&csep, buff, bufc);
                    }
                    if (!((r < 0) || (c < 0) || (r >= ogp->rows) || (c >= ogp->cols) || (ogp->data[r][c] == NULL)))
                    {
                        XSAFELBSTR(ogp->data[r][c], buff, bufc);
                    }
                }
            }
            else
            {
                for (i = 0; i < n_x && *bufc - buff < LBUF_SIZE - 1; i++)
                {
                    c = grid_index(x_elems[i]);
                    if (i != 0)
                    {
                        print_separator(&csep, buff, bufc);
                    }
                    if (!((r < 0) || (c < 0) || (r >= ogp->rows) || (c >= ogp->cols) || (ogp->data[r][c] == NULL)))
                    {
                        XSAFELBSTR(ogp->data[r][c], buff, bufc);
                    }
                }
            }
        }
    }
    else
    {
        for (j = 0; j < n_y && *bufc - buff < LBUF_SIZE - 1; j++)
        {
            if (j != 0)
            {
                print_separator(&rsep, buff, bufc);
            }

            r = grid_index(y_elems[j]);

            if (!((r < 0) || (r >= ogp->rows)))
            {
                if (n_x == -1)
                {
                    for (c = 0; c < ogp->cols && *bufc - buff < LBUF_SIZE - 1; c++)
                    {
                        if (c != 0)
                        {
                            print_separator(&csep, buff, bufc);
                        }
                        if (!((r < 0) || (c < 0) || (r >= ogp->rows) || ((c) >= ogp->cols) || (ogp->data[r][c] == NULL)))
                        {
                            XSAFELBSTR(ogp->data[r][c], buff, bufc);
                        }
                    }
                }
                else
                {
                    for (i = 0; i < n_x && *bufc - buff < LBUF_SIZE - 1; i++)
                    {
                        c = grid_index(x_elems[i]);
                        if (i != 0)
                        {
                            print_separator(&csep, buff, bufc);
                        }
                        if (!((r < 0) || (c < 0) || (r >= ogp->rows) || (c >= ogp->cols) || (ogp->data[r][c] == NULL)))
                        {
                            XSAFELBSTR(ogp->data[r][c], buff, bufc);
                        }
                    }
                }
            }
        }
    }

    if (n_x > 0)
    {
        XFREE(x_elems);
        XFREE(xlist);
    }

    if (n_y > 0)
    {
        XFREE(y_elems);
        XFREE(ylist);
    }
}

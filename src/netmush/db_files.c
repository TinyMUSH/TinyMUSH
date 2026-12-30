/**
 * @file db_files.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief File and pipe manipulation helpers for database I/O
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

#include <stdbool.h>
#include <ctype.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <string.h>
#include <unistd.h>
#include <stdlib.h>
#include <errno.h>
#include <stdint.h>

#include <stdbool.h>
#include <fcntl.h>
#include <unistd.h>

static FILE *t_fd;             /*!< Main BD file descriptor */

/**
 * @brief Close file/stream
 *
 * @param fd
 */
static void tf_xclose(FILE *fd)
{
    if (fd)
    {
        fclose(fd);
    }
    else
    {
        close(0);
    }

    t_fd = NULL;
}

/**
 * @brief Fiddle file/stream
 *
 * @param tfd   Descriptor
 * @return int
 */
static int tf_fiddle(int tfd)
{
    if (tfd < 0)
    {
        tfd = open(DEV_NULL, O_RDONLY, 0);
        return -1;
    }

    if (tfd != 0)
    {
        dup2(tfd, 0);
        close(tfd);
    }

    return 0;
}

/**
 * @brief Open a file
 *
 * @param fname Filename
 * @param mode  Mode
 * @return int
 */
static int tf_xopen(char *fname, int mode)
{
    int fd = open(fname, mode, 0600);

    fd = tf_fiddle(fd);

    return fd;
}

/**
 * @brief Convert mode to char mode
 *
 * @param mode
 * @return const char*
 */
static const char *mode_txt(int mode)
{
    switch (mode & (O_RDONLY | O_WRONLY | O_RDWR))
    {
    case O_RDONLY:
        return "r";

    case O_WRONLY:
        return "w";
    }

    return "r+";
}

/**
 * @brief Initialize tf file handler
 *
 */
void tf_init(void)
{
    fclose(stdin);
    tf_xopen(DEV_NULL, O_RDONLY);
    t_fd = NULL;
}

/**
 * @brief Open file
 *
 * @param fname Filename
 * @param mode  Mode
 * @return int
 */
int tf_open(char *fname, int mode)
{
    tf_xclose(t_fd);

    return tf_xopen(fname, mode);
}

/**
 * @brief Close file
 *
 * @param fdes  File descriptor
 */
void tf_close(int fdes)
{
    tf_xclose(t_fd);
    tf_xopen(DEV_NULL, O_RDONLY);
}

/**
 * @brief Open file
 *
 * @param fname File
 * @param mode  Mode
 * @return FILE*
 */
FILE *tf_fopen(char *fname, int mode)
{
    tf_xclose(t_fd);

    if (tf_xopen(fname, mode) >= 0)
    {
        t_fd = fdopen(0, mode_txt(mode));
        return t_fd;
    }

    return NULL;
}

/**
 * @brief Close file
 *
 * @param fd File descriptor
 */
void tf_fclose(FILE *fd)
{
    tf_xclose(t_fd);
    tf_xopen(DEV_NULL, O_RDONLY);
}

/**
 * @brief Continue the CRC-32 of a file with the bytes that follow
 *
 * @param crc  CRC-32 of the previous bytes, 0 at the start
 * @param data Bytes
 * @param size Number of bytes
 * @return CRC-32 of all the bytes
 */
uint32_t crc32_add(uint32_t crc, const char *data, size_t size)
{
    static uint32_t table[256];

    if (!table[1])
    {
        for (uint32_t i = 0; i < 256; i++)
        {
            uint32_t c = i;

            for (int bit = 0; bit < 8; bit++)
            {
                c = (c & 1) ? (c >> 1) ^ 0xedb88320U : c >> 1;
            }

            table[i] = c;
        }
    }

    crc = ~crc;

    for (size_t i = 0; i < size; i++)
    {
        crc = table[(crc ^ (unsigned char)data[i]) & 0xff] ^ (crc >> 8);
    }

    return ~crc;
}

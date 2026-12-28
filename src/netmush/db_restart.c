/**
 * @file db_restart.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief What the server keeps during a restart
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2025 TinyMUSH development team.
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

#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/**
 * @brief Let the new server start as usual, because it has no restart db
 *
 * It opens the port itself, and must not think that this server still runs.
 */
static void drop_connections(void)
{
    close(sock);

    for (DESC *d = descriptor_list; d; d = d->next)
    {
        close(d->descriptor);
    }

    remove(mushconf.pid_file);
}

/**
 * @brief Tell if there is a restart db that this process can use
 *
 * A file that is not complete, or that a dead server left, is removed: its
 * first descriptor is not a socket of this process.
 *
 * @return bool
 */
bool find_restart_db(void)
{
    char *dbf = XASPRINTF("dbf", "%s/%s.db.RESTART", mushconf.dbhome, mushconf.mush_shortname);
    FILE *f = fopen(dbf, "r");
    struct stat info;
    int version = 0, descriptor = -1;
    char end[3] = "";
    bool found = false;

    if (f)
    {
        found = fscanf(f, "+V%d %d", &version, &descriptor) == 2 && !fstat(descriptor, &info) && S_ISSOCK(info.st_mode) &&
                !fseek(f, -3, SEEK_END) && fread(end, 1, 3, f) == 3 && !strncmp(end, "\n0\n", 3);
        fclose(f);

        if (found)
        {
            log_write(LOG_ALWAYS, "INI", "LOAD", "There is a restart database, %s, present. Restarting", dbf);
        }
        else
        {
            log_write(LOG_ALWAYS, "INI", "LOAD", "The restart database %s cannot be used. Starting without it.", dbf);
            remove(dbf);
        }
    }

    XFREE(dbf);
    return found;
}

/**
 * @brief Write a restart db.
 *
 */
void dump_restart_db(void)
{
    FILE *f = NULL;
    DESC *d = NULL;
    int version = 0;
    char *dbf = NULL, *newf = NULL;

    /**
     * We maintain a version number for the restart database,
     * so we can restart even if the format of the restart db
     * has been changed in the new executable.
     *
     */
    version |= RS_RECORD_PLAYERS;
    version |= RS_NEW_STRINGS;
    version |= RS_COUNT_REBOOTS;
    dbf = XASPRINTF("dbf", "%s/%s.db.RESTART", mushconf.dbhome, mushconf.mush_shortname);
    log_write(LOG_ALWAYS, "WIZ", "RSTRT", "Restart DB: %s", dbf);
    newf = XASPRINTF("newf", "%s.new", dbf);
    f = fopen(newf, "w");

    if (f == NULL)
    {
        log_perror("WIZ", "RSTRT", "Writing restart DB", newf);
        drop_connections();
        XFREE(newf);
        XFREE(dbf);
        return;
    }

    fprintf(f, "+V%d\n", version);
    fprintf(f, "%d\n", (int)sock);
    fprintf(f, "%ld\n", (long)mushstate.start_time);
    fprintf(f, "%d\n", (int)mushstate.reboot_nums);
    putstring(f, mushstate.doing_hdr);
    fprintf(f, "%d\n", (int)mushstate.record_players);
    for (d = descriptor_list; (d); d = (d)->next)
    {
        if (d->handler)
        {
            /* The state of its module is lost, and its descriptor is closed */
            continue;
        }

        fprintf(f, "%d\n", d->descriptor);
        fprintf(f, "%d\n", d->flags);
        fprintf(f, "%ld\n", d->connected_at);
        fprintf(f, "%d\n", d->command_count);
        fprintf(f, "%d\n", d->timeout);
        fprintf(f, "%d\n", d->host_info);
        fprintf(f, "%d\n", d->player);
        fprintf(f, "%ld\n", d->last_time);
        putstring(f, d->output_prefix);
        putstring(f, d->output_suffix);
        putstring(f, d->addr);
        putstring(f, d->doing);
        putstring(f, d->username);
    }
    fprintf(f, "0\n");

    /* The addresses come last: a server that does not know them stops reading before */
    for (d = descriptor_list; d; d = d->next)
    {
        if (!d->handler)
        {
            fprintf(f, "%d %lu\n", d->descriptor, (unsigned long)ntohl(d->address.sin_addr.s_addr));
        }
    }

    fprintf(f, "0\n"); /* find_restart_db() wants this end */

    /* The new server only finds a complete file: without it, it starts as usual */
    if (ferror(f) | fclose(f) || rename(newf, dbf))
    {
        log_perror("WIZ", "RSTRT", "Writing restart DB", newf);
        remove(newf);
        drop_connections();
    }

    XFREE(newf);
    XFREE(dbf);
}

/**
 * @brief Load a restart DB
 *
 */
void load_restart_db(void)
{
    DESC *d = NULL, *dnext = NULL;
    DESC *p = NULL;
    struct stat fstatbuf;
    int val = 0, version = 0, new_strings = 0;
    char *temp = NULL, *buf = XMALLOC(SBUF_SIZE, "buf");
    char *dbf = XASPRINTF("dbf", "%s/%s.db.RESTART", mushconf.dbhome, mushconf.mush_shortname);
    FILE *f = fopen(dbf, "r");

    if (!f)
    {
        log_write(LOG_ALWAYS, "WIZ", "RSTRT", "Can't open restart DB %s", dbf);
        mushstate.restarting = 0;
        XFREE(buf);
        XFREE(dbf);
        return;
    }

    log_write(LOG_ALWAYS, "WIZ", "RSTRT", "Reading restart DB %s", dbf);

    if (fgets(buf, 3, f) != NULL)
    {
        if (strncmp(buf, "+V", 2))
        {
            log_write(LOG_ALWAYS, "WIZ", "RSTRT", "Invalid restart DB: Version marker not found.");
            abort();
        }
    }
    else
    {
        log_write(LOG_ALWAYS, "WIZ", "RSTRT", "Invalid restart DB: Cannot read.");
        abort();
    }

    version = getref(f);
    log_write(LOG_ALWAYS, "WIZ", "RSTRT", "Restart DB version %d.", version);
    log_write(LOG_ALWAYS, "WIZ", "RSTRT", "RS_NEW_STRINGS: %s", version & RS_NEW_STRINGS ? "true" : "false");
    log_write(LOG_ALWAYS, "WIZ", "RSTRT", "RS_COUNT_REBOOTS: %s", version & RS_COUNT_REBOOTS ? "true" : "false");
    log_write(LOG_ALWAYS, "WIZ", "RSTRT", "RS_CONCENTRATE: %s", version & RS_CONCENTRATE ? "true" : "false");
    log_write(LOG_ALWAYS, "WIZ", "RSTRT", "RS_RECORD_PLAYERS: %s", version & RS_RECORD_PLAYERS ? "true" : "false");

    sock = getref(f);

    if (version & RS_NEW_STRINGS)
    {
        new_strings = 1;
    }

    maxd = sock + 1;
    mushstate.start_time = (time_t)getlong(f);
    log_write(LOG_ALWAYS, "WIZ", "RSTRT", "Start time: %ld", mushstate.start_time);

    if (version & RS_COUNT_REBOOTS)
    {
        mushstate.reboot_nums = getref(f) + 1;
        log_write(LOG_ALWAYS, "WIZ", "RSTRT", "Reboot count: %d", mushstate.reboot_nums);
    }

    mushstate.doing_hdr = getstring(f, new_strings);

    if (version & RS_CONCENTRATE)
    {
        (void)getref(f);
    }

    if (version & RS_RECORD_PLAYERS)
    {
        mushstate.record_players = getref(f);
        log_write(LOG_ALWAYS, "WIZ", "RSTRT", "Record Player: %d", mushstate.record_players);
    }

    while ((val = getref(f)) != 0)
    {
        ndescriptors++;
        d = XMALLOC(sizeof(DESC), "d");
        d->descriptor = val;
        d->flags = getref(f);
        d->connected_at = (time_t)getlong(f);
        d->retries_left = mushconf.retry_limit;
        d->negotiations = 0;
        d->login_id = 0;
        d->login_ready = false;
        d->login_password = NULL;
        d->login_setting = NULL;
        d->login_hash = NULL;
        d->login_old_password = NULL;
        d->login_old_hash = NULL;
        d->login_new_password = NULL;
        d->login_new_hash = NULL;
        d->telnet_size = 0;
        d->subnegotiation = 0;
        d->command_count = getref(f);
        d->timeout = getref(f);
        d->host_info = getref(f);
        d->player = getref(f);
        d->last_time = (time_t)getlong(f);

        temp = getstring(f, new_strings);
        if (*temp)
        {
            d->output_prefix = temp;
        }
        else
        {
            d->output_prefix = NULL;
        }

        temp = getstring(f, new_strings);
        if (*temp)
        {
            d->output_suffix = temp;
        }
        else
        {
            d->output_suffix = NULL;
            XFREE(temp);
        }

        temp = getstring(f, new_strings);
        if (*temp)
        {
            XSTRNCPY(d->addr, temp, 50);
        }
        XFREE(temp);

        temp = getstring(f, new_strings);
        if (*temp)
        {
            d->doing = sane_doing(temp, "doing");
        }
        XFREE(temp);

        temp = getstring(f, new_strings);
        if (*temp)
        {
            XSTRNCPY(d->username, temp, 10);
        }
        XFREE(temp);

        d->colormap = NULL;

        if (version & RS_CONCENTRATE)
        {
            (void)getref(f);
            (void)getref(f);
        }

        d->output_size = 0;
        d->output_tot = 0;
        d->output_lost = 0;
        d->output_head = NULL;
        d->output_tail = NULL;
        d->input_head = NULL;
        d->input_tail = NULL;
        d->input_size = 0;
        d->input_tot = 0;
        d->input_lost = 0;
        d->raw_input = NULL;
        d->raw_input_at = NULL;
        d->quota = mushconf.cmd_quota_max;
        d->program_data = NULL;
        d->hashnext = NULL;
        d->handler = NULL;
        d->session_data = NULL;
        d->close_reason = 0;

        /* Read at the end of the file */
        memset(&d->address, 0, sizeof(d->address));
        d->address.sin_family = AF_INET;

        if (descriptor_list)
        {
            for (p = descriptor_list; p->next; p = p->next)
                ;

            d->prev = &p->next;
            p->next = d;
            d->next = NULL;
        }
        else
        {
            d->next = descriptor_list;
            d->prev = &descriptor_list;
            descriptor_list = d;
        }

        if (d->descriptor >= maxd)
        {
            maxd = d->descriptor + 1;
        }

        desc_addhash(d);

        if (isPlayer(d->player))
        {
            s_Flags2(d->player, Flags2(d->player) | CONNECTED);
        }
    }

    /* A server before v4.0.0.1246 does not write the addresses */
    int descriptor = -1;
    unsigned long address = 0;

    while (fscanf(f, "%d %lu", &descriptor, &address) == 2)
    {
        for (d = descriptor_list; d; d = d->next)
        {
            if (d->descriptor == descriptor)
            {
                d->address.sin_addr.s_addr = htonl((uint32_t)address);
            }
        }
    }

    /**
     * In case we've had anything bizarre happen...
     *
     */
    for (d = descriptor_list; d; d = dnext)
    {
        dnext = d->next;

        if (fstat(d->descriptor, &fstatbuf) < 0)
        {
            log_write(LOG_PROBLEMS, "ERR", "RESTART", "Bad descriptor %d", d->descriptor);
            bsd_conn_shutdown(d, R_SOCKDIED);
        }
    }

    for (d = descriptor_list; d; d = dnext)
    {
        dnext = d->next;

        if ((d->flags & DS_CONNECTED) && !isPlayer(d->player))
        {
            bsd_conn_shutdown(d, R_QUIT);
        }
    }

    log_write(LOG_ALWAYS, "WIZ", "RSTRT", "Restart DB read successfully.");

    fclose(f);
    remove(dbf);
    XFREE(dbf);
    XFREE(buf);
}

/**
 * @file net_prototypes.h
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Functions of the files net_*.c: connections, input and output, login, WHO
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2025 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#pragma once

#include <netinet/in.h>
#include <stdbool.h>
#include <stddef.h>
#include <sys/time.h>
#include <time.h>

#include "constants.h"
#include "typedefs.h"
#include "macros.h"

/* net_connection.c */
extern char *bsd_conn_reason_string(int reason);
extern char *bsd_conn_message_string(int reason);
extern void bsd_conn_shutdown(DESC *d, int reason);
extern DESC *bsd_conn_new(int sock);

/* net_descriptors.c */
extern struct timeval timeval_sub(struct timeval now, struct timeval then);
extern int msec_diff(struct timeval now, struct timeval then);
extern struct timeval msec_add(struct timeval t, int x);
extern struct timeval update_quotas(struct timeval last, struct timeval current);
extern void clearstrings(DESC *d);
extern void desc_addhash(DESC *d);
extern void desc_delhash(DESC *d);
extern void save_command(DESC *d, const char *text);
extern void set_userstring(char **userstring, const char *command);
extern void desc_reload(dbref player);
extern void check_idle(void);
extern void init_logout_cmdtab(void);
extern void logged_out_internal(DESC *d, int key, char *arg);
extern bool desc_is_active(const DESC *d);
extern void do_command(DESC *d, char *command, int first);
extern void logged_out(dbref player, dbref cause, int key, char *arg);
extern void process_commands(void);
extern dbref get_programmer(dbref target);
extern dbref find_connected_name(dbref player, char *name);
extern dbref find_connected_ambiguous(dbref player, char *name);

/* net_dns.c */
extern void bsd_dns_status_check(dbref player, dbref cause, int key);
extern void bsd_dns_request(struct in_addr ip);
extern char *bsd_dns_answer(struct in_addr *ip);
extern void bsd_dns_start(void);

/* net_guests.c */
extern dbref create_guest(int num);
extern void destroy_guest(dbref guest);
extern char *make_guest(DESC *d);

/* net_io.c */
extern int bsd_io_output_process(DESC *d);
extern int bsd_io_input_process(DESC *d);

/* net_login.c */
extern void welcome_user(DESC *d);
extern void parse_connect(const char *msg, char *command, char *user, char *pass);
extern void announce_connattr(DESC *d, dbref player, dbref loc, const char *reason, int num, int attr);
extern void announce_connect(dbref player, DESC *d, const char *reason);
extern void announce_disconnect(dbref player, DESC *d, const char *reason);
extern int boot_off(dbref player, char *message);
extern int boot_by_port(int port, int no_god, char *message);
extern void failconn(const char *logcode, const char *logtype, const char *logreason, DESC *d, int disconnect_reason, dbref player, int filecache, char *motd_msg, char *command, char *user, char *password);
extern int check_connect(DESC *d, char *msg);

/* net_login_thread.c */
extern void login_thread_start(void);
extern bool login_must_wait(DESC *d, const char *command);
extern void login_forget(DESC *d);

/* net_loop.c */
extern void bsd_main_event_loop(int port);
extern void bsd_conn_all_close(int emergency, char *message);
extern void bsd_status_report(void);

/* net_output.c */
extern void raw_notify_html(dbref player, const char *format, ...) PRINTF_FORMAT(2, 3);
extern void raw_notify(dbref player, const char *format, ...) PRINTF_FORMAT(2, 3);
extern void raw_notify_newline(dbref player);
extern void raw_broadcast(int inflags, char *template, ...) PRINTF_FORMAT(2, 3);
extern void queue_write(DESC *d, const char *b, int n);
extern void queue_raw(DESC *d, const char *b, int n);
extern void queue_string(DESC *d, const char *format, ...) PRINTF_FORMAT(2, 3);
extern void queue_rawstring(DESC *d, const char *format, ...) PRINTF_FORMAT(2, 3);
extern void freeqs(DESC *d);
extern void do_colormap(dbref player, dbref cause, int key, char *fstr, char *tstr);

/* net_session.c */
extern bool fd_watch_add(int fd, void (*ready)(int fd, void *data), void *data);
extern void fd_watch_remove(int fd);
extern void fd_watch_prepare(fd_set *input_set);
extern void fd_watch_dispatch(fd_set *input_set);
extern DESC *session_open(int fd, const char *addr, const SESSION_HANDLER *handler, void *data);
extern bool session_command(DESC *d, const char *command);
extern bool session_run_command(DESC *d, const char *command);
extern bool session_write(DESC *d, const char *data, size_t len);
extern void session_close(DESC *d, int reason);
extern void session_update_all(void);
extern void session_close_all(int reason);

/* net_site.c */
extern int site_check(struct in_addr host, SITE *site_list);
extern const char *stat_string(int strtype, int flag);
extern unsigned int mask_to_prefix(unsigned int mask_num);
extern void list_sites(dbref player, SITE *site_list, const char *header_txt, int stat_type, bool header, bool footer);
extern void list_siteinfo(dbref player);

/* net_socket.c */
extern int bsd_socket_create(int port);
extern void bsd_socket_nonblocking_set(int s);

/* net_who.c */
extern char *time_format_1(time_t dt);
extern char *time_format_2(time_t dt);
extern int fetch_idle(dbref target, int port_num);
extern int fetch_connect(dbref target, int port_num);
extern char *trimmed_name(dbref player);
extern char *trimmed_site(char *name);
extern void dump_users(DESC *e, char *match, int key);
extern void dump_info(DESC *call_by);
extern char *sane_doing(char *arg, char *name);
extern void do_doing(dbref player, dbref cause, int key, char *arg);
extern void make_ulist(dbref player, char *buff, char **bufc);
extern void make_portlist(dbref player, dbref target, char *buff, char **bufc);
extern void make_sessioninfo(dbref player, dbref target, int port_num, char *buff, char **bufc);
extern char *get_doing(dbref target, int port_num);

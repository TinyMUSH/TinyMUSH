/**
 * @file net_prototypes.h
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Functions of the files net_*.c: connections, input and output, login, WHO
 * @ingroup net
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#pragma once

#include <netinet/in.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/time.h>
#include <time.h>

#include "constants.h"
#include "typedefs.h"
#include "macros.h"

/* net_connection.c */
extern char *bsd_conn_reason_string(int reason);
extern char *bsd_conn_message_string(int reason);
extern void bsd_conn_shutdown(DESC *d, int reason);

/* net_descriptors.c */
extern struct timeval timeval_sub(struct timeval now, struct timeval then);
extern int msec_diff(struct timeval now, struct timeval then);
extern struct timeval msec_add(struct timeval t, int x);
extern struct timeval update_quotas(struct timeval last, struct timeval current);
extern void clearstrings(DESC *d);
extern void desc_addhash(DESC *d);
extern void desc_delhash(DESC *d);
extern void save_command(DESC *d, const char *text);
extern void free_command(CBLK *command);
extern void desc_reload(dbref player);
extern void check_idle(void);
extern void init_logout_cmdtab(void);
extern bool desc_is_active(const DESC *d);
extern void do_command(DESC *d, char *command, int first);
extern void logged_out(dbref player, dbref cause, int key, char *arg);
extern void logged_out_no_args(dbref player, dbref cause, int key);
extern void process_commands(void);
extern dbref get_programmer(dbref target);
extern dbref find_connected_name(dbref player, char *name);
extern dbref find_connected_ambiguous(dbref player, char *name);

/* net_address.c */
extern bool address_is_ipv4(const struct in6_addr *address);
extern bool address_read(const char *text, struct in6_addr *address);
extern void address_text(const struct in6_addr *address, char text[INET6_ADDRSTRLEN]);
extern bool address_equal(const struct in6_addr *a, const struct in6_addr *b);
extern struct in6_addr address_mask(const struct in6_addr *address, const struct in6_addr *mask);
extern struct in6_addr address_prefix(int bits);
extern struct in6_addr address_visitor(const struct in6_addr *address);

/* net_dns.c */
extern void bsd_dns_request(const struct in6_addr *ip);
extern void dns_ready(void);
extern void dns_stopped(void);
extern int dns_waiting(void);
extern void dns_answer(const char *name, const char *value);
extern void do_startslave(dbref player, dbref cause, int key);

/* net_guests.c */
extern char *make_guest(DESC *d);

/* net_io.c */
extern int bsd_io_output_process(DESC *d);

/* net_login.c */
extern void welcome_user(DESC *d);
extern void parse_connect(const char *msg, char *command, char *user, char *pass);
extern bool read_client_data(DESC *d, const char *data);
extern void read_login(DESC *d, const char *msg, char *command, char *user, char *pass);
extern void announce_disconnect(dbref player, DESC *d, const char *reason);
extern int boot_off(dbref player, char *message);
extern int boot_by_port(int port, int no_god, char *message);
extern int check_connect(DESC *d, char *msg);

/* net_history.c */
extern void history_connect(const DESC *d);
extern void history_disconnect(const DESC *d, const char *reason);
extern void history_forget(dbref player);
extern void history_do_second(void);
extern void history_load(void);
extern void do_connlog(dbref player, dbref cause, int key, char *name, char *limit);
extern void do_addrlog(dbref player, dbref cause, int key, char *pattern, char *limit);
extern void fun_connlog(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs);
extern void fun_addrlog(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs);

/* net_login_limit.c */
extern int login_wait(const struct in6_addr *address);
extern int login_failed(const struct in6_addr *address);
extern int create_wait(const struct in6_addr *address);
extern void create_done(const struct in6_addr *address);

/* net_passwords.c */
extern void passwords_ready(void);
extern void passwords_stopped(void);
extern int passwords_waiting(void);
extern void passwords_answer(const char *name, const char *value);
extern bool login_must_wait(DESC *d, const char *command);
extern void login_use(DESC *d);
extern bool login_known_hash(const char *password, const char *setting, const char **hash);
extern const char *login_known_new_hash(const char *password);
extern void login_forget(DESC *d);
extern void free_secret(char *secret);
extern void login_forget_first(DESC *d);

/* net_loop.c */
extern void bsd_main_event_loop(int port);
extern void bsd_conn_all_close(int emergency, char *message);
extern void bsd_status_report(void);

/* net_output.c */
extern void raw_notify_html(dbref player, const char *format, ...) PRINTF_FORMAT(2, 3);
extern bool wants_links(dbref player);
extern char *link_command(const char *verb, dbref thing, const char *holder, const char *name);
extern void add_link(TEXT_LINKS *links, size_t start, size_t end, const char *command);
extern void notify_links(dbref player, const char *text, TEXT_LINKS *links);
extern uint64_t remember_link(const char *command, bool prompt);
extern void queue_message(DESC *d, const char *text);
extern void raw_notify(dbref player, const char *format, ...) PRINTF_FORMAT(2, 3);
extern void raw_notify_newline(dbref player);
extern void raw_broadcast(int inflags, char *template, ...) PRINTF_FORMAT(2, 3);
extern void queue_file(DESC *d, char *text);
extern void queue_write(DESC *d, const char *b, int n);
extern void queue_raw(DESC *d, const char *b, int n);
extern void queue_string(DESC *d, const char *format, ...) PRINTF_FORMAT(2, 3);
extern void queue_rawstring(DESC *d, const char *format, ...) PRINTF_FORMAT(2, 3);
extern void freeqs(DESC *d);
extern void do_colormap(dbref player, dbref cause, int key, char *fstr, char *tstr);

/* net_slaves.c */
extern bool slaves_exist(void);
extern void slaves_start(void);
extern void slaves_update(void);
extern void slaves_prepare(fd_set *input_set);
extern void slaves_dispatch(fd_set *input_set);
extern void slaves_leave(void);
extern char *slave_file(const char *name);
extern void slaves_save(FILE *f);
extern void slaves_load(FILE *f);
extern void slave_resume(DESC *d);
extern void set_terminal(DESC *d, int colors, const char *name);
extern bool slave_runs(int which);
extern bool slave_send(int which, const char *name, const char *value);
extern int slave_add(const MODULE_SLAVE *module);
extern void slave_stop(int which);
extern void slave_restart(int which);
extern bool slave_wait(int which, int milliseconds);
extern void list_slaves(dbref player);
extern char *ssh_key_path(void);
extern void fun_slaves(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs);

/** @brief The slaves of net_slaves.c. Every game has Telnet, and SSH, TLS or the API if it has a port for them */
enum
{
	TELNET_SLAVE, /*!< Telnet */
	SSH_SLAVE, /*!< SSH */
	TLS_SLAVE, /*!< Telnet with TLS */
	API_SLAVE, /*!< API and web client */
	CONNECTION_SLAVES, /*!< Number of those above, which have clients: a restart keeps them */
	DNS_SLAVE = CONNECTION_SLAVES, /*!< Names of the addresses */
	PASSWORD_SLAVE, /*!< Passwords */
	SLAVES /*!< Number of all these */
};

/* net_api.c */
extern int send_client_data(dbref player, const char *data); /*!< A name, then a space and a JSON text, or nothing. Returns how many clients get it */
extern const SESSION_HANDLER api_handler;
extern SESSION_HANDLER api_network_handler; /*!< slaves_start() tells if it is encrypted */
extern const char *api_ai_model(const DESC *d);
extern bool api_session_open(int fd, const char *addr, const SESSION_HANDLER *handler);
extern bool api_session_open_from(int fd, const struct in6_addr *address, unsigned int port);

/* net_session.c */
extern bool fd_watch_add(int fd, void (*ready)(int fd, void *data), void *data);
extern void fd_watch_remove(int fd);
extern void fd_watch_prepare(fd_set *input_set);
extern void fd_watch_dispatch(fd_set *input_set);
extern DESC *session_open(int fd, const char *addr, const SESSION_HANDLER *handler, void *data);
extern DESC *session_open_from(int fd, const struct in6_addr *address, unsigned int port, const SESSION_HANDLER *handler, void *data);
extern int session_site(DESC *d);
extern void session_prompt(DESC *d, const char *text);
extern void session_hide(DESC *d, bool hidden);
extern bool session_command(DESC *d, const char *command);
extern bool session_run_command(DESC *d, const char *command);
extern bool session_write(DESC *d, const char *data, size_t len);
extern void session_close(DESC *d, int reason);
extern void session_update_all(void);
extern void session_close_all(int reason);
extern bool session_keep(int fd, bool keep);

/* net_site.c */
extern void site_lists_load(dbref player);
extern int site_lists_check(const struct in6_addr *address);
extern void site_lists_show(dbref player);
extern int site_check(const struct in6_addr *host, SITE *site_list);
extern void list_siteinfo(dbref player);

/* net_socket.c */
extern int bsd_socket_create(int port);
extern int bsd_socket_create_local(int port);

/* net_who.c */
extern int fetch_idle(dbref target, int port_num);
extern int fetch_connect(dbref target, int port_num);
extern DESC *fetch_connection(dbref target, int port_num);
extern void dump_users(DESC *e, char *match, int key);
extern void dump_info(DESC *call_by);
extern char *describe_game(void);
extern char *sane_doing(char *arg, char *name);
extern void do_doing(dbref player, dbref cause, int key, char *arg);
extern void make_ulist(dbref player, char *buff, char **bufc);
extern void make_portlist(dbref player, dbref target, char *buff, char **bufc);
extern void make_sessioninfo(dbref player, dbref target, int port_num, char *buff, char **bufc);
extern char *get_doing(dbref target, int port_num);

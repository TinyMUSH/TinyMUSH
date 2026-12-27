/**
 * @file core_prototypes.h
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Functions of the files core_*.c: start and stop, timer, log, signals, memory, hash tables, strings, backups
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2025 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#pragma once

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <sys/time.h>
#include <sys/types.h>

#include "constants.h"
#include "typedefs.h"
#include "macros.h"

/* core_alloc.c */
extern void *__xmalloc(size_t size, const char *file, int line, const char *function, const char *var);
extern void *__xcalloc(size_t nmemb, size_t size, const char *file, int line, const char *function, const char *var);
extern void *__xrealloc(void *ptr, size_t size, const char *file, int line, const char *function, const char *var);
extern MEMTRACK *__xfind(void *ptr);
extern int __xcheck(void *ptr);
extern void __xtree_repair(void);
extern int __xfree(void *ptr);
extern char *__xasprintf(const char *file, int line, const char *function, const char *var, const char *format, ...) PRINTF_FORMAT(5, 6);
extern char *__xavsprintf(const char *file, int line, const char *function, const char *var, const char *format, va_list va);
extern int __xsprintf(char *str, const char *format, ...) PRINTF_FORMAT(2, 3);
extern int __xvsprintf(char *str, const char *format, va_list ap);
extern int __xsnprintf(char *str, size_t size, const char *format, ...) PRINTF_FORMAT(3, 4);
extern int __xvsnprintf(char *str, size_t size, const char *format, va_list ap);
extern int __xsprintfcat(char *str, const char *format, ...) PRINTF_FORMAT(2, 3);
extern char *__xsafesprintf(char *buff, char **bufp, const char *format, ...) PRINTF_FORMAT(3, 4);
extern char *__xstrdup(const char *s, const char *file, int line, const char *function, const char *var);
extern char *__xstrndup(const char *s, size_t n, const char *file, int line, const char *function, const char *var);
extern char *__xstpcpy(char *dest, const char *src);
extern char *__xstrcat(char *dest, const char *src);
extern char *__xstrncat(char *dest, const char *src, size_t n);
extern char *__xstrccat(char *dest, const char src);
extern char *__xstrnccat(char *dest, const char src, size_t n);
extern char *__xstrcpy(char *dest, const char *src);
extern char *__xstrncpy(char *dest, const char *src, size_t n);
extern void *__xmemmove(void *dest, const void *src, size_t n);
extern void *__xmempcpy(void *dest, const void *src, size_t n);
extern void *__xmemccpy(void *dest, const void *src, int c, size_t n);
extern void *__xmemset(void *s, int c, size_t n);
extern void list_bufstats(dbref player);
extern void list_buftrace(dbref player);
extern int __xsorttrace(const void *p1, const void *p2);
extern void list_rawmemory(dbref player);
extern size_t total_rawmemory(void);
extern size_t __xsafestrncpy(char *dest, char **destp, const char *src, size_t n, size_t size);
extern int __xsafestrcatchr(char *dest, char **destp, char c, size_t size);
extern size_t __xsafestrncat(char *dest, char **destp, const char *src, size_t n, size_t size);
extern void __xsafeltos(char *dest, char **destp, long num, size_t size);
extern char *__xrepeatchar(size_t size, char c);

/* core_backup.c */
extern char **add_array(char **b, char *s, int *i);
extern char **add_array_with_cap(char **b, char *s, int *i, int *cap);
extern int backup_copy(char *src, char *dst, int flag);
extern char *mktimestamp(void);
extern void do_backup_mush(dbref player, dbref cause, int key);
extern int backup_mush(dbref player, dbref cause, int key);
extern void fork_and_backup(void);
extern int copy_file(char *src, char *dst, int flag);

/* core_dump.c */
extern void do_dump(dbref player, dbref cause, int key);
extern void dump_database_internal(int dump_type);
extern void dump_database(void);
extern void fork_and_dump(dbref player, dbref cause, int key);
extern void call_all_modules_nocache(char *xfn);
extern int load_game(void);

/* core_hashtable.c */
extern int hashval(char *str, int hashmask);
extern int get_hashmask(int *size);
extern void hashinit(HASHTAB *htab, int size, int flags);
extern void hashreset(HASHTAB *htab);
extern int *hashfind_generic(HASHKEY key, HASHTAB *htab);
extern int hashfindflags_generic(HASHKEY key, HASHTAB *htab);
extern CF_Result hashadd_generic(HASHKEY key, int *hashdata, HASHTAB *htab, int flags);
extern void hashdelete_generic(HASHKEY key, HASHTAB *htab);
extern void hashdelall(int *old, HASHTAB *htab);
extern void hashflush(HASHTAB *htab, int size);
extern int hashrepl_generic(HASHKEY key, int *hashdata, HASHTAB *htab);
extern void hashreplall(int *old, int *new, HASHTAB *htab);
extern int *hash_firstentry(HASHTAB *htab);
extern int *hash_nextentry(HASHTAB *htab);
extern HASHKEY hash_firstkey_generic(HASHTAB *htab);
extern HASHKEY hash_nextkey_generic(HASHTAB *htab);
extern void hashresize(HASHTAB *htab, int min_size);
extern int search_nametab(dbref player, NAMETAB *ntab, char *flagname);
extern NAMETAB *find_nametab_ent(dbref player, NAMETAB *ntab, char *flagname);
extern NAMETAB *find_nametab_ent_flag(dbref player, NAMETAB *ntab, int flag);
extern void display_nametab(dbref player, NAMETAB *ntab, bool list_if_none, const char *format, ...) PRINTF_FORMAT(4, 5);
extern void interp_nametab(dbref player, NAMETAB *ntab, int flagword, char *prefix, char *state, char *true_text, char *false_text, bool show_sep);
extern void listset_nametab(dbref player, NAMETAB *ntab, int flagword, bool list_if_none, char *format, ...) PRINTF_FORMAT(5, 6);
extern int cf_ntab_access(int *vp, char *str, long extra, dbref player, char *cmd);

/* core_log.c */
extern char *logfile_init(char *filename);
extern void logfile_move(char *oldfn, char *newfn);
extern int log_command_key(dbref player);
extern char *log_command_text(const char *command);
extern char *log_login_text(const char *text);
extern int start_log(const char *primary, const char *secondary, int key);
extern void end_log(void);
extern void _log_perror(const char *file, int line, const char *primary, const char *secondary, const char *extra, const char *failing_object);
extern void _log_write_va(const char *file, int line, int key, const char *primary, const char *secondary, const char *format, va_list ap);
extern void _log_write(const char *file, int line, int key, const char *primary, const char *secondary, const char *format, ...) PRINTF_FORMAT(6, 7);
extern void log_write_raw(int key, const char *format, ...) PRINTF_FORMAT(2, 3);
extern char *log_getname(dbref target);
extern const char *log_gettype(dbref thing);
extern void do_logrotate(dbref player, dbref cause, int key);
extern void logfile_close(void);

/* core_main.c */
extern pid_t isrunning(char *pidfile);
extern int fileexist(char *file);
extern void handlestartupflatfiles(int flag);
extern void do_hashresize(dbref player, dbref cause, int key);
extern void report_timecheck(dbref player, int yes_screen, int yes_log, int yes_clear);
extern void do_timecheck(dbref player, dbref cause, int key);
extern pid_t write_pidfile(char *fn);
extern FILE *fmkstemp(char *template);
extern void write_status_file(dbref player, char *message);
extern void do_shutdown(dbref player, dbref cause, int key, char *message);
extern void do_logwrite(dbref player, dbref cause, int key, char *msgtype, char *message);
extern void do_readcache(dbref player, dbref cause, int key);
extern void process_preload(void);
extern void usage(char *prog, int which);
extern int main(int argc, char *argv[]);
extern void init_rlimit(void);

/* core_module_api.c */
extern void register_api(char *module_name, char *api_name, API_FUNCTION *ftable);
extern void *request_api_function(char *api_name, char *fn_name);
extern void register_commands(CMDENT *cmdtab);
extern void register_prefix_cmds(const char *cmdchars);
extern void register_functions(FUN *functab);
extern void register_hashtables(MODHASHES *htab, MODHASHES *ntab);
extern unsigned int register_dbtype(char *modname);

/* core_object_lists.c */
extern void olist_push(void);
extern void olist_pop(void);
extern void olist_add(dbref item);
extern dbref olist_first(void);
extern dbref olist_next(void);

/* core_signals.c */
extern void bsd_signal_enable(void);
extern void bsd_signal_handler(int sig);
extern void bsd_signal_log(const char *signame);

/* core_strings.c */
extern const char *skip_whitespace(const char *pBuf);
extern const char *safe_strerror(int errnum);
extern int safe_gettimeofday(struct timeval *tv);
extern char *upcasestr(char *s);
extern char *munge_space(const char *string);
extern char *trim_spaces(char *string);
extern char *grabto(char **str, char targ);
extern int string_compare(const char *s1, const char *s2);
extern int string_prefix(const char *string, const char *prefix);
extern const char *string_match(const char *src, const char *sub);
extern char *replace_string(const char *old, const char *new, const char *string);
extern void edit_string(char *src, char **dst, char *from, char *to, dbref player, dbref cause);
extern int minmatch(char *str, char *target, int min);
extern int matches_exit_from_list(char *exit_list, char *pattern);
extern char *ltos(long num);
extern char *repeatchar(int count, char ch);
extern bool is_integer(char *str);
extern int is_number(char *str);

/* core_text_cache.c */
extern void do_list_file(dbref player, dbref cause, int extra, char *arg);
extern FBLOCK *fcache_fill(FBLOCK *fp, char ch);
extern int fcache_read(FBLOCK **cp, char *filename);
extern void fcache_rawdump(int fd, int num);
extern void fcache_dump(DESC *d, int num);
extern void fcache_send(dbref player, int num);
extern void fcache_load(dbref player);
extern void fcache_init(void);

/* core_timer.c */
extern void check_cron(void);
extern char *parse_cronlist(dbref player, unsigned char *bits, int low, int high, char *bufp);
extern int call_cron(dbref player, dbref thing, int attrib, char *timestr);
extern void do_cron(dbref player, dbref cause, int key, char *objstr, char *timestr);
extern int cron_clr(dbref thing, int attr);
extern void do_crondel(dbref player, dbref cause, int key, char *objstr);
extern void do_crontab(dbref player, dbref cause, int key, char *objstr);
extern void init_timer(void);
extern void dispatch(void);
extern void do_timewarp(dbref player, dbref cause, int key, char *arg);

/* core_version.c */
extern void do_version(dbref player, dbref cause, int extra);
extern void init_version(void);
extern void log_version(void);
extern void format_version(void);

/* core_wildcard.c */
extern int check_literals(char *tstr, char *dstr);
extern int real_quick_wild(char *tstr, char *dstr);
extern int quick_wild(char *tstr, char *dstr);
extern int real_wild1(char *tstr, char *dstr, int arg);
extern int wild1(char *tstr, char *dstr, int arg);
extern int wild(char *tstr, char *dstr, char *args[], int nargs);
extern int wild_match(char *tstr, char *dstr);
extern int register_match(char *tstr, char *dstr, char *args[], int nargs);

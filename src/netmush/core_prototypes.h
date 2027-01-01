/**
 * @file core_prototypes.h
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Functions of the files core_*.c: start and stop, timer, log, signals, memory, hash tables, strings, backups
 * @ingroup core
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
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
extern char *__xtext(size_t size, const char *file, int line, const char *function, const char *var);
extern void *__xcalloc(size_t nmemb, size_t size, const char *file, int line, const char *function, const char *var);
extern void *__xrealloc(void *ptr, size_t size, const char *file, int line, const char *function, const char *var);
extern MEMTRACK *__xfind(void *ptr);
extern int __xcheck(void *ptr);
extern void __xtree_repair(void);
extern void keep_memory(void);
extern int __xfree(void *ptr);
extern void __xfree_later(void *ptr);
extern void xfree_waiting(void);
extern char *__xasprintf(const char *file, int line, const char *function, const char *var, const char *format, ...) PRINTF_FORMAT(5, 6);
extern char *__xavsprintf(const char *file, int line, const char *function, const char *var, const char *format, va_list va);
extern int __xsprintf(char *str, const char *format, ...) PRINTF_FORMAT(2, 3);
extern int __xvsprintf(char *str, const char *format, va_list ap);
extern int __xsnprintf(char *str, size_t size, const char *format, ...) PRINTF_FORMAT(3, 4);
extern int __xvsnprintf(char *str, size_t size, const char *format, va_list ap);
extern int __xsprintfcat(char *str, const char *format, ...) PRINTF_FORMAT(2, 3);
extern char *__xsafesprintf(char *buff, char **bufp, const char *format, ...) PRINTF_FORMAT(3, 4);
extern char *__xstrdup(const char *s, const char *file, int line, const char *function, const char *var);
extern char *__xstrcat(char *dest, const char *src);
extern char *__xstrncat(char *dest, const char *src, size_t n);
extern char *__xstrccat(char *dest, const char src);
extern char *__xstrnccat(char *dest, const char src, size_t n);
extern char *__xstrcpy(char *dest, const char *src);
extern char *__xstrncpy(char *dest, const char *src, size_t n);
extern void *__xmemmove(void *dest, const void *src, size_t n);
extern void *__xmemset(void *s, int c, size_t n);
extern void list_bufstats(dbref player);
extern void list_buftrace(dbref player);
extern void list_rawmemory(dbref player);
extern size_t total_rawmemory(void);
extern size_t __xsafestrncpy(char *dest, char **destp, const char *src, size_t n, size_t size);
extern int __xsafestrcatchr(char *dest, char **destp, char c, size_t size);
extern size_t __xsafestrncat(char *dest, char **destp, const char *src, size_t n, size_t size);
extern void __xsafeltos(char *dest, char **destp, long num, size_t size);

/* core_backup.c */
extern char **add_array(char **b, char *s, int *i);
extern char *mktimestamp(void);
extern void do_backup_mush(dbref player, dbref cause, int key);
extern int backup_mush(dbref player, dbref cause, int key);
extern int backup_run(const char *command);
extern void fork_and_backup(void);
extern int copy_file(char *src, char *dst, int flag);

/* core_dump.c */
extern void do_dump(dbref player, dbref cause, int key);
extern bool dump_database_internal(int dump_type);
extern void dump_database(void);
extern void fork_and_dump(dbref player, dbref cause, int key);
extern void call_all_modules_nocache(char *xfn);
extern int load_game(void);

/* core_events.c */
extern void run_event(dbref cause, const char *name, const char *format, ...) PRINTF_FORMAT(3, 4);
extern void run_object_event(dbref object, dbref cause, const char *name, const char *format, ...) PRINTF_FORMAT(4, 5);

/* core_hashtable.c */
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
extern void _log_perror(const char *file, int line, const char *primary, const char *secondary, const char *extra, const char *failing_object);
extern void _log_write_va(const char *file, int line, int key, const char *primary, const char *secondary, const char *format, va_list ap);
extern void _log_write(const char *file, int line, int key, const char *primary, const char *secondary, const char *format, ...) PRINTF_FORMAT(6, 7);
extern void log_write_raw(int key, const char *format, ...) PRINTF_FORMAT(2, 3);
extern char *log_getname(dbref target);
extern const char *log_gettype(dbref thing);
extern void do_logrotate(dbref player, dbref cause, int key);
extern void logfile_close(void);
extern char *log_archive_name(const char *file);

/* core_main.c */
extern void do_hashresize(dbref player, dbref cause, int key);
extern void do_timecheck(dbref player, dbref cause, int key);
extern FILE *fmkstemp(char *template);
extern void write_status_file(dbref player, char *message);
extern void do_shutdown(dbref player, dbref cause, int key, char *message);
extern void do_logwrite(dbref player, dbref cause, int key, char *msgtype, char *message);
extern void do_readcache(dbref player, dbref cause, int key);
extern void usage(char *prog, int which);
extern int main(int argc, char *argv[]);

/* core_module_api.c */
extern void register_api(char *module_name, char *api_name, API_FUNCTION *ftable);
extern void *request_api_function(char *api_name, char *fn_name);
extern void register_commands(CMDENT *cmdtab);
extern void register_prefix_cmds(const char *cmdchars);
extern void register_functions(FUN *functab);
extern void use_server_version(MODVER *version, const char *description);
extern void register_hashtables(MODHASHES *htab, MODHASHES *ntab);
extern unsigned int register_dbtype(char *modname);

/* core_object_lists.c */
extern void olist_push(void);
extern void olist_pop(void);
extern void olist_add(dbref item);
extern dbref olist_first(void);
extern dbref olist_next(void);

/* core_random.c */
extern bool random_bytes(void *data, size_t size);
extern uint64_t random_number(void);
extern uint64_t random_range(uint64_t low, uint64_t high);

/* core_digest.c */
extern void digest_base64(const unsigned char *digest, size_t size, char *text);
extern size_t digest_text(const char *name, const char *text, unsigned char *result);
extern size_t digest_hmac(const char *name, const char *text, const char *key, unsigned char *result);
extern uint32_t digest_crc32(uint32_t crc, const char *text);
extern bool sha256_file(const char *path, char text[SHA256_SIZE]);

/* core_signals.c */
extern void bsd_signal_enable(void);
extern void bsd_signal_log(const char *signame);

/* core_characters.c */
extern size_t utf8_size(const char *text);
extern size_t utf8_write_code(long code, char *out);
extern bool utf8_is_allowed(const char *text);
extern long utf8_read_code(const char *text, size_t *size);
extern size_t utf8_count(const char *text);
extern bool utf8_is_ascii(const char *text);
extern bool utf8_is_valid(const char *text);
extern size_t utf8_offset(const char *text, size_t count);
extern bool utf8_match(const char *text, const char *needle, size_t size);
extern bool utf8_contains(const char *set, const char *character, size_t size);
extern int utf8_width(const char *text, size_t size);
extern int utf8_width_in(const char *text, size_t size, int space);
extern int utf8_columns(const char *text);
extern size_t utf8_fit(const char *text, int columns);
extern int utf8_field(const char *text, int columns, bool cut);
extern size_t utf8_cut(const char *text, size_t size);
extern size_t utf8_unfinished(const char *text, const char *end);
extern size_t utf8_change_case(const char **text, bool upper, char *out);
extern int utf8_strcasecmp(const char *text1, const char *text2);
extern bool utf8_same_letter(const char *text1, const char *text2, size_t *size1, size_t *size2);
extern size_t utf8_fold(const char *text, char *out, size_t size);
extern void utf8_capitalize(char *text, char **end, size_t room);
extern bool utf8_is_alpha(const char *text);
extern bool utf8_is_alnum(const char *text);
extern size_t utf8_code_size(const char *text);
extern int utf8_base_letter(const char *text);
extern size_t utf8_clean(char *text, size_t room, bool latin1);
extern bool utf8_is_clean(const char *text);
extern bool utf8_is_visible(const char *text);
extern bool utf8_one_alphabet(const char *name);
extern bool utf8_is_upper(const char *text);
extern bool utf8_is_lower(const char *text);
extern int utf8_find_charset(const char *name, size_t size);
extern size_t utf8_to_client(const char *text, CLIENT_CHARSET charset, char *out);
extern int utf8_order(const char *text1, const char *text2, bool nocase);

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

/* core_suggest.c */
extern void suggest_start(SUGGESTIONS *found, const char *wanted);
extern bool suggest_is_close(const SUGGESTIONS *found, const char *name);
extern void suggest_name(SUGGESTIONS *found, const char *name);
extern void suggest_function(const char *wanted, dbref player, char *buff, char **bufc);
extern void suggest_command(dbref player, const char *command);
extern void suggest_write(const SUGGESTIONS *found, char *buff, char **bufc);

/* core_text_cache.c */
extern void do_list_file(dbref player, dbref cause, int extra, char *arg);
extern void fcache_rawdump(int fd, int num);
extern void fcache_dump(DESC *d, int num);
extern void fcache_send(dbref player, int num);
extern char *find_text_file(const char *name, const char *extension);
extern char *login_page_path(int num, int page);
extern void login_page_dump(DESC *d, int num);
extern void fcache_load(dbref player);
extern void fcache_init(void);

/* core_timer.c */
extern int call_cron(dbref player, dbref thing, int attrib, char *timestr);
extern void do_cron(dbref player, dbref cause, int key, char *objstr, char *timestr);
extern int cron_clr(dbref thing, int attr);
extern void do_crondel(dbref player, dbref cause, int key, char *objstr, char *rest);
extern void do_crontab(dbref player, dbref cause, int key, char *objstr);
extern void init_timer(void);
extern void dispatch(void);
extern void do_timewarp(dbref player, dbref cause, int key, char *arg);

/* core_version.c */
extern void do_version(dbref player, dbref cause, int extra);
extern void init_version(void);
extern void log_version(void);

/* core_wildcard.c */
extern int quick_wild(char *tstr, char *dstr);
extern int wild(char *tstr, char *dstr, char *args[], int nargs);
extern int wild_match(char *tstr, char *dstr);
extern int register_match(char *tstr, char *dstr, char *args[], int nargs);

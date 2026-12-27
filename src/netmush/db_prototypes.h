/**
 * @file db_prototypes.h
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Functions of the files db_*.c: database, attributes, flatfiles, checks
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2025 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "constants.h"
#include "typedefs.h"
#include "macros.h"

/* db_admin.c */
extern void do_attribute(dbref player, dbref cause, int key, char *aname, char *value);
extern void do_fixdb(dbref player, dbref cause, int key, char *arg1, char *arg2);

/* db_attr_list.c */
extern int al_decode(char **app);
extern void al_code(char **app, int atrnum);
extern bool Commer(dbref thing);
extern void al_extend(char **buffer, int *bufsiz, int len, bool copy);
extern int al_size(char *astr);
extern void al_store(void);
extern char *al_fetch(dbref thing);
extern void al_add(dbref thing, int attrnum);
extern void al_delete(dbref thing, int attrnum);
extern void al_destroy(dbref thing);
extern void atr_free(dbref thing);
extern void atr_cpy(dbref player, dbref dest, dbref source);
extern void atr_chown(dbref obj);
extern int atr_next(char **attrp);
extern void atr_push(void);
extern void atr_pop(void);
extern int atr_head(dbref thing, char **attrp);

/* db_attr_names.c */
extern void init_attrtab(void);
extern ATTR *atr_str(char *s);
extern void anum_extend(int newtop);
extern ATTR *atr_num(int anum);
extern int mkattr(char *buff);

/* db_attributes.c */
extern void makekey(dbref thing, int atr, UDB_ANAME *abuff);
extern char *atr_encode(char *iattr, dbref thing, dbref owner, int flags, int atr);
extern void atr_decode(char *iattr, char *oattr, dbref thing, dbref *owner, int *flags, int atr, int *alen);
extern void atr_clr(dbref thing, int atr);
extern void atr_add_raw(dbref thing, int atr, char *buff);
extern void atr_add(dbref thing, int atr, char *buff, dbref owner, int flags);
extern void atr_set_owner(dbref thing, int atr, dbref owner);
extern void atr_set_flags(dbref thing, int atr, dbref flags);
extern char *atr_get_raw(dbref thing, int atr); /* caller must XFREE */
extern char *atr_get_str(char *s, dbref thing, int atr, dbref *owner, int *flags, int *alen);
extern char *atr_get(dbref thing, int atr, dbref *owner, int *flags, int *alen);
extern bool atr_get_info(dbref thing, int atr, dbref *owner, int *flags);
extern char *atr_pget_str(char *s, dbref thing, int atr, dbref *owner, int *flags, int *alen);
extern char *atr_pget(dbref thing, int atr, dbref *owner, int *flags, int *alen);
extern int atr_pget_info(dbref thing, int atr, dbref *owner, int *flags);
extern int db_sync_attributes(void);

/* db_backend_gdbm.c */
#ifdef USE_GDBM
extern void usage_dbrecover(void);
extern void gdbm_panic(const char *mesg);
extern int dbrecover(int argc, char *argv[]);
#endif

/* db_backend_gdbm.c, db_backend_lmdb.c */
extern void usage_dbconvert(void);
extern int dbconvert(int argc, char *argv[]);

/* db_boolexp.c */
extern bool getboolexp1(FILE *f, BOOLEXP **lock);
extern bool getboolexp(FILE *f, BOOLEXP **lock);
extern void putbool_subexp(FILE *f, BOOLEXP *b);
extern void putboolexp(FILE *f, BOOLEXP *b);

/* db_check.c */
extern void Log_pointer_err(dbref prior, dbref obj, dbref loc, dbref ref, const char *reftype, const char *errtype);
extern void Log_header_err(dbref obj, dbref loc, dbref val, int is_object, const char *valtype, const char *errtype);
extern void Log_simple_err(dbref obj, dbref loc, const char *errtype);
extern void check_pennies(dbref thing, int limit, const char *qual);
extern void check_dead_refs(void);
extern void check_loc_exits(dbref loc);
extern void check_exit_chains(void);
extern void check_misplaced_obj(dbref *obj, dbref back, dbref loc);
extern void check_loc_contents(dbref loc);
extern void check_contents_chains(void);
extern void do_dbck(dbref player, dbref cause, int key);

/* db_convert.c */
extern void dbconvert_find_modules(const char *name);
extern bool dbconvert_write(char *file, int format, int version, bool modules);
extern void info(int fmt, int flags, int ver);
extern void recover_flatfile(char *flat);
extern void dbconvert_remove(char *path);
extern bool dbconvert_read(char *name, char *path, int *format, int *version, int *flags);

/* db_files.c */
extern void tf_xclose(FILE *fd);
extern int tf_fiddle(int tfd);
extern int tf_xopen(char *fname, int mode);
extern const char *mode_txt(int mode);
extern void tf_init(void);
extern int tf_open(char *fname, int mode);
extern void tf_close(int fdes);
extern FILE *tf_fopen(char *fname, int mode);
extern void tf_fclose(FILE *fd);
extern uint32_t crc32_add(uint32_t crc, const char *data, size_t size);

/* db_flatfile.c */
extern dbref db_read_flatfile(FILE *f, int *db_format, int *db_version, int *db_flags);
extern dbref db_write_flatfile(FILE *f, int format, int version);
extern bool db_flatfile_complete(FILE *f);
extern bool valid_number(int number, int first, int next);
extern bool valid_attribute(int number);

/* db_flatfile_v3.c */
extern bool flat3_check(FILE *f);
extern dbref flat3_read(FILE *f, int *db_format, int *db_version, int *db_flags);
extern int flat3_write(FILE *f, int flags, int next, const int *old_table, int *n_atrt);

/* db_flatfile_v4.c */
extern void flat4_write(FILE *f, int next, const int *old_table);
extern bool flat4_detect(FILE *f);
extern bool flat4_check(FILE *f);
extern dbref flat4_read(FILE *f);

/* db_fwdlist.c */
extern void fwdlist_set(dbref thing, FWDLIST *ifp);
extern void fwdlist_clr(dbref thing);
extern int fwdlist_load(FWDLIST *fp, dbref player, char *atext);
extern int fwdlist_rewrite(FWDLIST *fp, char *atext);
extern int fwdlist_ck(int key, dbref player, dbref thing, int anum, char *atext);
extern FWDLIST *fwdlist_get(dbref thing);

/* db_module.c */
extern FILE *db_module_flatfile(char *filename, bool wrflag);
extern char *db_module_flat_write(MODULE *mp, const char *gamefile);
extern bool db_module_flat_export(const char *gamefile);
extern char *db_module_flat_exists(const char *gamefile);
extern bool db_module_flat_load(const char *gamefile, bool force, bool install);
extern void db_module_keep_damaged(const char *modname);
extern void db_module_save_changes(void);
extern void db_module_write(MODULE *mp, void (*writer)(FILE *));

/* db_objects.c */
extern void safe_name(dbref thing, char *outbuf, char **bufc);
extern char *Name(dbref thing);
extern char *PureName(dbref thing);
extern void s_Name(dbref thing, char *s);
extern void free_old_names(void);
extern void safe_exit_name(dbref it, char *buff, char **bufc);
extern void s_Pass(dbref thing, const char *s);
extern void initialize_objects(dbref first, dbref last);
extern void db_grow(dbref newtop);
extern void db_free(void);
extern void db_make_minimal(void);
extern int init_database(char *dbfile);

/* db_propdir.c */
extern void propdir_set(dbref thing, PROPDIR *ifp);
extern void propdir_clr(dbref thing);
extern int propdir_load(PROPDIR *fp, dbref player, char *atext);
extern int propdir_rewrite(PROPDIR *fp, char *atext);
extern int propdir_ck(int key, dbref player, dbref thing, int anum, char *atext);
extern PROPDIR *propdir_get(dbref thing);

/* db_records.c */
extern int db_read(void);
extern dbref db_write(void);
extern void db_save_changes(void);

/* db_restart.c */
extern void dump_restart_db(void);
extern bool find_restart_db(void);
extern void load_restart_db(void);

/* db_serialization.c */
extern UDB_OBJECT *unroll_obj(char *data);
extern char *rollup_obj(UDB_OBJECT *o);
extern int obj_siz(UDB_OBJECT *o);
extern void objfree(UDB_OBJECT *o);
extern char *obj_get_attrib(int anam, UDB_OBJECT *obj);
extern void obj_set_attrib(int anam, UDB_OBJECT *obj, char *value);
extern void obj_del_attrib(int anam, UDB_OBJECT *obj);
extern UDB_OBJECT *get_free_objpipe(unsigned int obj);
extern char *pipe_get_attrib(int anum, unsigned int obj);
extern void pipe_set_attrib(int anum, unsigned int obj, char *value);
extern void pipe_del_attrib(int anum, unsigned int obj);
extern void attrib_sync(void);
extern void attrib_set_dirty(void);

/* db_storage.c */
extern void dddb_setsync(int flag);
extern int dddb_commit(void);
extern bool dddb_is_full(void);
extern int dddb_optimize(void);
extern int dddb_init(void);
extern int dddb_setfile(char *fil);
extern bool dddb_close(void);
extern UDB_DATA db_get(UDB_DATA gamekey, unsigned int type);
extern int db_put(UDB_DATA gamekey, UDB_DATA gamedata, unsigned int type);
extern int db_del(UDB_DATA gamekey, unsigned int type);
extern void db_lock(void);
extern void db_unlock(void);

/* db_upgrade.c */
extern int unscramble_attrnum(int attrnum);
extern void upgrade_flags(FLAG *flags1, FLAG *flags2, FLAG *flags3, dbref thing, int db_format, int db_version);
extern void fix_mux_zones(void);
extern void fix_typed_quotas(void);

/* db_user_attributes.c */
extern void vattr_init(void);
extern VATTR *vattr_find(char *name);
extern VATTR *vattr_alloc(char *name, int flags);
extern VATTR *vattr_define(char *name, int number, int flags);
extern void vattr_delete(char *name);
extern VATTR *vattr_rename(char *name, char *newname);
extern VATTR *vattr_first(void);
extern VATTR *vattr_next(VATTR *vp);
extern void fixcase(char *name);
extern char *store_string(char *str);

/* db_values.c */
extern dbref parse_dbref_only(const char *s);
extern dbref parse_objid(const char *s, const char *p);
extern dbref parse_dbref(const char *s);
extern void putstring(FILE *f, const char *s);
extern void putref(FILE *f, int d);
extern void putlong(FILE *f, long l);
extern char *getstring(FILE *f, bool new_strings);
extern dbref getref(FILE *f);
extern long getlong(FILE *f);

/* db_zone.c */
extern bool check_zone(dbref player, dbref thing);
extern bool check_zone_for_player(dbref player, dbref thing);

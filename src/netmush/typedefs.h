/**
 * @file typedefs.h
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Core typedefs for dbrefs, flags, buffers, and engine data structures
 * @ingroup headers
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#pragma once

#include <stdint.h>
#include <stdio.h>
#include <stdbool.h>
#include <time.h>
#include <sys/select.h>
#include <sys/time.h>
#include <netinet/in.h>

typedef int dbref; /*!< Number of an object, or NOTHING, AMBIGUOUS, HOME or NOPERM */
typedef int FLAG; /*!< Word of flags */
typedef int POWER; /*!< Word of powers */

/**
 * @brief Memory tracking header structure
 *
 * Alignment is configured at build time via CMake based on target architecture.
 * This ensures optimal cache line alignment and prevents false sharing.
 * Default alignments: x86_64/ARM64=16 bytes, x86/ARM32=8 bytes.
 *
 * @note The alignment value must match MEMTRACK_ALIGNMENT from config.h
 */
typedef struct tracemem_header
{
    size_t size; /*!< Size that was asked for */
    void *bptr; /*!< The memory that the caller got */
    const char *file; /*!< File of the source that asked for it */
    int line; /*!< Line in this file */
    int later; /*!< 1 once it is given to XFREE_LATER() */
    const char *function; /*!< Function that asked for it */
    const char *var; /*!< What it is for */
    char *magic; /*!< Not aligned: only read and write it with memcpy() */
    struct tracemem_header *next; /*!< Next block, in the order of the requests */
    struct tracemem_header *prev; /*!< Previous block */
    struct tracemem_header *same;  /*!< Next block with the same place in the table of the blocks */
    struct tracemem_header *left;  /*!< Tree of the blocks, sorted by address. Its own address: not in the tree yet */
    struct tracemem_header *right; /*!< See `left` */
} __attribute__((aligned(MEMTRACK_ALIGNMENT))) MEMTRACK;

/** @brief What \@hook runs for a command, or what a permission of a command asks */
typedef struct hookentry
{
    dbref thing; /*!< Object that has the attribute */
    int atr;  /*!< Attribute, or NOTHING for all the $-commands of the object */
    bool now; /*!< Run the $-command at once, not from the queue */
    time_t created; /*!< When the object was created: see same_object() */
} HOOKENT;

/** How a hook runs the $-commands of an object: see atr_match_hook() */
typedef struct matchhook
{
    int atr;                                  /*!< Only this attribute, or NOTHING */
    bool now;                                 /*!< Run it at once */
    void (*evaluate)(void *data, char *args[]); /*!< Called with what the pattern found, before the $-command runs */
    void *data; /*!< First argument of the functions */
} MATCHHOOK;

/** @brief List of names with a number */
typedef struct key_linked_list
{
    char *name; /*!< Name */
    int data; /*!< Number */
    struct key_linked_list *next; /*!< Next one, or NULL */
} KEYLIST;

/** @brief List of names with a text */
typedef struct str_linked_list
{
    char *name; /*!< Name */
    char *value; /*!< Text */
    struct str_linked_list *next; /*!< Next one, or NULL */
} LINKEDLIST;

/** @brief Function of a module that decides a permission */
typedef struct named_function
{
    char *fn_name; /*!< Its name in the configuration */
    int (*handler)(dbref); /*!< The function: true if this object can */
} NAMEDFUNC;

/** @brief Functions of modules that decide a permission of a command or of a function */
typedef struct external_funcs
{
    int num_funcs; /*!< How many */
    NAMEDFUNC **ext_funcs; /*!< The functions */
} EXTFUNCS;

/** @brief Global registers */
typedef struct global_register_data
{
    int q_alloc; /*!< Room for the registers of one character */
    char **q_regs; /*!< Values of the registers of one character */
    int *q_lens; /*!< Their lengths */
    int xr_alloc; /*!< Room for the registers with a long name */
    char **x_names; /*!< Their names */
    char **x_regs; /*!< Their values */
    int *x_lens; /*!< Their lengths */
    int dirty; /*!< Changes each time that a register changes */
} GDATA;

typedef struct bque BQUE; /*!< Command queue */
/** @brief List of commands that waits in the queue */
struct bque
{
    BQUE *next;              /*!< pointer to next command */
    dbref player;            /*!< player who will do command - halt is #-1 */
    dbref cause;             /*!< player causing command (for %N) */
    int pid;                 /*!< internal process ID */
    time_t waittime;         /*!< time to run command */
    dbref sem;               /*!< blocking semaphore */
    int attr;                /*!< blocking attribute */
    char *text;              /*!< buffer for comm, env, and scr text */
    char *comm;              /*!< command */
    char *env[NUM_ENV_VARS]; /*!< environment vars */
    GDATA *gdata;            /*!< temp vars */
    int nargs;               /*!< How many args I have */
};

/**
 * Return values for cf_ functions.
 *
 */
typedef enum CF_RESULT
{
    CF_Failure = -1, /*!< Refused */
    CF_Success, /*!< Accepted */
    CF_Partial /*!< Accepted in part, or added to a list */
} CF_Result;

/**
 * @brief Function that reads the value of a configuration parameter
 *
 * This is the usual form of the cf_*() functions. CONF keeps a pointer without the arguments, because some of them
 * have another first argument: cf_site() takes a `long **`.
 *
 * @param vp     Where to store the value: often an `int *` or a `char **`
 * @param str    Value written in the configuration file, or given to \@admin
 * @param extra  Meaning depends on the function: a size, a table of names, a flag...
 * @param player Who changes the parameter, or NOTHING while the configuration files are read
 * @param cmd    Name of the parameter
 * @return CF_Success, CF_Partial if only a part of the value was accepted, or CF_Failure
 */
typedef CF_Result (*cf_interpreter_t)(int *vp, char *str, long extra, dbref player, char *cmd);

/**
 * DB Related typedefs
 *
 */

typedef char boolexp_type;

/** @brief Attribute */
typedef struct attr
{
    const char *name;                             /*!< This has to be first.  braindeath. */
    int number;                                   /*!< attr number */
    int flags;                                    /*!< attr flags */
    int (*check)(int, dbref, dbref, int, char *); /*!< check function */
} ATTR;

extern ATTR attr[];

extern ATTR **anum_table;

typedef struct boolexp BOOLEXP;
/** @brief Part of a lock: a tree */
struct boolexp
{
    boolexp_type type; /*!< BOOLEXP_* */
    BOOLEXP *sub1; /*!< First part, for BOOLEXP_AND, BOOLEXP_OR and those that have one */
    BOOLEXP *sub2; /*!< Second part, for BOOLEXP_AND and BOOLEXP_OR */
    dbref thing; /*!< thing refers to an object */
};

/** @brief Object of the database */
typedef struct object
{
    dbref location;     /*!< PLAYER, THING: where it is */
                        /*!< ROOM: dropto: */
                        /*!< EXIT: where it goes to */
    dbref contents;     /*!< PLAYER, THING, ROOM: head of contentslist */
                        /*!< EXIT: unused */
    dbref exits;        /*!< PLAYER, THING, ROOM: head of exitslist */
                        /*!< EXIT: where it is */
    dbref next;         /*!< PLAYER, THING: next in contentslist */
                        /*!< EXIT: next in exitslist */
                        /*!< ROOM: unused */
    dbref link;         /*!< PLAYER, THING: home location */
                        /*!< ROOM, EXIT: unused */
    dbref parent;       /*!< ALL: defaults for attrs, exits, $cmds, */
    dbref owner;        /*!< PLAYER: domain number + class + moreflags */
                        /*!< THING, ROOM, EXIT: owning player number */
    dbref zone;         /*!< Whatever the object is zoned to. */
    FLAG flags;         /*!< ALL: Flags set on the object */
    FLAG flags2;        /*!< ALL: even more flags */
    FLAG flags3;        /*!< ALL: yet _more_ flags */
    POWER powers;       /*!< ALL: Powers on object */
    POWER powers2;      /*!< ALL: even more powers */
    time_t create_time; /*!< ALL: Time created (used in ObjID) */
    time_t last_access; /*!< ALL: Time last accessed */
    time_t last_mod;    /*!< ALL: Time last modified */
    /**
     * Make sure everything you want to write to the DBM database is in
     * the first part of the structure and included in DUMPOBJ
     *
     */
    FLAG module_flags;            /*!< ALL: Flags of the modules. In a record of their own: see object_module_flags.c */
    POWER module_powers;          /*!< ALL: Powers of the modules */
    int name_length;              /*!< ALL: Length of name string */
    int stack_count;              /*!< ALL: number of things on the stack */
    int vars_count;               /*!< ALL: number of variables */
    int struct_count;             /*!< ALL: number of structures */
    int instance_count;           /*!< ALL: number of struct instances */
    struct timeval cpu_time_used; /*!< ALL: CPU time eaten */
} OBJ;

/**
 * @brief The DUMPOBJ structure exists for use during database writes. It is a
 * duplicate of the OBJ structure except for items we don't need to write
 *
 */
// typedef struct dump_object DUMPOBJ;
/** @brief Object, as it is written in the database */
typedef struct dump_object
{
    dbref location;     /*!< PLAYER, THING: where it is */
                        /*!< ROOM: dropto: */
                        /*!< EXIT: where it goes to */
    dbref contents;     /*!< PLAYER, THING, ROOM: head of contentslist */
                        /*!< EXIT: unused */
    dbref exits;        /*!< PLAYER, THING, ROOM: head of exitslist */
                        /*!< EXIT: where it is */
    dbref next;         /*!< PLAYER, THING: next in contentslist */
                        /*!< EXIT: next in exitslist */
                        /*!< ROOM: unused */
    dbref link;         /*!< PLAYER, THING: home location */
                        /*!< ROOM, EXIT: unused */
    dbref parent;       /*!< ALL: defaults for attrs, exits, $cmds, */
    dbref owner;        /*!< PLAYER: domain number + class + moreflags */
                        /*!< THING, ROOM, EXIT: owning player number */
    dbref zone;         /*!< Whatever the object is zoned to. */
    FLAG flags;         /*!< ALL: Flags set on the object */
    FLAG flags2;        /*!< ALL: even more flags */
    FLAG flags3;        /*!< ALL: yet _more_ flags */
    POWER powers;       /*!< ALL: Powers on object */
    POWER powers2;      /*!< ALL: even more powers */
    time_t create_time; /*!< ALL: Time created (used in ObjID) */
    time_t last_access; /*!< ALL: Time last accessed */
    time_t last_mod;    /*!< ALL: Time last modified */
} DUMPOBJ;

typedef char *NAME; /*!< Name type */

/** @brief Log file of a kind of messages */
typedef struct logfiletable
{
    int log_flag; /*!< LOG_* */
    FILE *fileptr; /*!< File, or NULL for the usual one */
    char *filename; /*!< Its name */
} LOGFILETAB;

/** @brief Number in a hash table */
typedef struct numbertable
{
    int num; /*!< The number */
} NUMBERTAB;

/**
 * @brief File cache related typedefs
 *
 */

typedef struct filecache_hdr FCACHE;
typedef struct filecache_block_hdr FBLKHDR;
typedef struct filecache_block FBLOCK;

/** @brief Text of the login screen, kept in memory */
struct filecache_hdr
{
    char **filename; /*!< Parameter that has the name of its file */
    FBLOCK *fileblock; /*!< Text */
    const char *desc; /*!< Name for the messages */
};

/** @brief Part of such a text */
struct filecache_block
{
    struct filecache_block_hdr
    {
        struct filecache_block *nxt; /*!< Next part, or NULL */
        int nchars; /*!< How many bytes this one has */
    } hdr; /*!< Header */
    char data[MBUF_SIZE - sizeof(FBLKHDR)]; /*!< Bytes */
};

/**
 * @brief Power related typedefs
 *
 */

/**
 * Information about object powers.
 *
 */
typedef struct power_entry
{
    const char *powername;                       /*!< Name of the flag */
    int powervalue;                              /*!< Which bit in the object is the flag */
    int powerpower;                              /*!< Ctrl flags for this power (recursive? :-) */
    int listperm;                                /*!< Who sees this flag when set */
    int (*handler)(dbref, dbref, int, int, int); /*!< Handler for setting/clearing this flag */
} POWERENT;

/** @brief Powers of an object */
typedef struct powerset
{
    POWER word1; /*!< First word for power */
    POWER word2; /*!< Second word for power */
    POWER module; /*!< Powers of the modules */
} POWERSET;

/**
 * @brief Flags related typedefs
 *
 */

/**
 * @brief Information about object flags.
 *
 */
typedef struct flag_entry
{
    const char *flagname;                        /*!< Name of the flag */
    int flagvalue;                               /*!< Which bit in the object is the flag */
    char flaglett;                               /*!< Flag letter for listing */
    int flagflag;                                /*!< Ctrl flags for this flag (recursive? :-) */
    int listperm;                                /*!< Who sees this flag when set */
    int (*handler)(dbref, dbref, int, int, int); /*!< Handler for setting/clearing this flag */
} FLAGENT;

/**
 * @brief Flags and powers of a module, for register_flags() and register_powers(). A table ends with a NULL name
 *
 */
typedef struct module_flag
{
    const char *name; /*!< Uppercase letters, digits and _ */
    char letter;      /*!< Shown after the number of the object, or 0 */
    int set;          /*!< Who can set it: CA_PUBLIC, CA_ADMIN, CA_WIZARD or CA_GOD */
    int see;          /*!< Who can see it: CA_PUBLIC, CA_WIZARD or CA_GOD, and CA_NO_DECOMP to hide it from \@decompile */
    FLAG bit;         /*!< Filled by the server. 0 if it refused this flag */
} MODULE_FLAG;

/** @brief Power that a module gives to register_powers() */
typedef struct module_power
{
    const char *name; /*!< Lowercase letters, digits and _ */
    int set;          /*!< Who can give it: the same values */
    int see;          /*!< Who can see it */
    POWER bit;        /*!< Filled by the server. 0 if it refused this power */
} MODULE_POWER;

/**
 * @brief Fundamental object types
 *
 */
typedef struct object_entry
{
    const char *name; /*!< Name of the type */
    char lett; /*!< Letter after the number of an object */
    int perm; /*!< Who can see it: CA_* */
    int flags; /*!< What this type has: OF_* */
} OBJENT;

/** @brief Flags of an object */
typedef struct flagset
{
    FLAG word1; /*!< First word, with the type */
    FLAG word2; /*!< Second word */
    FLAG word3; /*!< Third word */
    FLAG module; /*!< Flags of the modules */
} FLAGSET;

/**
 * @brief Functions related typedefs
 *
 */

/** @brief Function of the softcode */
typedef struct fun
{
    const char *name;                                                               /*!< Function name */
    void (*fun)(char *, char **, dbref, dbref, dbref, char **, int, char *[], int); /*!< Handler */
    int nargs;                                                                      /*!< Number of args needed or expected */
    unsigned int flags;                                                             /*!< Function flags */
    int perms;                                                                      /*!< Access to function */
    EXTFUNCS *xperms;                                                               /*!< Extended access to function */
} FUN;

/** @brief Function made by \@function */
typedef struct ufun
{
    char *name;         /*!< Function name */
    dbref obj;          /*!< Object ID */
    time_t created;     /*!< When the object was created: see same_object() */
    int atr;            /*!< Attribute ID */
    unsigned int flags; /*!< Function flags */
    int perms;          /*!< Access to function */
    struct ufun *next;  /*!< Next ufun in chain */
} UFUN;

/** @brief Separator of a list */
typedef struct delim
{
    size_t len; /*!< Its length */
    char str[MAX_DELIM_LEN]; /*!< Its text */
} Delim;

/** @brief Variable of setx() */
typedef struct var_entry
{
    char *text; /*!< variable text */
} VARENT;

/** @brief Component of a structure */
typedef struct component_def
{
    int (*typer_func)(char *); /*!< type-checking handler */
    char *def_val;             /*!< default value */
} COMPONENT;

/** @brief Definition of a structure */
typedef struct structure_def
{
    char *s_name;        /*!< name of the structure */
    char **c_names;      /*!< array of component names */
    COMPONENT **c_array; /*!< array of pointers to components */
    int c_count;         /*!< number of components */
    char delim;          /*!< output delimiter when unloading */
    int need_typecheck;  /*!< any components without types of any? */
    int n_instances;     /*!< number of instances out there */
    char *names_base;    /*!< pointer for later freeing */
    char *defs_base;     /*!< pointer for later freeing */
} STRUCTDEF;

/** @brief Instance of a structure */
typedef struct instance_def
{
    STRUCTDEF *datatype; /*!< pointer to structure data type def */
} INSTANCE;

/** @brief Value of a component of an instance */
typedef struct data_def
{
    char *text; /*!< Value */
} STRUCTDATA;

typedef struct object_stack OBJSTACK;
/** @brief Item of the stack of an object */
struct object_stack
{
    char *data; /*!< Text */
    OBJSTACK *next; /*!< Item under this one, or NULL */
};

/** @brief Grid of an object */
typedef struct object_grid
{
    int rows; /*!< How many rows */
    int cols; /*!< How many columns */
    char ***data; /*!< Texts, by row then by column. NULL for an empty cell */
} OBJGRID;

/** @brief All the functions that modules give for the permissions */
typedef struct object_xfuncs
{
    NAMEDFUNC **func; /*!< The functions */
    int count; /*!< How many */
} OBJXFUNCS;

/**
 * @brief Search structure, used by \@search and search().
 *
 */
typedef struct search_type
{
    int s_wizard; /*!< The player can see all the objects */
    dbref s_owner; /*!< Player who searches */
    dbref s_rst_owner; /*!< Owner of the objects, or ANY_OWNER */
    int s_rst_type; /*!< Type of the objects, or NOTYPE */
    FLAGSET s_fset; /*!< Flags of the objects */
    POWERSET s_pset; /*!< Powers of the objects */
    dbref s_parent; /*!< Parent of the objects, or NOTHING */
    dbref s_zone; /*!< Zone of the objects, or NOTHING */
    char *s_rst_name; /*!< Start of their name, or NULL */
    char *s_rst_eval; /*!< Text that must be true for them, or NULL */
    char *s_rst_ufuntxt; /*!< The same, from an attribute, or NULL */
    int low_bound; /*!< First object */
    int high_bound; /*!< Last object */
} SEARCH;

/**
 * * @brief Stats structure, used by \@stats and stats().
 *
 */
typedef struct stats_type
{
    int s_total; /*!< All */
    int s_rooms; /*!< Rooms */
    int s_exits; /*!< Exits */
    int s_things; /*!< Things */
    int s_players; /*!< Players */
    int s_going; /*!< Objects that will be destroyed */
    int s_garbage; /*!< Numbers without an object */
    int s_unknown; /*!< Objects with a type that does not exist */
} STATS;

/**
 * @brief Help related typedefs
 *
 */

/** @brief Topic, in the index of a help file */
typedef struct
{
    long pos;                       /*!< index into help file */
    int len;                        /*!< length of help entry */
    char topic[TOPIC_NAME_LEN + 1]; /*!< topic of help entry */
} help_indx;

#define MAX_SUGGESTIONS 3 /*!< Names given for a name with a typing error */
#define MAX_SUGGESTED 60  /*!< Longest name that is compared */

/**
 * @brief Names that look like one that does not exist. See core_suggest.c
 */
typedef struct
{
	const char *wanted;								  /*!< Name that does not exist */
	int errors;										  /*!< Errors of the names found, or the limit. -1 if there is nothing to look for */
	int count;										  /*!< Number of names */
	char names[MAX_SUGGESTIONS][MAX_SUGGESTED + 4]; /*!< Names, the nearest ones in alphabetical order */
} SUGGESTIONS;

/**
 * Pointers to this struct is what gets stored in the help_htab's
 *
 */
struct help_entry
{
    int pos; /*!< Position, copied from help_indx */
    int len; /*!< Length of entry, copied from help_indx */
    const char *file; /*!< Path of the text, without its extension. It is not freed with the entry */
};

/** @brief List of topics, while the index is made */
typedef struct _help_indx_list
{
    help_indx entry; /*!< Topic */
    struct _help_indx_list *next; /*!< Next one, or NULL */
} help_indx_list;

/**
 * @brief htab related typedefs
 *
 */

/** @brief Key of a hash table */
typedef union
{
    char *s; /*!< Text */
    int i; /*!< Number */
} HASHKEY;

/** @brief Entry of a hash table */
typedef struct hashentry
{
    HASHKEY target; /*!< Key */
    int *data; /*!< Value */
    int flags; /*!< HASH_* */
    struct hashentry *next; /*!< Next entry in the same place, or NULL */
} HASHENT;

/** @brief Hash table */
typedef struct hashtable
{
    int hashsize; /*!< Number of places, a power of 2 */
    int mask; /*!< Bits that give the place */
    int checks; /*!< Entries looked at, since the statistics started */
    int scans; /*!< Searches */
    int max_scan; /*!< Most entries looked at in one search */
    int hits; /*!< Searches that found something */
    int entries; /*!< Entries now */
    int deletes; /*!< Entries removed */
    int nulls; /*!< Places without an entry */
    int flags; /*!< HT_* */
    HASHENT **entry; /*!< The places */
    int last_hval;       /*!< Used for hashfirst & hashnext. */
    HASHENT *last_entry; /*!< like last_hval */
} HASHTAB;

/** @brief Hash table of a module */
typedef struct mod_hashes
{
    char *tabname; /*!< Name for \@list hashstats */
    HASHTAB *htab; /*!< Table */
    int size_factor; /*!< First size, multiplied by the parameter `hash_factor` */
    int min_size; /*!< Smallest size */
} MODHASHES;

/**
 * Definition of a name table
 *
 */
typedef struct name_table
{
    char *name; //!< Name of the entry
    int minlen; //!< Minimum length of the entry
    int perm;   //!< Permissions
    int flag;   //!< Flags
} NAMETAB;

/**
 * Command related typedefs
 *
 */

/** @brief Attribute that \@addcommand gives to a command */
typedef struct addedentry
{
    dbref thing; /*!< Object that has it */
    time_t created; /*!< When the object was created: see same_object() */
    int atr; /*!< Attribute */
    char *name; /*!< Name of the command */
    struct addedentry *next; /*!< Next one for this command, or NULL */
} ADDENT;

/**
 * @brief Function of a command, or what \@addcommand gave to it
 *
 * `callseq` of the command says which member is used: the table of a command names the same one, so the compiler checks
 * the arguments of the function.
 */
typedef union cmdfunction
{
    void (*any)(void);                                                                       /*!< Any function: to copy it or to compare it, never to call it */
    void (*no_args)(dbref, dbref, int);                                                      /*!< CS_NO_ARGS */
    void (*one_arg)(dbref, dbref, int, char *);                                              /*!< CS_ONE_ARG */
    void (*one_arg_unparse)(dbref, char *);                                                  /*!< CS_ONE_ARG, CS_UNPARSE */
    void (*one_arg_cmdargs)(dbref, dbref, int, char *, char *[], int);                       /*!< CS_ONE_ARG, CS_CMDARG */
    void (*two_args)(dbref, dbref, int, char *, char *);                                     /*!< CS_TWO_ARG */
    void (*two_args_cmdargs)(dbref, dbref, int, char *, char *, char *[], int);              /*!< CS_TWO_ARG, CS_CMDARG */
    void (*two_args_argv)(dbref, dbref, int, char *, char *[], int);                         /*!< CS_TWO_ARG, CS_ARGV */
    void (*two_args_argv_cmdargs)(dbref, dbref, int, char *, char *[], int, char *[], int);  /*!< CS_TWO_ARG, CS_ARGV, CS_CMDARG */
    ADDENT *added;                                                                           /*!< Its attributes, with CS_ADDED */
} CMDFUNCTION;

/** @brief Command */
typedef struct cmdentry
{
    char *cmdname; /*!< Name */
    NAMETAB *switches; /*!< Its switches, or NULL */
    int perms; /*!< Who can use it: CA_* */
    int extra; /*!< First value of the key that its function gets */
    int callseq; /*!< How to read its arguments and to call it: CS_* */
    HOOKENT *userperms; /*!< Attribute that says who can use it, or NULL */
    HOOKENT *pre_hook; /*!< What runs before it, or NULL */
    HOOKENT *post_hook; /*!< What runs after it, or NULL */
    CMDFUNCTION info; /*!< What it runs */
    HOOKENT *override; /*!< $-command to run in place of the command */
    HOOKENT *extend;   /*!< $-command to run when a switch is unknown */
} CMDENT;

/**
 * @brief Interface related typedefs
 *
 */

/** @brief Header of a line that waits */
typedef struct cmd_block_hdr
{
    struct cmd_block *nxt; /*!< Next line, or NULL */
} CBLKHDR;

/** @brief Line that a client typed, and that waits */
typedef struct cmd_block
{
    CBLKHDR hdr; /*!< Header */
    char cmd[LBUF_SIZE - sizeof(CBLKHDR)]; /*!< Line */
} CBLK;

/** @brief Header of a part of the text for a client */
typedef struct text_block_hdr
{
    struct text_block *nxt; /*!< Next part, or NULL */
    char *start; /*!< First byte that is not sent */
    char *end; /*!< Where to write next */
    int nchars; /*!< Bytes that are not sent */
} TBLKHDR;

/** @brief Part of the text that waits for a client */
typedef struct text_block
{
    TBLKHDR hdr; /*!< Header */
    char *data; /*!< Bytes */
} TBLOCK;

/** @brief What \@program keeps while it waits for a line */
typedef struct prog_data
{
    dbref wait_cause; /*!< Object that started it */
    GDATA *wait_data; /*!< Global registers */
} PROG;

struct descriptor_data;

typedef struct message MESSAGE; /*!< What \@message sends: see cmd_message.c */

/**
 * @brief Protocol of a connection: Telnet, or the one that a module gives to session_open()
 *
 * None of these functions may free the session: use session_close().
 */
typedef struct session_handler
{
    const char *name;                                                             /*!< For the logs, and for WHO: 6 characters at most */
    bool (*input)(struct descriptor_data *d);                                     /*!< The descriptor can be read. Returns false if the client is gone */
    void (*output)(struct descriptor_data *d, const char *data, size_t len);      /*!< Text for the player */
    void (*command_begin)(struct descriptor_data *d);                             /*!< Before a command of this session, can be NULL */
    bool (*command)(struct descriptor_data *d, const char *command);              /*!< Runs it instead of the game if it returns true, can be NULL */
    void (*command_end)(struct descriptor_data *d);                               /*!< After it, unless it closed the session, can be NULL */
    void (*flush)(struct descriptor_data *d);                                     /*!< Before the server waits, can be NULL */
    void (*closed)(struct descriptor_data *d, int reason);                        /*!< Last call: free session_data here, can be NULL */
    char *(*encode)(struct descriptor_data *d, char *text);                       /*!< Text for the character set of the client. Returns the same, or releases it and returns another. NULL for UTF-8 */
    void (*prompt)(struct descriptor_data *d, const char *text);                  /*!< Text that waits for an answer on the same line, NULL to send it as any text */
    const char *(*charset)(struct descriptor_data *d, const char *name);          /*!< Changes the character set, unless the name is empty. Returns its name, or NULL if it does not know it. NULL for UTF-8 only */
    void (*hide)(struct descriptor_data *d, bool hidden);                         /*!< Hides the next line typed, a password, or shows what is typed again. NULL if the protocol does not show it */
    void (*login)(struct descriptor_data *d, bool accepted);                      /*!< Answer to a name and a password that the protocol gave itself: it has no login screen before. NULL for the others */
    void (*data)(struct descriptor_data *d, const char *data);                    /*!< Data for a client that accepts them (GMCP): a name, then a space and a JSON text, or nothing. NULL if the protocol has none */
    bool (*accept)(struct descriptor_data *d, dbref player);                      /*!< Last word on a login whose password is right. If it returns false, it told why. NULL accepts everybody */
    const char *encrypted;                                                        /*!< Nobody can read it on the network: the word of terminfo() for it, or NULL */
    bool terminal;                                                                /*!< Somebody reads it: it has the login screen, stays during a restart, and loses its oldest text if it is too slow */
    int login_page;                                                               /*!< LOGIN_PAGE_...: its own part of the login screen, or 0 */
} SESSION_HANDLER;

/** @brief Characters that a client can show */
typedef enum
{
    CLIENT_UTF8, /*!< UTF-8 */
    CLIENT_LATIN1, /*!< ISO 8859-1 */
    CLIENT_ASCII /*!< ASCII */
} CLIENT_CHARSET;

/** A part of a text that types a command */
typedef struct
{
    size_t start;  /*!< Its first byte in the text */
    size_t end;    /*!< The byte after its last one */
    char *command; /*!< What a click types */
    bool prompt;   /*!< The click only writes it in the line of the player */
} TEXT_LINK;

/** Links of a text, for notify_links(). It starts with zeros */
typedef struct
{
    TEXT_LINK *link; /*!< The links */
    size_t count; /*!< How many */
    size_t room; /*!< Room for them */
} TEXT_LINKS;

/** @brief Connection of a client */
typedef struct descriptor_data
{
    int descriptor; /*!< Descriptor, which is also its number in WHO */
    int flags; /*!< DS_* */
    int retries_left; /*!< Wrong passwords that it can still type */
    unsigned long login_id; /*!< Request that waits for the hash of a password, 0 if none */
    unsigned long login_turn; /*!< Turn of this request */
    bool login_ready;       /*!< The hash is known */
    char *login_password;   /*!< Password that was typed, NULL if none was checked */
    char *login_setting;    /*!< Hash of the player when the request was sent */
    char *login_hash;       /*!< Hash of the password that was typed, NULL if it failed */
    char *login_old_password; /*!< The same without its accents, NULL if it was not checked */
    char *login_old_hash;   /*!< Its hash */
    char *login_new_password; /*!< New password, NULL if none was hashed */
    char *login_new_hash;   /*!< Its hash */
    char *login_name;       /*!< Name typed with "cn", "cnd" or "create": the next line is its password. NULL if there is none */
    char *login_first;      /*!< Password of a new character, typed once: the next line must be the same. NULL if there is none */
    char *login_key;        /*!< Public key that proved this name with SSH: no password is needed. NULL if there is none */
    int login_kind;         /*!< LOGIN_KIND_...: which one it was */
    bool login_asked;       /*!< A connection program waits for the answer: see login() */
    int width;              /*!< Columns of the screen of the client, 0 if not known */
    int height;             /*!< Its lines */
    int terminal_colors;    /*!< Sum of the TERMINAL_ values */
    char *terminal_name;    /*!< Name of the client, NULL if not known */
    char *client_data;      /*!< Data that the client sent before the login, one in each line: they wait for it. NULL if there are none */
    int command_count; /*!< Commands typed */
    int timeout; /*!< Seconds without a command before it is closed */
    int host_info; /*!< What the rules of sites say of its address: H_* */
    char addr[51]; /*!< Name of its address, or the address */
    char username[11]; /*!< Name of the user at this address, or an empty text */
    char *doing; /*!< Text of \@doing */
    dbref player; /*!< Player, or NOTHING on the login screen */
    int *colormap; /*!< Colors changed by \@colormap, or NULL */
    char *output_prefix; /*!< Text before the answer to a command, or NULL */
    char *output_suffix; /*!< Text after it, or NULL */
    int output_size; /*!< Bytes that wait to be sent */
    long long output_tot; /*!< Bytes sent */
    long long output_lost; /*!< Bytes thrown away: the client was too slow */
    TBLOCK *output_head; /*!< First part of the text that waits */
    TBLOCK *output_tail; /*!< Last part */
    int input_size; /*!< Bytes typed that wait */
    long long input_tot; /*!< Bytes typed */
    long long input_lost; /*!< Bytes thrown away: a line was too long */
    CBLK *input_head; /*!< First line that waits */
    CBLK *input_tail; /*!< Last one */
    time_t connected_at; /*!< When it connected */
    time_t last_time; /*!< When the last command was typed, or 0 */
    int quota; /*!< Commands that it can still run now */
    PROG *program_data; /*!< \@program that waits for a line, or NULL */
    struct in6_addr address;        /*!< Address of the client, :: if it does not come from the network: see net_address.c */
    const SESSION_HANDLER *handler; /*!< Protocol of the client */
    void *session_data;             /*!< Data of this protocol */
    int close_reason;               /*!< Session to close by the main loop, 0 if not */
    struct descriptor_data *hashnext; /*!< Next connection of the same player, or NULL */
    struct descriptor_data *next; /*!< Next connection, or NULL */
    struct descriptor_data **prev; /*!< Place that points to this one */
} DESC;

/**
 * @brief UDB related typedefs
 *
 */

/**
 * For MUSH, an int works great as an object ID And attributes are zero
 * terminated strings, so we heave the size out. We hand around attribute
 * identifiers in the last things.
 *
 */
typedef struct udb_aname
{
    unsigned int object; /*!< Object */
    unsigned int attrnum; /*!< Attribute */
} UDB_ANAME;

/**
 * In general, we want binary attributes, so we do this.
 *
 */
typedef struct udb_attrib
{
    int attrnum; /*!< MUSH specific identifier */
    int size; /*!< Size of the text, with its end */
    char *data; /*!< Text */
} UDB_ATTRIB;

/**
 * An object is a name, an attribute count, and a vector of attributes which
 * Attr's are stowed in a contiguous array pointed at by atrs.
 *
 */
typedef struct udb_object
{
    unsigned int name; /*!< Number of the object */
    time_t counter; /*!< When it was last used: the oldest one leaves the cache */
    int dirty; /*!< It must be written to the database */
    int at_count; /*!< How many attributes */
    UDB_ATTRIB *atrs; /*!< Attributes, sorted by number */
} UDB_OBJECT;

/** @brief Key or value of the database */
typedef struct udb_data
{
    void *dptr; /*!< Bytes */
    int dsize; /*!< How many */
} UDB_DATA;

/**
 * @brief Match related typedefs
 *
 */

/** @brief Search of an object by its name */
typedef struct match_state
{
    int confidence;      /*!< How confident are we?  CON_xx */
    int count;           /*!< # of matches at this confidence */
    int pref_type;       /*!< The preferred object type */
    int check_keys;      /*!< Should we test locks? */
    dbref absolute_form; /*!< If \#num, then the number */
    dbref match;         /*!< What I've found so far */
    dbref player;        /*!< Who is performing match */
    char *string;        /*!< The string to search for */
} MSTATE;

/**
 * @brief MUSH Configuration related typedefs
 *
 */

/**
 * Modules and related things.
 *
 */
/**
 * @brief Slave of a module: a program next to the server, for what would stop the game. See slave_add()
 *
 * Without a function, use NULL.
 */
typedef struct module_slave
{
    const char *name;                                     /*!< Its file: "netmush-" and a name */
    const char *unit;                                     /*!< What work() counts, for "\@list slaves". NULL for "requests" */
    int (*work)(void);                                    /*!< Number of requests that wait */
    char *(*setting)(const char *name);                   /*!< Text of a setting that it asks, from XSTRDUP(), or NULL if it cannot have it */
    void (*answer)(const char *name, const char *value);  /*!< It sent this value */
    void (*ready)(void);                                  /*!< It started, and can take requests */
    void (*stopped)(void);                                /*!< It stopped: the answers that did not come will never come */
} MODULE_SLAVE;

/** @brief What a module says of itself */
typedef struct module_version_info
{
    char *version; /*!< Version */
    char *author; /*!< Author */
    char *email; /*!< Address of the author */
    char *url; /*!< Web page */
    char *description; /*!< What it does */
    char *copyright; /*!< Copyright notice */
} MODVER;

/* Types of the functions that the server calls in a module: module.h declares those of a module with them, and the server calls them with the same ones */

/** @brief Something happens, without more details */
typedef void MODULE_ACTION(void);
/** @brief Read or write a file */
typedef void MODULE_FILE(FILE *f);
/** @brief An object is created or destroyed by this player */
typedef void MODULE_OBJECT(dbref player, dbref obj);
/** @brief A player is created */
typedef void MODULE_CREATE_PLAYER(dbref creator, dbref player, int isrobot, int isguest);
/** @brief A player connects or disconnects. `num` is the number of their connections */
typedef void MODULE_ANNOUNCE(dbref player, const char *reason, int num);
/** @brief Somebody examines an object */
typedef void MODULE_EXAMINE(dbref player, dbref cause, dbref thing, int control, int key);
/** @brief A line, before the commands of the server */
typedef int MODULE_PROCESS_COMMAND(dbref player, dbref cause, int interactive, char *command, char *args[], int nargs);
/** @brief A line that nothing understood */
typedef int MODULE_PROCESS_NO_MATCH(dbref player, dbref cause, int interactive, char *eval_cmd, char *raw_cmd, char *args[], int nargs);
/** @brief An object is used: see did_it() */
typedef int MODULE_DID_IT(dbref player, dbref thing, dbref master, int what, const char *def, int owhat, const char *odef, int awhat, int ctrl_flags, char *args[], int nargs, int msg_key);
/** @brief There are more objects */
typedef void MODULE_GROW(int newsize, int newtop);
/** @brief An attribute changes, or is deleted */
typedef void MODULE_CACHE(UDB_DATA key, unsigned int type);
/** @brief Add a file to a backup. Returns its name, or NULL */
typedef char *MODULE_BACKUP(const char *directory, bool *failed);

/** @brief Module that is loaded, and its functions that the server calls. Each can be NULL */
typedef struct module_linked_list
{
    char *modname; /*!< Name */
    void *handle; /*!< Library */
    struct module_linked_list *next; /*!< Next module, or NULL */
    MODULE_PROCESS_COMMAND *process_command; /*!< A line, before the commands of the server. Not 0: the module ran it */
    MODULE_PROCESS_NO_MATCH *process_no_match; /*!< A line that nothing understood. Not 0: the module ran it */
    MODULE_DID_IT *did_it; /*!< An object is used: see did_it() */
    MODULE_OBJECT *create_obj; /*!< An object is created */
    MODULE_OBJECT *destroy_obj; /*!< An object is destroyed */
    MODULE_CREATE_PLAYER *create_player; /*!< A player is created */
    MODULE_OBJECT *destroy_player; /*!< A player is destroyed */
    MODULE_ANNOUNCE *announce_connect; /*!< A player connects */
    MODULE_ANNOUNCE *announce_disconnect; /*!< A player disconnects */
    MODULE_EXAMINE *examine; /*!< Somebody examines an object */
    MODULE_FILE *dump_database; /*!< Write the data of the module to its file */
    MODULE_ACTION *db_write; /*!< The database is written */
    MODULE_GROW *db_grow; /*!< There are more objects */
    MODULE_FILE *db_write_flatfile; /*!< A flatfile is written */
    MODULE_ACTION *do_second; /*!< Once per second */
    MODULE_CACHE *cache_put_notify; /*!< An attribute changes */
    MODULE_CACHE *cache_del_notify; /*!< An attribute is deleted */
    /** What the module says of itself */
    MODVER(*version)
    (dbref, dbref, int);
    bool saved_known;    /*!< saved_crc is that of the file in db/ */
    bool saved_once;     /*!< The data was looked at since the server started */
    unsigned int saved_crc; /*!< CRC-32 of the data in the file */
} MODULE;

/** @brief Function that a module gives to the others */
typedef struct api_function_data
{
    const char *name; /*!< Name */
    const char *param_fmt; /*!< Its parameters */
    void (*handler)(void *, void *); /*!< The function */
} API_FUNCTION;

/**
 * Runtime configurable parameters
 *
 */
typedef struct confparm
{
    char *pname;          /*!< parm name */
    cf_interpreter_t interpreter; /*!< routine to interp parameter */
    int flags;            /*!< control flags */
    int rperms;           /*!< read permission flags */
    int *loc;             /*!< where to store value */
    long extra;           /*!< extra data for interpreter */
} CONF;

/** @brief Configuration: a field for each parameter */
typedef struct confdata
{
    int cache_size;            /*!< Maximum size of cache */
    int cache_width;           /*!< Number of cache cells */
    int paylimit;              /*!< getting money gets hard over this much */
    int digcost;               /*!< cost of \@dig command */
    int linkcost;              /*!< cost of \@link command */
    int opencost;              /*!< cost of \@open command */
    int robotcost;             /*!< cost of \@robot command */
    int createmin;             /*!< default (and minimum) cost of \@create cmd */
    int createmax;             /*!< max cost of \@create command */
    int quotas;                /*!< TRUE = have building quotas */
    int room_quota;            /*!< quota needed to make a room */
    int exit_quota;            /*!< quota needed to make an exit */
    int thing_quota;           /*!< quota needed to make a thing */
    int player_quota;          /*!< quota needed to make a robot player */
    int sacfactor;             /*!< sacrifice earns (obj_cost/sfactor) + sadj */
    int sacadjust;             /*!< ... */
    dbref start_room;          /*!< initial location for non-Guest players */
    dbref start_home;          /*!< initial HOME for players */
    dbref default_home;        /*!< HOME when home is inaccessible */
    dbref guest_start_room;    /*!< initial location for Guests */
    int vattr_flags;           /*!< Attr flags for all user-defined attrs */
    KEYLIST *vattr_flag_list;  /*!< Linked list, for attr_type conf */
    int log_options;           /*!< What gets logged */
    int log_info;              /*!< Info that goes into log entries */
    int log_diversion;         /*!< What logs get diverted? */
    uint8_t markdata[8];       /*!< Masks for marking/unmarking */
    int ntfy_nest_lim;         /*!< Max nesting of notifys */
    int fwdlist_lim;           /*!< Max objects in \@forwardlist */
    int propdir_lim;           /*!< Max objects in \@propdir */
    int dbopt_interval;        /*!< Optimize db every N dumps */
    char *dbhome;              /*!< Database home directory */
    char *txthome;             /*!< Text files home directory */
    char *common_txthome;      /*!< Text files used when txthome does not have them, or empty */
    char *binhome;             /*!< Binary home directory */
    char *bakhome;             /*!< Backup home directory */
    char *status_file;         /*!< Where to write arg to \@shutdown */
    char *config_file;         /*!< MUSH's config file */
    char *config_home;         /*!< MUSH's config directory */
    char *log_file;            /*!< MUSH's log file */
    char *log_home;            /*!< MUSH's log directory */
    char *pid_file;            /*!< MUSH's pid file */
    char *pid_home;            /*!< MUSH's pid directory */
    char *db_file;             /*!< MUSH's db file */
    char *backup_exec;         /*!< Executable run to tar files */
    char *backup_compress;     /*!< Flags used to compress */
    char *backup_extract;      /*!< Flags used to extract */
    char *backup_ext;          /*!< Filename extension for backup */
    char *mush_owner;          /*!< Email of the game owner */
    char *modules_home;        /*!< Base path for modules */
    char *game_exec;           /*!< MUSH's executable full path and name */
    char *game_home;           /*!< MUSH's working directory */
    char *scripts_home;        /*!< MUSH's scripts directory */
    int have_pueblo;           /*!< Is Pueblo support compiled in? */
    int have_zones;            /*!< Should zones be active? */
    int port;                  /*!< user port */
    int tls_port;              /*!< port for Telnet with TLS, 0 if there is none */
    char *tls_certificate;     /*!< file with the certificate for TLS */
    char *tls_key;             /*!< file with its key, or an empty name if it is in the same file */
    int api_port;              /*!< port for the public API, 0 if there is none */
    char *api_sounds;          /*!< directory of the sounds that the web client can play, or an empty name */
    char *api_proxy;           /*!< address of a web server that gives the ones of its clients to the API, or an empty name */
    int api_operations;        /*!< the API of the network has the operations of the softcode */
    int ssh_port;              /*!< port for SSH, 0 if there is none */
    int ipv6;                  /*!< do the ports accept IPv6 too? */
    int slave_timeout;         /*!< seconds without an answer before the game stops a slave, 0 to wait forever */
    int conc_port;             /*!< concentrator port */
    int init_size;             /*!< initial db size */
    int output_block_size;     /*!< Block size of output */
    int use_global_aconn;      /*!< Do we want to use global \@aconn code? */
    int global_aconn_uselocks; /*!< global \@aconn obeys uselocks? */
    int have_guest;            /*!< Do we wish to allow a GUEST character? */
    int guest_char;            /*!< player num of prototype GUEST character */
    int guest_nuker;           /*!< Wiz who nukes the GUEST characters. */
    int number_guests;         /*!< number of guest characters allowed */
    char *guest_basename;      /*!< Base name or alias for guest char */
    char *guest_prefixes;      /*!< Prefixes for the guest char's name */
    char *guest_suffixes;      /*!< Suffixes for the guest char's name */
    char *guest_password;      /*!< Default password for guests */
    char *help_users;          /*!< Help file for users */
    char *help_wizards;        /*!< Help file for wizards and god */
    char *help_quick;          /*!< Quick help file */
    char *guest_file;          /*!< display if guest connects */
    char *conn_file;           /*!< display on connect if no registration */
    char *creg_file;           /*!< display on connect if registration */
    char *regf_file;           /*!< display on (failed) create if reg is on */
    char *motd_file;           /*!< display this file on login */
    char *wizmotd_file;        /*!< display this file on login to wizards */
    char *quit_file;           /*!< display on quit */
    char *down_file;           /*!< display this file if no logins */
    char *full_file;           /*!< display when max users exceeded */
    char *site_file;           /*!< display if conn from bad site */
    char *crea_file;           /*!< display this on login for new users */
    char *motd_msg;            /*!< Wizard-settable login message */
    char *wizmotd_msg;         /*!< Login message for wizards only */
    char *downmotd_msg;        /*!< Settable 'logins disabled' message */
    char *fullmotd_msg;        /*!< Settable 'Too many players' message */
    char *dump_msg;            /*!< Message displayed when \@dump-ing */
    char *postdump_msg;        /*!< Message displayed after \@dump-ing */
    char *fixed_home_msg;      /*!< Message displayed when going home and FIXED */
    char *fixed_tel_msg;       /*!< Message displayed when teleporting and FIXED */
    char *huh_msg;             /*!< Message displayed when a Huh? is gotten */
    char *pueblo_msg;          /*!< Message displayed to Pueblo clients */
    char *pueblo_version;      /*!< Message displayed to indicate Pueblo's capabilities */
    char *htmlconn_file;       /*!< display on PUEBLOCLIENT message */
    char *exec_path;           /*!< argv[0] */
    LINKEDLIST *infotext_list; /*!< Linked list of INFO fields and values */
    int indent_desc;           /*!< Newlines before and after descs? */
    int name_spaces;           /*!< allow player names to have spaces */
    int site_chars;            /*!< where to truncate site name */
    int fork_dump;             /*!< perform dump in a forked process */
    int sig_action;            /*!< What to do with fatal signals */
    int charset;               /*!< Characters that the players can use: CHARSET_* */
    int max_players;           /*!< Max # of connected players */
    int dump_interval;         /*!< interval between checkpoint dumps in secs */
    int db_commit_interval;    /*!< seconds between two commits of the attributes, 0 for each change (LMDB) */
    int check_interval;        /*!< interval between db check/cleans in secs */
    int events_daily_hour;     /*!< At what hour should \@daily be executed? */
    int dump_offset;           /*!< when to take first checkpoint dump */
    int check_offset;          /*!< when to perform first check and clean */
    int idle_timeout;          /*!< Boot off players idle this long in secs */
    int conn_timeout;          /*!< Allow this long to connect before booting */
    int idle_interval;         /*!< when to check for idle users */
    int retry_limit;           /*!< close conn after this many bad logins */
    int connection_log;        /*!< Keep a history of the connections, for connlog() */
    int connection_log_days;   /*!< Days before a connection leaves this history */
    int recover_days;          /*!< Days before the copy of a destroyed object is lost, 0 for no copy */
    int recover_size;          /*!< Megabytes that these copies can take */
    int snapshot_limit;        /*!< Snapshots that a player can keep */
    int create_limit;          /*!< New characters of an address in create_limit_period, 0 for no limit */
    int create_limit_period;   /*!< Seconds to forget them */
    char *forbid_site_file;    /*!< File of the addresses to refuse */
    char *register_site_file;  /*!< File of the addresses that cannot create a character */
    char *guest_site_file;     /*!< File of the addresses that cannot have a guest */
    int login_fail_limit;      /*!< Wrong passwords of an address in login_fail_period, 0 for no limit */
    int login_fail_period;     /*!< Seconds to forget them */
    int output_limit;          /*!< Max # chars queued for output */
    int paycheck;              /*!< players earn this much each day connected */
    int paystart;              /*!< new players start with this much money */
    int start_quota;           /*!< Quota for new players */
    int start_room_quota;      /*!< Room quota for new players */
    int start_exit_quota;      /*!< Exit quota for new players */
    int start_thing_quota;     /*!< Thing quota for new players */
    int start_player_quota;    /*!< Player quota for new players */
    int payfind;               /*!< chance to find a penny with wandering */
    int killmin;               /*!< default (and minimum) cost of kill cmd */
    int killmax;               /*!< max cost of kill command */
    int killguarantee;         /*!< cost of kill cmd that guarantees success */
    int pagecost;              /*!< cost of @page command */
    int searchcost;            /*!< cost of commands that search the whole DB */
    int waitcost;              /*!< cost of \@wait (refunded when finishes) */
    int building_limit;        /*!< max number of objects in the db */
    int queuemax;              /*!< max commands a player may have in queue */
    int queue_chunk;           /*!< # cmds to run from queue when idle */
    int active_q_chunk;        /*!< # cmds to run from queue when active */
    int machinecost;           /*!< One in mc+1 cmds costs 1 penny (POW2-1) */
    int clone_copy_cost;       /*!< Does \@clone copy value? */
    int use_hostname;          /*!< TRUE = use machine NAME rather than quad */
    int typed_quotas;          /*!< TRUE = use quotas by type */
    int ex_flags;              /*!< TRUE = show flags on examine */
    int robot_speak;           /*!< TRUE = allow robots to speak in public */
    int pub_flags;             /*!< TRUE = flags() works on anything */
    int quiet_look;            /*!< TRUE = don't see attribs when looking */
    int exam_public;           /*!< Does EXAM show public attrs by default? */
    int read_rem_desc;         /*!< Can the DESCs of nonlocal objs be read? */
    int read_rem_name;         /*!< Can the NAMEs of nonlocal objs be read? */
    int sweep_dark;            /*!< Can you sweep dark places? */
    int player_listen;         /*!< Are AxHEAR triggered on players? */
    int quiet_whisper;         /*!< Can others tell when you whisper? */
    int dark_sleepers;         /*!< Are sleeping players 'dark'? */
    int see_own_dark;          /*!< Do you see your own dark stuff? */
    int idle_wiz_dark;         /*!< Do idling wizards get set dark? */
    int visible_wizzes;        /*!< Do dark wizards show up on contents? */
    int pemit_players;         /*!< Can you \@pemit to faraway players? */
    int pemit_any;             /*!< Can you \@pemit to ANY remote object? */
    int addcmd_match_blindly;  /*!< Does \@addcommand produce a Huh? if syntax issues mean no wildcard is matched? */
    int addcmd_obey_stop;      /*!< Does \@addcommand still multiple match on STOP objs? */
    int addcmd_obey_uselocks;  /*!< Does \@addcommand obey uselocks? */
    int lattr_oldstyle;        /*!< Bad lattr() return empty or #-1 NO MATCH? */
    int bools_oldstyle;        /*!< TinyMUSH 2.x and TinyMUX bools */
    int match_mine;            /*!< Should you check yourself for $-commands? */
    int match_mine_pl;         /*!< Should players check selves for $-cmds? */
    int switch_df_all;         /*!< Should \@switch match all by default? */
    int fascist_objeval;       /*!< Does objeval() require victim control? */
    int fascist_tport;         /*!< Src of teleport must be owned/JUMP_OK */
    int terse_look;            /*!< Does manual look obey TERSE */
    int terse_contents;        /*!< Does TERSE look show exits */
    int terse_exits;           /*!< Does TERSE look show obvious exits */
    int terse_movemsg;         /*!< Show move msgs (SUCC/LEAVE/etc) if TERSE? */
    int trace_topdown;         /*!< Is TRACE output top-down or bottom-up? */
    int safe_unowned;          /*!< Are objects not owned by you safe? */
    int trace_limit;           /*!< Max lines of trace output if top-down */
    int wiz_obey_linklock;     /*!< Do wizards obey linklocks? */
    int wiz_obey_openlock;     /*!< Do wizards obey openlocks? */
    int local_masters;         /*!< Do we check Zone rooms as local masters? */
    int match_zone_parents;    /*!< Objects in local master rooms inherit commands from their parents, just like normal? */
    int req_cmds_flag;         /*!< COMMANDS flag required to check $-cmds? */
    int ansi_colors;           /*!< allow ANSI colors? */
    int safer_passwords;       /*!< enforce reasonably good password choices? */
    int space_compress;        /*!< Convert multiple spaces into one space */
    int instant_recycle;       /*!< Do destroy_ok objects get insta-nuke? */
    int dark_actions;          /*!< Trigger \@a-actions even when dark? */
    int no_ambiguous_match;    /*!< match_result() -> last_match_result() */
    int exit_calls_move;       /*!< Matching an exit in the main command parser invokes the 'move' command. */
    int move_match_more;       /*!< Exit matches in 'move' parse like the main command parser (local, global, zone; pick random on ambiguous). */
    int autozone;              /*!< New objs are zoned to creator's zone */
    int page_req_equals;       /*!< page command must always contain '=' */
    int comma_say;             /*!< Use grammatically-correct comma in says */
    int you_say;               /*!< Show 'You say' to the player */
    int c_cmd_subst;           /*!< Is %c last command or ansi? */
    int player_name_min;       /*!< Minimum length of a player name */
    dbref event_handler;       /*!< Object whose attributes are the events of the game: see core_events.c */
    dbref master_room;         /*!< Room containing default cmds/exits/etc */
    dbref player_proto;        /*!< Player prototype to clone */
    dbref room_proto;          /*!< Room prototype to clone */
    dbref exit_proto;          /*!< Exit prototype to clone */
    dbref thing_proto;         /*!< Thing prototype to clone */
    dbref player_defobj;       /*!< Players use this for attr template */
    dbref room_defobj;         /*!< Rooms use this for attr template */
    dbref exit_defobj;         /*!< Exits use this for attr template */
    dbref thing_defobj;        /*!< Things use this for attr template */
    dbref player_parent;       /*!< Parent that players start with */
    dbref room_parent;         /*!< Parent that rooms start with */
    dbref exit_parent;         /*!< Parent that exits start with */
    dbref thing_parent;        /*!< Parent that things start with */
    FLAGSET player_flags;      /*!< Flags players start with */
    FLAGSET room_flags;        /*!< Flags rooms start with */
    FLAGSET exit_flags;        /*!< Flags exits start with */
    FLAGSET thing_flags;       /*!< Flags things start with */
    FLAGSET robot_flags;       /*!< Flags robots start with */
    FLAGSET stripped_flags;    /*!< Flags stripped by \@clone and \@chown */
    char *flag_sep;            /*!< Separator of dbref from marker flags */
    char *mush_name;           /*!< Name of the Mush */
    char *mush_shortname;      /*!< Shorter name, for log */
    char *one_coin;            /*!< name of one coin (ie. "penny") */
    char *many_coins;          /*!< name of many coins (ie. "pennies") */
    int timeslice;             /*!< How often do we bump people's cmd quotas? */
    int cmd_quota_max;         /*!< Max commands at one time */
    int cmd_quota_incr;        /*!< Bump #cmds allowed by this each timeslice */
    int lag_check;             /*!< Is CPU usage checking compiled in? */
    int lag_check_clk;         /*!< track object use time with wall-clock (need lag_check == true) */
    int lag_check_cpu;         /*!< track object use time with getrusage() instead of wall-clock (need lag_check_clk == true) */
    int malloc_logger;         /*!< log allocation of memory */
    int max_global_regs;       /*!< How many global register are available (min 10, max 36) */
    int max_command_args;      /*!< Maximum arguments a command may have */
    int player_name_length;    /*!< Maximum length of a player name */
    int hash_factor;           /*!< Hash factor */
    int max_cmdsecs;           /*!< Threshold for real time taken by command */
    int control_flags;         /*!< Global runtime control flags */
    int wild_times_lim;        /*!< Max recursions in wildcard match */
    int cmd_nest_lim;          /*!< Max nesting of commands like \@switch/now */
    int cmd_invk_lim;          /*!< Max commands in one queue entry */
    int func_nest_lim;         /*!< Max nesting of functions */
    int func_invk_lim;         /*!< Max funcs invoked by a command */
    int parse_stack_limit;     /*!< Max nesting depth for parse_to delimiter stack */
    int func_cpu_lim_secs;     /*!< Max secs of func CPU time by a cmd */
    int lock_nest_lim;         /*!< Max nesting of lock evals */
    int parent_nest_lim;       /*!< Max levels of parents */
    int zone_nest_lim;         /*!< Max nesting of zones */
    int numvars_lim;           /*!< Max number of variables per object */
    int stack_lim;             /*!< Max number of items on an object stack */
    int struct_lim;            /*!< Max number of defined structures for obj */
    int instance_lim;          /*!< Max number of struct instances for obj */
    int max_grid_size;         /*!< Maximum cells in a grid */
    int max_player_aliases;    /*!< Max number of aliases for a player */
    int register_limit;        /*!< Max number of named q-registers */
    int max_qpid;              /*!< Max total number of queue entries */
    char *struct_dstr;         /*!< Delim string used for struct 'examine' */
} CONFDATA;

/** @brief Rule of access, for a list of addresses */
typedef struct site_data
{
    struct site_data *next; /*!< Next site in chain */
    struct in6_addr address; /*!< Host or network address: see net_address.c */
    struct in6_addr mask;    /*!< Mask to apply before comparing */
    bool everybody;          /*!< 0.0.0.0/0: also for IPv6. Any other rule is only for its kind of address */
    int flag;               /*!< Value to return on match */
} SITE;

typedef struct objlist_block OBLOCK;
/** @brief Part of a list of objects */
struct objlist_block
{
    struct objlist_block *next; /*!< Next part, or NULL */
    dbref data[(LBUF_SIZE - sizeof(OBLOCK *)) / sizeof(dbref)]; /*!< Objects */
};

/** @brief List of objects, in the stack of these lists */
typedef struct objlist_stack
{
    struct objlist_stack *next; /*!< Next object list in stack */
    OBLOCK *head;               /*!< Head of object list */
    OBLOCK *tail;               /*!< Tail of object list */
    OBLOCK *cblock;             /*!< Current block for scan */
    int count;                  /*!< Number of objs in last obj list block */
    dbref citm;                 /*!< Current item for scan */
} OLSTK;

// Mark buffer sized dynamically to (db_size+7)>>3 bytes.
// Mark buffer stored as a raw byte array sized to (db_size+7)>>3.
// Previously a fixed-size struct; now a pointer to bytes for correctness.
typedef char MARKBYTE;

/** @brief List of the attributes of an object, while it is read */
typedef struct alist
{
    char *data; /*!< Attributes */
    int len; /*!< Size of `data` */
    struct alist *next; /*!< List that was read before this one, or NULL */
} ALIST;

/** @brief Pattern of the names that nobody can have */
typedef struct badname_struc
{
    char *name; /*!< Pattern */
    struct badname_struc *next; /*!< Next one, or NULL */
} BADNAME;

/** @brief Forward list of an object */
typedef struct forward_list
{
    int count; /*!< How many objects */
    int *data; /*!< Objects */
} FWDLIST;

/** @brief Property directories of an object */
typedef struct propdir_list
{
    int count; /*!< How many objects */
    int *data; /*!< Objects */
} PROPDIR;

/** @brief State of a version */
typedef enum release_status
{
    RELEASE_ALPHA, /*!< Alpha */
    RELEASE_BETA, /*!< Beta */
    RELEASE_CANDIDATE, /*!< Release candidate */
    RELEASE_STABLE /*!< Stable */
} RELEASE_STATUS;

/**
 * Version number is Major.Minor.Status.PatchLevel
 *
 */
typedef struct
{
    char *versioninfo;     /*!< Version string */
    int major;             /*!< Major Version */
    int minor;             /*!< Minor Version */
    int patch;             /*!< Patch level */
    int tweak;             /*!< Tweak level */
    RELEASE_STATUS status; /*!< Release status */
    char *git_date;        /*!< Date of release */
    char *git_hash;        /*!< Git hash of release */
    bool git_dirty;        /*!< Git dirty flag */
} versioninfo;

/** @brief What the evaluator needs for $0 to $9 in the result of reswitch() */
typedef struct regexp_tokens
{
    struct pcre2_real_match_data_8 *match; /*!< What the regular expression found */
    dbref player;                          /*!< Who evaluates this reswitch() */
    char **cargs;                          /*!< With these arguments */
} REGEXP_TOKENS;

/** @brief State of the server while it runs */
typedef struct statedata
{
    int record_players;                  /*!< The maximum # of player logged on */
    int db_block_size;                   /*!< Block size of database */
    UDB_OBJECT *objpipes[NUM_OBJPIPES];  /*!< Number of object pipelines */
    unsigned int objc;                   /*!< Object reference counter */
    versioninfo version;                 /*!< MUSH version info */
    char *modloaded;                     /*!< Modules loaded */
    char **cfiletab;                     /*!< Array of config files */
    int configfiles;                     /*!< Number of config files */
    int initializing;                    /*!< Are we reading config file at startup? */
    int loading_db;                      /*!< Are we loading the db? */
    int standalone;                      /*!< Are we converting the database? */
    int panicking;                       /*!< Are we in the middle of dying horribly? */
    int restarting;                      /*!< Are we restarting? */
    int dumping;                         /*!< Are we dumping? */
    int logstderr;                       /*!< Echo log to stderr too? */
    int debug;                           /*!< Are we being debug? */
    pid_t dumper;                        /*!< If forked-dumping, with what pid? */
    int logging;                         /*!< Are we in the middle of logging? */
    int epoch;                           /*!< Generation number for dumps */
    int generation;                      /*!< DB global generation number */
    int mush_lognum;                     /*!< Number of logfile */
    int helpfiles;                       /*!< Number of external indexed helpfiles */
    int hfiletab_size;                   /*!< Size of the table storing path pointers */
    char **hfiletab;                     /*!< Array of path pointers */
    HASHTAB *hfile_hashes;               /*!< Pointer to an array of index hashtables */
    dbref curr_enactor;                  /*!< Who initiated the current command */
    dbref curr_player;                   /*!< Who is running the current command */
    dbref queue_player;                  /*!< Whose entry of the queue is running, or NOTHING */
    int dump_status;                     /*!< How the process of the last dump ended, plus 1: see waitpid(). 0 once it is told */
    char *curr_cmd;                      /*!< The current command */
    int alarm_triggered;                 /*!< Has periodic alarm signal occurred? */
    time_t now;                          /*!< What time is it now? */
    time_t dump_counter;                 /*!< Countdown to next db dump */
    time_t check_counter;                /*!< Countdown to next db check */
    time_t idle_counter;                 /*!< Countdown to next idle check */
    time_t mstats_counter;               /*!< Countdown to next mstats snapshot */
    time_t events_counter;               /*!< Countdown to next events check */
    int shutdown_flag;                   /*!< Should interface be shut down? */
    int shutdown_signal;                 /*!< Signal that asked for the shutdown, or 0 */
    int restart_flag;                    /*!< Restart when we have the chance */
    int dump_signal_flag;                /*!< A signal asked for a dump, it is not logged yet */
    int flatfile_flag;                   /*!< Dump a flatfile when we have the chance */
    int backup_flag;                     /*!< Force a live backup when we have the chance */
    time_t start_time;                   /*!< When was MUSH started */
    time_t restart_time;                 /*!< When did we last restart? */
    int reboot_nums;                     /*!< How many times have we restarted? */
    time_t cpu_count_from;               /*!< When did we last reset CPU counters? */
    char *debug_cmd;                     /*!< The command we are executing (if any) */
    char *doing_hdr;                     /*!< Doing column header in WHO display */
    SITE *access_list;                   /*!< Access states for sites */
    SITE *suspect_list;                  /*!< Sites that are suspect */
    HASHTAB command_htab;                /*!< Commands hashtable */
    HASHTAB logout_cmd_htab;             /*!< Logged-out commands hashtable (WHO, etc) */
    HASHTAB func_htab;                   /*!< Functions hashtable */
    HASHTAB ufunc_htab;                  /*!< Local functions hashtable */
    HASHTAB powers_htab;                 /*!< Powers hashtable */
    HASHTAB flags_htab;                  /*!< Flags hashtable */
    HASHTAB attr_name_htab;              /*!< Attribute names hashtable */
    HASHTAB vattr_name_htab;             /*!< User attribute names hashtable */
    HASHTAB player_htab;                 /*!< Player name->number hashtable */
    HASHTAB nref_htab;                   /*!< Object name reference #_name_ mapping */
    HASHTAB desc_htab;                   /*!< Socket descriptor hashtable */
    HASHTAB fwdlist_htab;                /*!< Room forwardlists */
    HASHTAB propdir_htab;                /*!< Propdir lists */
    HASHTAB qpid_htab;                   /*!< Queue process IDs */
    HASHTAB redir_htab;                  /*!< Redirections */
    HASHTAB objstack_htab;               /*!< Object stacks */
    HASHTAB objgrid_htab;                /*!< Object grids */
    HASHTAB parent_htab;                 /*!< Parent $-command exclusion */
    HASHTAB vars_htab;                   /*!< Persistent variables hashtable */
    HASHTAB structs_htab;                /*!< Structure hashtable */
    HASHTAB cdefs_htab;                  /*!< Components hashtable */
    HASHTAB instance_htab;               /*!< Instances hashtable */
    HASHTAB instdata_htab;               /*!< Structure data hashtable */
    HASHTAB api_func_htab;               /*!< Registered module API functions */
    MODULE *modules_list;                /*!< Loadable modules hashtable */
    int max_structs;                     /*!< Maximum number of structures */
    int max_cdefs;                       /*!< Maximum number of components */
    int max_instance;                    /*!< Maximum number of structure instances */
    int max_instdata;                    /*!< Maximum number of structure instance data entries */
    int max_stacks;                      /*!< Maximum number of object stacks */
    int max_vars;                        /*!< Maximum number of persistent variables */
    int attr_next;                       /*!< Next attr to alloc when freelist is empty */
    BQUE *qfirst;                        /*!< Head of player queue */
    BQUE *qlast;                         /*!< Tail of player queue */
    BQUE *qlfirst;                       /*!< Head of object queue */
    BQUE *qllast;                        /*!< Tail of object queue */
    BQUE *qwait;                         /*!< Head of wait queue */
    BQUE *qsemfirst;                     /*!< Head of semaphore queue */
    BQUE *qsemlast;                      /*!< Tail of semaphore queue */
    BADNAME *badname_head;               /*!< List of disallowed names */
    int mstat_ixrss[2];                  /*!< Summed shared size */
    int mstat_idrss[2];                  /*!< Summed private data size */
    int mstat_isrss[2];                  /*!< Summed private stack size */
    time_t mstat_secs[2];                /*!< Time of samples */
    int mstat_curr;                      /*!< Which sample is latest */
    ALIST iter_alist;                    /*!< Attribute list for iterations */
    char *mod_alist;                     /*!< Attribute list for modifying */
    int mod_size;                        /*!< Length of modified buffer */
    dbref mod_al_id;                     /*!< Where did mod_alist come from? */
    OLSTK *olist;                        /*!< Stack of object lists for nested searches */
    dbref freelist;                      /*!< Head of object freelist */
    int min_size;                        /*!< Minimum db size (from file header) */
    int db_top;                          /*!< Number of items in the db */
    int db_size;                         /*!< Allocated size of db structure */
    unsigned int moduletype_top;         /*!< Highest module DBTYPE */
    //int *guest_free;                     /*!< Table to keep track of free guests */
    MARKBYTE *markbits;                  /*!< temp storage for marking/unmarking */
    int in_loop;                         /*!< In a loop() statement? */
    char *loop_token[MAX_ITER_NESTING];  /*!< Value of ## */
    char *loop_token2[MAX_ITER_NESTING]; /*!< Value of #? */
    int loop_number[MAX_ITER_NESTING];   /*!< Value of #@ */
    int loop_break[MAX_ITER_NESTING];    /*!< Kill this iter() loop? */
    int in_switch;                       /*!< In a switch() statement? */
    char *switch_token;                  /*!< Value of #$ */
    REGEXP_TOKENS *regexp_tokens;        /*!< Values of $0 to $9 in reswitch(), or NULL */
    int func_nest_lev;                   /*!< Current nesting of functions */
    int func_invk_ctr;                   /*!< Functions invoked so far by this command */
    unsigned long total_functions;       /*!< Functions since the start of the server, for the flag COST */
    unsigned long total_reads;           /*!< Attributes read since then */
    int ntfy_nest_lev;                   /*!< Current nesting of notifys */
    int lock_nest_lev;                   /*!< Current nesting of lock evals */
    int cmd_nest_lev;                    /*!< Current nesting of commands like \@sw/now */
    int cmd_invk_ctr;                    /*!< Commands invoked so far by this qentry */
    int wild_times_lev;                  /*!< Wildcard matching tries. */
    GDATA *rdata;                        /*!< Global register data */
    int zone_nest_num;                   /*!< Global current zone nest position */
    bool vattrs_deleted;                 /*!< A user attribute was deleted, and the table is not saved yet */
    int break_called;                    /*!< Boolean flag for \@break and \@assert */
    bool retry_called;                   /*!< \@retry: the list of actions in progress starts again */
    char **retry_args;                   /*!< Its new arguments, or NULL to keep the same */
    int retry_nargs;                     /*!< How many */
    int f_limitmask;                     /*!< Flagword for limiter for functions */
    int inpipe;                          /*!< Boolean flag for command piping */
    char *pout;                          /*!< The output of the pipe used in %| */
    char *poutnew;                       /*!< The output being build by the current command */
    char *poutbufc;                      /*!< Buffer position for poutnew */
    dbref poutobj;                       /*!< Object doing the piping */
    clock_t cputime_base;                /*!< CPU baselined at beginning of command */
    long slave_waited;                   /*!< Microseconds that this command waited in slave_wait() */
    time_t cputime_start;                /*!< Second of the monotonic clock at that time */
    const unsigned char *retabs;         /*!< PCRE regexp tables */
    MEMTRACK *raw_allocs;                /*!< Tracking of raw memory allocations */
    int dbm_fd;                          /*!< File descriptor of our DBM database */
} STATEDATA;

/**
 * @brief Player related typedefs
 *
 */

/** @brief Login */
typedef struct hostdtm
{
    char *host; /*!< From where */
    char *dtm; /*!< When */
} HOSTDTM;

/** @brief Last logins of a player */
typedef struct logindata
{
    HOSTDTM good[NUM_GOOD]; /*!< Those that worked */
    HOSTDTM bad[NUM_BAD]; /*!< Those that failed */
    int tot_good; /*!< How many worked, since the player exists */
    int tot_bad; /*!< How many failed */
    int new_bad; /*!< How many failed since the last one that worked */
} LDATA;

/** @brief What the server often needs about a player */
typedef struct player_cache
{
    dbref player; /*!< Player */
    int money; /*!< Money */
    int queue; /*!< Commands in the queue */
    int qmax; /*!< Most commands in the queue, or -1 for the usual limit */
    int cflags; /*!< PF_* */
    struct player_cache *next; /*!< Next player, or NULL */
} PCACHE;

/**
 * @brief User attributes related typedefs
 *
 */

/** @brief Attribute of the user */
typedef struct user_attribute
{
    char *name; /*!< Name of user attribute */
    int number; /*!< Assigned attribute number */
    int flags;  /*!< Attribute flags */
} VATTR;

/**
 * @brief Sort list related typedefs
 *
 */

/** @brief Element of a list of numbers, to sort it */
typedef struct f_record
{
    double data; /*!< Number */
    char *str; /*!< Text */
    int pos; /*!< Its place in the list */
} F_RECORD;

/** @brief Element of a list of whole numbers, to sort it */
typedef struct i_record
{
    long data; /*!< Number */
    char *str; /*!< Text */
    int pos; /*!< Its place in the list */
} I_RECORD;

/** @brief Element of a list of texts, to sort it */
typedef struct a_record
{
    char *str; /*!< Text */
    int pos; /*!< Its place in the list */
} A_RECORD;

/**
 * @brief Time conversion related typedefs
 *
 */
typedef struct monthdays
{
    char *month; /*!< Name of the month */
    int day; /*!< How many days */
} MONTHDAYS;

/** Copy of an object in a file: a destroyed object for \@recover, or a \@snapshot */
typedef struct object_copy
{
    dbref object;     /*!< Its number */
    int type;         /*!< Its type */
    time_t date;      /*!< When the copy was made */
    time_t created;   /*!< When the object was created */
    time_t room_date; /*!< For an exit destroyed with its room: date of the copy of this room */
    dbref owner;      /*!< Its owner at that time */
    dbref place;      /*!< Where it was */
    long size;        /*!< Size of the file */
    char *name;       /*!< Its name */
    char *label;      /*!< Name of the snapshot, or NULL if the object was destroyed */
} OBJECT_COPY;

/** What to do with an attribute of a copy: data, number, flags, text */
typedef void (*OBJECT_COPY_ATTRIBUTE)(void *data, int number, int flags, const char *text);

/**
 * @file macros.h
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Engine-wide macros for memory tracking, flag checks, logging, and utilities
 * @ingroup headers
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#pragma once

/**
 * @brief XMALLOC related macros
 *
 */

// Allocation Functions
/** Block for a text, whose memory is not set to zero: only for a buffer that is filled at once */
#define XTEXT(s, v) __xtext(s, __FILE__, __LINE__, __func__, v)
#define XMALLOC(s, v) __xmalloc(s, __FILE__, __LINE__, __func__, v) /*!< Block of `s` bytes, set to zero. `v` says what it is for */
#define XNMALLOC(s) __xmalloc(s, NULL, 0, NULL, NULL) /*!< As XMALLOC(), without its place in the source */
#define XCALLOC(n, s, v) __xcalloc(n, s, __FILE__, __LINE__, __func__, v) /*!< Block for `n` items of `s` bytes, set to zero. `v` says what it is for */
#define XNCALLOC(n, s) __xcalloc(n, s, NULL, 0, NULL, NULL) /*!< As XCALLOC(), without its place in the source */
/** Change the size of a block, which can move. `v` says what it is for */
#define XREALLOC(p, s, v) __xrealloc((void *)(p), s, __FILE__, __LINE__, __func__, v)
#define XNREALLOC(p, s) __xrealloc((void *)(p), s, NULL, 0, NULL, NULL) /*!< As XREALLOC(), without its place in the source */
#define XFREE(p) __xfree((void *)(p)) /*!< Free a block. NULL is accepted */
#define XFREE_LATER(p) __xfree_later((void *)(p)) /*!< Free it when no command is running */
#define XHEADER(p) (MEMTRACK *)((char *)(p) - sizeof(MEMTRACK)); /*!< Header of a block */

/**
 * Let the compiler check the arguments of functions that work like printf()
 *
 */
#if defined(__GNUC__) || defined(__clang__)
#define PRINTF_FORMAT(fmt, first) __attribute__((format(printf, fmt, first))) /*!< The compiler checks the arguments of this function as those of printf() */
#else
#define PRINTF_FORMAT(fmt, first) /*!< The compiler checks the arguments of this function as those of printf() */
#endif

// String Functions
/** New block with a text made as printf(). `v` says what it is for */
#define XASPRINTF(v, f, ...) __xasprintf(__FILE__, __LINE__, __func__, v, (const char *)(f), ##__VA_ARGS__)
#define XAVSPRINTF(v, f, a) __xavsprintf(__FILE__, __LINE__, __func__, v, (const char *)(f), a) /*!< As XASPRINTF(), with a va_list */
#define XNASPRINTF(f, ...) __xasprintf(NULL, 0, NULL, NULL, (const char *)(f), ##__VA_ARGS__); /*!< As XASPRINTF(), without its place in the source */
#define XSPRINTF(s, f, ...) __xsprintf((char *)(s), (const char *)(f), ##__VA_ARGS__) /*!< As sprintf(), never past the end of the block */
#define XSPRINTFCAT(s, f, ...) __xsprintfcat((char *)(s), (const char *)(f), ##__VA_ARGS__) /*!< As XSPRINTF(), at the end of the text */
#define XVSPRINTF(s, f, a) __xvsprintf((char *)(s), (const char *)(f), a) /*!< As XSPRINTF(), with a va_list */
#define XSNPRINTF(s, n, f, ...) __xsnprintf((char *)(s), n, (const char *)(f), ##__VA_ARGS__) /*!< As snprintf(), never past the end of the block */
#define XVSNPRINTF(s, n, f, a) __xvsnprintf((char *)(s), n, (const char *)(f), a) /*!< As XSNPRINTF(), with a va_list */
#define XSTRDUP(s, v) __xstrdup((const char *)(s), __FILE__, __LINE__, __func__, v) /*!< New block with a copy of a text. `v` says what it is for */
#define XNSTRDUP(s) __xstrdup((const char *)(s), NULL, 0, NULL, NULL) /*!< As XSTRDUP(), without its place in the source */
#define XSTRCAT(d, s) __xstrcat((char *)(d), (const char *)(s)) /*!< As strcat(), never past the end of the block */
#define XSTRNCAT(d, s, n) __xstrncat((char *)(d), (const char *)(s), n) /*!< As strncat(), never past the end of the block */
#define XSTRCCAT(d, c) __xstrccat((char *)(d), (const char)(c)) /*!< Add a character to a text, never past the end of the block */
#define XSTRNCCAT(d, c, n) __xstrnccat((char *)(d), (const char)(c), n) /*!< As XSTRCCAT(), with a limit */
#define XSTRCPY(d, s) __xstrcpy((char *)(d), (const char *)(s)) /*!< As strcpy(), never past the end of the block */
#define XSTRNCPY(d, s, n) __xstrncpy((char *)(d), (const char *)(s), n) /*!< As strncpy(), never past the end of the block */
#define XMEMMOVE(d, s, n) __xmemmove((void *)(d), (void *)(s), n) /*!< As memmove(), never past the end of the block */
#define XMEMCPY(d, s, n) __xmemmove((void *)(d), (void *)(s), n) /*!< The same as XMEMMOVE(): the blocks can overlap */
#define XMEMSET(s, c, n) __xmemset((void *)(s), c, n) /*!< As memset(), never past the end of the block */

// Replacement for the safe_* functions.
/** Add to a buffer a text made as printf(), and move the place where to write next */
#define XSAFESPRINTF(s, p, f, ...) __xsafesprintf(s, p, f, ##__VA_ARGS__)
#define XSAFECOPYCHR(c, b, p, s) __xsafestrcatchr(b, p, c, s) /*!< Add a character to a buffer that has room for `s` */

#define XSAFESBCHR(c, b, p) __xsafestrcatchr(b, p, c, SBUF_SIZE - 1) /*!< Add a character to a buffer of SBUF_SIZE */
#define XSAFEMBCHR(c, b, p) __xsafestrcatchr(b, p, c, MBUF_SIZE - 1) /*!< Add a character to a buffer of MBUF_SIZE */
#define XSAFELBCHR(c, b, p) __xsafestrcatchr(b, p, c, LBUF_SIZE - 1) /*!< Add a character to a buffer of LBUF_SIZE */
#define XSAFESBSTR(s, b, p) __xsafestrncpy(b, p, s, SIZE_MAX, SBUF_SIZE - 1) /*!< Add a text to a buffer of SBUF_SIZE */
#define XSAFEMBSTR(s, b, p) __xsafestrncpy(b, p, s, SIZE_MAX, MBUF_SIZE - 1) /*!< Add a text to a buffer of MBUF_SIZE */
#define XSAFELBSTR(s, b, p) __xsafestrncpy(b, p, s, SIZE_MAX, LBUF_SIZE - 1) /*!< Add a text to a buffer of LBUF_SIZE */
#define XSAFESTRCAT(b, p, s, n) __xsafestrncat(b, p, s, SIZE_MAX, n) /*!< Add a text to a buffer that has room for `n` */
#define XSAFESTRNCAT(b, p, s, n, z) __xsafestrncat(b, p, s, n, z) /*!< Add the first `n` bytes of a text to a buffer that has room for `z` */

#define XSAFECRLF(b, p) __xsafestrncat(b, p, "\r\n", 2, LBUF_SIZE - 1) /*!< Add the end of a line to a buffer of LBUF_SIZE */
#define XSAFENOTHING(b, p) __xsafestrncat(b, p, "#-1", 3, LBUF_SIZE - 1) /*!< Answer of a function: no object */
#define XSAFENOPERM(b, p) __xsafestrncat(b, p, "#-1 PERMISSION DENIED", 21, LBUF_SIZE - 1) /*!< Answer of a function: permission denied */
#define XSAFENOMATCH(b, p) __xsafestrncat(b, p, "#-1 NO MATCH", 12, LBUF_SIZE - 1) /*!< Answer of a function: no match */
#define XSAFEBOOL(b, p, n) __xsafestrcatchr((b), (p), ((n) ? '1' : '0'), LBUF_SIZE - 1) /*!< Answer of a function: `1` or `0` */

#define XSAFELTOS(d, p, n, s) __xsafeltos(d, p, n, s) /*!< Add a number to a buffer that has room for `s` */


// Misc Macros
#define XGETSIZE(p) (((char *)__xfind(p)->magic - p) - sizeof(char)) /*!< Room that is left in a block from this place */
#define XCALSIZE(s, d, p) ((s - ((*p) - d))) /*!< Room that is left in a buffer of `s` bytes */
#define XLTOS(n) __xasprintf(__FILE__, __LINE__, __func__, "XLTOS", "%ld", n) /*!< New block with a number as a text */

/**
 * @brief DB related macros
 *
 */

/**
 * @brief Macros to help deal with batch writes of attribute numbers and objects
 *
 */
#define ATRNUM_BLOCK_SIZE (int)((mushstate.db_block_size - 32) / (2 * sizeof(int) + VNAME_SIZE))
#define ATRNUM_BLOCK_BYTES (int)((ATRNUM_BLOCK_SIZE) * (2 * sizeof(int) + VNAME_SIZE)) /*!< Size of these names */
#define OBJECT_BLOCK_SIZE (int)((mushstate.db_block_size - 32) / (sizeof(int) + sizeof(DUMPOBJ))) /*!< How many objects a block of the database has */
#define OBJECT_BLOCK_BYTES (int)((OBJECT_BLOCK_SIZE) * (sizeof(int) + sizeof(DUMPOBJ))) /*!< Size of these objects */
#define ENTRY_NUM_BLOCKS(total, blksize) (int)(total / blksize) /*!< Number of the block that has this entry */
#define ENTRY_BLOCK_STARTS(blk, blksize) (int)(blk * blksize) /*!< First entry of a block */
#define ENTRY_BLOCK_ENDS(blk, blksize) (int)(blk * blksize) + (blksize - 1) /*!< Last entry of a block */

#define Hasprivs(x) (Royalty(x) || Wizard(x)) /*!< Is a wizard or royalty */

#define anum_get(x) (anum_table[(x)]) /*!< Attribute of the user that has this number */
#define anum_set(x, v) anum_table[(x)] = v /*!< Set the attribute of the user that has this number */

#define TRUE_BOOLEXP ((BOOLEXP *)NULL) /*!< Lock that everybody passes */

#define Location(t) db[t].location /*!< Place of an object, destination of an exit, or dropto of a room */
#define Zone(t) db[t].zone /*!< Zone */
#define Contents(t) db[t].contents /*!< First object that it contains */
#define Exits(t) db[t].exits /*!< First exit, or place of an exit */
#define Next(t) db[t].next /*!< Next object in the same list */
#define Link(t) db[t].link /*!< Home of an object */
#define Owner(t) db[t].owner /*!< Owner */
#define Parent(t) db[t].parent /*!< Parent */
#define Flags(t) db[t].flags /*!< Flags, first word, with the type */
#define Flags2(t) db[t].flags2 /*!< Flags, second word */
#define Flags3(t) db[t].flags3 /*!< Flags, third word */
#define Powers(t) db[t].powers /*!< Powers, first word */
#define Powers2(t) db[t].powers2 /*!< Powers, second word */
#define Module_flags(t) db[t].module_flags /*!< Flags of the modules */
#define Module_powers(t) db[t].module_powers /*!< Powers of the modules */
#define Has_module_flag(t, f) ((Module_flags(t) & (f).bit) != 0)   /*!< f: entry of the table of the module */
#define Has_module_power(t, p) ((Module_powers(t) & (p).bit) != 0) /*!< p: entry of the table of the module */
#define NameLen(t) db[t].name_length /*!< Length of the name */
#define Home(t) db[t].link /*!< Home. The same field as Link() */
#define Dropto(t) db[t].location /*!< Dropto of a room. The same field as Location() */
#define AccessTime(t) db[t].last_access /*!< When it was last used */
#define ModTime(t) db[t].last_mod /*!< When it was last changed */
#define CreateTime(t) db[t].create_time /*!< When it was created */
#define VarsCount(t) db[t].vars_count /*!< Number of variables of setx() */
#define StackCount(t) db[t].stack_count /*!< Number of items in its stack */
#define StructCount(t) db[t].struct_count /*!< Number of structures */
#define InstanceCount(t) db[t].instance_count /*!< Number of instances of structures */
#define Time_Used(t) db[t].cpu_time_used /*!< Processor time that it used */

/**
 * @brief If we modify something on the db object that needs to be written at dump
 * time, set the object DIRTY
 *
 */
#define s_Location(t, n)  \
    db[t].location = (n); \
    db[t].flags3 |= DIRTY
/** Set the zone */
#define s_Zone(t, n)  \
    db[t].zone = (n); \
    db[t].flags3 |= DIRTY
/** Set the first object that it contains */
#define s_Contents(t, n)  \
    db[t].contents = (n); \
    db[t].flags3 |= DIRTY
/** Set the first exit, or the place of an exit */
#define s_Exits(t, n)  \
    db[t].exits = (n); \
    db[t].flags3 |= DIRTY
/** Set the next object in the same list */
#define s_Next(t, n)  \
    db[t].next = (n); \
    db[t].flags3 |= DIRTY
/** Set the home */
#define s_Link(t, n)  \
    db[t].link = (n); \
    db[t].flags3 |= DIRTY
/** Set the owner */
#define s_Owner(t, n)  \
    db[t].owner = (n); \
    db[t].flags3 |= DIRTY
/** Set the parent */
#define s_Parent(t, n)  \
    db[t].parent = (n); \
    db[t].flags3 |= DIRTY
/** Set the first word of flags */
#define s_Flags(t, n)  \
    db[t].flags = (n); \
    db[t].flags3 |= DIRTY
/** Set the second word of flags */
#define s_Flags2(t, n)  \
    db[t].flags2 = (n); \
    db[t].flags3 |= DIRTY
/** Set the third word of flags */
#define s_Flags3(t, n)  \
    db[t].flags3 = (n); \
    db[t].flags3 |= DIRTY
/** Set the first word of powers */
#define s_Powers(t, n)  \
    db[t].powers = (n); \
    db[t].flags3 |= DIRTY
/** Set the second word of powers */
#define s_Powers2(t, n)  \
    db[t].powers2 = (n); \
    db[t].flags3 |= DIRTY
/** Set when it was last used */
#define s_AccessTime(t, n)   \
    db[t].last_access = (n); \
    db[t].flags3 |= DIRTY
/** Set when it was last changed */
#define s_ModTime(t, n)   \
    db[t].last_mod = (n); \
    db[t].flags3 |= DIRTY
/** Set when it was created */
#define s_CreateTime(t, n)   \
    db[t].create_time = (n); \
    db[t].flags3 |= DIRTY
/** It is used now */
#define s_Accessed(t)                  \
    db[t].last_access = mushstate.now; \
    db[t].flags3 |= DIRTY
/** It is changed now */
#define s_Modified(t)               \
    db[t].last_mod = mushstate.now; \
    db[t].flags3 |= DIRTY
/** It is created now */
#define s_Created(t)                   \
    db[t].create_time = mushstate.now; \
    db[t].flags3 |= DIRTY

#define s_Clean(t) db[t].flags3 = db[t].flags3 & ~DIRTY /*!< It does not have to be written to the database */
#define s_NameLen(t, n) db[t].name_length = (n) /*!< Set the length of the name */
#define s_Home(t, n) s_Link(t, n) /*!< Set the home */
#define s_Dropto(t, n) s_Location(t, n) /*!< Set the dropto */
#define s_VarsCount(t, n) db[t].vars_count = n; /*!< Set the number of variables */
#define s_StackCount(t, n) db[t].stack_count = n; /*!< Set the number of items in its stack */
#define s_StructCount(t, n) db[t].struct_count = n; /*!< Set the number of structures */
#define s_InstanceCount(t, n) db[t].instance_count = n; /*!< Set the number of instances */

#define Dropper(thing) (Connected(Owner(thing)) && Hearer(thing)) /*!< Something with a connected owner that can hear */

/**
 * Sizes, on disk, of Object and (within the object) Attribute headers
 *
 */
#define OBJ_HEADER_SIZE (sizeof(unsigned int) + sizeof(int))
#define ATTR_HEADER_SIZE (sizeof(int) * 2) /*!< Size of the header of an attribute in the database */

/**
 * @brief Messages related macros.
 *
 */
#define MSG_ME_ALL (MSG_ME | MSG_INV_EXITS | MSG_FWDLIST)
#define MSG_F_CONTENTS (MSG_INV) /*!< To what it contains */
#define MSG_F_UP (MSG_NBR_A | MSG_LOC_A) /*!< To its neighbors and to its place */
#define MSG_F_DOWN (MSG_INV_L) /*!< To what it contains, if it listens */
/**
 * @brief Log related macros.
 *
 */
#define log_write(i, p, s, f, ...) _log_write(__FILE__, __LINE__, i, p, s, f, ##__VA_ARGS__)
#define log_perror(p, s, e, o) _log_perror(__FILE__, __LINE__, p, s, e, o) /*!< Write an error of the system in the log */
/**
 * A zillion ways to notify things.
 *
 */
#define notify(p, m, ...) notify_check(p, p, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, NULL, m, ##__VA_ARGS__)
/** As notify(), for the clients that use HTML */
#define notify_html(p, m, ...) notify_check(p, p, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN | MSG_HTML, NULL, m, ##__VA_ARGS__)
/** Send a message to an object only, not to what is in it */
#define notify_quiet(p, m, ...) notify_check(p, p, MSG_PUP_ALWAYS | MSG_ME, NULL, m, ##__VA_ARGS__)
/** As notify(), with who sends it */
#define notify_with_cause(p, c, m, ...) notify_check(p, c, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, NULL, m, ##__VA_ARGS__)
/** As notify_with_cause(), for the clients that use HTML */
#define notify_with_cause_html(p, c, m, ...) notify_check(p, c, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN | MSG_HTML, NULL, m, ##__VA_ARGS__)
/** As notify_with_cause(), with other MSG_* bits */
#define notify_with_cause_extra(p, c, m, f, ...) notify_check(p, c, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN | (f), NULL, m, ##__VA_ARGS__)
#define notify_quiet_with_cause(p, c, m, ...) notify_check(p, c, MSG_PUP_ALWAYS | MSG_ME, NULL, m, ##__VA_ARGS__) /*!< As notify_quiet(), with who sends it */
/** As notify_with_cause(), but a puppet does not always repeat it */
#define notify_puppet(p, c, m, ...) notify_check(p, c, MSG_ME_ALL | MSG_F_DOWN, NULL, m, ##__VA_ARGS__)
/** As notify_quiet_with_cause(), but a puppet does not always repeat it */
#define notify_quiet_puppet(p, c, m, ...) notify_check(p, c, MSG_ME, NULL, m, ##__VA_ARGS__)
/** Send a message to an object, what it contains, its neighbors and its place */
#define notify_all(p, c, m, ...) notify_check(p, c, MSG_ME_ALL | MSG_NBR_EXITS | MSG_F_UP | MSG_F_CONTENTS, NULL, m, ##__VA_ARGS__)
/** Send a message to a place and all that is there, for something that happens in it */
#define notify_all_from_inside(p, c, m, ...) notify_check(p, c, MSG_ME_ALL | MSG_NBR_EXITS_A | MSG_F_UP | MSG_F_CONTENTS | MSG_S_INSIDE, NULL, m, ##__VA_ARGS__)
/** As notify_all_from_inside(), for what is said */
#define notify_all_from_inside_speech(p, c, m, ...) notify_check(p, c, MSG_ME_ALL | MSG_NBR_EXITS_A | MSG_F_UP | MSG_F_CONTENTS | MSG_S_INSIDE | MSG_SPEECH, NULL, m, ##__VA_ARGS__)
/** As notify_all_from_inside(), for a movement */
#define notify_all_from_inside_move(p, c, m, ...) notify_check(p, c, MSG_ME_ALL | MSG_NBR_EXITS_A | MSG_F_UP | MSG_F_CONTENTS | MSG_S_INSIDE | MSG_MOVE, NULL, m, ##__VA_ARGS__)
/** As notify_all_from_inside(), for the clients that use HTML */
#define notify_all_from_inside_html(p, c, m, ...) notify_check(p, c, MSG_ME_ALL | MSG_NBR_EXITS_A | MSG_F_UP | MSG_F_CONTENTS | MSG_S_INSIDE | MSG_HTML, NULL, m, ##__VA_ARGS__)
/** As notify_all_from_inside_speech(), for the clients that use HTML */
#define notify_all_from_inside_html_speech(p, c, m, ...) notify_check(p, c, MSG_ME_ALL | MSG_NBR_EXITS_A | MSG_F_UP | MSG_F_CONTENTS | MSG_S_INSIDE | MSG_HTML | MSG_SPEECH, NULL, m, ##__VA_ARGS__)
/** Send a message to a place and all that is there, for something that happens outside */
#define notify_all_from_outside(p, c, m, ...) notify_check(p, c, MSG_ME_ALL | MSG_NBR_EXITS | MSG_F_UP | MSG_F_CONTENTS | MSG_S_OUTSIDE, NULL, m, ##__VA_ARGS__)
/**
 * General macros.
 *
 */
#define Protect(f) (cmdp->perms & f)
/** The command `cmdp` is not for this type of object */
#define Invalid_Objtype(x) ((Protect(CA_LOCATION) && !Has_location(x)) || (Protect(CA_CONTENTS) && !Has_contents(x)) || (Protect(CA_PLAYER) && (Typeof(x) != TYPE_PLAYER)))
#define test_top() ((mushstate.qfirst != NULL) ? 1 : 0) /*!< Is there something in the queue? */
#define controls(p, x) Controls(p, x) /*!< As Controls() */

/**
 * @brief Flags related macros
 *
 */

#define GOD ((dbref)1) /*!< The first player, \#1 */

/**
 * Object Permission/Attribute Macros:
 *
 * IS(X,T,F)            - Is X of type T and have flag F set?
 * Typeof(X)            - What object type is X
 * God(X)               - Is X player #1
 * Robot(X)             - Is X a robot player
 * Wizard(X)            - Does X have wizard privs
 * Immortal(X)          - Is X unkillable
 * Alive(X)             - Is X a player or a puppet
 * Dark(X)              - Is X dark
 * Quiet(X)             - Should 'Set.' messages et al from X be disabled
 * Verbose(X)           - Should owner receive all commands executed?
 * Trace(X)             - Should owner receive eval trace output?
 * Player_haven(X)      - Is the owner of X no-page
 * Haven(X)             - Is X no-kill(rooms) or no-page(players)
 * Halted(X)            - Is X halted (not allowed to run commands)?
 * Suspect(X)           - Is X someone the wizzes should keep an eye on
 * Slave(X)             - Should X be prevented from db-changing commands
 * Safe(X,P)            - Does P need the /OVERRIDE switch to \@destroy X?
 * Monitor(X)           - Should we check for ^xxx:xxx listens on player?
 * Terse(X)             - Should we only show the room name on a look?
 * Myopic(X)            - Should things as if we were nonowner/nonwiz
 * Audible(X)           - Should X forward messages?
 * Findroom(X)          - Can players in room X be found via \@whereis?
 * Unfindroom(X)        - Is \@whereis blocked for players in room X?
 * Findable(X)          - Can \@whereis find X
 * Unfindable(X)        - Is \@whereis blocked for X
 * No_robots(X)         - Does X disallow robot players from using
 * Has_location(X)      - Is X something with a location (ie plyr or obj)
 * Has_home(X)          - Is X something with a home (ie plyr or obj)
 * Has_contents(X)      - Is X something with contents (ie plyr/obj/room)
 * Good_dbref(X)        - Is X inside the DB?
 * Good_obj(X)          - Is X inside the DB and have a valid type?
 * Good_owner(X)        - Is X a good owner value?
 * Good_home(X)         - Is X a good home value?
 * Good_loc(X)          - Is X a good location value?
 * Going(X)             - Is X marked GOING?
 * Inherits(X)          - Does X inherit the privs of its owner
 * Examinable(P,X)      - Can P look at attribs of X
 * MyopicExam(P,X)      - Can P look at attribs of X (obeys MYOPIC)
 * Controls(P,X)        - Can P force X to do something
 * Darkened(P,X)        - Is X dark, and does P pass its DarkLock?
 * Can_See(P,X,L)       - Can P see thing X, depending on location dark (L)?
 * Can_See_Exit(P,X,L)  - Can P see exit X, depending on loc dark (L)?
 * Abode(X)             - Is X an ABODE room
 * Link_exit(P,X)       - Can P link from exit X
 * Linkable(P,X)        - Can P link to X
 * Mark(x)              - Set marked flag on X
 * Unmark(x)            - Clear marked flag on X
 * Marked(x)            - Check marked flag on X
 * See_attr(P,X,A,O,F)  - Can P see text attr A on X if attr has owner O
 * Set_attr(P,X,A,F)    - Can P set/change text attr A (with flags F) on X
 * Read_attr(P,X,A,O,F) - Can P see attr A on X if attr has owner O
 * Write_attr(P,X,A,F)  - Can P set/change attr A (with flags F) on X
 * Lock_attr(P,X,A,O)   - Can P lock/unlock attr A (with owner O) on X
 *
 */

#define IS(thing, type, flag) ((Typeof(thing) == (type)) && (Flags(thing) & (flag))) /*!< Has this type and this flag */
#define Typeof(x) (Flags(x) & TYPE_MASK) /*!< Type of an object, TYPE_* */
#define God(x) ((x) == GOD) /*!< Is \#1 */
#define Robot(x) (isPlayer(x) && ((Flags(x) & ROBOT) != 0)) /*!< Is a player with the flag ROBOT */
#define Alive(x) (isPlayer(x) || (Puppet(x) && Has_contents(x))) /*!< Is a player, or a puppet */
#define OwnsOthers(x) ((object_types[Typeof(x)].flags & OF_OWNER) != 0) /*!< Its type has OF_OWNER */
#define Has_location(x) ((object_types[Typeof(x)].flags & OF_LOCATION) != 0) /*!< Its type has OF_LOCATION */
#define Has_contents(x) ((object_types[Typeof(x)].flags & OF_CONTENTS) != 0) /*!< Its type has OF_CONTENTS */
#define Has_exits(x) ((object_types[Typeof(x)].flags & OF_EXITS) != 0) /*!< Its type has OF_EXITS */
#define Has_siblings(x) ((object_types[Typeof(x)].flags & OF_SIBLINGS) != 0) /*!< Its type has OF_SIBLINGS */
#define Has_home(x) ((object_types[Typeof(x)].flags & OF_HOME) != 0) /*!< Its type has OF_HOME */
#define Has_dropto(x) ((object_types[Typeof(x)].flags & OF_DROPTO) != 0) /*!< Its type has OF_DROPTO */
#define Home_ok(x) ((object_types[Typeof(x)].flags & OF_HOME) != 0) /*!< Its type has OF_HOME */
#define isPlayer(x) (Typeof(x) == TYPE_PLAYER) /*!< Is a player */
#define isRoom(x) (Typeof(x) == TYPE_ROOM) /*!< Is a room */
#define isExit(x) (Typeof(x) == TYPE_EXIT) /*!< Is an exit */
#define isThing(x) (Typeof(x) == TYPE_THING) /*!< Is a thing */
#define isGarbage(x) (Typeof(x) == TYPE_GARBAGE) /*!< Is a number without an object */

#define Good_dbref(x) (((x) >= 0) && ((x) < mushstate.db_top)) /*!< Is a number between those of the first and of the last object */
#define Good_obj(x) (Good_dbref(x) && (Typeof(x) < GOODTYPE)) /*!< Is an object that exists */

/* Arguments of a text in a column: printf() counts bytes, but the players see characters */
#define FIELD(text, columns) utf8_field(text, columns, false), (text)								   /*!< For "%-*s" */
#define CUT_FIELD(text, columns) utf8_field(text, columns, true), (int)utf8_fit(text, columns), (text) /*!< For "%-*.*s": the text is cut */

#define Good_owner(x) (Good_obj(x) && OwnsOthers(x)) /*!< Can own something */
#define Good_home(x) (Good_obj(x) && Home_ok(x)) /*!< Can be a home */
#define Good_loc(x) (Good_obj(x) && Has_contents(x)) /*!< Can contain something */

#define Royalty(x) ((Flags(x) & ROYALTY) != 0) /*!< Has the flag ROYALTY */
#define WizRoy(x) (Royalty(x) || Wizard(x)) /*!< Is a wizard or royalty */
#define Staff(x) ((Flags2(x) & STAFF) != 0) /*!< Has the flag STAFF */
#define Head(x) ((Flags2(x) & HEAD_FLAG) != 0) /*!< Has the flag HEAD_FLAG */
#define Fixed(x) ((Flags2(x) & FIXED) != 0) /*!< Has the flag FIXED */
#define Uninspected(x) ((Flags2(x) & UNINSPECTED) != 0) /*!< Has the flag UNINSPECTED */
#define Ansi(x) ((Flags2(x) & ANSI) != 0) /*!< Has the flag ANSI */
#define Color256(x) ((Flags3(x) & COLOR256) != 0) /*!< Has the flag COLOR256 */
#define Agent(x) (isPlayer(x) && (Flags3(x) & AI_AGENT) != 0) /*!< Is a player with the flag AI_AGENT */
#define Color24Bit(x) ((Flags3(x) & COLOR24BIT) != 0) /*!< Has the flag COLOR24BIT */
#define NoBleed(x) ((Flags2(x) & NOBLEED) != 0) /*!< Has the flag NOBLEED */

#define Transparent(x) ((Flags(x) & SEETHRU) != 0) /*!< Has the flag SEETHRU */
#define Link_ok(x) (((Flags(x) & LINK_OK) != 0) && Has_contents(x)) /*!< Has the flag LINK_OK, and can contain something */
#define Show_cost(x) ((Flags3(x) & SHOW_COST) != 0) /*!< Has the flag COST */
#define Navigable(x) ((Flags3(x) & NAVIGABLE) != 0) /*!< Has the flag NAVIGABLE */
#define Open_ok(x) (((Flags3(x) & OPEN_OK) != 0) && Has_contents(x)) /*!< Has the flag OPEN_OK, and can contain something */
#define Wizard(x) ((Flags(x) & WIZARD) || ((Flags(Owner(x)) & WIZARD) && Inherits(x))) /*!< Is a wizard: itself, or its owner if it inherits */
/** Is dark. A player must also be a wizard or have the power to do it */
#define Dark(x) (((Flags(x) & DARK) != 0) && (!Alive(x) || (Wizard(x) && !mushconf.visible_wizzes) || Can_Cloak(x)))
#define DarkMover(x) ((Wizard(x) || Can_Cloak(x)) && Dark(x)) /*!< Nobody sees it move */
#define Jump_ok(x) (((Flags(x) & JUMP_OK) != 0) && Has_contents(x)) /*!< Has the flag JUMP_OK, and can contain something */
#define Sticky(x) ((Flags(x) & STICKY) != 0) /*!< Has the flag STICKY */
#define Destroy_ok(x) ((Flags(x) & DESTROY_OK) != 0) /*!< Has the flag DESTROY_OK */
#define Haven(x) ((Flags(x) & HAVEN) != 0) /*!< Has the flag HAVEN */
#define Player_haven(x) ((Flags(Owner(x)) & HAVEN) != 0) /*!< Has the flag HAVEN, on its owner */
#define Quiet(x) ((Flags(x) & QUIET) != 0) /*!< Has the flag QUIET */
#define Halted(x) ((Flags(x) & HALT) != 0) /*!< Has the flag HALT */
#define Trace(x) ((Flags(x) & TRACE) != 0) /*!< Has the flag TRACE */
#define Going(x) ((Flags(x) & GOING) != 0) /*!< Has the flag GOING */
#define Monitor(x) ((Flags(x) & MONITOR) != 0) /*!< Has the flag MONITOR */
#define Myopic(x) ((Flags(x) & MYOPIC) != 0) /*!< Has the flag MYOPIC */
#define Puppet(x) ((Flags(x) & PUPPET) != 0) /*!< Has the flag PUPPET */
#define Chown_ok(x) ((Flags(x) & CHOWN_OK) != 0) /*!< Has the flag CHOWN_OK */
#define Enter_ok(x) (((Flags(x) & ENTER_OK) != 0) && Has_location(x) && Has_contents(x)) /*!< Has the flag ENTER_OK, and somebody can enter it */
#define Visual(x) ((Flags(x) & VISUAL) != 0) /*!< Has the flag VISUAL */
#define Immortal(x) ((Flags(x) & IMMORTAL) || ((Flags(Owner(x)) & IMMORTAL) && Inherits(x))) /*!< Is immortal: itself, or its owner if it inherits */
#define Opaque(x) ((Flags(x) & OPAQUE) != 0) /*!< Has the flag OPAQUE */
#define Verbose(x) ((Flags(x) & VERBOSE) != 0) /*!< Has the flag VERBOSE */
#define Inherits(x) (((Flags(x) & INHERIT) != 0) || ((Flags(Owner(x)) & INHERIT) != 0) || ((x) == Owner(x))) /*!< Has the privileges of its owner */
#define Nospoof(x) ((Flags(x) & NOSPOOF) != 0) /*!< Has the flag NOSPOOF */
#define Safe(x, p) (OwnsOthers(x) || (Flags(x) & SAFE) || (mushconf.safe_unowned && (Owner(x) != Owner(p)))) /*!< Must not be destroyed by accident */
#define Control_ok(x) ((Flags2(x) & CONTROL_OK) != 0) /*!< Has the flag CONTROL_OK */
#define Constant_Attrs(x) ((Flags2(x) & CONSTANT_ATTRS) != 0) /*!< Has the flag CONSTANT_ATTRS */
#define Audible(x) ((Flags(x) & HEARTHRU) != 0) /*!< Has the flag HEARTHRU */
#define Terse(x) ((Flags(x) & TERSE) != 0) /*!< Has the flag TERSE */

#define Gagged(x) ((Flags2(x) & GAGGED) != 0) /*!< Has the flag GAGGED */
#define Vacation(x) ((Flags2(x) & VACATION) != 0) /*!< Has the flag VACATION */
#define Key(x) ((Flags2(x) & KEY) != 0) /*!< Has the flag KEY */
#define Abode(x) (((Flags2(x) & ABODE) != 0) && Home_ok(x)) /*!< Has the flag ABODE, and can be a home */
#define Auditorium(x) ((Flags2(x) & AUDITORIUM) != 0) /*!< Has the flag AUDITORIUM */
#define Findable(x) ((Flags2(x) & UNFINDABLE) == 0) /*!< Does not have the flag UNFINDABLE */
#define Hideout(x) ((Flags2(x) & UNFINDABLE) != 0) /*!< Has the flag UNFINDABLE */
#define Parent_ok(x) ((Flags2(x) & PARENT_OK) != 0) /*!< Has the flag PARENT_OK */
#define Light(x) ((Flags2(x) & LIGHT) != 0) /*!< Has the flag LIGHT */
#define Suspect(x) ((Flags2(Owner(x)) & SUSPECT) != 0) /*!< Has the flag SUSPECT, on its owner */
#define Watcher(x) ((Flags2(x) & WATCHER) != 0) /*!< Has the flag WATCHER */
#define Connected(x) (((Flags2(x) & CONNECTED) != 0) && (Typeof(x) == TYPE_PLAYER)) /*!< Is a player who is connected */
#define Slave(x) ((Flags2(Owner(x)) & SLAVE) != 0) /*!< Has the flag SLAVE, on its owner */
#define ParentZone(x) ((Flags2(x) & ZONE_PARENT) != 0) /*!< Has the flag ZONE_PARENT */
#define Stop_Match(x) ((Flags2(x) & STOP_MATCH) != 0) /*!< Has the flag STOP_MATCH */
#define Has_Commands(x) ((Flags2(x) & HAS_COMMANDS) != 0) /*!< Has the flag HAS_COMMANDS */
#define Bouncer(x) ((Flags2(x) & BOUNCE) != 0) /*!< Has the flag BOUNCE */
#define Hidden(x) ((Flags(x) & DARK) != 0) /*!< Has the flag DARK */
#define Blind(x) ((Flags2(x) & BLIND) != 0) /*!< Has the flag BLIND */
#define Redir_ok(x) ((Flags3(x) & REDIR_OK) != 0) /*!< Has the flag REDIR_OK */
#define Orphan(x) ((Flags3(x) & ORPHAN) != 0) /*!< Has the flag ORPHAN */
#define NoDefault(x) ((Flags3(x) & NODEFAULT) != 0) /*!< Has the flag NODEFAULT */
#define Unreal(x) ((Flags3(x) & PRESENCE) != 0) /*!< Has the flag PRESENCE */

#define H_Startup(x) ((Flags(x) & HAS_STARTUP) != 0) /*!< Has the flag HAS_STARTUP */
#define H_Fwdlist(x) ((Flags2(x) & HAS_FWDLIST) != 0) /*!< Has the flag HAS_FWDLIST */
#define H_Listen(x) ((Flags2(x) & HAS_LISTEN) != 0) /*!< Has the flag HAS_LISTEN */
#define H_Redirect(x) ((Flags3(x) & HAS_REDIRECT) != 0) /*!< Has the flag HAS_REDIRECT */
#define H_Darklock(x) ((Flags3(x) & HAS_DARKLOCK) != 0) /*!< Has the flag HAS_DARKLOCK */
#define H_Speechmod(x) ((Flags3(x) & HAS_SPEECHMOD) != 0) /*!< Has the flag HAS_SPEECHMOD */
#define H_Propdir(x) ((Flags3(x) & HAS_PROPDIR) != 0) /*!< Has the flag HAS_PROPDIR */

#define H_Marker0(x) ((Flags3(x) & MARK_0) != 0) /*!< Has the flag MARK_0 */
#define H_Marker1(x) ((Flags3(x) & MARK_1) != 0) /*!< Has the flag MARK_1 */
#define H_Marker2(x) ((Flags3(x) & MARK_2) != 0) /*!< Has the flag MARK_2 */
#define H_Marker3(x) ((Flags3(x) & MARK_3) != 0) /*!< Has the flag MARK_3 */
#define H_Marker4(x) ((Flags3(x) & MARK_4) != 0) /*!< Has the flag MARK_4 */
#define H_Marker5(x) ((Flags3(x) & MARK_5) != 0) /*!< Has the flag MARK_5 */
#define H_Marker6(x) ((Flags3(x) & MARK_6) != 0) /*!< Has the flag MARK_6 */
#define H_Marker7(x) ((Flags3(x) & MARK_7) != 0) /*!< Has the flag MARK_7 */
#define H_Marker8(x) ((Flags3(x) & MARK_8) != 0) /*!< Has the flag MARK_8 */
#define H_Marker9(x) ((Flags3(x) & MARK_9) != 0) /*!< Has the flag MARK_9 */
#define isMarkerFlag(fp) (((fp)->flagflag & FLAG_WORD3) && ((fp)->flagvalue & MARK_FLAGS)) /*!< Is it one of the flags MARKER0 to MARKER9? */

#define s_Halted(x) s_Flags((x), Flags(x) | HALT) /*!< Set the flag HALT */
#define s_Going(x) s_Flags((x), Flags(x) | GOING) /*!< Set the flag GOING */
#define s_Connected(x) s_Flags2((x), Flags2(x) | CONNECTED) /*!< A player connects */
#define c_Connected(x) s_Flags2((x), Flags2(x) & ~CONNECTED) /*!< A player disconnects */
#define isConnFlag(fp) (((fp)->flagflag & FLAG_WORD2) && ((fp)->flagvalue & CONNECTED)) /*!< Is it the flag CONNECTED? */
#define s_Has_Darklock(x) s_Flags3((x), Flags3(x) | HAS_DARKLOCK) /*!< Set the flag HAS_DARKLOCK */
#define c_Has_Darklock(x) s_Flags3((x), Flags3(x) & ~HAS_DARKLOCK) /*!< Clear the flag HAS_DARKLOCK */
#define s_Trace(x) s_Flags((x), Flags(x) | TRACE) /*!< Set the flag TRACE */
#define c_Trace(x) s_Flags((x), Flags(x) & ~TRACE) /*!< Clear the flag TRACE */

#define Html(x) ((Flags2(x) & HTML) != 0) /*!< Has the flag HTML */
#define s_Html(x) s_Flags2((x), Flags2(x) | HTML) /*!< Set the flag HTML */
#define c_Html(x) s_Flags2((x), Flags2(x) & ~HTML) /*!< Clear the flag HTML */

/**
 * @brief Base control-oriented predicates.
 *
 */
#define Parentable(p, x) (Controls(p, x) || (Parent_ok(x) && could_doit(p, x, A_LPARENT)))
#define OnControlLock(p, x) (check_zone(p, x)) /*!< Does `p` pass the control lock of the zone of `x`? */
/** Does `p` control `x`? */
#define Controls(p, x) (Good_obj(x) && (!(God(x) && !God(p))) && (Control_All(p) || ((Owner(p) == Owner(x)) && (Inherits(p) || !Inherits(x))) || OnControlLock(p, x)))
/** objeval() of `p` cannot use the rights of `x` */
#define Cannot_Objeval(p, x) ((x == NOTHING) || God(x) || (mushconf.fascist_objeval ? !Controls(p, x) : ((Owner(x) != Owner(p)) && !Wizard(p))))
#define Has_power(p, x) (check_access((p), powers_nametab[x].flag)) /*!< Does `p` have this power of the table of the powers? */
#define Mark(x) (mushstate.markbits[(x) >> 3] |= mushconf.markdata[(x) & 7]) /*!< Mark an object */
#define Unmark(x) (mushstate.markbits[(x) >> 3] &= ~mushconf.markdata[(x) & 7]) /*!< Remove the mark of an object */
#define Marked(x) (mushstate.markbits[(x) >> 3] & mushconf.markdata[(x) & 7]) /*!< Is it marked? */

/**
 * @brief Visibility constraints.
 *
 */
#define Examinable(p, x) (((Flags(x) & VISUAL) != 0) || (See_All(p)) || (Owner(p) == Owner(x)) || OnControlLock(p, x))
/** Can `p` examine `x`, with the flag MYOPIC of `p`? */
#define MyopicExam(p, x) (((Flags(x) & VISUAL) != 0) || (!Myopic(p) && (See_All(p) || (Owner(p) == Owner(x)) || OnControlLock(p, x))))

/**
 * @brief An object is considered Darkened if: It is set Dark. It does not have a
 * DarkLock set (no HAS_DARKLOCK flag on the object; an empty lock means the
 * player would pass the DarkLock), OR the player passes the DarkLock.
 * DarkLocks only apply when we are checking if we can see something on a
 * 'look'. They are not checked when matching, when looking at lexits(), when
 * determining whether a move is seen, on \@sweep, etc.
 *
 */
#define Darkened(p, x) (Dark(x) && (!H_Darklock(x) || could_doit(p, x, A_LDARK)))

/**
 * @brief For an object in a room, don't show if all of the following apply:
 * Sleeping players should not be seen. The thing is a disconnected player.
 * The player is not a puppet. You don't see yourself or exits. If a location
 * is not dark, you see it if it's not dark or you control it. If the
 * location is dark, you see it if you control it. Seeing your own dark
 * objects is controlled by mushconf.see_own_dark. In dark locations, you also
 * see things that are LIGHT and !DARK.
 *
 */
#define Sees(p, x) (!Darkened(p, x) || (mushconf.see_own_dark && MyopicExam(p, x)))
#define Sees_Always(p, x) (!Darkened(p, x) || (mushconf.see_own_dark && Examinable(p, x))) /*!< As Sees(), without the flag MYOPIC of `p` */
#define Sees_In_Dark(p, x) ((Light(x) && !Darkened(p, x)) || (mushconf.see_own_dark && MyopicExam(p, x))) /*!< Does `p` see `x` in a dark place? */
/** Is `x` in the contents that `p` sees? `l`: the place has light */
#define Can_See(p, x, l) (!(((p) == (x)) || isExit(x) || (mushconf.dark_sleepers && isPlayer(x) && !Connected(x) && !Puppet(x))) && ((l) ? Sees(p, x) : Sees_In_Dark(p, x)) && ((!Unreal(x) || Check_Known(p, x)) && (!Unreal(p) || Check_Knows(x, p))))
/** Is `x` in the exits that `p` sees? `l`: the place is dark */
#define Can_See_Exit(p, x, l) (!Darkened(p, x) && (!(l) || Light(x)) && ((!Unreal(x) || Check_Known(p, x)) && (!Unreal(p) || Check_Knows(x, p))))

/**
 * @brief nearby_or_control: Check if player is near or controls thing
 *
 */
#define nearby_or_control(p, t) (Good_obj(p) && Good_obj(t) && (Controls(p, t) || nearby(p, t)))

/**
 * @brief For exits visible (for lexits(), etc.), this is true if we can examine the
 * exit's location, examine the exit, or the exit is LIGHT. It is also true
 * if neither the location or base or exit is dark.
 *
 */
#define Exit_Visible(x, p, k) (((k) & VE_LOC_XAM) || Examinable(p, x) || Light(x) || (!((k) & (VE_LOC_DARK | VE_BASE_DARK)) && !Dark(x)))

/**
 * @brief Linking.
 *
 */

/**
 * @brief Can I link this exit to something else?
 *
 */
#define Link_exit(p, x) ((Typeof(x) == TYPE_EXIT) && ((Location(x) == NOTHING) || Controls(p, x)))

/**
 * @brief Is this something I can link to? - It must be a valid object, and be able
 * to have contents. - I must control it, or have it be Link_ok, or I must
 * the link_to_any power and not have the destination be God.
 *
 */
#define Linkable(p, x) (Good_obj(x) && Has_contents(x) && (Controls(p, x) || Link_ok(x) || (LinkToAny(p) && !God(x))))

/**
 * @brief Can I pass the linklock check on this? - I must have link_to_any (or be a
 * wizard) and wizards must ignore linklocks, OR - I must be able to pass the
 * linklock.
 *
 */
#define Passes_Linklock(p, x) ((LinkToAny(p) && !mushconf.wiz_obey_linklock) || could_doit(p, x, A_LLINK))

/**
 * @brief Is this somewhere I can open exits from? - It must be a valid object, and be able
 * to have contents. - I must control it, or have it be Open_ok, or I must have
 * the open_anywhere power and not have the location be God.
 *
 */
#define Openable(p, x) (Good_obj(x) && Has_contents(x) && (Controls(p, x) || Open_ok(x) || (Open_Anywhere(p) && !God(x))))

/**
 * @brief Can I pass the openlock check on this? - I must have open_anywhere (or be a
 * wizard) and wizards must ignore openlocks, OR - I must be able to pass the
 * openlock.
 *
 */
#define Passes_Openlock(p, x) ((Open_Anywhere(p) && !mushconf.wiz_obey_openlock) || could_doit(p, x, A_LOPEN))

/**
 * @brief Attribute visibility and write permissions.
 *
 */
#define AttrFlags(a, f) ((f) | (a)->flags)
/** Is `p` near enough to read this attribute, if it is the description? */
#define Visible_desc(p, x, a) (((a)->number != A_DESC) || mushconf.read_rem_desc || nearby(p, x))
/** `p` cannot read this attribute because of its flags or of its object */
#define Invisible_attr(p, x, a, o, f) ((!Examinable(p, x) && (Owner(p) != o)) || ((AttrFlags(a, f) & AF_MDARK) && !Sees_Hidden_Attrs(p)) || ((AttrFlags(a, f) & AF_DARK) && !God(p)))
/** Can `p` read this attribute, from its flags and its object? */
#define Visible_attr(p, x, a, o, f) (((AttrFlags(a, f) & AF_VISUAL) && Visible_desc(p, x, a)) || !Invisible_attr(p, x, a, o, f))
/** Can `p` see this attribute in a list? Not a lock, nor one that the server hides */
#define See_attr(p, x, a, o, f) (!((a)->flags & (AF_INTERNAL | AF_IS_LOCK)) && !(f & AF_STRUCTURE) && Visible_attr(p, x, a, o, f))
/** Can `p` read this attribute, which can be a lock? */
#define Read_attr(p, x, a, o, f) (!((a)->flags & AF_INTERNAL) && !(f & AF_STRUCTURE) && Visible_attr(p, x, a, o, f))
/** As See_attr(). `y`: also for the structures */
#define See_attr_all(p, x, a, o, f, y) (!((a)->flags & (AF_INTERNAL | AF_IS_LOCK)) && ((y) || !(f & AF_STRUCTURE)) && Visible_attr(p, x, a, o, f))
/** As Read_attr(). `y`: also for the structures */
#define Read_attr_all(p, x, a, o, f, y) (!((a)->flags & AF_INTERNAL) && ((y) || !(f & AF_STRUCTURE)) && Visible_attr(p, x, a, o, f))

/**
 * @brief We can set it if: The (master) attribute is not internal or a lock AND
 * we're God OR we meet the following criteria: - The object is not God. -
 * The attribute on the object is not locked. - The object is not set
 * Constant. - We control the object, and the attribute and master attribute
 * do not have the Wizard or God flags, OR We are a Wizard and the attribute
 * and master attribute do not have the God flags.
 *
 */
#define Set_attr(p, x, a, f) (!((a)->flags & (AF_INTERNAL | AF_IS_LOCK | AF_CONST)) && (God(p) || (!God(x) && !((f) & AF_LOCK) && !Constant_Attrs(x) && ((Controls(p, x) && !((a)->flags & (AF_WIZARD | AF_GOD)) && !((f) & (AF_WIZARD | AF_GOD))) || (Sets_Wiz_Attrs(p) && !((a)->flags & AF_GOD) && !((f) & AF_GOD))))))

/**
 * @brief Write_attr() is only used by atr_cpy(), and thus is not subject to the
 * effects of the Constant flag.
 *
 */
#define Write_attr(p, x, a, f) (!((a)->flags & (AF_INTERNAL | AF_NOCLONE)) && (God(p) || (!God(x) && !(f & AF_LOCK) && ((Controls(p, x) && !((a)->flags & (AF_WIZARD | AF_GOD)) && !((f) & (AF_WIZARD | AF_GOD))) || (Sets_Wiz_Attrs(p) && !((a)->flags & AF_GOD))))))

/**
 * @brief We can lock/unlock it if: we're God OR we meet the following criteria: -
 * The (master) attribute is not internal or a lock AND - The object is not
 * God. - The object is not set Constant. - The master attribute does not
 * have the Wizard or God flags, OR We are a Wizard and the master attribute
 * does not have the God flag. - We are a Wizard OR we own the attribute.
 *
 */
#define Lock_attr(p, x, a, o) (God(p) || (!God(x) && !((a)->flags & (AF_INTERNAL | AF_IS_LOCK | AF_CONST)) && !Constant_Attrs(x) && (!((a)->flags & (AF_WIZARD | AF_GOD)) || (Sets_Wiz_Attrs(p) && !((a)->flags & AF_GOD))) && (Wizard(p) || (o) == Owner(p))))

/**
 * @brief Visibility abstractions
 *
 */
#define Are_Real(p, t) (!(Unreal(p) || Unreal(t)))
#define Check_Heard(t, p) (could_doit((t), (p), A_LHEARD)) /*!< Does `p` pass the lock HeardLock of `t`? */
#define Check_Noticed(t, p) (could_doit((t), (p), A_LMOVED)) /*!< Does `p` pass the lock MovedLock of `t`? */
#define Check_Known(t, p) (could_doit((t), (p), A_LKNOWN)) /*!< Does `p` pass the lock KnownLock of `t`? */
#define Check_Hears(p, t) (could_doit((p), (t), A_LHEARS)) /*!< Does `t` pass the lock HearsLock of `p`? */
#define Check_Notices(p, t) (could_doit((p), (t), A_LMOVES)) /*!< Does `t` pass the lock MovesLock of `p`? */
#define Check_Knows(p, t) (could_doit((p), (t), A_LKNOWS)) /*!< Does `t` pass the lock KnowsLock of `p`? */

/**
 * @brief Functions related macros
 *
 */

/**
 * @brief Miscellaneous macros.
 *
 * Get function flags. Note that Is_Func() and Func_Mask() are identical;
 * they are given specific names for code clarity.
 *
 */
#define Func_Flags(x) (((FUN *)(x)[-1])->flags)
#define Is_Func(x) (((FUN *)fargs[-1])->flags & (x)) /*!< Does the function that runs have one of these flags? */
#define Func_Mask(x) (((FUN *)fargs[-1])->flags & (x)) /*!< Flags of the function that runs, among these */

/** Is a destroyed object, with nothing left */
#define IS_CLEAN(i) (IS(i, TYPE_GARBAGE, GOING) && (Location(i) == NOTHING) && (Contents(i) == NOTHING) && (Exits(i) == NOTHING) && (Next(i) == NOTHING) && (Owner(i) == GOD))
/**
 * Check access to built-in function.
 *
 */
#define Check_Func_Access(p, f) (check_access(p, (f)->perms) && (!((f)->xperms) || check_mod_access(p, (f)->xperms)))
/**
 * Trim spaces.
 *
 */
#define Eat_Spaces(x) trim_space_sep((x), &SPACE_DELIM)
/** @brief Has the command used more CPU time than function_cpu_limit allows? */
#define Too_Much_CPU() (too_much_cpu())

/**
 * @brief Database macros
 *
 */

/** Flags of the format that a flatfile always has */
#define MANDFLAGS (V_LINK | V_PARENT | V_XFLAGS | V_ZONE | V_POWERS | V_3FLAGS | V_QUOTED | V_TQUOTAS | V_TIMESTAMPS | V_VISUALATTRS | V_CREATETIME)
#define OFLAGS1 (V_GDBM | V_ATRKEY)                  /*!< GDBM has these */
#define OFLAGS2 (V_ATRNAME | V_ATRMONEY)             /*!< */
#define OUTPUT_FLAGS (MANDFLAGS | OFLAGS1 | OFLAGS2) /*!< format for dumps */
#define UNLOAD_OUTFLAGS (MANDFLAGS)                  /*!< format for export */

/**
 * @brief HTab macros
 *
 */

#define nhashinit(h, sz) hashinit((h), (sz), HT_NUM) /*!< Prepare a table whose keys are numbers */
#define nhashreset(h) hashreset((h)) /*!< Set the statistics of a table to zero */
#define hashfind(s, h) hashfind_generic((HASHKEY)(s), (h)) /*!< Find a text in a table */
#define nhashfind(n, h) hashfind_generic((HASHKEY)(n), (h)) /*!< Find a number in a table */
#define hashfindflags(s, h) hashfindflags_generic((HASHKEY)(s), (h)) /*!< Flags of a text in a table */
#define hashadd(s, d, h, f) hashadd_generic((HASHKEY)(s), (d), (h), (f)) /*!< Add a text to a table */
#define nhashadd(n, d, h) hashadd_generic((HASHKEY)(n), (d), (h), 0) /*!< Add a number to a table */
#define hashdelete(s, h) hashdelete_generic((HASHKEY)(s), (h)) /*!< Remove a text from a table */
#define nhashdelete(n, h) hashdelete_generic((HASHKEY)(n), (h)) /*!< Remove a number from a table */
#define nhashflush(h, sz) hashflush((h), (sz)) /*!< Empty a table whose keys are numbers */
#define hashrepl(s, d, h) hashrepl_generic((HASHKEY)(s), (d), (h)) /*!< Change the value of a text in a table */
#define nhashrepl(n, d, h) hashrepl_generic((HASHKEY)(n), (d), (h)) /*!< Change the value of a number in a table */
#define hash_firstkey(h) (hash_firstkey_generic((h)).s) /*!< First key of a table */
#define hash_nextkey(h) (hash_nextkey_generic((h)).s) /*!< Next key of a table */
#define nhashresize(h, sz) hashresize((h), (sz)) /*!< Change the size of a table whose keys are numbers */

/**
 * @brief MUSH macros
 *
 */

#define OBLOCK_SIZE (dbref)((LBUF_SIZE - sizeof(OBLOCK *)) / sizeof(dbref)) /*!< How many objects a block of a list has */

/**
 * @brief Powers macros
 *
 */

#define s_Change_Quotas(c) s_Powers((c), Powers(c) | POW_CHG_QUOTAS) /*!< Give the power POW_CHG_QUOTAS */
#define s_Chown_Any(c) s_Powers((c), Powers(c) | POW_CHOWN_ANY) /*!< Give the power POW_CHOWN_ANY */
#define s_Announce(c) s_Powers((c), Powers(c) | POW_ANNOUNCE) /*!< Give the power POW_ANNOUNCE */
#define s_Can_Boot(c) s_Powers((c), Powers(c) | POW_BOOT) /*!< Give the power POW_BOOT */
#define s_Can_Halt(c) s_Powers((c), Powers(c) | POW_HALT) /*!< Give the power POW_HALT */
#define s_Control_All(c) s_Powers((c), Powers(c) | POW_CONTROL_ALL) /*!< Give the power POW_CONTROL_ALL */
#define s_Wizard_Who(c) s_Powers((c), Powers(c) | POW_WIZARD_WHO) /*!< Give the power POW_WIZARD_WHO */
#define s_See_All(c) s_Powers((c), Powers(c) | POW_EXAM_ALL) /*!< Give the power POW_EXAM_ALL */
#define s_Find_Unfindable(c) s_Powers((c), Powers(c) | POW_FIND_UNFIND) /*!< Give the power POW_FIND_UNFIND */
#define s_Free_Money(c) s_Powers((c), Powers(c) | POW_FREE_MONEY) /*!< Give the power POW_FREE_MONEY */
#define s_Free_Quota(c) s_Powers((c), Powers(c) | POW_FREE_QUOTA) /*!< Give the power POW_FREE_QUOTA */
#define s_Can_Hide(c) s_Powers((c), Powers(c) | POW_HIDE) /*!< Give the power POW_HIDE */
#define s_Can_Idle(c) s_Powers((c), Powers(c) | POW_IDLE) /*!< Give the power POW_IDLE */
#define s_Search(c) s_Powers((c), Powers(c) | POW_SEARCH) /*!< Give the power POW_SEARCH */
#define s_Long_Fingers(c) s_Powers((c), Powers(c) | POW_LONGFINGERS) /*!< Give the power POW_LONGFINGERS */
#define s_Prog(c) s_Powers((c), Powers(c) | POW_PROG) /*!< Give the power POW_PROG */
#define s_See_Queue(c) s_Powers((c), Powers(c) | POW_SEE_QUEUE) /*!< Give the power POW_SEE_QUEUE */
#define s_See_Hidden(c) s_Powers((c), Powers(c) | POW_SEE_HIDDEN) /*!< Give the power POW_SEE_HIDDEN */
#define s_Can_Watch(c) s_Powers((c), Powers(c) | POW_WATCH) /*!< Give the power POW_WATCH */
#define s_Can_Poll(c) s_Powers((c), Powers(c) | POW_POLL) /*!< Give the power POW_POLL */
#define s_No_Destroy(c) s_Powers((c), Powers(c) | POW_NO_DESTROY) /*!< Give the power POW_NO_DESTROY */
#define s_Guest(c) s_Powers((c), Powers(c) | POW_GUEST) /*!< Give the power POW_GUEST */
#define s_Set_Maint_Flags(c) s_Powers((c), Powers(c) | POW_SET_MFLAGS) /*!< Give the power POW_SET_MFLAGS */
#define s_Stat_Any(c) s_Powers((c), Powers(c) | POW_STAT_ANY) /*!< Give the power POW_STAT_ANY */
#define s_Steal(c) s_Powers((c), Powers(c) | POW_STEAL) /*!< Give the power POW_STEAL */
#define s_Tel_Anywhere(c) s_Powers((c), Powers(c) | POW_TEL_ANYWHR) /*!< Give the power POW_TEL_ANYWHR */
#define s_Tel_Anything(c) s_Powers((c), Powers(c) | POW_TEL_UNRST) /*!< Give the power POW_TEL_UNRST */
#define s_Unkillable(c) s_Powers((c), Powers(c) | POW_UNKILLABLE) /*!< Give the power POW_UNKILLABLE */
#define s_Builder(c) s_Powers2((c), Powers2(c) | POW_BUILDER) /*!< Give the power POW_BUILDER */

#define Can_Set_Quota(c) (((Powers(c) & POW_CHG_QUOTAS) != 0) || Wizard(c)) /*!< Has the power POW_CHG_QUOTAS, or is a wizard */
#define Chown_Any(c) (((Powers(c) & POW_CHOWN_ANY) != 0) || Wizard(c)) /*!< Has the power POW_CHOWN_ANY, or is a wizard */
#define Announce(c) (((Powers(c) & POW_ANNOUNCE) != 0) || Wizard(c)) /*!< Has the power POW_ANNOUNCE, or is a wizard */
#define Can_Boot(c) (((Powers(c) & POW_BOOT) != 0) || Wizard(c)) /*!< Has the power POW_BOOT, or is a wizard */
#define Can_Halt(c) (((Powers(c) & POW_HALT) != 0) || Wizard(c)) /*!< Has the power POW_HALT, or is a wizard */
#define Control_All(c) (((Powers(c) & POW_CONTROL_ALL) != 0) || Wizard(c)) /*!< Has the power POW_CONTROL_ALL, or is a wizard */
#define Wizard_Who(c) (((Powers(c) & POW_WIZARD_WHO) != 0) || WizRoy(c)) /*!< Has the power POW_WIZARD_WHO, or is a wizard or royalty */
#define See_All(c) (((Powers(c) & POW_EXAM_ALL) != 0) || WizRoy(c)) /*!< Has the power POW_EXAM_ALL, or is a wizard or royalty */
#define Find_Unfindable(c) ((Powers(c) & POW_FIND_UNFIND) != 0) /*!< Has the power POW_FIND_UNFIND */
#define Free_Money(c) (((Powers(c) & POW_FREE_MONEY) != 0) || Immortal(c)) /*!< Has the power POW_FREE_MONEY, or is immortal */
#define Free_Quota(c) (((Powers(c) & POW_FREE_QUOTA) != 0) || Wizard(c)) /*!< Has the power POW_FREE_QUOTA, or is a wizard */
#define Can_Hide(c) (((Powers(c) & POW_HIDE) != 0) || Wizard(c)) /*!< Has the power POW_HIDE, or is a wizard */
#define Can_Idle(c) (((Powers(c) & POW_IDLE) != 0) || Wizard(c)) /*!< Has the power POW_IDLE, or is a wizard */
#define Search(c) (((Powers(c) & POW_SEARCH) != 0) || WizRoy(c)) /*!< Has the power POW_SEARCH, or is a wizard or royalty */
#define Long_Fingers(c) (((Powers(c) & POW_LONGFINGERS) != 0) || Wizard(c)) /*!< Has the power POW_LONGFINGERS, or is a wizard */
#define See_Queue(c) (((Powers(c) & POW_SEE_QUEUE) != 0) || WizRoy(c)) /*!< Has the power POW_SEE_QUEUE, or is a wizard or royalty */
#define See_Hidden(c) (((Powers(c) & POW_SEE_HIDDEN) != 0) || WizRoy(c)) /*!< Has the power POW_SEE_HIDDEN, or is a wizard or royalty */
#define Can_Watch(c) (((Powers(c) & POW_WATCH) != 0) || Wizard(c)) /*!< Has the power POW_WATCH, or is a wizard */
#define Can_Poll(c) (((Powers(c) & POW_POLL) != 0) || Wizard(c)) /*!< Has the power POW_POLL, or is a wizard */
#define No_Destroy(c) (((Powers(c) & POW_NO_DESTROY) != 0) || Wizard(c)) /*!< Has the power POW_NO_DESTROY, or is a wizard */
#define Guest(c) ((Powers(c) & POW_GUEST) != 0) /*!< Has the power POW_GUEST */
#define Set_Maint_Flags(c) ((Powers(c) & POW_SET_MFLAGS) != 0) /*!< Has the power POW_SET_MFLAGS */
#define Stat_Any(c) ((Powers(c) & POW_STAT_ANY) != 0) /*!< Has the power POW_STAT_ANY */
#define Steal(c) (((Powers(c) & POW_STEAL) != 0) || Wizard(c)) /*!< Has the power POW_STEAL, or is a wizard */
#define Tel_Anywhere(c) (((Powers(c) & POW_TEL_ANYWHR) != 0) || Tel_Anything(c)) /*!< Has the power POW_TEL_ANYWHR, or the one of Tel_Anything() */
#define Tel_Anything(c) (((Powers(c) & POW_TEL_UNRST) != 0) || WizRoy(c)) /*!< Has the power POW_TEL_UNRST, or is a wizard or royalty */
#define Unkillable(c) (((Powers(c) & POW_UNKILLABLE) != 0) || Immortal(c)) /*!< Has the power POW_UNKILLABLE, or is immortal */
#define Prog(c) (((Powers(c) & POW_PROG) != 0) || Wizard(c)) /*!< Has the power POW_PROG, or is a wizard */
#define Sees_Hidden_Attrs(c) (((Powers(c) & POW_MDARK_ATTR) != 0) || WizRoy(c)) /*!< Has the power POW_MDARK_ATTR, or is a wizard or royalty */
#define Sets_Wiz_Attrs(c) (((Powers(c) & POW_WIZ_ATTR) != 0) || Wizard(c)) /*!< Has the power POW_WIZ_ATTR, or is a wizard */
#define Pass_Locks(c) ((Powers(c) & POW_PASS_LOCKS) != 0) /*!< Has the power POW_PASS_LOCKS */
#define Builder(c) (((Powers2(c) & POW_BUILDER) != 0) || WizRoy(c)) /*!< Has the power POW_BUILDER, or is a wizard or royalty */
#define LinkVariable(c) (((Powers2(c) & POW_LINKVAR) != 0) || Wizard(c)) /*!< Has the power POW_LINKVAR, or is a wizard */
#define LinkToAny(c) (((Powers2(c) & POW_LINKTOANY) != 0) || Wizard(c)) /*!< Has the power POW_LINKTOANY, or is a wizard */
#define LinkAnyHome(c) (((Powers2(c) & POW_LINKHOME) != 0) || Wizard(c)) /*!< Has the power POW_LINKHOME, or is a wizard */
#define Open_Anywhere(c) ((Powers2(c) & POW_OPENANYLOC) != 0) /*!< Has the power POW_OPENANYLOC */
#define Can_Cloak(c) ((Powers2(c) & POW_CLOAK) != 0) /*!< Has the power POW_CLOAK */
#define Can_Use_Module(c) can_use_sql(c) /*!< Can use the functions and commands of SQL */

/** Do the locks of presence let this message go from `p` to `t`? */
#define OK_To_Send(p, t) (!herekey || ((!Unreal(p) || ((key & MSG_SPEECH) && Check_Heard((t), (p))) || ((key & MSG_MOVE) && Check_Noticed((t), (p))) || ((key & MSG_PRESENCE) && Check_Known((t), (p)))) && (!Unreal(t) || ((key & MSG_SPEECH) && Check_Hears((p), (t))) || ((key & MSG_MOVE) && Check_Notices((p), (t))) || ((key & MSG_PRESENCE) && Check_Knows((p), (t))))))

/**
 * @brief Cron macros
 *
 */
#define MINUTE_COUNT (LAST_MINUTE - FIRST_MINUTE + 1)
#define HOUR_COUNT (LAST_HOUR - FIRST_HOUR + 1) /*!< How many hours */
#define DOM_COUNT (LAST_DOM - FIRST_DOM + 1) /*!< How many days of the month */
#define MONTH_COUNT (LAST_MONTH - FIRST_MONTH + 1) /*!< How many months */
#define DOW_COUNT (LAST_DOW - FIRST_DOW + 1) /*!< How many days of the week, with Sunday twice */

/**
 * @brief The functions of a module that the server can call
 *
 * A module starts with MODULE_FUNCTIONS(<name>): the compiler then checks those that it has. See docs/Code/MODULES.md
 */
#define MODULE_FUNCTIONS(name)                                                                                              \
	void mod_##name##_init(void);                                                                                           \
	void mod_##name##_make_minimal(void);                                                                                   \
	void mod_##name##_cleanup_startup(void);                                                                                \
	void mod_##name##_do_second(void);                                                                                      \
	void mod_##name##_shutdown(void);                                                                                       \
	void mod_##name##_create_obj(dbref player, dbref obj);                                                                  \
	void mod_##name##_destroy_obj(dbref player, dbref obj);                                                                 \
	void mod_##name##_create_player(dbref creator, dbref player, int isrobot, int isguest);                                 \
	void mod_##name##_destroy_player(dbref player, dbref victim);                                                           \
	void mod_##name##_announce_connect(dbref player, const char *reason, int num);                                          \
	void mod_##name##_announce_disconnect(dbref player, const char *reason, int num);                                       \
	void mod_##name##_examine(dbref player, dbref cause, dbref thing, int control, int key);                                \
	int mod_##name##_process_command(dbref player, dbref cause, int interactive, char *command, char *args[], int nargs);   \
	int mod_##name##_process_no_match(dbref player, dbref cause, int interactive, char *eval_cmd, char *raw_cmd, char *args[], int nargs); \
	int mod_##name##_did_it(dbref player, dbref thing, dbref master, int what, const char *def, int owhat, const char *odef, int awhat, int ctrl_flags, char *args[], int nargs, int msg_key); \
	void mod_##name##_load_database(FILE *f);                                                                               \
	void mod_##name##_dump_database(FILE *f);                                                                               \
	char *mod_##name##_backup(const char *directory, bool *failed);                                                         \
	void mod_##name##_db_read(void);                                                                                        \
	void mod_##name##_db_write(void);                                                                                       \
	void mod_##name##_db_grow(int newsize, int newtop);                                                                     \
	void mod_##name##_db_write_flatfile(FILE *f);                                                                           \
	void mod_##name##_cache_put_notify(UDB_DATA key, unsigned int type);                                                    \
	void mod_##name##_cache_del_notify(UDB_DATA key, unsigned int type)

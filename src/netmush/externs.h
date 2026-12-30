/**
 * @file externs.h
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Shared extern declarations and globals used across the game engine
 * @ingroup headers
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#pragma once

extern OBJ *db;          /*!< struct database */
extern NAME *names;      /*!< Name buffer */
extern NAME *purenames;  /*!< Pure Name Buffer */
extern int anum_alc_top; /*!< Top of attr num lookup table */

extern OBJENT object_types[8]; /*!< Object types flags */

extern const Delim SPACE_DELIM;
extern OBJXFUNCS xfunctions;
extern FUN flist[];

extern DESC *descriptor_list;
extern int sock;
extern int maxd;
extern int ndescriptors;

extern CONFDATA mushconf; /*!< Configuration of the game */
extern STATEDATA mushstate; /*!< State of the server */

/**
 * @brief Name Tables
 *
 */
extern NAMETAB lock_sw[];
extern NAMETAB access_nametab[];
extern NAMETAB attraccess_nametab[];
extern NAMETAB indiv_attraccess_nametab[];
extern NAMETAB list_names[];
extern NAMETAB bool_names[];
extern NAMETAB list_files[];
extern NAMETAB logdata_nametab[];
extern NAMETAB logoptions_nametab[];
extern NAMETAB enable_names[];
extern NAMETAB logout_cmdtable[];

extern CMDENT command_table[];    /*!< Command Tables */
extern CONF conftable[];          /*!< Config Tables */
extern LOGFILETAB logfds_table[]; /*!< Logfile Tables */
extern ATTR attr[];               /*!< List of built-in attributes*/

/* Command subsystem global variables */
extern CMDENT *prefix_cmds[256];
extern CMDENT *goto_cmdp, *enter_cmdp, *leave_cmdp, *internalgoto_cmdp;


/**
 */


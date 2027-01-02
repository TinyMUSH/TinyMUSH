/**
 * @file object_fields.h
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Write in the fields of an object
 * @ingroup headers
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 * The next save only writes the objects that are DIRTY: change a field with these functions, not in `db[]`.
 * The macros that read the fields, such as Location(), are in macros.h.
 */

#pragma once

#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"

/** @brief Set the place of an object, the destination of an exit, or the dropto of a room */
static inline void s_Location(dbref thing, dbref value)
{
	db[thing].location = value;
	db[thing].flags3 |= DIRTY;
}

/** @brief Set the zone */
static inline void s_Zone(dbref thing, dbref value)
{
	db[thing].zone = value;
	db[thing].flags3 |= DIRTY;
}

/** @brief Set the first object that it contains */
static inline void s_Contents(dbref thing, dbref value)
{
	db[thing].contents = value;
	db[thing].flags3 |= DIRTY;
}

/** @brief Set the first exit, or the place of an exit */
static inline void s_Exits(dbref thing, dbref value)
{
	db[thing].exits = value;
	db[thing].flags3 |= DIRTY;
}

/** @brief Set the next object in the same list */
static inline void s_Next(dbref thing, dbref value)
{
	db[thing].next = value;
	db[thing].flags3 |= DIRTY;
}

/** @brief Set the home */
static inline void s_Link(dbref thing, dbref value)
{
	db[thing].link = value;
	db[thing].flags3 |= DIRTY;
}

/** @brief Set the owner */
static inline void s_Owner(dbref thing, dbref value)
{
	db[thing].owner = value;
	db[thing].flags3 |= DIRTY;
}

/** @brief Set the parent */
static inline void s_Parent(dbref thing, dbref value)
{
	db[thing].parent = value;
	db[thing].flags3 |= DIRTY;
}

/** @brief Set the first word of flags */
static inline void s_Flags(dbref thing, FLAG value)
{
	db[thing].flags = value;
	db[thing].flags3 |= DIRTY;
}

/** @brief Set the second word of flags */
static inline void s_Flags2(dbref thing, FLAG value)
{
	db[thing].flags2 = value;
	db[thing].flags3 |= DIRTY;
}

/** @brief Set the third word of flags */
static inline void s_Flags3(dbref thing, FLAG value)
{
	db[thing].flags3 = value;
	db[thing].flags3 |= DIRTY;
}

/** @brief Set the first word of powers */
static inline void s_Powers(dbref thing, POWER value)
{
	db[thing].powers = value;
	db[thing].flags3 |= DIRTY;
}

/** @brief Set the second word of powers */
static inline void s_Powers2(dbref thing, POWER value)
{
	db[thing].powers2 = value;
	db[thing].flags3 |= DIRTY;
}

/** @brief Set the home. The same field as s_Link() */
static inline void s_Home(dbref thing, dbref value)
{
	s_Link(thing, value);
}

/** @brief Set the dropto. The same field as s_Location() */
static inline void s_Dropto(dbref thing, dbref value)
{
	s_Location(thing, value);
}

/* Times */

/** @brief Set when it was last used */
static inline void s_AccessTime(dbref thing, time_t value)
{
	db[thing].last_access = value;
	db[thing].flags3 |= DIRTY;
}

/** @brief Set when it was last changed */
static inline void s_ModTime(dbref thing, time_t value)
{
	db[thing].last_mod = value;
	db[thing].flags3 |= DIRTY;
}

/** @brief Set when it was created */
static inline void s_CreateTime(dbref thing, time_t value)
{
	db[thing].create_time = value;
	db[thing].flags3 |= DIRTY;
}

/** @brief It is used now */
static inline void s_Accessed(dbref thing)
{
	db[thing].last_access = mushstate.now;
	db[thing].flags3 |= DIRTY;
}

/** @brief It is changed now */
static inline void s_Modified(dbref thing)
{
	db[thing].last_mod = mushstate.now;
	db[thing].flags3 |= DIRTY;
}

/** @brief It is created now */
static inline void s_Created(dbref thing)
{
	db[thing].create_time = mushstate.now;
	db[thing].flags3 |= DIRTY;
}

/* Flags and powers */

/** @brief Set the flag HALT */
static inline void s_Halted(dbref thing)
{
	s_Flags(thing, Flags(thing) | HALT);
}

/** @brief Set the flag GOING */
static inline void s_Going(dbref thing)
{
	s_Flags(thing, Flags(thing) | GOING);
}

/** @brief A player connects */
static inline void s_Connected(dbref thing)
{
	s_Flags2(thing, Flags2(thing) | CONNECTED);
}

/** @brief A player disconnects */
static inline void c_Connected(dbref thing)
{
	s_Flags2(thing, Flags2(thing) & ~CONNECTED);
}

/** @brief Set the flag HAS_DARKLOCK */
static inline void s_Has_Darklock(dbref thing)
{
	s_Flags3(thing, Flags3(thing) | HAS_DARKLOCK);
}

/** @brief Clear the flag HAS_DARKLOCK */
static inline void c_Has_Darklock(dbref thing)
{
	s_Flags3(thing, Flags3(thing) & ~HAS_DARKLOCK);
}

/** @brief Set the flag TRACE */
static inline void s_Trace(dbref thing)
{
	s_Flags(thing, Flags(thing) | TRACE);
}

/** @brief Clear the flag TRACE */
static inline void c_Trace(dbref thing)
{
	s_Flags(thing, Flags(thing) & ~TRACE);
}

/** @brief Set the flag HTML */
static inline void s_Html(dbref thing)
{
	s_Flags2(thing, Flags2(thing) | HTML);
}

/** @brief Clear the flag HTML */
static inline void c_Html(dbref thing)
{
	s_Flags2(thing, Flags2(thing) & ~HTML);
}

/** @brief Give the power POW_GUEST */
static inline void s_Guest(dbref thing)
{
	s_Powers(thing, Powers(thing) | POW_GUEST);
}

/* What is not saved with the object */

/** @brief It does not have to be written to the database */
static inline void s_Clean(dbref thing)
{
	db[thing].flags3 &= ~DIRTY;
}

/** @brief Set the length of the name */
static inline void s_NameLen(dbref thing, int value)
{
	db[thing].name_length = value;
}

/** @brief Set the number of variables */
static inline void s_VarsCount(dbref thing, int value)
{
	db[thing].vars_count = value;
}

/** @brief Set the number of items in its stack */
static inline void s_StackCount(dbref thing, int value)
{
	db[thing].stack_count = value;
}

/** @brief Set the number of structures */
static inline void s_StructCount(dbref thing, int value)
{
	db[thing].struct_count = value;
}

/** @brief Set the number of instances */
static inline void s_InstanceCount(dbref thing, int value)
{
	db[thing].instance_count = value;
}

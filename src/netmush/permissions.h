/**
 * @file permissions.h
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief What an object can do to another one: control, see, link, and read or change its attributes
 * @ingroup headers
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 * In all these functions, `p` is the object that wants to do something, and `x` the other one. `p` must exist.
 * A lock can run softcode. The order of the tests is a part of the rules: the locks come last.
 */

#pragma once

#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"

/* Roles */

/** @brief Is it \#1, God? */
static inline bool God(dbref x)
{
	return x == GOD;
}

/** @brief Does it have the privileges of its owner? It does if it or its owner has the flag INHERIT, and a player always does */
static inline bool Inherits(dbref x)
{
	return (Flags(x) & INHERIT) || (Flags(Owner(x)) & INHERIT) || x == Owner(x);
}

/** @brief Is it a wizard: itself, or its owner if it inherits? */
static inline bool Wizard(dbref x)
{
	return (Flags(x) & WIZARD) || ((Flags(Owner(x)) & WIZARD) && Inherits(x));
}

/** @brief Is it immortal: itself, or its owner if it inherits? */
static inline bool Immortal(dbref x)
{
	return (Flags(x) & IMMORTAL) || ((Flags(Owner(x)) & IMMORTAL) && Inherits(x));
}

/** @brief Does it have the flag ROYALTY? */
static inline bool Royalty(dbref x)
{
	return (Flags(x) & ROYALTY) != 0;
}

/** @brief Is it a wizard or royalty? */
static inline bool WizRoy(dbref x)
{
	return Royalty(x) || Wizard(x);
}

/** @brief Does it have the flag STAFF? */
static inline bool Staff(dbref x)
{
	return (Flags2(x) & STAFF) != 0;
}

/** @brief Does it have the flag HEAD? */
static inline bool Head(dbref x)
{
	return (Flags2(x) & HEAD_FLAG) != 0;
}

/* Powers. Most of them also come with a role. Those of the modules are in object_module_flags.c */

/** @brief Does it have the power POW_CHG_QUOTAS, or is it a wizard? */
static inline bool Can_Set_Quota(dbref x)
{
	return (Powers(x) & POW_CHG_QUOTAS) || Wizard(x);
}

/** @brief Does it have the power POW_CHOWN_ANY, or is it a wizard? */
static inline bool Chown_Any(dbref x)
{
	return (Powers(x) & POW_CHOWN_ANY) || Wizard(x);
}

/** @brief Does it have the power POW_ANNOUNCE, or is it a wizard? */
static inline bool Announce(dbref x)
{
	return (Powers(x) & POW_ANNOUNCE) || Wizard(x);
}

/** @brief Does it have the power POW_BOOT, or is it a wizard? */
static inline bool Can_Boot(dbref x)
{
	return (Powers(x) & POW_BOOT) || Wizard(x);
}

/** @brief Does it have the power POW_HALT, or is it a wizard? */
static inline bool Can_Halt(dbref x)
{
	return (Powers(x) & POW_HALT) || Wizard(x);
}

/** @brief Does it have the power POW_CONTROL_ALL, or is it a wizard? */
static inline bool Control_All(dbref x)
{
	return (Powers(x) & POW_CONTROL_ALL) || Wizard(x);
}

/** @brief Does it have the power POW_WIZARD_WHO, or is it a wizard or royalty? */
static inline bool Wizard_Who(dbref x)
{
	return (Powers(x) & POW_WIZARD_WHO) || WizRoy(x);
}

/** @brief Does it have the power POW_EXAM_ALL, or is it a wizard or royalty? */
static inline bool See_All(dbref x)
{
	return (Powers(x) & POW_EXAM_ALL) || WizRoy(x);
}

/** @brief Does it have the power POW_FIND_UNFIND? */
static inline bool Find_Unfindable(dbref x)
{
	return (Powers(x) & POW_FIND_UNFIND) != 0;
}

/** @brief Does it have the power POW_FREE_MONEY, or is it immortal? */
static inline bool Free_Money(dbref x)
{
	return (Powers(x) & POW_FREE_MONEY) || Immortal(x);
}

/** @brief Does it have the power POW_FREE_QUOTA, or is it a wizard? */
static inline bool Free_Quota(dbref x)
{
	return (Powers(x) & POW_FREE_QUOTA) || Wizard(x);
}

/** @brief Does it have the power POW_HIDE, or is it a wizard? */
static inline bool Can_Hide(dbref x)
{
	return (Powers(x) & POW_HIDE) || Wizard(x);
}

/** @brief Does it have the power POW_IDLE, or is it a wizard? */
static inline bool Can_Idle(dbref x)
{
	return (Powers(x) & POW_IDLE) || Wizard(x);
}

/** @brief Does it have the power POW_SEARCH, or is it a wizard or royalty? */
static inline bool Search(dbref x)
{
	return (Powers(x) & POW_SEARCH) || WizRoy(x);
}

/** @brief Does it have the power POW_LONGFINGERS, or is it a wizard? */
static inline bool Long_Fingers(dbref x)
{
	return (Powers(x) & POW_LONGFINGERS) || Wizard(x);
}

/** @brief Does it have the power POW_SEE_QUEUE, or is it a wizard or royalty? */
static inline bool See_Queue(dbref x)
{
	return (Powers(x) & POW_SEE_QUEUE) || WizRoy(x);
}

/** @brief Does it have the power POW_SEE_HIDDEN, or is it a wizard or royalty? */
static inline bool See_Hidden(dbref x)
{
	return (Powers(x) & POW_SEE_HIDDEN) || WizRoy(x);
}

/** @brief Does it have the power POW_WATCH, or is it a wizard? */
static inline bool Can_Watch(dbref x)
{
	return (Powers(x) & POW_WATCH) || Wizard(x);
}

/** @brief Does it have the power POW_POLL, or is it a wizard? */
static inline bool Can_Poll(dbref x)
{
	return (Powers(x) & POW_POLL) || Wizard(x);
}

/** @brief Does it have the power POW_NO_DESTROY, or is it a wizard? */
static inline bool No_Destroy(dbref x)
{
	return (Powers(x) & POW_NO_DESTROY) || Wizard(x);
}

/** @brief Does it have the power POW_GUEST? */
static inline bool Guest(dbref x)
{
	return (Powers(x) & POW_GUEST) != 0;
}

/** @brief Does it have the power POW_STAT_ANY? */
static inline bool Stat_Any(dbref x)
{
	return (Powers(x) & POW_STAT_ANY) != 0;
}

/** @brief Does it have the power POW_STEAL, or is it a wizard? */
static inline bool Steal(dbref x)
{
	return (Powers(x) & POW_STEAL) || Wizard(x);
}

/** @brief Does it have the power POW_TEL_UNRST, or is it a wizard or royalty? */
static inline bool Tel_Anything(dbref x)
{
	return (Powers(x) & POW_TEL_UNRST) || WizRoy(x);
}

/** @brief Does it have the power POW_TEL_ANYWHR, or the one of Tel_Anything()? */
static inline bool Tel_Anywhere(dbref x)
{
	return (Powers(x) & POW_TEL_ANYWHR) || Tel_Anything(x);
}

/** @brief Does it have the power POW_UNKILLABLE, or is it immortal? */
static inline bool Unkillable(dbref x)
{
	return (Powers(x) & POW_UNKILLABLE) || Immortal(x);
}

/** @brief Does it have the power POW_PROG, or is it a wizard? */
static inline bool Prog(dbref x)
{
	return (Powers(x) & POW_PROG) || Wizard(x);
}

/** @brief Does it have the power POW_MDARK_ATTR, or is it a wizard or royalty? */
static inline bool Sees_Hidden_Attrs(dbref x)
{
	return (Powers(x) & POW_MDARK_ATTR) || WizRoy(x);
}

/** @brief Does it have the power POW_WIZ_ATTR, or is it a wizard? */
static inline bool Sets_Wiz_Attrs(dbref x)
{
	return (Powers(x) & POW_WIZ_ATTR) || Wizard(x);
}

/** @brief Does it have the power POW_PASS_LOCKS? */
static inline bool Pass_Locks(dbref x)
{
	return (Powers(x) & POW_PASS_LOCKS) != 0;
}

/** @brief Does it have the power POW_BUILDER, or is it a wizard or royalty? */
static inline bool Builder(dbref x)
{
	return (Powers2(x) & POW_BUILDER) || WizRoy(x);
}

/** @brief Does it have the power POW_LINKVAR, or is it a wizard? */
static inline bool LinkVariable(dbref x)
{
	return (Powers2(x) & POW_LINKVAR) || Wizard(x);
}

/** @brief Does it have the power POW_LINKTOANY, or is it a wizard? */
static inline bool LinkToAny(dbref x)
{
	return (Powers2(x) & POW_LINKTOANY) || Wizard(x);
}

/** @brief Does it have the power POW_LINKHOME, or is it a wizard? */
static inline bool LinkAnyHome(dbref x)
{
	return (Powers2(x) & POW_LINKHOME) || Wizard(x);
}

/** @brief Does it have the power POW_OPENANYLOC? */
static inline bool Open_Anywhere(dbref x)
{
	return (Powers2(x) & POW_OPENANYLOC) != 0;
}

/** @brief Does it have the power POW_CLOAK? */
static inline bool Can_Cloak(dbref x)
{
	return (Powers2(x) & POW_CLOAK) != 0;
}

/** @brief Can it use the functions and commands of SQL? */
static inline bool Can_Use_Module(dbref x)
{
	return can_use_sql(x);
}

/* Flags, powers and commands */

/** @brief Does `p` see this flag, this power or this type, when its entry in the table has these permissions? */
static inline bool Sees_Listed(dbref p, int permissions)
{
	return (!(permissions & CA_WIZARD) || Wizard(p)) && (!(permissions & CA_GOD) || God(p));
}

/** @brief Does the flag FIXED keep `p` where it is? That of its owner also does */
static inline bool Is_Fixed(dbref p)
{
	return Fixed(p) || Fixed(Owner(p));
}

/** @brief Is this command for an object of the type of `p`? */
static inline bool Command_For_Type(dbref p, const CMDENT *command)
{
	if (((command->perms & CA_LOCATION) && !Has_location(p)) || ((command->perms & CA_CONTENTS) && !Has_contents(p)))
	{
		return false;
	}

	return !(command->perms & CA_PLAYER) || isPlayer(p);
}

/** @brief Can `p` use this command now, if it builds something? Only the builders can when the game forbids it */
static inline bool Can_Build_Now(dbref p, const CMDENT *command)
{
	return !(command->perms & CA_GBL_BUILD) || (mushconf.control_flags & CF_BUILD) || Builder(p);
}

/* What an object can do to another one */

/** @brief Does `p` control `x`? False if `x` does not exist */
static inline bool Controls(dbref p, dbref x)
{
	if (!Good_obj(x) || (God(x) && !God(p)))
	{
		return false;
	}

	if (Control_All(p))
	{
		return true;
	}

	/* The same owner. What does not inherit cannot control what does */
	if (Owner(p) == Owner(x) && (Inherits(p) || !Inherits(x)))
	{
		return true;
	}

	return check_zone(p, x);
}

/** @brief Can `p` use `x` as a parent? */
static inline bool Parentable(dbref p, dbref x)
{
	return Controls(p, x) || (Parent_ok(x) && could_doit(p, x, A_LPARENT));
}

/** @brief objeval() of `p` cannot use the rights of `x` */
static inline bool Cannot_Objeval(dbref p, dbref x)
{
	if (x == NOTHING || God(x))
	{
		return true;
	}

	if (mushconf.fascist_objeval)
	{
		return !Controls(p, x);
	}

	return Owner(x) != Owner(p) && !Wizard(p);
}

/** @brief Do both exist, and does `p` control `x` or is it near? */
static inline bool nearby_or_control(dbref p, dbref x)
{
	return Good_obj(p) && Good_obj(x) && (Controls(p, x) || nearby(p, x));
}

/** @brief Can `p` link the exit `x` to something else? */
static inline bool Link_exit(dbref p, dbref x)
{
	return isExit(x) && (Location(x) == NOTHING || Controls(p, x));
}

/** @brief Can `p` examine `x`? */
static inline bool Examinable(dbref p, dbref x)
{
	return (Flags(x) & VISUAL) != 0 || See_All(p) || Owner(p) == Owner(x) || check_zone(p, x);
}

/** @brief As Examinable(), but the flag MYOPIC of `p` takes its rights away */
static inline bool MyopicExam(dbref p, dbref x)
{
	if ((Flags(x) & VISUAL) != 0)
	{
		return true;
	}

	return !Myopic(p) && (See_All(p) || Owner(p) == Owner(x) || check_zone(p, x));
}

/**
 * @brief Is `x` dark for `p`?
 *
 * It is DARK, and it has no DarkLock or `p` passes it. Only the commands that show a place, such as look, use the
 * DarkLock: not those that look for a name, lexits(), \@sweep, or the messages of a move.
 */
static inline bool Darkened(dbref p, dbref x)
{
	return Dark(x) && (!H_Darklock(x) || could_doit(p, x, A_LDARK));
}

/** @brief Does `p` see `x` in a place with light? Its own dark objects too, if the game wants it */
static inline bool Sees(dbref p, dbref x)
{
	return !Darkened(p, x) || (mushconf.see_own_dark && MyopicExam(p, x));
}

/** @brief As Sees(), without the flag MYOPIC of `p` */
static inline bool Sees_Always(dbref p, dbref x)
{
	return !Darkened(p, x) || (mushconf.see_own_dark && Examinable(p, x));
}

/** @brief Does `p` see `x` in a dark place? */
static inline bool Sees_In_Dark(dbref p, dbref x)
{
	return (Light(x) && !Darkened(p, x)) || (mushconf.see_own_dark && MyopicExam(p, x));
}

/** @brief Do the locks of presence let `p` know that `x` is there? */
static inline bool Knows_Presence(dbref p, dbref x)
{
	return (!Unreal(x) || Check_Known(p, x)) && (!Unreal(p) || Check_Knows(x, p));
}

/**
 * @brief Can `x` be in the contents that `p` sees, if nothing hides it?
 *
 * Not itself, nor an exit, nor a player who sleeps if the game hides them.
 */
static inline bool Listed_In_Contents(dbref p, dbref x)
{
	if (p == x || isExit(x))
	{
		return false;
	}

	return !mushconf.dark_sleepers || !isPlayer(x) || Connected(x) || Puppet(x);
}

/** @brief Is `x` in the contents that `p` sees? `light`: `p` sees the place */
static inline bool Can_See(dbref p, dbref x, bool light)
{
	return Listed_In_Contents(p, x) && (light ? Sees(p, x) : Sees_In_Dark(p, x)) && Knows_Presence(p, x);
}

/** @brief As Can_See(), when nobody looked yet if `p` sees the place. Its lock is only tried if it matters */
static inline bool Can_See_In(dbref p, dbref x, dbref place)
{
	return Listed_In_Contents(p, x) && (Sees_Always(p, place) ? Sees(p, x) : Sees_In_Dark(p, x)) && Knows_Presence(p, x);
}

/** @brief Is `x` in the exits that `p` sees? `dark`: the place is dark */
static inline bool Can_See_Exit(dbref p, dbref x, bool dark)
{
	return !Darkened(p, x) && (!dark || Light(x)) && Knows_Presence(p, x);
}

/** @brief As Can_See_Exit(), when nobody looked yet if the place is dark. Its lock is only tried if it matters */
static inline bool Can_See_Exit_In(dbref p, dbref x, dbref place)
{
	return !Darkened(p, x) && (!Darkened(p, place) || Light(x)) && Knows_Presence(p, x);
}

/**
 * @brief Is the exit `x` in lexits() and the functions like it?
 *
 * `k` tells about the place: VE_LOC_XAM, `p` can examine it. VE_LOC_DARK and VE_BASE_DARK, it is dark, or the object
 * where the search started.
 */
static inline bool Exit_Visible(dbref x, dbref p, int k)
{
	if ((k & VE_LOC_XAM) || Examinable(p, x) || Light(x))
	{
		return true;
	}

	return !(k & (VE_LOC_DARK | VE_BASE_DARK)) && !Dark(x);
}

/**
 * @brief Can `p` link something to `x`?
 *
 * It must be able to have contents. `p` controls it, or it is LINK_OK, or `p` has the power to link anywhere, except to God.
 */
static inline bool Linkable(dbref p, dbref x)
{
	if (!Good_obj(x) || !Has_contents(x))
	{
		return false;
	}

	return Controls(p, x) || Link_ok(x) || (LinkToAny(p) && !God(x));
}

/** @brief Does `p` pass the LinkLock of `x`, or not need it? */
static inline bool Passes_Linklock(dbref p, dbref x)
{
	return (LinkToAny(p) && !mushconf.wiz_obey_linklock) || could_doit(p, x, A_LLINK);
}

/**
 * @brief Can `p` open exits from `x`?
 *
 * It must be able to have contents. `p` controls it, or it is OPEN_OK, or `p` has the power to open anywhere, except in God.
 */
static inline bool Openable(dbref p, dbref x)
{
	if (!Good_obj(x) || !Has_contents(x))
	{
		return false;
	}

	return Controls(p, x) || Open_ok(x) || (Open_Anywhere(p) && !God(x));
}

/** @brief Does `p` pass the OpenLock of `x`, or not need it? */
static inline bool Passes_Openlock(dbref p, dbref x)
{
	return (Open_Anywhere(p) && !mushconf.wiz_obey_openlock) || could_doit(p, x, A_LOPEN);
}

/*
 * Attributes. `a` is the entry of the attribute in the table: its flags are for all the objects. On `x`, the attribute
 * has the owner `o` and the flags `f`.
 */

/** @brief Is `p` near enough to read this attribute, if it is the description? */
static inline bool Visible_desc(dbref p, dbref x, const ATTR *a)
{
	return a->number != A_DESC || mushconf.read_rem_desc || nearby(p, x);
}

/** @brief `p` cannot read this attribute because of its flags or of its object */
static inline bool Invisible_attr(dbref p, dbref x, const ATTR *a, dbref o, int f)
{
	const int flags = f | a->flags;

	if (!Examinable(p, x) && Owner(p) != o)
	{
		return true;
	}

	return ((flags & AF_MDARK) && !Sees_Hidden_Attrs(p)) || ((flags & AF_DARK) && !God(p));
}

/** @brief Can `p` read this attribute, from its flags and its object? */
static inline bool Visible_attr(dbref p, dbref x, const ATTR *a, dbref o, int f)
{
	if (((f | a->flags) & AF_VISUAL) && Visible_desc(p, x, a))
	{
		return true;
	}

	return !Invisible_attr(p, x, a, o, f);
}

/** @brief As See_attr(). `structures`: also for the structures */
static inline bool See_attr_all(dbref p, dbref x, const ATTR *a, dbref o, int f, bool structures)
{
	if ((a->flags & (AF_INTERNAL | AF_IS_LOCK)) || (!structures && (f & AF_STRUCTURE)))
	{
		return false;
	}

	return Visible_attr(p, x, a, o, f);
}

/** @brief Can `p` see this attribute in a list? Not a lock, nor one that the server hides */
static inline bool See_attr(dbref p, dbref x, const ATTR *a, dbref o, int f)
{
	return See_attr_all(p, x, a, o, f, false);
}

/** @brief As Read_attr(). `structures`: also for the structures */
static inline bool Read_attr_all(dbref p, dbref x, const ATTR *a, dbref o, int f, bool structures)
{
	if ((a->flags & AF_INTERNAL) || (!structures && (f & AF_STRUCTURE)))
	{
		return false;
	}

	return Visible_attr(p, x, a, o, f);
}

/** @brief Can `p` read this attribute, which can be a lock? */
static inline bool Read_attr(dbref p, dbref x, const ATTR *a, dbref o, int f)
{
	return Read_attr_all(p, x, a, o, f, false);
}

/**
 * @brief Can `p` set this attribute?
 *
 * - Nobody sets an internal attribute, a lock or a constant one this way.
 * - God sets all the others.
 * - Nobody else sets those of God, those that are locked, nor those of an object that is CONSTANT.
 * - Who controls the object sets those that are not for wizards or God.
 * - Who has the right to set the attributes of wizards sets all but those of God.
 */
static inline bool Set_attr(dbref p, dbref x, const ATTR *a, int f)
{
	if (a->flags & (AF_INTERNAL | AF_IS_LOCK | AF_CONST))
	{
		return false;
	}

	if (God(p))
	{
		return true;
	}

	if (God(x) || (f & AF_LOCK) || Constant_Attrs(x))
	{
		return false;
	}

	if (Controls(p, x) && !((a->flags | f) & (AF_WIZARD | AF_GOD)))
	{
		return true;
	}

	return Sets_Wiz_Attrs(p) && !((a->flags | f) & AF_GOD);
}

/**
 * @brief Can `p` copy this attribute to `x`?
 *
 * As Set_attr(), with these differences: the flag CONSTANT of the object does not matter, a lock can be copied, an
 * attribute that is never cloned cannot.
 */
static inline bool Write_attr(dbref p, dbref x, const ATTR *a, int f)
{
	if (a->flags & (AF_INTERNAL | AF_NOCLONE))
	{
		return false;
	}

	if (God(p))
	{
		return true;
	}

	if (God(x) || (f & AF_LOCK))
	{
		return false;
	}

	if (Controls(p, x) && !((a->flags | f) & (AF_WIZARD | AF_GOD)))
	{
		return true;
	}

	return Sets_Wiz_Attrs(p) && !(a->flags & AF_GOD);
}

/**
 * @brief Can `p` lock or unlock this attribute, so that its value does not change?
 *
 * - God can always do it.
 * - Nobody else, on God, on an object that is CONSTANT, or for an internal attribute, a lock or a constant one.
 * - Those of wizards need the right to set them, and those of God are only for God.
 * - `p` is a wizard, or owns the attribute.
 */
static inline bool Lock_attr(dbref p, dbref x, const ATTR *a, dbref o)
{
	if (God(p))
	{
		return true;
	}

	if (God(x) || (a->flags & (AF_INTERNAL | AF_IS_LOCK | AF_CONST)) || Constant_Attrs(x))
	{
		return false;
	}

	if ((a->flags & (AF_WIZARD | AF_GOD)) && (!Sets_Wiz_Attrs(p) || (a->flags & AF_GOD)))
	{
		return false;
	}

	return Wizard(p) || o == Owner(p);
}

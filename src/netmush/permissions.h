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

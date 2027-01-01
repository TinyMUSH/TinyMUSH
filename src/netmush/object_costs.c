/**
 * @file object_costs.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief What objects cost: money and quota
 * @ingroup object
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#include "config.h"

#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"

#include <limits.h>

static void add_quota(dbref who, int payment, int type);
static int type_quota(int objtype);

/**
 * @brief Does a player have enough quota?
 *
 * @param player  Who creates the object
 * @param who     Who pays
 * @param cost    Quota needed
 * @param objtype TYPE_* of the object
 * @return 1 or 0
 */
static int canpayquota(dbref player, dbref who, int cost, int objtype)
{
	register int quota;
	int q_list[5];

	/*
	 * If no cost, succeed
	 */

	if (cost <= 0)
	{
		return 1;
	}

	/*
	 * determine basic quota
	 */
	load_quota(q_list, Owner(who), A_RQUOTA);
	quota = q_list[QTYPE_ALL];
	/*
	 * enough to build?  Wizards always have enough.
	 */
	quota -= cost;

	if ((quota < 0) && !Free_Quota(who) && !Free_Quota(Owner(who)))
	{
		return 0;
	}

	if (mushconf.typed_quotas)
	{
		quota = q_list[type_quota(objtype)];

		if ((quota <= 0) && !Free_Quota(who) && !Free_Quota(Owner(who)))
		{
			return 0;
		}
	}

	return 1;
}

/**
 * @brief Remove some quota from a player
 *
 * @param who     Who pays
 * @param cost    Quota. A negative number gives some back
 * @param objtype TYPE_* of the object
 * @return Always 1
 */
static int pay_quota(dbref who, int cost, int objtype)
{
	/*
	 * If no cost, succeed.  Negative costs /must/ be managed, however
	 */
	if (cost == 0)
	{
		return 1;
	}

	add_quota(who, -cost, type_quota(objtype));
	return 1;
}

/**
 * @brief Can a player pay for an object, in money and in quota? If not, tell why
 *
 * @param player  Who gets the message
 * @param who     Who pays
 * @param pennies Money
 * @param quota   Quota
 * @param objtype TYPE_* of the object
 * @return 1 or 0
 */
int canpayfees(dbref player, dbref who, int pennies, int quota, int objtype)
{
	if (!Wizard(who) && !Wizard(Owner(who)) && !Free_Money(who) && !Free_Money(Owner(who)) && (Pennies(Owner(who)) < pennies))
	{
		if (player == who)
		{
			notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Sorry, you don't have enough %s.", mushconf.many_coins);
		}
		else
		{
			notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Sorry, that player doesn't have enough %s.", mushconf.many_coins);
		}

		return 0;
	}

	if (mushconf.quotas)
	{
		if (!canpayquota(player, who, quota, objtype))
		{
			if (player == who)
			{
				notify(player, "Sorry, your building contract has run out.");
			}
			else
			{
				notify(player, "Sorry, that player's building contract has run out.");
			}

			return 0;
		}
	}

	return 1;
}

/**
 * @brief Kind of quota for a type of object
 *
 * @param objtype TYPE_*
 * @return QTYPE_*
 */
static int type_quota(int objtype)
{
	int qtype;

	/*
	 * determine typed quota
	 */

	switch (objtype)
	{
	case TYPE_ROOM:
		qtype = QTYPE_ROOM;
		break;

	case TYPE_EXIT:
		qtype = QTYPE_EXIT;
		break;

	case TYPE_PLAYER:
		qtype = QTYPE_PLAYER;
		break;

	default:
		qtype = QTYPE_THING;
	}

	return (qtype);
}

/**
 * @brief Take money from a player. It is free for some
 *
 * @param who  Who pays
 * @param cost Money
 * @return 0 if they do not have enough: nothing is taken
 */
int payfor(dbref who, dbref cost)
{
	dbref tmp;

	if (Wizard(who) || Wizard(Owner(who)) || Free_Money(who) || Free_Money(Owner(who)) || Immortal(who) || Immortal(Owner(who)))
	{
		return 1;
	}

	who = Owner(who);
	tmp = Pennies(who);

	/* Validate Pennies() returned a reasonable value */
	if (tmp < 0)
	{
		return 0;
	}

	if (tmp >= cost)
	{
		s_Pennies(who, tmp - cost);
		return 1;
	}

	return 0;
}

/**
 * @brief Take the money and the quota for an object. Call canpayfees() first
 *
 * @param who     Who pays
 * @param pennies Money
 * @param quota   Quota
 * @param objtype TYPE_* of the object
 * @return What payfor() returns
 */
int payfees(dbref who, int pennies, int quota, int objtype)
{
	/*
	 * You /must/ have called canpayfees() first.  If not, your
	 * * database will be eaten by rabid squirrels.
	 */
	if (mushconf.quotas)
	{
		pay_quota(who, quota, objtype);
	}

	return payfor(who, pennies);
}

/**
 * @brief Add some quota to what a player has left
 *
 * @param who     Player
 * @param payment Quota
 * @param type    QTYPE_*
 */
static void add_quota(dbref who, int payment, int type)
{
	int q_list[5];
	load_quota(q_list, Owner(who), A_RQUOTA);
	q_list[QTYPE_ALL] += payment;

	if (mushconf.typed_quotas)
	{
		q_list[type] += payment;
	}

	save_quota(q_list, Owner(who), A_RQUOTA);
}

/**
 * @brief Give money to a player, except those for whom everything is free
 *
 * @param who     Player
 * @param pennies Money
 */
void giveto(dbref who, int pennies)
{
	if (Wizard(who) || Wizard(Owner(who)) || Free_Money(who) || Free_Money(Owner(who)) || Immortal(who) || Immortal(Owner(who)))
	{
		return;
	}

	who = Owner(who);

	/* Too much money must not become a debt */
	const long long total = (long long)Pennies(who) + pennies;

	s_Pennies(who, (total > INT_MAX) ? INT_MAX : (total < INT_MIN) ? INT_MIN : (int)total);
}

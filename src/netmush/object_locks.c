/**
 * @file object_locks.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Evaluation functions for boolean expressions
 * @ingroup object
 * @version 4.0
 */

#include "config.h"
#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"

#include <string.h>

/** Indirections (\@other) followed by the current lock, the locks that it names included. */
static int lock_indirections = 0;

/** The object whose lock uses the lock of another one (\@other), for %@ in the attributes of an evaluation lock. */
static dbref lock_originator = NOTHING;

static bool boolexp_eval_atr(dbref player, dbref thing, dbref from, char *key);

/* Forward declarations */

static bool _boolexp_check_attr(dbref player, dbref lockobj, ATTR *attr, char *key);
static bool _boolexp_check_attr_lock(BOOLEXP *b, dbref player, dbref from, bool check_inventory);

/**
 * @ingroup boolexp_internal
 * @brief Checks if the specified attribute on the player matches the given key, taking into account visibility permissions.
 *
 * This function evaluates whether a particular attribute of a player passes a key check when performed by a locked object.
 * It handles special cases for control (A_LCONTROL) and name (A_NAME) attributes, and uses wildcard pattern matching
 * to compare the attribute's value with the provided key.
 *
 * @param player    DBref of the player whose attribute is being checked.
 * @param lockobj   DBref of the locked object performing the check (used for visibility permission controls).
 * @param attr      Pointer to the ATTR structure representing the attribute to check.
 * @param key       String representing the key to compare with the attribute's value.
 * @return          true if the attribute matches the key and is visible according to permissions, false otherwise.
 */
static bool _boolexp_check_attr(dbref player, dbref lockobj, ATTR *attr, char *key)
{
	char *buff = NULL;
	dbref aowner = NOTHING;
	int aflags = 0, alen = 0, checkit = 0;

	buff = atr_pget(player, attr->number, &aowner, &aflags, &alen);
	checkit = false;

	if (attr->number == A_LCONTROL)
	{
		/* We can see control locks... else we'd break zones */
		checkit = true;
	}
	else if (See_attr(lockobj, player, attr, aowner, aflags))
	{
		checkit = true;
	}
	else if (attr->number == A_NAME)
	{
		checkit = true;
	}

	if (checkit && (!wild_match(key, buff)))
	{
		checkit = false;
	}

	XFREE(buff);
	return checkit;
}

/**
 * @ingroup boolexp_internal
 * @brief Helper function for attribute-based lock checks (IS and CARRY operators)
 *
 * This function performs attribute-based checks for lock expressions using the IS (=) and CARRY (+) operators.
 * It searches for objects that have a specific attribute matching a given key value.
 *
 * For IS operator (check_inventory=false):
 * - Checks if the player object itself has the attribute with the matching key
 *
 * For CARRY operator (check_inventory=true):
 * - Checks all objects in the player's inventory for the attribute with the matching key
 * - Uses the same attribute checking logic as the IS operator
 *
 * The function handles permission checking through the existing _boolexp_check_attr() function,
 * ensuring that attribute visibility rules are properly enforced.
 *
 * @param b				BOOLEXP structure containing the attribute check (BOOLEXP_ATR type expected in sub1)
 * @param player		DBref of the player being checked
 * @param from			DBref of the object containing the lock (used for permission checks)
 * @param check_inventory	If true, check player's inventory (CARRY operator), else check player only (IS operator)
 * @return bool			True if any checked object has the attribute matching the key, false otherwise
 */
static bool _boolexp_check_attr_lock(BOOLEXP *b, dbref player, dbref from, bool check_inventory)
{
	ATTR *a = NULL;
	dbref obj = NOTHING;
	char *key = NULL;

	/* Get the attribute */
	a = atr_num(b->sub1->thing);

	if (!a)
	{
		return false;
	}

	/* Cache the key pointer */
	key = (char *)(b->sub1)->sub1;

	/* Validate key pointer */
	if (!key)
	{
		log_write(LOG_ALWAYS, "BUG", "BOOLEXP", check_inventory ? "CARRY node has NULL sub1->sub1" : "IS node has NULL sub1->sub1");
		return false;
	}

	/* Check player first (only for IS operator) */
	if (!check_inventory && _boolexp_check_attr(player, from, a, key))
	{
		return true;
	}

	/* If checking inventory (CARRY operator), iterate through contents */
	if (check_inventory)
	{
		for (obj = Contents(player); (obj != NOTHING) && (Next(obj) != obj); obj = Next(obj))
		{
			if (_boolexp_check_attr(obj, from, a, key))
			{
				return true;
			}
		}
		return false;
	}

	return false;
}

/**
 * @ingroup boolexp_evaluation
 * @brief Evaluates a boolean expression tree for lock checking.
 *
 * This function recursively evaluates a BOOLEXP (boolean expression) tree to determine
 * if a player satisfies the lock conditions. It handles various types of boolean operations
 * including logical AND/OR/NOT, attribute checks, object ownership, and indirection.
 * The evaluation considers player permissions, attribute visibility, and recursion limits
 * to prevent stack overflows.
 *
 * @param player The DBref of the player attempting to pass the lock.
 * @param thing The DBref of the object the lock is on.
 * @param from The DBref of the object from which the evaluation is performed (for permissions).
 * @param b Pointer to the BOOLEXP structure to evaluate. If b is TRUE_BOOLEXP, returns true.
 * @return true if the player satisfies the boolean expression, false otherwise.
 */
static bool eval_boolexp(dbref player, dbref thing, dbref from, BOOLEXP *b)
{
	/* A list of terms: the right side is the rest of the list */
	while (b != TRUE_BOOLEXP && (b->type == BOOLEXP_AND || b->type == BOOLEXP_OR))
	{
		bool is_or = (b->type == BOOLEXP_OR);

		if (eval_boolexp(player, thing, from, b->sub1) == is_or)
		{
			return is_or;
		}

		b = b->sub2;
	}

	if (b == TRUE_BOOLEXP)
	{
		return true;
	}

	switch (b->type)
	{
	case BOOLEXP_NOT:
		return !eval_boolexp(player, thing, from, b->sub1);

	case BOOLEXP_INDIR:
	{
		/* BOOLEXP_INDIR (i.e. @) is a unary operation which is replaced at evaluation time by the lock of the object whose number is the argument of the operation. */
		char *pname = NULL, *lname = NULL;
		char *key = NULL;
		dbref before = lock_originator;
		int c = 0;

		/* A few locks that name each other several times give billions of paths */
		if (lock_indirections >= LOCK_INDIRECTION_LIM)
		{
			return false;
		}

		if (++lock_indirections == LOCK_INDIRECTION_LIM)
		{
			pname = log_getname(player);
			log_write(LOG_BUGS, "BUG", "LOCK", "%s: Lock of #%d has too many indirections.", pname, thing);
			XFREE(pname);
			notify(player, "Sorry, broken lock!");
			return false;
		}

		mushstate.lock_nest_lev++;

		if (mushstate.lock_nest_lev >= mushconf.lock_nest_lim)
		{
			pname = log_getname(player);

			if ((mushconf.log_info & LOGOPT_LOC) && Has_location(player))
			{
				lname = log_getname(Location(player));
				log_write(LOG_BUGS, "BUG", "LOCK", "%s in %s: Lock exceeded recursion limit.", pname, lname);
				XFREE(lname);
			}
			else
			{
				log_write(LOG_BUGS, "BUG", "LOCK", "%s: Lock exceeded recursion limit.", pname);
			}

			XFREE(pname);
			notify(player, "Sorry, broken lock!");
			mushstate.lock_nest_lev--;
			return false;
		}

		if ((b->sub1->type != BOOLEXP_CONST) || !Good_obj(b->sub1->thing))
		{
			pname = log_getname(player);
			if ((mushconf.log_info & LOGOPT_LOC) && Has_location(player))
			{
				lname = log_getname(Location(player));

				log_write(LOG_BUGS, "BUG", "LOCK", "%s in %s: Lock had bad indirection (%c, type %d)", pname, lname, INDIR_TOKEN, b->sub1->type);
				XFREE(lname);
			}
			else
			{
				log_write(LOG_BUGS, "BUG", "LOCK", "%s: Lock had bad indirection (%c, type %d)", pname, INDIR_TOKEN, b->sub1->type);
			}
			XFREE(pname);

			notify(player, "Sorry, broken lock!");
			mushstate.lock_nest_lev--;
			return false;
		}

		key = object_lock(b->sub1->thing, A_LOCK, NULL);
		lock_originator = thing;
		c = boolexp_eval_atr(player, b->sub1->thing, from, key);
		lock_originator = before;
		XFREE(key);
		mushstate.lock_nest_lev--;
		return (c);
	}

	case BOOLEXP_CONST:
		return (b->thing == player || member(b->thing, Contents(player)));

	case BOOLEXP_ATR:
	{
		ATTR *a = NULL;
		dbref obj = NOTHING;

		a = atr_num(b->thing);

		if (!a)
		{
			/* no such attribute */
			return false;
		}

		/* Validate sub1 pointer before casting to char* */
		if (!b->sub1)
		{
			log_write(LOG_ALWAYS, "BUG", "BOOLEXP", "ATR node has NULL sub1");
			return false;
		}

		/* First check the object itself, then its contents */
		if (_boolexp_check_attr(player, from, a, (char *)b->sub1))
		{
			return true;
		}

		for (obj = Contents(player); (obj != NOTHING) && (Next(obj) != obj); obj = Next(obj))
		{
			if (_boolexp_check_attr(obj, from, a, (char *)b->sub1))
			{
				return true;
			}
		}
		return false;
	}

	case BOOLEXP_EVAL:
	{
		ATTR *a = NULL;
		dbref source = NOTHING, aowner = NOTHING;
		int aflags = 0, alen = 0, checkit = 0;
		char *buff = NULL, *buff2 = NULL, *bp = NULL, *str = NULL;
		GDATA *preserve = NULL;

		a = atr_num(b->thing);

		if (!a)
		{
			/* no such attribute */
			return false;
		}

		/* Validate sub1 pointer before casting to char* */
		if (!b->sub1)
		{
			log_write(LOG_ALWAYS, "BUG", "BOOLEXP", "EVAL node has NULL sub1");
			return false;
		}

		source = from;
		buff = atr_pget(from, a->number, &aowner, &aflags, &alen);

		if (!*buff)
		{
			XFREE(buff);
			buff = atr_pget(thing, a->number, &aowner, &aflags, &alen);
			source = thing;
		}

		checkit = false;

		if ((a->number == A_NAME) || (a->number == A_LCONTROL))
		{
			checkit = true;
		}
		else if (Read_attr(source, source, a, aowner, aflags))
		{
			checkit = true;
		}

		if (checkit)
		{
			preserve = save_global_regs("eval_boolexp_save");
			buff2 = bp = XTEXT(LBUF_SIZE, "buff2");
			str = buff;
			eval_expression_string(buff2, &bp, source, ((lock_originator == NOTHING) ? player : lock_originator), player, EV_FCHECK | EV_EVAL | EV_TOP, &str, (char **)NULL, 0);
			restore_global_regs("eval_boolexp_save", preserve);
			checkit = !string_compare(buff2, (char *)b->sub1);
			XFREE(buff2);
		}

		XFREE(buff);
		return checkit;
	}

	case BOOLEXP_IS:

		/* If an object check, do that */
		if (b->sub1->type == BOOLEXP_CONST)
		{
			return (b->sub1->thing == player);
		}

		/* Attribute check - use helper function */
		return _boolexp_check_attr_lock(b, player, from, false);

	case BOOLEXP_CARRY:

		/* If an object check, do that */
		if (b->sub1->type == BOOLEXP_CONST)
		{
			return (member(b->sub1->thing, Contents(player)));
		}

		/* Attribute check - use helper function (with inventory check) */
		return _boolexp_check_attr_lock(b, player, from, true);

	case BOOLEXP_OWNER:
		return Good_obj(b->sub1->thing) && (Owner(b->sub1->thing) == Owner(player));

	default:
		log_write(LOG_ALWAYS, "BUG", "BOOLEXP", "Unknown expression type in boolexp_eval()");
		/* bad type */
		abort();
		return false; /* Unreachable, but for safety */
	}
	return false; /* Unreachable */
}

/**
 * @ingroup boolexp_evaluation
 * @brief Evaluates a boolean expression stored in an attribute.
 *
 * This function parses a string containing a boolean expression (typically from an attribute like A_LOCK),
 * evaluates it against the given player and context, and returns the result. If parsing fails (returns NULL),
 * it defaults to true, allowing access. The parsed expression is properly cleaned up after evaluation.
 *
 * @param player The DBref of the player to evaluate the expression for.
 * @param thing The DBref of the object the expression is associated with.
 * @param from The DBref of the object performing the evaluation (for permissions).
 * @param key The string containing the boolean expression to parse and evaluate.
 * @return true if the expression evaluates to true or parsing fails, false otherwise.
 */
static bool boolexp_eval_atr(dbref player, dbref thing, dbref from, char *key)
{
	BOOLEXP *b = boolexp_parse(player, key, 1);

	if (b == NULL)
	{
		return true;
	}

	bool result = boolexp_eval(player, thing, from, b);
	boolexp_free(b);
	return result;
}

/**
 * @brief Does an object pass a lock?
 *
 * @param player Object that tries
 * @param thing  Object that has the lock
 * @param from   Object that the lock was read from: the same, or a parent
 * @param b      Lock
 */
bool boolexp_eval(dbref player, dbref thing, dbref from, BOOLEXP *b)
{
	/* The count is for the whole lock, with the locks that it names */
	if (mushstate.lock_nest_lev == 0)
	{
		lock_indirections = 0;
	}

	return eval_boolexp(player, thing, from, b);
}

/* The locks that a parent can give to its children, and the attribute of the parent that has them */
static const struct
{
	int lock;	  /*!< Lock of the child */
	int children; /*!< Lock of the parent, for the children */
} children_locks[] = {
	{A_LOCK, A_LINHERIT},
	{A_LDROP, A_LIDROP},
	{A_LENTER, A_LIENTER},
	{A_LGIVE, A_LIGIVE},
	{A_LLEAVE, A_LILEAVE},
	{A_LRECEIVE, A_LIRECEIVE},
	{A_LSPEECH, A_LISPEECH},
	{A_LTELOUT, A_LITELOUT},
	{A_LTPORT, A_LITPORT},
	{A_LUSE, A_LIUSE},
};

#define CHILDREN_LOCKS (sizeof(children_locks) / sizeof(children_locks[0]))

/**
 * @brief The attribute of a parent that gives a lock to its children
 *
 * The locks that give rights over an object, such as the ControlLock, are not
 * there: the owner of a parent must not give away the children of the others.
 *
 * @param lock Lock, such as A_LUSE
 * @return int Attribute, or 0 if the children cannot inherit this lock
 */
int children_lock(int lock)
{
	for (size_t i = 0; i < CHILDREN_LOCKS; i++)
	{
		if (children_locks[i].lock == lock)
		{
			return children_locks[i].children;
		}
	}

	return 0;
}

/**
 * @brief The lock that an attribute of a parent gives to its children: the contrary of children_lock()
 *
 * @param attr Attribute, such as A_LIUSE
 * @return int Lock, or 0 if this attribute is something else
 */
int lock_of_children(int attr)
{
	for (size_t i = 0; i < CHILDREN_LOCKS; i++)
	{
		if (children_locks[i].children == attr)
		{
			return children_locks[i].lock;
		}
	}

	return 0;
}

/**
 * @brief The lock that counts for an object: its own, or the one that the nearest parent gives to its children
 *
 * The lock of a parent itself is not inherited: it protects the parent.
 *
 * @param thing Object
 * @param lock Lock, such as A_LOCK or A_LUSE
 * @param source If not NULL, receives the object that has this lock, or NOTHING
 * @return char* Text of the lock, empty without a lock. Free it with XFREE()
 */
char *object_lock(dbref thing, int lock, dbref *source)
{
	const int children = children_lock(lock);
	dbref aowner = NOTHING, from = thing;
	int aflags = 0, alen = 0;
	char *key = atr_get(thing, lock, &aowner, &aflags, &alen);

	for (int level = 1; children && !*key && level < mushconf.parent_nest_lim && Good_obj(Parent(from)); level++)
	{
		from = Parent(from);
		XFREE(key);
		key = atr_get(from, children, &aowner, &aflags, &alen);
	}

	if (source)
	{
		*source = *key ? from : NOTHING;
	}

	return key;
}

/**
 * @brief Does an object pass one of the locks of another one?
 *
 * @param player  Object that tries
 * @param thing   Object that has the lock
 * @param locknum Attribute of the lock
 * @return 1 or 0
 */
int could_doit(dbref player, dbref thing, int locknum)
{
	char *key;
	int doit;

	/*
	 * no if nonplayer tries to get key
	 */

	if (!isPlayer(player) && Key(thing))
	{
		return 0;
	}

	if (Pass_Locks(player))
	{
		return 1;
	}

	key = object_lock(thing, locknum, NULL);
	doit = boolexp_eval_atr(player, thing, thing, key);
	XFREE(key);
	return doit;
}

/**
 * @file cmd_warnings.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Look for what is missing in what the players build: \@warnings and \@wcheck
 * @ingroup cmd
 * @version 4.0
 *
 * The idea and the names of the warnings are those of PennMUSH.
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

#include <stdarg.h>
#include <string.h>
#include <strings.h>

#define WARN_EXIT_UNLINKED 0x001
#define WARN_EXIT_ONEWAY 0x002
#define WARN_EXIT_MULTIPLE 0x004
#define WARN_EXIT_MSGS 0x008
#define WARN_EXIT_DESC 0x010
#define WARN_ROOM_DESC 0x020
#define WARN_THING_MSGS 0x040
#define WARN_THING_DESC 0x080
#define WARN_MY_DESC 0x100
#define WARN_LOCK_CHECKS 0x200

#define WARN_SERIOUS (WARN_EXIT_UNLINKED | WARN_THING_DESC | WARN_ROOM_DESC | WARN_MY_DESC | WARN_LOCK_CHECKS)
#define WARN_NORMAL (WARN_SERIOUS | WARN_EXIT_ONEWAY | WARN_EXIT_MULTIPLE | WARN_EXIT_MSGS)
#define WARN_EXTRA (WARN_NORMAL | WARN_THING_MSGS)
#define WARN_ALL (WARN_EXTRA | WARN_EXIT_DESC)

#define MAX_WARNINGS 200 /*!< Lines shown by one check */

typedef struct
{
	const char *name;
	int flags;
} WARNING_NAME;

static const WARNING_NAME warning_names[] = {
	{"none", 0},
	{"serious", WARN_SERIOUS},
	{"normal", WARN_NORMAL},
	{"extra", WARN_EXTRA},
	{"all", WARN_ALL},
	{"exit-unlinked", WARN_EXIT_UNLINKED},
	{"exit-oneway", WARN_EXIT_ONEWAY},
	{"exit-multiple", WARN_EXIT_MULTIPLE},
	{"exit-msgs", WARN_EXIT_MSGS},
	{"exit-desc", WARN_EXIT_DESC},
	{"room-desc", WARN_ROOM_DESC},
	{"thing-msgs", WARN_THING_MSGS},
	{"thing-desc", WARN_THING_DESC},
	{"my-desc", WARN_MY_DESC},
	{"lock-checks", WARN_LOCK_CHECKS}};

/** A check of one or several objects */
typedef struct
{
	dbref player; /*!< Who reads the warnings */
	int count;
} CHECK;

/**
 * @brief Read a list of warnings
 *
 * @param text    Names, with "!" before those to leave out
 * @param flags   Receives them. Not changed without any known name
 * @param unknown Receives the first name that does not exist, in SBUF_SIZE bytes, or an empty text. Can be NULL
 */
static void read_warnings(const char *text, int *flags, char *unknown)
{
	int with = 0, without = 0;
	bool named = false, found = false;

	if (unknown)
	{
		*unknown = '\0';
	}

	while (*(text += strspn(text, " ")))
	{
		size_t size = strcspn(text, " ");
		const bool negated = *text == '!';
		const char *name = text + negated;
		size_t length = size - negated;
		const WARNING_NAME *known = NULL;

		for (size_t i = 0; i < sizeof(warning_names) / sizeof(warning_names[0]); i++)
		{
			if (strlen(warning_names[i].name) == length && !strncasecmp(warning_names[i].name, name, length))
			{
				known = &warning_names[i];
			}
		}

		if (known && negated)
		{
			without |= known->flags;
			found = true;
		}
		else if (known)
		{
			with |= known->flags;
			named = found = true;
		}
		else if (unknown && !*unknown)
		{
			length = (length < SBUF_SIZE) ? length : utf8_cut(name, SBUF_SIZE - 1);
			XMEMCPY(unknown, name, length);
			unknown[length] = '\0';
		}

		text += size;
	}

	if (found)
	{
		/* "!exit-oneway" alone is the usual list without it */
		*flags = (named ? with : WARN_NORMAL) & ~without;
	}
}

/**
 * @brief Warnings that an object asks for itself. Returns false if it does not say
 *
 * @param thing Object
 * @param flags Gets WARN_*
 */
static bool own_warnings(dbref thing, int *flags)
{
	int aflags = 0, alen = 0;
	dbref aowner = NOTHING;
	char *text = atr_get(thing, A_WARNINGS, &aowner, &aflags, &alen);
	bool found = *text != '\0';

	if (found)
	{
		*flags = WARN_NORMAL;
		read_warnings(text, flags, NULL);
	}

	XFREE(text);
	return found;
}

/** @brief Tell something about an object */
static void PRINTF_FORMAT(4, 5) warn(CHECK *check, dbref thing, const char *name, const char *format, ...)
{
	char *text = NULL, *object = NULL;
	va_list ap;

	if (++check->count > MAX_WARNINGS)
	{
		return;
	}

	text = XMALLOC(MBUF_SIZE, "text");
	va_start(ap, format);
	XVSNPRINTF(text, MBUF_SIZE, format, ap);
	va_end(ap);
	object = unparse_object(check->player, thing, false);
	notify_check(check->player, check->player, MSG_PUP_ALWAYS | MSG_ME, "%s: %s: %s", object, name, text);
	XFREE(object);
	XFREE(text);
}

/**
 * @brief Tell if an object has this message, on itself, a parent, or the object with the default ones
 *
 * @param thing Object
 * @param attr  Attribute
 */
static bool has_text(dbref thing, int attr)
{
	const dbref defaults[] = {mushconf.room_defobj, mushconf.thing_defobj, mushconf.exit_defobj, mushconf.player_defobj};
	const dbref places[] = {thing, NoDefault(thing) ? NOTHING : defaults[Typeof(thing)]};
	bool found = false;

	for (int i = 0; i < 2 && !found; i++)
	{
		if (Good_obj(places[i]))
		{
			int aflags = 0, alen = 0;
			dbref aowner = NOTHING;
			char *text = atr_pget(places[i], attr, &aowner, &aflags, &alen);

			found = *text != '\0';
			XFREE(text);
		}
	}

	return found;
}

/**
 * @brief Tell the names of the messages that are missing, among those of a list that ends with 0
 *
 * @param check Who asks, and what
 * @param thing Object
 * @param name  Name of the warning
 * @param what  Start of the message
 * @param attrs Attributes, until 0
 */
static void check_messages(CHECK *check, dbref thing, const char *name, const char *what, const int attrs[])
{
	char missing[MBUF_SIZE] = "", *end = missing;

	for (; *attrs; attrs++)
	{
		if (!has_text(thing, *attrs))
		{
			XSAFEMBCHR(' ', missing, &end);
			XSAFEMBSTR(atr_num(*attrs)->name, missing, &end);
		}
	}

	*end = '\0';

	if (*missing)
	{
		warn(check, thing, name, "%s, without:%s.", what, missing);
	}
}

/** @brief Has the object a default lock, its own or inherited? */
static bool has_lock(dbref thing)
{
	char *key = object_lock(thing, A_LOCK, NULL);
	const bool found = *key != '\0';

	XFREE(key);
	return found;
}

/**
 * @brief Look at the messages of the exits and things, for those who pass their lock and those who do not
 *
 * @param check Who asks, and what
 * @param thing Object
 * @param name  Name of the warning
 */
static void check_use(CHECK *check, dbref thing, const char *name)
{
	static const int exit_messages[] = {A_SUCC, A_OSUCC, A_ODROP, 0}, thing_messages[] = {A_SUCC, A_OSUCC, A_DROP, A_ODROP, 0}, fail[] = {A_FAIL, 0};
	char *key = object_lock(thing, A_LOCK, NULL);
	BOOLEXP *lock = boolexp_parse(thing, key, true);
	const BOOLEXP *who = (lock != TRUE_BOOLEXP && (lock->type == BOOLEXP_IS || lock->type == BOOLEXP_CARRY)) ? lock->sub1 : lock;

	/* A lock with #0 or an object that does not exist is the usual way to let nobody pass */
	const bool closed = who != TRUE_BOOLEXP && who->type == BOOLEXP_CONST && (who->thing == 0 || !Good_obj(who->thing));

	if (!closed)
	{
		check_messages(check, thing, name, lock ? "can be used by some players" : "can be used", isExit(thing) ? exit_messages : thing_messages);
	}

	if (lock != TRUE_BOOLEXP)
	{
		check_messages(check, thing, name, "has a lock", fail);
	}

	boolexp_free(lock);
	XFREE(key);
}

/**
 * @brief Look at the parts of a lock
 *
 * @param check   Who asks, and what
 * @param thing   Object that has the lock
 * @param name    Name of the lock
 * @param lock    Lock, or a part of it
 * @param inherit The children use it too
 */
static void check_lock(CHECK *check, dbref thing, const char *name, const BOOLEXP *lock, bool inherit)
{
	dbref target = NOTHING;

	/* The right side of a list is the rest of the list */
	for (; lock && (lock->type == BOOLEXP_AND || lock->type == BOOLEXP_OR); lock = lock->sub2)
	{
		check_lock(check, thing, name, lock->sub1, inherit);

		if (lock->sub2->type != BOOLEXP_AND && lock->sub2->type != BOOLEXP_OR)
		{
			check_lock(check, thing, name, lock->sub2, inherit);
			return;
		}
	}

	if (!lock)
	{
		return;
	}

	switch (lock->type)
	{
	case BOOLEXP_NOT:
		check_lock(check, thing, name, lock->sub1, inherit);
		break;

	case BOOLEXP_ATR:
		if (!atr_num(lock->thing))
		{
			warn(check, thing, "lock-checks", "%s names an attribute that does not exist.", name);
		}

		break;

	case BOOLEXP_EVAL:
		/* The lock for the children can use an attribute that each of them has */
		if (!atr_num(lock->thing) || (!inherit && !has_text(thing, lock->thing)))
		{
			warn(check, thing, "lock-checks", "%s uses the attribute %s, which this object does not have.", name, atr_num(lock->thing) ? atr_num(lock->thing)->name : "?");
		}

		break;

	case BOOLEXP_IS:
	case BOOLEXP_CARRY:
		if (lock->sub1->type != BOOLEXP_CONST)
		{
			check_lock(check, thing, name, lock->sub1, inherit);
			break;
		}
		/* fall through */

	default:
		target = (lock->type == BOOLEXP_CONST) ? lock->thing : lock->sub1->thing;

		if (!Good_obj(target) || Going(target))
		{
			warn(check, thing, "lock-checks", "%s names #%d, which does not exist.", name, target);
		}
		else if (lock->type == BOOLEXP_INDIR && !has_lock(target))
		{
			warn(check, thing, "lock-checks", "%s uses the lock of #%d, which has none.", name, target);
		}
	}
}

/**
 * @brief Look at all the locks of an object. Those of its parents are told for the parents
 *
 * @param check Who asks, and what
 * @param thing Object
 */
static void check_locks(CHECK *check, dbref thing)
{
	for (const ATTR *type = attr; type->name; type++)
	{
		if (type->flags & AF_IS_LOCK)
		{
			int aflags = 0, alen = 0;
			dbref aowner = NOTHING;
			char *key = atr_get(thing, type->number, &aowner, &aflags, &alen);

			if (*key)
			{
				BOOLEXP *lock = boolexp_parse(thing, key, true);

				if (lock == TRUE_BOOLEXP)
				{
					warn(check, thing, "lock-checks", "%s cannot be read: everybody passes it.", type->name);
				}
				else
				{
					check_lock(check, thing, type->name, lock, lock_of_children(type->number) != 0);
				}

				boolexp_free(lock);
			}

			XFREE(key);
		}
	}
}

/** @brief Count the exits of a place, or of its parents, that go to another one */
static int count_exits(dbref from, dbref to)
{
	int count = 0, left = mushstate.db_top;

	for (int level = 0; Good_obj(from) && Has_exits(from) && level <= mushconf.parent_nest_lim; level++, from = Parent(from))
	{
		for (dbref exit = Exits(from); Good_obj(exit) && left > 0; exit = Next(exit), left--)
		{
			count += Location(exit) == to;
		}
	}

	return count;
}

/**
 * @brief Look for what is missing in an exit
 *
 * @param check Who asks, and what
 * @param exit  Exit
 * @param flags WARN_*
 */
static void check_exit(CHECK *check, dbref exit, int flags)
{
	/* For an exit, Exits() is where it is, and Location() where it goes */
	const dbref from = Exits(exit), to = Location(exit);

	if ((flags & WARN_EXIT_UNLINKED) && to == NOTHING)
	{
		warn(check, exit, "exit-unlinked", "goes nowhere: other players can link it.");
	}
	else if ((flags & WARN_EXIT_UNLINKED) && to == AMBIGUOUS && !has_text(exit, A_EXITVARDEST))
	{
		warn(check, exit, "exit-unlinked", "is variable, without: ExitVarDest.");
	}

	if (!Dark(exit))
	{
		if (flags & WARN_EXIT_MSGS)
		{
			check_use(check, exit, "exit-msgs");
		}

		if ((flags & WARN_EXIT_DESC) && !has_text(exit, A_DESC))
		{
			warn(check, exit, "exit-desc", "has no description.");
		}
	}

	/* The exits of the master room are everywhere: they have no way back */
	if (Good_obj(from) && Good_obj(to) && from != to && from != mushconf.master_room && Has_exits(to))
	{
		int back = count_exits(to, from);

		if (back == 0 && (flags & WARN_EXIT_ONEWAY) && !(Good_obj(mushconf.master_room) && count_exits(mushconf.master_room, from) > 0))
		{
			warn(check, exit, "exit-oneway", "has no exit to come back from #%d.", to);
		}
		else if (back > 1 && (flags & WARN_EXIT_MULTIPLE))
		{
			warn(check, exit, "exit-multiple", "has %d exits to come back from #%d.", back, to);
		}
	}
}

/**
 * @brief Look at one object, with the warnings that it or its owner asks for, or those of somebody else who reads it
 *
 * @param check Who asks, and what
 * @param thing Object
 */
static void check_object(CHECK *check, dbref thing)
{
	int flags = WARN_NORMAL;

	if (Going(thing))
	{
		return;
	}

	if (Owner(thing) != Owner(check->player) || !own_warnings(thing, &flags))
	{
		(void)own_warnings(Owner(check->player), &flags);
	}

	if (flags & WARN_LOCK_CHECKS)
	{
		check_locks(check, thing);
	}

	switch (Typeof(thing))
	{
	case TYPE_ROOM:
		if ((flags & WARN_ROOM_DESC) && thing != mushconf.master_room && !has_text(thing, A_DESC))
		{
			warn(check, thing, "room-desc", "has no description.");
		}

		break;

	case TYPE_EXIT:
		check_exit(check, thing, flags);
		break;

	case TYPE_PLAYER:
		if ((flags & WARN_MY_DESC) && !has_text(thing, A_DESC))
		{
			warn(check, thing, "my-desc", "has no description.");
		}

		break;

	case TYPE_THING:

		/* Nobody sees what is in the master room, nor what the reader carries */
		if (Location(thing) == check->player || Location(thing) == mushconf.master_room)
		{
			break;
		}

		if ((flags & WARN_THING_DESC) && !has_text(thing, A_DESC))
		{
			warn(check, thing, "thing-desc", "has no description.");
		}

		if (flags & WARN_THING_MSGS)
		{
			check_use(check, thing, "thing-msgs");
		}

		break;
	}
}

/** @brief \@wcheck: look at an object, at all those of the player, or at all of them */
void do_wcheck(dbref player, dbref cause, int key, char *name)
{
	CHECK check = {.player = player};

	if (key & WCHECK_ALL && !Wizard(player))
	{
		notify_quiet(player, NOPERM_MESSAGE);
		return;
	}

	if (!(key & (WCHECK_ALL | WCHECK_ME)) && *name)
	{
		dbref thing = NOTHING;

		init_match(player, name, NOTYPE);
		match_everything(MAT_EXIT_PARENTS);
		thing = noisy_match_result();

		if (!Good_obj(thing))
		{
			return;
		}

		if (!Controls(player, thing) && !See_All(player))
		{
			notify_quiet(player, NOPERM_MESSAGE);
			return;
		}

		check_object(&check, thing);
	}
	else
	{
		if (!payfor(player, mushconf.searchcost))
		{
			notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "You don't have enough %s.", mushconf.many_coins);
			return;
		}

		for (dbref thing = 0; thing < mushstate.db_top; thing++)
		{
			if (Good_obj(thing) && ((key & WCHECK_ALL) || Owner(thing) == Owner(player)))
			{
				check_object(&check, thing);
			}
		}
	}

	if (check.count > MAX_WARNINGS)
	{
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "Only the first %d warnings are shown.", MAX_WARNINGS);
	}

	notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "%d warning%s.", check.count, (check.count == 1) ? "" : "s");
}

/**
 * @brief \@warnings: show or choose the warnings of an object, or those of all the objects of a player
 *
 * @param player Who does it
 * @param cause  Object that started everything
 * @param key    Switches
 * @param name   Object, or nothing
 * @param list   Warnings
 */
void do_warnings(dbref player, dbref cause, int key, char *name, char *list)
{
	char unknown[SBUF_SIZE];
	int flags = -1;
	dbref thing = match_controlled(player, name);

	if (!Good_obj(thing))
	{
		return;
	}

	list = trim_spaces(list);

	if (!*list)
	{
		int aflags = 0, alen = 0;
		dbref aowner = NOTHING;
		char *text = atr_get(thing, A_WARNINGS, &aowner, &aflags, &alen);

		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "Warnings: %s", *text ? text : isPlayer(thing) ? "default (normal)" : "default (those of the owner)");
		XFREE(text);
	}
	else if (!strcasecmp(list, "default"))
	{
		atr_clr(thing, A_WARNINGS);
		notify_quiet(player, "Cleared.");
	}
	else
	{
		read_warnings(list, &flags, unknown);

		if (*unknown)
		{
			notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "There is no warning named '%s'. See 'help warnings'.", unknown);
		}
		else
		{
			atr_add(thing, A_WARNINGS, list, Owner(player), 0);
			notify_quiet(player, "Set.");
		}
	}

	XFREE(list);
}

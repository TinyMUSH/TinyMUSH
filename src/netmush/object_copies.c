/**
 * @file object_copies.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Copies of objects in files: \@recover gives back a destroyed object, \@snapshot the attributes of an object
 * @ingroup object
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 * The two commands are ideas from RhostMUSH.
 *
 * A copy is a file of \<dbhome>/\<name>.objects, in the format of the flatfiles: see db_flatfile_v4.c. What
 * they are is also in memory, read when the server starts. A copy names other objects by their number. Such
 * a number is still right if the object that has it is older than the copy: see still_there().
 */

#include "config.h"

#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define COPIES_SHOWN 100 /*!< Copies that a list shows */
#define LABEL_SIZE 32	 /*!< Longest name of a snapshot */
#define DISK_BLOCK 4096	 /*!< A file takes at least this on the disk */

static OBJECT_COPY *copies = NULL; /*!< In no order */
static int copies_count = 0;
static int copies_room = 0;
static long long destroyed_size = 0;  /*!< Size of the copies of the destroyed objects */
static time_t room_destroyed = 0;	  /*!< Date of the copy of the room whose exits are being destroyed */

/*
 * ---------------------------------------------------------------------------
 * Files
 */

/** @brief Path of the directory. The caller frees it */
static char *copies_directory(void)
{
	return XASPRINTF("path", "%s/%s.objects", mushconf.dbhome, mushconf.mush_shortname);
}

/** @brief Path of a copy. The caller frees it */
static char *copy_path(const OBJECT_COPY *copy)
{
	char *dir = copies_directory();
	char *path = copy->label ? XASPRINTF("path", "%s/snapshot.%d.%lld.%s", dir, copy->object, (long long)copy->created, copy->label) : XASPRINTF("path", "%s/destroyed.%d.%lld", dir, copy->object, (long long)copy->date);

	XFREE(dir);
	return path;
}

/** @brief What a file takes on the disk */
static long disk_size(long size)
{
	return (size + DISK_BLOCK - 1) / DISK_BLOCK * DISK_BLOCK;
}

/** @brief Add a copy to those in memory. It keeps the texts of `copy` */
static void remember_copy(const OBJECT_COPY *copy)
{
	if (copies_count >= copies_room)
	{
		copies_room = copies_room ? copies_room * 2 : 64;
		copies = XREALLOC(copies, copies_room * sizeof(OBJECT_COPY), "copies");
	}

	copies[copies_count++] = *copy;
	destroyed_size += copy->label ? 0 : disk_size(copy->size);
}

/** @brief Delete a copy, and its file. The last one takes its place */
static void delete_copy(int which)
{
	OBJECT_COPY *copy = &copies[which];
	char *path = copy_path(copy);

	if (unlink(path) && errno != ENOENT)
	{
		log_write(LOG_PROBLEMS, "OBJ", "COPY", "Cannot delete %s: %s", path, safe_strerror(errno));
	}

	XFREE(path);
	destroyed_size -= copy->label ? 0 : disk_size(copy->size);
	XFREE(copy->name);
	XFREE(copy->label);
	*copy = copies[--copies_count];
}

/**
 * @brief Write a copy, and remember it
 *
 * @param copy Its object, its dates and its label. This function fills the rest
 * @return false if the file was not written
 */
static bool write_copy(OBJECT_COPY *copy)
{
	char *dir = copies_directory(), *path = NULL, *temporary = NULL;
	const dbref obj = copy->object;
	bool ok = false;

	copy->type = Typeof(obj);
	copy->owner = Owner(obj);
	copy->place = isExit(obj) ? Exits(obj) : Location(obj);
	copy->created = CreateTime(obj);
	path = copy_path(copy);
	temporary = XASPRINTF("temporary", "%s/new", dir);
	mkdir(dir, 0700);

	/* It has the password of a player: nobody else reads it */
	const int fd = open(temporary, O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW, 0600);
	FILE *f = (fd >= 0) ? fdopen(fd, "w") : NULL;

	if (f)
	{
		ok = flat4_write_object(f, copy, !copy->label);
		copy->size = ftell(f);
		ok = (fclose(f) == 0) && ok && rename(temporary, path) == 0;
	}

	if (ok)
	{
		copy->name = XSTRDUP(Name(obj), "copy->name");
		copy->label = copy->label ? XSTRDUP(copy->label, "copy->label") : NULL;
		remember_copy(copy);
	}
	else
	{
		log_write(LOG_PROBLEMS, "OBJ", "COPY", "Cannot write %s: %s", path, safe_strerror(errno));
		unlink(temporary);
	}

	XFREE(temporary);
	XFREE(path);
	XFREE(dir);
	return ok;
}

/** @brief Open the file of a copy, or NULL */
static FILE *open_copy(const OBJECT_COPY *copy)
{
	char *path = copy_path(copy);
	FILE *f = fopen(path, "r");

	if (!f)
	{
		log_write(LOG_PROBLEMS, "OBJ", "COPY", "Cannot read %s: %s", path, safe_strerror(errno));
	}

	XFREE(path);
	return f;
}

/*
 * ---------------------------------------------------------------------------
 * Copies to forget
 */

/** @brief Was the object of a snapshot destroyed? It can come back */
static bool was_destroyed(const OBJECT_COPY *copy)
{
	for (int i = 0; i < copies_count; i++)
	{
		if (!copies[i].label && copies[i].object == copy->object && copies[i].created == copy->created)
		{
			return true;
		}
	}

	return false;
}

/** @brief Is the object of a snapshot still the same one? Not another one, created in the same second */
static bool is_same_object(const OBJECT_COPY *copy)
{
	return Good_obj(copy->object) && CreateTime(copy->object) == copy->created && Typeof(copy->object) == copy->type && !was_destroyed(copy);
}

/** @brief Order of two copies, the last one first, for qsort() */
static int compare_copies(const void *a, const void *b)
{
	const OBJECT_COPY *one = a, *other = b;

	return (one->date != other->date) ? ((one->date < other->date) ? 1 : -1) : (one->object < other->object) - (one->object > other->object);
}

/**
 * @brief Delete copies until they take 9/10 of recover_size
 *
 * Those of the owner who has the most of them go first, the oldest before the others: who creates and destroys
 * many objects does not take the place of the copies of the other players.
 */
static void delete_biggest(void)
{
	const long long wanted = (mushconf.recover_size > 0) ? (long long)mushconf.recover_size * 1024 * 1024 / 10 * 9 : 0;
	const long long step = (destroyed_size - wanted) / 16;
	long long *sizes = XCALLOC(mushstate.db_top + 1, sizeof(long long), "sizes");

	/* The last place is for the owners who do not exist any more */
	for (int i = 0; i < copies_count; i++)
	{
		sizes[Good_dbref(copies[i].owner) ? copies[i].owner : mushstate.db_top] += copies[i].label ? 0 : disk_size(copies[i].size);
	}

	while (destroyed_size > wanted)
	{
		int biggest = 0;
		long long second = 0, start = 0;

		for (int i = 1; i <= mushstate.db_top; i++)
		{
			biggest = (sizes[i] > sizes[biggest]) ? i : biggest;
		}

		for (int i = 0; i <= mushstate.db_top; i++)
		{
			second = (i != biggest && sizes[i] > second) ? sizes[i] : second;
		}

		/* At least a part of what must go, so that owners with the same size do not take a turn for each copy */
		start = sizes[biggest];

		/* The oldest ones are at the end */
		qsort(copies, copies_count, sizeof(OBJECT_COPY), compare_copies);

		for (int i = copies_count - 1; i >= 0 && destroyed_size > wanted && (sizes[biggest] >= second || start - sizes[biggest] < step); i--)
		{
			const int owner = Good_dbref(copies[i].owner) ? copies[i].owner : mushstate.db_top;

			if (!copies[i].label && owner == biggest)
			{
				/* The copy that takes this place comes after it: it was already seen */
				sizes[owner] -= disk_size(copies[i].size);
				delete_copy(i);
			}
		}
	}

	XFREE(sizes);
}

/** @brief Delete the copies that are too old, those over the size, and the snapshots without object */
void object_copies_check(void)
{
	const time_t oldest = time(NULL) - (time_t)((mushconf.recover_days > 0) ? mushconf.recover_days : 0) * 86400;

	if (mushstate.standalone)
	{
		return;
	}

	for (int i = copies_count - 1; i >= 0; i--)
	{
		if (!copies[i].label && (copies[i].date < oldest || mushconf.recover_days <= 0))
		{
			delete_copy(i);
		}
	}

	if (destroyed_size > (long long)mushconf.recover_size * 1024 * 1024)
	{
		delete_biggest();
	}

	/* The snapshots of a destroyed object stay for as long as it can come back */
	for (int i = copies_count - 1; i >= 0; i--)
	{
		if (copies[i].label && !is_same_object(&copies[i]) && !was_destroyed(&copies[i]))
		{
			delete_copy(i);
		}
	}
}

/** @brief Read what the copies are, when the server starts */
void object_copies_load(void)
{
	char *dir = copies_directory();
	DIR *d = opendir(dir);

	for (struct dirent *entry = d ? readdir(d) : NULL; entry; entry = readdir(d))
	{
		OBJECT_COPY copy = {0};
		struct stat st;

		if (strncmp(entry->d_name, "destroyed.", 10) && strncmp(entry->d_name, "snapshot.", 9))
		{
			continue;
		}

		char *path = XASPRINTF("path", "%s/%s", dir, entry->d_name);
		FILE *f = fopen(path, "r");
		bool ok = f && !fstat(fileno(f), &st) && flat4_read_head(f, &copy);

		if (f)
		{
			fclose(f);
		}

		if (ok)
		{
			/* The name of the file must be the one of its content */
			char *expected = copy_path(&copy);
			ok = !strcmp(expected, path);
			XFREE(expected);
		}

		if (ok)
		{
			copy.size = st.st_size;
			remember_copy(&copy);
		}
		else
		{
			log_write(LOG_PROBLEMS, "OBJ", "COPY", "%s is not the copy of an object: ignored", path);
			XFREE(copy.name);
			XFREE(copy.label);
		}

		XFREE(path);
	}

	if (d)
	{
		closedir(d);
	}

	XFREE(dir);
	object_copies_check();
}

/*
 * ---------------------------------------------------------------------------
 * Destroyed objects
 */

/** @brief Keep a copy of an object that will be destroyed */
void keep_destroyed(dbref obj)
{
	OBJECT_COPY copy = {.object = obj, .date = time(NULL), .room_date = isExit(obj) ? room_destroyed : 0};

	if (mushstate.standalone || mushconf.recover_days <= 0 || !Good_obj(obj) || (isPlayer(obj) && Guest(obj)))
	{
		return;
	}

	/* The same number can be destroyed twice in a second */
	for (int i = 0; i < copies_count; i++)
	{
		if (!copies[i].label && copies[i].object == obj && copies[i].date >= copy.date)
		{
			copy.date = copies[i].date + 1;
		}
	}

	if (isRoom(obj))
	{
		room_destroyed = copy.date;
	}

	write_copy(&copy);

	if (destroyed_size > (long long)mushconf.recover_size * 1024 * 1024)
	{
		delete_biggest();
	}
}

/** @brief The exits that will be destroyed are not those of the last room any more */
void keep_destroyed_end(void)
{
	room_destroyed = 0;
}

/**
 * @brief Find the object that a copy names by its number
 *
 * @param copy   Copy
 * @param target New number of the object of this copy
 * @param ref    Number to check
 * @return The object, or NOTHING if it does not exist any more
 */
static dbref still_there(const OBJECT_COPY *copy, dbref target, dbref ref)
{
	return (ref == copy->object) ? target : (Good_obj(ref) && !Going(ref) && CreateTime(ref) <= copy->date) ? ref : NOTHING;
}

/**
 * @brief Take a number for the object that comes back: the one that it had if possible
 *
 * @return Number, or NOTHING if the database cannot grow
 */
static dbref take_number(dbref wanted)
{
	if (wanted >= mushstate.db_top && wanted + 1 < mushconf.building_limit)
	{
		const dbref top = mushstate.db_top;

		/* The server forgets the numbers at the end of the database, if they are free */
		db_grow(wanted + 1);

		for (dbref i = wanted - 1; i >= top; i--)
		{
			s_Link(i, mushstate.freelist);
			mushstate.freelist = i;
		}

		return wanted;
	}

	if (Good_dbref(wanted) && IS_CLEAN(wanted))
	{
		if (mushstate.freelist == wanted)
		{
			mushstate.freelist = Link(wanted);
			return wanted;
		}

		for (dbref i = mushstate.freelist; Good_dbref(i) && IS_CLEAN(i); i = Link(i))
		{
			if (Link(i) == wanted)
			{
				s_Link(i, Link(wanted));
				break;
			}
		}

		return wanted;
	}

	return (mushstate.db_top + 1 >= mushconf.building_limit && mushstate.freelist == NOTHING) ? NOTHING : free_number();
}

/**
 * @brief Repair the attributes of an object that came back: their owners, and the lists that are also in memory
 *
 * @param player Who asked for it
 * @param target Object
 * @param copy   Its copy
 */
static void repair_attributes(dbref player, dbref target, const OBJECT_COPY *copy)
{
	char *list = NULL, *text = XMALLOC(LBUF_SIZE, "text");

	atr_push();

	for (int number = atr_head(target, &list); number; number = atr_next(&list))
	{
		dbref owner = NOTHING;
		int flags = 0, len = 0;
		ATTR *ap = atr_num(number);

		text = atr_get_str(text, target, number, &owner, &flags, &len);

		const dbref right = still_there(copy, target, owner);

		if (right != owner)
		{
			atr_set_owner(target, number, Good_obj(right) ? right : Owner(target));
		}

		if (ap && (number == A_FORWARDLIST || number == A_PROPDIR))
		{
			(*ap->check)(0, player, target, number, text);
		}
	}

	atr_pop();
	XFREE(text);
	atr_clr(target, A_SEMAPHORE);
	atr_clr(target, A_DESTROYER);
}

/** @brief Give back its names to a player. An alias that another player took is lost */
static void restore_player_names(dbref target)
{
	dbref owner = NOTHING;
	int flags = 0, len = 0;
	char *next = NULL, *aliases = atr_get(target, A_ALIAS, &owner, &flags, &len);
	char *kept = XMALLOC(LBUF_SIZE, "kept"), *end = kept;

	add_player_name(target, Name(target));

	for (char *alias = strtok_r(aliases, ";", &next); alias; alias = strtok_r(NULL, ";", &next))
	{
		if (lookup_player(NOTHING, alias, 0) == NOTHING)
		{
			add_player_name(target, alias);

			if (end != kept)
			{
				XSAFELBCHR(';', kept, &end);
			}

			XSAFELBSTR(alias, kept, &end);
		}
	}

	if (*kept)
	{
		atr_add(target, A_ALIAS, kept, owner, flags);
	}
	else
	{
		atr_clr(target, A_ALIAS);
	}

	XFREE(kept);
	XFREE(aliases);
}

/**
 * @brief Choose where an object comes back. An exit needs a room
 *
 * @param player Who asked for it
 * @param target New number of the object
 * @param copy   Its copy
 */
static dbref choose_place(dbref player, dbref target, const OBJECT_COPY *copy)
{
	const dbref place = still_there(copy, target, copy->place);

	if (copy->type == TYPE_EXIT)
	{
		return (Good_obj(place) && Has_exits(place)) ? place : Has_exits(Location(player)) ? Location(player) : NOTHING;
	}

	if (Good_obj(place) && Has_contents(place) && place != target)
	{
		return place;
	}

	return (copy->type == TYPE_PLAYER) ? new_home(target) : player;
}

/**
 * @brief Correct the fields of an object that came back
 *
 * @param player Who asked for it
 * @param target Object, as it was in its copy
 * @param copy   Its copy
 * @param room   Where to put an exit, or NOTHING to choose
 */
static void repair_object(dbref player, dbref target, const OBJECT_COPY *copy, dbref room)
{
	const dbref owner = still_there(copy, target, Owner(target));
	const dbref destination = Location(target);
	int price = 0, quota = 0;

	s_Flags(target, Flags(target) & ~GOING);
	s_Flags2(target, Flags2(target) & ~CONNECTED);
	s_Flags3(target, Flags3(target) & ~HAS_REDIRECT);
	s_Owner(target, (Good_obj(owner) && isPlayer(owner)) ? owner : Owner(player));
	s_Parent(target, still_there(copy, target, Parent(target)));
	s_Zone(target, still_there(copy, target, Zone(target)));
	s_Link(target, still_there(copy, target, Link(target)));
	s_Location(target, NOTHING);
	s_Contents(target, NOTHING);
	s_Exits(target, NOTHING);
	s_Next(target, NOTHING);

	if (target != copy->object)
	{
		/* It is another object for those who note the number and the date */
		s_Created(target);
	}

	repair_attributes(player, target, copy);

	switch (copy->type)
	{
	case TYPE_EXIT:
		room = (room == NOTHING) ? choose_place(player, target, copy) : room;
		s_Location(target, (destination < 0) ? destination : still_there(copy, target, destination));
		s_Exits(target, room);
		s_Next(target, Exits(room));
		s_Exits(room, target);
		break;

	case TYPE_ROOM:
		s_Location(target, (destination < 0) ? destination : still_there(copy, target, destination));
		break;

	default:
		if (!Good_home(Link(target)) || Link(target) == target)
		{
			s_Home(target, new_home(target));
		}

		move_object(target, choose_place(player, target, copy));
	}

	if (copy->type == TYPE_PLAYER)
	{
		restore_player_names(target);
	}

	/* Its owner had their money and their quota back */
	if (Owner(target) != target)
	{
		object_price(target, &price, &quota);
		payfees(Owner(target), price, quota, copy->type);
	}

	if (copy->type == TYPE_PLAYER && mushconf.quotas)
	{
		/* Their objects are now those of somebody else */
		fix_remaining_quota(target);
	}
}

/**
 * @brief Can this name be the one of the object? Tells why not
 *
 * @param player Who asked for it
 * @param type   Type of the object
 * @param name   Name
 */
static bool check_name(dbref player, int type, char *name)
{
	if (type != TYPE_PLAYER)
	{
		if (ok_name(name) && (type != TYPE_EXIT || ok_exit_name(name)))
		{
			return true;
		}
	}
	else if (lookup_player(NOTHING, name, 0) != NOTHING)
	{
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "The name %s is already taken. Give another one after an equal sign.", name);
		return false;
	}
	else if (ok_player_name(name) && badname_check(name))
	{
		return true;
	}

	notify(player, "This name is not valid. Give another one after an equal sign.");
	return false;
}

/**
 * @brief Give back a destroyed object
 *
 * @param player Who asked for it
 * @param which  Its copy
 * @param name   New name, or an empty text
 * @param room   Where to put an exit, or NOTHING to choose
 * @return Its number, or NOTHING
 */
static dbref recover_object(dbref player, int which, char *name, dbref room)
{
	const OBJECT_COPY copy = copies[which];
	char *new_name = XSTRDUP(*name ? name : copy.name, "new_name");
	dbref target = NOTHING;
	FILE *f = NULL;

	if (((*name || copy.type == TYPE_PLAYER) && !check_name(player, copy.type, new_name)))
	{
		XFREE(new_name);
		return NOTHING;
	}

	if (copy.type == TYPE_EXIT && room == NOTHING && choose_place(player, NOTHING, &copy) == NOTHING)
	{
		notify(player, "The room of this exit does not exist any more. Go in another room first.");
	}
	else if (!(f = open_copy(&copy)) || !flat4_check(f))
	{
		notify(player, "The copy of this object is damaged.");
	}
	else if ((target = take_number(copy.object)) == NOTHING)
	{
		notify(player, "The database building limit has been reached.");
	}
	else if (!flat4_read_copy(f, target, NULL, NULL))
	{
		notify(player, "The copy of this object is damaged.");
		make_garbage(target);
		target = NOTHING;
	}
	else if (!God(player) && (still_there(&copy, target, Owner(target)) == GOD || flags_need_god(target) || powers_need_god(target)))
	{
		/* Who cannot give it cannot give it back */
		notify(player, "Only #1 can recover it: it is an object of #1, or it has a flag or a power that only #1 gives.");
		make_garbage(target);
		target = NOTHING;
	}

	if (f)
	{
		fclose(f);
	}

	if (target != NOTHING)
	{
		s_Name(target, new_name);
		repair_object(player, target, &copy, room);
		delete_copy(which);

		for (MODULE *mp = mushstate.modules_list; mp != NULL; mp = mp->next)
		{
			if (mp->create_obj)
			{
				(*(mp->create_obj))(player, target);
			}

			if (mp->create_player && isPlayer(target))
			{
				(*(mp->create_player))(player, target, Robot(target), 0);
			}
		}

		if (!isPlayer(target))
		{
			run_event(player, "OBJECT`CREATE", "#%d\n", target);
		}

		log_write(LOG_WIZARD, "WIZ", "RECOV", "%s(#%d) recovered %s(#%d), which was #%d", PureName(player), player, PureName(target), target, copy.object);
	}

	XFREE(new_name);
	return target;
}

/**
 * @brief Find the copy of a destroyed object
 *
 * @param what `#number` for the last one that had it, or `#number:date`
 * @return Its place, or -1
 */
static int find_destroyed(const char *what)
{
	int object = 0, used = 0, found = -1;
	long long date = 0;

	if (sscanf(what, "#%9d%n", &object, &used) != 1)
	{
		return -1;
	}

	const bool exact = what[used] == ':';

	if (exact)
	{
		char extra = 0;

		if (sscanf(what + used, ":%18lld%c", &date, &extra) != 1)
		{
			return -1;
		}
	}
	else if (what[used])
	{
		return -1;
	}

	for (int i = 0; i < copies_count; i++)
	{
		if (!copies[i].label && copies[i].object == object && (exact ? copies[i].date == date : (found < 0 || copies[i].date > copies[found].date)))
		{
			found = i;
		}
	}

	return found;
}

/** @brief Write a date for the lists */
static void write_date(char *buff, size_t size, time_t date)
{
	struct tm tm;

	XSTRNCPY(buff, "?", size);

	if (localtime_r(&date, &tm))
	{
		strftime(buff, size, "%Y-%m-%d %H:%M:%S", &tm);
	}
}

/**
 * @brief List the destroyed objects, the last one first
 *
 * @param player  Who asks
 * @param pattern Name, with wildcards, or an empty text
 * @param owner   Their owner, or NOTHING
 */
static void list_destroyed(dbref player, char *pattern, dbref owner)
{
	int shown = 0, count = 0;

	qsort(copies, copies_count, sizeof(OBJECT_COPY), compare_copies);

	for (int i = 0; i < copies_count; i++)
	{
		const OBJECT_COPY *copy = &copies[i];
		char date[SBUF_SIZE], number[SBUF_SIZE];

		if (copy->label || (owner != NOTHING && copy->owner != owner))
		{
			continue;
		}

		char *plain = ansi_strip_ansi(copy->name);
		const bool wanted = !*pattern || quick_wild(pattern, plain);

		if (wanted && count++ < COPIES_SHOWN)
		{
			char *who = (Good_obj(copy->owner) && isPlayer(copy->owner) && CreateTime(copy->owner) <= copy->date) ? XSTRDUP(PureName(copy->owner), "who") : XASPRINTF("who", "#%d", copy->owner);
			snprintf(number, sizeof(number), "#%d", copy->object);

			if (&copies[find_destroyed(number)] != copy)
			{
				/* The number alone is for the last object that had it */
				snprintf(number, sizeof(number), "#%d:%lld", copy->object, (long long)copy->date);
			}

			if (!shown++)
			{
				notify(player, "Destroyed            Type    Owner             Object");
			}

			write_date(date, sizeof(date), copy->date);
			notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%-19s  %-6s  %-16.16s  %s %s", date, object_types[copy->type].name, who, number, plain);
			XFREE(who);
		}

		XFREE(plain);
	}

	if (count > shown)
	{
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "And %d older ones. Give a name, with wildcards, to see less of them.", count - shown);
	}

	notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%d object%s to recover.", count, count == 1 ? "" : "s");
}

/**
 * @brief Forget destroyed objects: \@recover/purge
 *
 * @param player Who asks
 * @param what   Object, or `all`
 */
static void purge_destroyed(dbref player, const char *what)
{
	const bool all = !strcasecmp(what, "all");
	const int which = all ? -1 : find_destroyed(what);
	int count = 0;

	for (int i = copies_count - 1; i >= 0; i--)
	{
		if (i == which || (all && !copies[i].label))
		{
			delete_copy(i);
			count++;
		}
	}

	object_copies_check();
	log_write(LOG_WIZARD, "WIZ", "RECOV", "%s(#%d) purged %d copies of destroyed objects", PureName(player), player, count);
	notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%d object%s cannot be recovered any more.", count, count == 1 ? "" : "s");
}

/**
 * @brief \@recover: list the destroyed objects, or give one back
 *
 * @param player Who asks
 * @param cause  Not used
 * @param key    RECOVER_LIST or RECOVER_PURGE
 * @param what   Object, or name for the list
 * @param arg    New name, or owner for the list
 */
void do_recover(dbref player, dbref cause, int key, char *what, char *arg)
{
	int which = -1;

	object_copies_check();

	if (mushconf.recover_days <= 0 && !copies_count)
	{
		notify(player, "This game does not keep the destroyed objects.");
		return;
	}

	if ((key & RECOVER_LIST) || !*what)
	{
		const dbref owner = *arg ? lookup_player(player, arg, 1) : NOTHING;

		if (*arg && owner == NOTHING)
		{
			notify(player, "I couldn't find that player.");
			return;
		}

		list_destroyed(player, what, owner);
		return;
	}

	if (key & RECOVER_PURGE)
	{
		purge_destroyed(player, what);
		return;
	}

	if ((which = find_destroyed(what)) < 0)
	{
		notify(player, "There is no such object to recover. '@recover' alone lists them.");
		return;
	}

	const OBJECT_COPY copy = copies[which];
	const dbref target = recover_object(player, which, arg, NOTHING);
	int exits = 0;

	if (target == NOTHING)
	{
		return;
	}

	/* A room comes back with the exits that were destroyed with it */
	for (int i = copies_count - 1; i >= 0 && copy.type == TYPE_ROOM; i--)
	{
		if (!copies[i].label && copies[i].type == TYPE_EXIT && copies[i].place == copy.object && copies[i].room_date == copy.date)
		{
			exits += recover_object(player, i, "", target) != NOTHING;
		}
	}

	char *shown = unparse_object(player, target, 0);
	notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Recovered: %s", shown);
	XFREE(shown);

	if (target != copy.object)
	{
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Another object has its old number, #%d: correct what still uses it.", copy.object);
	}

	if (exits)
	{
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "With %d exit%s.", exits, exits == 1 ? "" : "s");
	}
}

/*
 * ---------------------------------------------------------------------------
 * Snapshots
 */

/** What \@snapshot/load and \@snapshot/compare do */
typedef struct
{
	dbref player;
	dbref thing;
	bool change;	 /*!< Change the object, or only tell */
	bool *in_copy;	 /*!< Attributes of the snapshot */
	int size;		 /*!< Size of this table */
	int changed;
	int refused;	 /*!< Attributes that the player cannot change */
} LOADING;

/** @brief Find a snapshot of an object, or -1 */
static int find_snapshot(dbref thing, const char *label)
{
	for (int i = 0; i < copies_count; i++)
	{
		if (copies[i].label && is_same_object(&copies[i]) && copies[i].object == thing && !strcasecmp(copies[i].label, label))
		{
			return i;
		}
	}

	return -1;
}

/**
 * @brief Can the player give this attribute to the object, or take it away?
 *
 * @param ap    Attribute
 * @param flags Its flags on the object, and those that it will have
 */
static bool can_change(const LOADING *l, const ATTR *ap, int flags)
{
	const bool ordinary = !(ap->flags & (AF_INTERNAL | AF_CONST)) && (!(ap->flags & AF_NOCMD) || (ap->flags & AF_IS_LOCK));

	return ordinary && (God(l->player) || (!Constant_Attrs(l->thing) && !(flags & AF_GOD))) && Write_attr(l->player, l->thing, ap, flags);
}

/** @brief Tell what happens to an attribute */
static void tell_attribute(LOADING *l, const ATTR *ap, const char *what)
{
	l->changed++;

	if (!l->change || !Quiet(l->player))
	{
		notify_check(l->player, l->player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "  %-9s %s", what, ap->name);
	}
}

/**
 * @brief Give an attribute of a snapshot to the object, if it is not the same
 *
 * @param data   LOADING
 * @param number Attribute
 * @param flags  Its flags in the snapshot
 * @param text   Its text
 */
static void load_attribute(void *data, int number, int flags, const char *text)
{
	LOADING *l = data;
	const ATTR *ap = atr_num(number);
	dbref owner = NOTHING;
	int now = 0, len = 0;

	if (!ap)
	{
		return;
	}

	if (number < l->size)
	{
		l->in_copy[number] = true;
	}

	char *old = atr_get(l->thing, number, &owner, &now, &len);
	const bool there = atr_get_info(l->thing, number, &owner, &now);

	if (!there || strcmp(old, text) || (now & ~AF_DIRTY) != (flags & ~AF_DIRTY))
	{
		if (!can_change(l, ap, (there ? now : 0) | flags))
		{
			l->refused++;
		}
		else
		{
			tell_attribute(l, ap, there ? "Changed" : "Added");

			if (l->change)
			{
				char *copy = XSTRDUP(text, "copy");

				if (number == A_FORWARDLIST || number == A_PROPDIR)
				{
					(*ap->check)(0, l->player, l->thing, number, copy);
				}

				atr_add(l->thing, number, copy, Owner(l->thing), flags);
				XFREE(copy);
			}
		}
	}

	XFREE(old);
}

/**
 * @brief Give back to an object the attributes and the locks of a snapshot, or tell what would change
 *
 * @param player Who asks
 * @param thing  Object
 * @param which  Snapshot
 * @param change Change the object
 */
static void load_snapshot(dbref player, dbref thing, int which, bool change)
{
	LOADING l = {.player = player, .thing = thing, .change = change, .size = anum_alc_top + 1};
	const int could_hear = Hearer(thing);
	char *list = NULL;
	FILE *f = open_copy(&copies[which]);

	if (!f || !flat4_check(f))
	{
		notify(player, "This snapshot is damaged.");

		if (f)
		{
			fclose(f);
		}

		return;
	}

	l.in_copy = XCALLOC(l.size, sizeof(bool), "in_copy");
	flat4_read_copy(f, NOTHING, load_attribute, &l);
	fclose(f);
	atr_push();

	/* Those that the object did not have. An attribute over the size of the table is in the snapshot */
	for (int number = atr_head(thing, &list); number; number = atr_next(&list))
	{
		const ATTR *ap = atr_num(number);
		dbref owner = NOTHING;
		int flags = 0;

		if (!ap || (ap->flags & AF_INTERNAL) || number >= l.size || l.in_copy[number] || !atr_get_info(thing, number, &owner, &flags))
		{
			continue;
		}

		if (!can_change(&l, ap, flags))
		{
			l.refused++;
			continue;
		}

		tell_attribute(&l, ap, "Removed");

		if (change)
		{
			atr_clr(thing, number);
		}
	}

	atr_pop();
	XFREE(l.in_copy);

	if (change)
	{
		handle_ears(thing, could_hear, Hearer(thing));
	}

	if (l.refused)
	{
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "You cannot change %d other attribute%s.", l.refused, l.refused == 1 ? "" : "s");
	}

	notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%d attribute%s %s.", l.changed, l.changed == 1 ? "" : "s", change ? "restored" : "would change");
}

/**
 * @brief List the snapshots of an object, or all those that the player controls
 *
 * @param player Who asks
 * @param thing  Object, or NOTHING
 */
static void list_snapshots(dbref player, dbref thing)
{
	int count = 0;

	qsort(copies, copies_count, sizeof(OBJECT_COPY), compare_copies);

	for (int i = 0; i < copies_count; i++)
	{
		const OBJECT_COPY *copy = &copies[i];
		char date[SBUF_SIZE];

		if (!copy->label || !is_same_object(copy) || (thing != NOTHING ? copy->object != thing : !Controls(player, copy->object)))
		{
			continue;
		}

		if (count++ < COPIES_SHOWN)
		{
			write_date(date, sizeof(date), copy->date);
			notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%-19s  %-*s  %s(#%d)", date, LABEL_SIZE, copy->label, PureName(copy->object), copy->object);
		}
	}

	notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%d snapshot%s.", count, count == 1 ? "" : "s");
}

/**
 * @brief Check the name of a snapshot, that is a part of the name of a file
 *
 * @param label Name. It becomes lower case
 */
static bool check_label(char *label)
{
	for (char *s = label; *s; s++)
	{
		*s = tolower((unsigned char)*s);

		if (!isascii((unsigned char)*s) || (!isalnum((unsigned char)*s) && *s != '-' && *s != '_'))
		{
			return false;
		}
	}

	return *label && strlen(label) < LABEL_SIZE;
}

/**
 * @brief Make a snapshot of an object
 *
 * @param player Who asks
 * @param thing  Object
 * @param label  Its name, or an empty text for the date
 */
static void make_snapshot(dbref player, dbref thing, char *label)
{
	OBJECT_COPY copy = {.object = thing, .date = time(NULL)};
	char date[SBUF_SIZE] = "";
	int count = 0;

	if (!*label)
	{
		struct tm tm;

		if (localtime_r(&copy.date, &tm))
		{
			strftime(date, sizeof(date), "%Y%m%d-%H%M%S", &tm);
		}

		label = date;
	}

	if (find_snapshot(thing, label) >= 0)
	{
		notify(player, "This object already has a snapshot with this name. Delete it first, or choose another name.");
		return;
	}

	for (int i = 0; i < copies_count; i++)
	{
		count += copies[i].label && is_same_object(&copies[i]) && Owner(copies[i].object) == Owner(thing);
	}

	if (!Wizard(player) && count >= mushconf.snapshot_limit)
	{
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "The objects of a player can have %d snapshots. Delete one first.", mushconf.snapshot_limit);
		return;
	}

	copy.label = label;

	if (!write_copy(&copy))
	{
		notify(player, "The snapshot could not be written.");
		return;
	}

	notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Snapshot %s of %s(#%d) made.", label, PureName(thing), thing);
}

/**
 * @brief \@snapshot: keep the attributes and the locks of an object, and give them back
 *
 * @param player Who asks
 * @param cause  Not used
 * @param key    SNAPSHOT_LIST, SNAPSHOT_LOAD, SNAPSHOT_COMPARE or SNAPSHOT_DELETE
 * @param what   Object
 * @param label  Name of the snapshot
 */
void do_snapshot(dbref player, dbref cause, int key, char *what, char *label)
{
	dbref thing = NOTHING;
	int which = -1;

	if ((key & SNAPSHOT_LIST) && !*what)
	{
		list_snapshots(player, NOTHING);
		return;
	}

	if ((thing = match_controlled(player, what)) == NOTHING)
	{
		return;
	}

	if (key & SNAPSHOT_LIST)
	{
		list_snapshots(player, thing);
		return;
	}

	if ((*label || key) && !check_label(label))
	{
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "The name of a snapshot has 1 to %d letters without accents, digits, - or _.", LABEL_SIZE - 1);
		return;
	}

	if (!key)
	{
		make_snapshot(player, thing, label);
		return;
	}

	if ((which = find_snapshot(thing, label)) < 0)
	{
		notify(player, "This object has no snapshot with this name.");
		return;
	}

	if (key & SNAPSHOT_DELETE)
	{
		delete_copy(which);
		notify(player, "Snapshot deleted.");
		return;
	}

	load_snapshot(player, thing, which, (key & SNAPSHOT_LOAD) != 0);
}

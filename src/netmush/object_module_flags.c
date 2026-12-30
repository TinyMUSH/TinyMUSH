/**
 * @file object_module_flags.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Flags and powers of the modules
 * @ingroup object
 * @version 4.0
 *
 * They have their own words in the objects, apart from those of the server. A module declares names, and the
 * server chooses the bits. These bits can be others the next time, so the database and the flatfile only
 * know the names. What belongs to a module that is not loaded is kept, but nobody sees it.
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

#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MOST_BITS 32		/*!< In a word */
#define RECORD_KEY "flags"	/*!< Key of the only record of DBTYPE_MODULEFLAGS */
#define RECORD_START "1\n"	/*!< Version of its text */
#define SEED_USE_SQL 1		/*!< Place of use_sql in the powers */

/** What the entries of the server do not have */
typedef struct
{
	const char *module;
	bool loaded;
	bool access; /*!< flag_access or power_access already chose who can set it */
} OWNER;

/* Those of the modules of TinyMUSH always exist, for the bits of the older databases and for the configuration */
static FLAGENT module_flags[MOST_BITS] = {{"PLAYER_MAILS", 1, '`', FLAG_MODULE, CA_GOD | CA_NO_DECOMP, NULL}};
static OWNER flag_owners[MOST_BITS] = {{"mail", false, false}};
static int flag_count = 1;

static POWERENT module_powers[MOST_BITS] = {{"comm_all", 1, POWER_MODULE, 0, NULL}, {"use_sql", 1 << SEED_USE_SQL, POWER_MODULE, 0, NULL}};
static OWNER power_owners[MOST_BITS] = {{"comsys", false, false}, {"sql", false, false}};
static int power_count = 2;

static bool dirty = false; /*!< The record must be written */

/* The names written without their module, as before v4.0.0.1311: an older server can read them */
#define SEED_FLAGS 1
#define SEED_POWERS 2

/** @brief Add the first ones to the hash table of the flags */
void init_module_flags(void)
{
	module_flags[0].handler = flag_handler(CA_GOD);
	hashadd((char *)module_flags[0].flagname, (int *)&module_flags[0], &mushstate.flags_htab, 0);
}

/** @brief Add the first ones to the hash table of the powers */
void init_module_powers(void)
{
	module_powers[0].handler = power_handler(CA_WIZARD);
	module_powers[SEED_USE_SQL].handler = power_handler(CA_GOD);

	for (int i = 0; i < SEED_POWERS; i++)
	{
		hashadd((char *)module_powers[i].powername, (int *)&module_powers[i], &mushstate.powers_htab, 0);
	}

	hashadd((char *)OLD_USE_SQL, (int *)&module_powers[SEED_USE_SQL], &mushstate.powers_htab, HASH_ALIAS);
}

/** @brief The next flag of a module that is loaded, after one of the server or of a module. NULL at the end */
FLAGENT *next_module_flag(const FLAGENT *fp)
{
	for (int i = (fp->flagflag & FLAG_MODULE) ? (int)(fp - module_flags) + 1 : 0; i < flag_count; i++)
	{
		if (flag_owners[i].loaded)
		{
			return &module_flags[i];
		}
	}

	return NULL;
}

/** @brief The same for the powers */
POWERENT *next_module_power(const POWERENT *fp)
{
	for (int i = (fp->powerpower & POWER_MODULE) ? (int)(fp - module_powers) + 1 : 0; i < power_count; i++)
	{
		if (power_owners[i].loaded)
		{
			return &module_powers[i];
		}
	}

	return NULL;
}

/** @brief Is the module of this flag loaded? Always true for those of the server */
bool module_flag_is_loaded(const FLAGENT *fp)
{
	return !(fp->flagflag & FLAG_MODULE) || flag_owners[fp - module_flags].loaded;
}

/** @brief Is the module of this power loaded? Always true for those of the server */
bool module_power_is_loaded(const POWERENT *fp)
{
	return !(fp->powerpower & POWER_MODULE) || power_owners[fp - module_powers].loaded;
}

/** @brief flag_access can come before the module: it must not change this choice */
void module_flag_has_access(const FLAGENT *fp)
{
	if (fp->flagflag & FLAG_MODULE)
	{
		flag_owners[fp - module_flags].access = true;
	}
}

/** @brief Remember that the configuration chose who can set the power of a module */
void module_power_has_access(const POWERENT *fp)
{
	if (fp->powerpower & POWER_MODULE)
	{
		power_owners[fp - module_powers].access = true;
	}
}

/** @brief Tell if a player has the power of the module sql, for the permission sql_ok */
bool can_use_sql(dbref player)
{
	return (Module_powers(player) & module_powers[SEED_USE_SQL].powervalue) != 0;
}

/**
 * @brief Change the flags of the modules of an object
 *
 * @param thing Object
 * @param flags Flags
 */
void s_Module_flags(dbref thing, FLAG flags)
{
	dirty = dirty || flags != db[thing].module_flags;
	db[thing].module_flags = flags;
}

/**
 * @brief Change the powers of the modules of an object
 *
 * @param thing  Object
 * @param powers Powers
 */
void s_Module_powers(dbref thing, POWER powers)
{
	dirty = dirty || powers != db[thing].module_powers;
	db[thing].module_powers = powers;
}

/**
 * @brief Set or clear a flag of a module, for this module
 *
 * @param thing Object
 * @param flag  Flag, as it was registered
 * @param on    Set it, and do not clear it
 */
void set_module_flag(dbref thing, const MODULE_FLAG *flag, bool on)
{
	s_Module_flags(thing, on ? (Module_flags(thing) | flag->bit) : (Module_flags(thing) & ~flag->bit));
}

/**
 * @brief Tell if the name of a module, or of one of its flags or powers, can go in a record and in a flatfile
 *
 * @param name       Name
 * @param wrong_case Test of a letter that is not accepted: islower() or isupper()
 */
static bool is_name(const char *name, int (*wrong_case)(int))
{
	size_t size = 0;

	for (; name && name[size]; size++)
	{
		unsigned char c = (unsigned char)name[size];

		if (c >= 128 || (!isalnum(c) && c != '_') || (wrong_case && wrong_case(c)))
		{
			return false;
		}
	}

	return size > 0 && size < SBUF_SIZE;
}

/**
 * @brief Find a flag of a module, or add its name. Returns its place, or -1 if there is no more room
 *
 * @param module Name of the module
 * @param name   Name
 */
static int find_flag_place(const char *module, const char *name)
{
	for (int i = 0; i < flag_count; i++)
	{
		if (!strcmp(flag_owners[i].module, module) && !strcmp(module_flags[i].flagname, name))
		{
			return i;
		}
	}

	if (flag_count == MOST_BITS)
	{
		return -1;
	}

	module_flags[flag_count] = (FLAGENT){XSTRDUP(name, "name"), (int)(1U << flag_count), 0, FLAG_MODULE, CA_GOD, flag_handler(CA_GOD)};
	flag_owners[flag_count] = (OWNER){.module = XSTRDUP(module, "module")};
	return flag_count++;
}

/**
 * @brief The same for the powers
 *
 * @param module Name of the module
 * @param name   Name
 */
static int find_power_place(const char *module, const char *name)
{
	for (int i = 0; i < power_count; i++)
	{
		if (!strcmp(power_owners[i].module, module) && !strcmp(module_powers[i].powername, name))
		{
			return i;
		}
	}

	if (power_count == MOST_BITS)
	{
		return -1;
	}

	module_powers[power_count] = (POWERENT){XSTRDUP(name, "name"), (int)(1U << power_count), POWER_MODULE, CA_GOD, power_handler(CA_GOD)};
	power_owners[power_count] = (OWNER){.module = XSTRDUP(module, "module")};
	return power_count++;
}

/**
 * @brief Say why a flag or a power of a module does not exist
 *
 * @param module Name of the module
 * @param kind   `flag` or `power`
 * @param name   Name
 * @param reason Why
 */
static void log_refused(const char *module, const char *kind, const char *name, const char *reason)
{
	log_write(LOG_ALWAYS, "MOD", "FLAG", "Module %s: %s %s refused: %s", module, kind, name ? name : "", reason);
}

/** @brief Tell if a letter already means a flag or a type of object */
static bool is_letter_used(char letter)
{
	for (int type = 0; type < 8; type++)
	{
		if (object_types[type].name && object_types[type].lett == letter)
		{
			return true;
		}
	}

	for (const FLAGENT *fp = next_flag(NULL); fp; fp = next_flag(fp))
	{
		if (fp->flaglett == letter)
		{
			return true;
		}
	}

	return false;
}

/**
 * @brief Add the flags of a module. Call it in its function init()
 *
 * @param module Name of the module
 * @param table  Flags. The server fills their bit, or lets 0 if it refuses one, and says why in the log
 * @return bool  true if it accepted them all
 */
bool register_flags(const char *module, MODULE_FLAG *table)
{
	bool good = true;

	for (MODULE_FLAG *flag = table; flag->name; flag++)
	{
		const FLAGENT *known = is_name(flag->name, islower) ? (FLAGENT *)hashfind((char *)flag->name, &mushstate.flags_htab) : NULL;
		const char *reason = NULL;
		int i = -1;

		flag->bit = 0;

		if (!is_name(module, NULL) || !is_name(flag->name, islower))
		{
			reason = "its name is not valid";
		}
		else if (known && (!(known->flagflag & FLAG_MODULE) || flag_owners[known - module_flags].loaded || strcmp(flag_owners[known - module_flags].module, module)))
		{
			reason = "this name is already used";
		}
		else if (flag->letter && (!isgraph((unsigned char)flag->letter) || is_letter_used(flag->letter)))
		{
			reason = "its letter is already used, or not valid";
		}
		else if ((i = find_flag_place(module, flag->name)) < 0)
		{
			reason = "the modules have too many flags";
		}

		if (reason)
		{
			log_refused(module, "flag", flag->name, reason);
			good = false;
			continue;
		}

		module_flags[i].flaglett = flag->letter;
		module_flags[i].listperm = flag->see;
		module_flags[i].handler = flag_owners[i].access ? module_flags[i].handler : flag_handler(flag->set);
		flag_owners[i].loaded = true;
		flag->bit = module_flags[i].flagvalue;

		if (!known)
		{
			hashadd((char *)module_flags[i].flagname, (int *)&module_flags[i], &mushstate.flags_htab, 0);
		}
	}

	return good;
}

/**
 * @brief Add the powers of a module, as register_flags()
 *
 * @param module Name of the module
 * @param table  Its powers
 */
bool register_powers(const char *module, MODULE_POWER *table)
{
	bool good = true;

	for (MODULE_POWER *power = table; power->name; power++)
	{
		const POWERENT *known = is_name(power->name, isupper) ? (POWERENT *)hashfind((char *)power->name, &mushstate.powers_htab) : NULL;
		const char *reason = NULL;
		int i = -1;

		power->bit = 0;

		if (!is_name(module, NULL) || !is_name(power->name, isupper))
		{
			reason = "its name is not valid";
		}
		else if (known && (!(known->powerpower & POWER_MODULE) || power_owners[known - module_powers].loaded || strcmp(power_owners[known - module_powers].module, module)))
		{
			reason = "this name is already used";
		}
		else if ((i = find_power_place(module, power->name)) < 0)
		{
			reason = "the modules have too many powers";
		}

		if (reason)
		{
			log_refused(module, "power", power->name, reason);
			good = false;
			continue;
		}

		module_powers[i].listperm = power->see;
		module_powers[i].handler = power_owners[i].access ? module_powers[i].handler : power_handler(power->set);
		power_owners[i].loaded = true;
		power->bit = module_powers[i].powervalue;

		if (!known)
		{
			hashadd((char *)module_powers[i].powername, (int *)&module_powers[i], &mushstate.powers_htab, 0);
		}
	}

	return good;
}

/** @brief Until v4.0.0.1309, three bits of the words of the server were for modules. Move them */
void move_old_module_bits(dbref thing)
{
	if (Flags2(thing) & OLD_PLAYER_MAILS)
	{
		s_Module_flags(thing, Module_flags(thing) | module_flags[0].flagvalue);
		s_Flags2(thing, Flags2(thing) & ~OLD_PLAYER_MAILS);
	}

	if (Powers(thing) & OLD_COMM_ALL)
	{
		s_Module_powers(thing, Module_powers(thing) | module_powers[0].powervalue);
		s_Powers(thing, Powers(thing) & ~OLD_COMM_ALL);
	}

	if (Powers2(thing) & OLD_USE_MODULE)
	{
		s_Module_powers(thing, Module_powers(thing) | module_powers[SEED_USE_SQL].powervalue);
		s_Powers2(thing, Powers2(thing) & ~OLD_USE_MODULE);
	}
}

/** @brief Second word of flags for the flatfile of TinyMUSH 3, which only has bits */
FLAG old_flags2(dbref thing)
{
	return Flags2(thing) | ((Module_flags(thing) & module_flags[0].flagvalue) ? OLD_PLAYER_MAILS : 0);
}

/** @brief First word of powers, the same way */
POWER old_powers(dbref thing)
{
	return Powers(thing) | ((Module_powers(thing) & module_powers[0].powervalue) ? OLD_COMM_ALL : 0);
}

/** @brief Second word of powers, the same way */
POWER old_powers2(dbref thing)
{
	return Powers2(thing) | (can_use_sql(thing) ? OLD_USE_MODULE : 0);
}

/**
 * @brief Name of a flag or of a power of an object in the flatfile, one after the other
 *
 * @param powers true for the powers
 * @param thing  Object
 * @param last   -1 at first, then what this function put there
 * @param buff   Receives "module:name", or the name alone for those that older versions know. MBUF_SIZE
 * @return bool  false at the end
 */
bool module_bit_name(bool powers, dbref thing, int *last, char *buff)
{
	unsigned int word = (unsigned int)(powers ? Module_powers(thing) : Module_flags(thing));

	for (int i = *last + 1; i < (powers ? power_count : flag_count); i++)
	{
		if (word & (1U << i))
		{
			const char *name = powers ? module_powers[i].powername : module_flags[i].flagname;
			const char *module = powers ? power_owners[i].module : flag_owners[i].module;
			bool seed = i < (powers ? SEED_POWERS : SEED_FLAGS);

			XSNPRINTF(buff, MBUF_SIZE, "%s%s%s", seed ? "" : module, seed ? "" : ":", name);
			*last = i;
			return true;
		}
	}

	return false;
}

/**
 * @brief Set a flag or a power from its name in the flatfile
 *
 * @param powers true for the powers
 * @param thing  Object
 * @param name   As module_bit_name() writes it. The module does not need to be loaded
 * @return bool  false if this is not such a name, or if there is no more room
 */
bool set_module_bit_name(bool powers, dbref thing, const char *name)
{
	char module[SBUF_SIZE], *p = NULL;
	const char *colon = strchr(name, ':');
	int i = -1;

	if (!colon)
	{
		for (i = powers ? SEED_POWERS - 1 : SEED_FLAGS - 1; i >= 0 && strcasecmp(powers ? module_powers[i].powername : module_flags[i].flagname, name); i--)
			;

		i = (powers && !strcasecmp(name, OLD_USE_SQL)) ? SEED_USE_SQL : i;
	}
	else if ((size_t)(colon - name) < sizeof(module))
	{
		XSNPRINTF(module, sizeof(module), "%.*s", (int)(colon - name), name);
		p = XSTRDUP(colon + 1, "p");

		if (is_name(module, NULL) && is_name(p, powers ? isupper : islower))
		{
			i = powers ? find_power_place(module, p) : find_flag_place(module, p);
		}

		XFREE(p);
	}

	if (i < 0)
	{
		return false;
	}

	if (powers)
	{
		s_Module_powers(thing, (POWER)((unsigned int)Module_powers(thing) | (1U << i)));
	}
	else
	{
		s_Module_flags(thing, (FLAG)((unsigned int)Module_flags(thing) | (1U << i)));
	}

	return true;
}

/** @brief Tell if the record must be written */
bool module_flags_changed(void)
{
	return dirty;
}

/** @brief The record must be written again: its last write failed */
void module_flags_set_dirty(void)
{
	dirty = true;
}

/**
 * @brief Write the record: the names, then the objects that have one of them. db_write() calls it
 *
 * @return bool false if it failed
 */
bool module_flags_write(void)
{
	char *text = NULL;
	size_t size = 0;
	unsigned int flags = 0, powers = 0;
	bool written = false;
	UDB_DATA key = {.dptr = RECORD_KEY, .dsize = sizeof(RECORD_KEY)}, data;

	if (!dirty && !mushstate.standalone)
	{
		return true;
	}

	for (dbref thing = 0; thing < mushstate.db_top; thing++)
	{
		flags |= (unsigned int)Module_flags(thing);
		powers |= (unsigned int)Module_powers(thing);
	}

	if (!flags && !powers)
	{
		db_del(key, DBTYPE_MODULEFLAGS);
		dirty = false;
		return true;
	}

	FILE *f = open_memstream(&text, &size);

	if (!f)
	{
		return false;
	}

	fputs(RECORD_START, f);

	for (int i = 0; i < MOST_BITS; i++)
	{
		if (flags & (1U << i))
		{
			fprintf(f, "f %d %s %s\n", i, flag_owners[i].module, module_flags[i].flagname);
		}

		if (powers & (1U << i))
		{
			fprintf(f, "p %d %s %s\n", i, power_owners[i].module, module_powers[i].powername);
		}
	}

	/* The date of creation: after a stay in an older version, this number can be another object */
	for (dbref thing = 0; thing < mushstate.db_top; thing++)
	{
		if ((Module_flags(thing) || Module_powers(thing)) && !isGarbage(thing))
		{
			fprintf(f, "o %d %x %x %lld\n", thing, (unsigned int)Module_flags(thing), (unsigned int)Module_powers(thing), (long long)CreateTime(thing));
		}
	}

	written = !ferror(f);

	if (fclose(f) == 0 && written)
	{
		data.dptr = text;
		data.dsize = (int)size;
		written = db_put(key, data, DBTYPE_MODULEFLAGS) == 0;
	}
	else
	{
		written = false;
	}

	free(text);
	dirty = !written;
	return written;
}

/**
 * @brief Bits of the record that this server gives to other places
 *
 * @param word   Bits of the record
 * @param places Place of each bit in this server
 */
static unsigned int translate_bits(unsigned int word, const int *places)
{
	unsigned int found = 0;

	for (int i = 0; i < MOST_BITS; i++)
	{
		if ((word & (1U << i)) && places[i] >= 0)
		{
			found |= 1U << places[i];
		}
	}

	return found;
}

/** @brief Read the record, after the objects, and move the bits of an older database. db_read() calls it */
void module_flags_read(void)
{
	UDB_DATA key = {.dptr = RECORD_KEY, .dsize = sizeof(RECORD_KEY)}, data = db_get(key, DBTYPE_MODULEFLAGS);
	int flag_places[MOST_BITS], power_places[MOST_BITS];
	bool first = true;

	for (int i = 0; i < MOST_BITS; i++)
	{
		flag_places[i] = power_places[i] = -1;
	}

	if (data.dptr)
	{
		char *text = XMALLOC((size_t)data.dsize + 1, "text"), *next = NULL;

		XMEMCPY(text, data.dptr, data.dsize);
		XFREE(data.dptr);

		for (char *line = strtok_r(text, "\n", &next); line; line = strtok_r(NULL, "\n", &next))
		{
			char kind = 0, module[SBUF_SIZE], name[SBUF_SIZE];
			unsigned int flags = 0, powers = 0;
			long long created = 0;
			int number = 0;
			bool good = first ? !strcmp(line, "1") : false;

			if (first)
			{
				first = false;
			}
			else if (sscanf(line, "o %d %x %x %lld", &number, &flags, &powers, &created) == 4)
			{
				good = true;

				if (Good_dbref(number) && !isGarbage(number) && (long long)CreateTime(number) == created)
				{
					db[number].module_flags = (FLAG)translate_bits(flags, flag_places);
					db[number].module_powers = (POWER)translate_bits(powers, power_places);
				}
			}
			else if (sscanf(line, "%c %d %63s %63s", &kind, &number, module, name) == 4 && number >= 0 && number < MOST_BITS && (kind == 'f' || kind == 'p') && is_name(module, NULL) && is_name(name, (kind == 'p') ? isupper : islower))
			{
				int *place = (kind == 'p') ? &power_places[number] : &flag_places[number];

				*place = (kind == 'p') ? find_power_place(module, name) : find_flag_place(module, name);
				good = *place >= 0;
			}

			if (!good)
			{
				log_write(LOG_ALWAYS, "DBR", "FLAG", "Flags of the modules: this line of the database is lost: %.80s", line);
			}
		}

		XFREE(text);
	}

	for (dbref thing = 0; thing < mushstate.db_top; thing++)
	{
		move_old_module_bits(thing);
	}
}

/**
 * @file conf_directives.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Configuration helpers for aliases, info fields, logging diversion, sites, and access control
 * @ingroup conf
 * @version 4.0
 *
 * Contains configuration interpreters and helpers related to hash-table aliases,
 * INFO text management, log diversion, site/netmask parsing, and configuration
 * directive access (read/write) listing and modification.
 */

#include "config.h"

#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"

#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/**
 * @brief Make a table of the server now, if an alias needs it before its time
 *
 * @param htab Table
 * @return false if this table cannot be made here
 */
static bool _cf_alias_ensure_hashtab(HASHTAB *htab)
{
	bool initialized = false;

	if (htab == NULL)
	{
		return false;
	}

	initialized = ((htab->entry != NULL) && (htab->hashsize > 0));

	if (initialized)
	{
		return true;
	}

	if (htab == &mushstate.command_htab)
	{
		init_cmdtab();
	}
	else if (htab == &mushstate.logout_cmd_htab)
	{
		init_logout_cmdtab();
	}
	else if (htab == &mushstate.flags_htab)
	{
		init_flagtab();
	}
	else if (htab == &mushstate.powers_htab)
	{
		init_powertab();
	}
	else if (htab == &mushstate.func_htab)
	{
		init_functab();
	}
	else if (htab == &mushstate.attr_name_htab)
	{
		init_attrtab();
	}

	return ((htab->entry != NULL) && (htab->hashsize > 0));
}

/**
 * @brief Parameters `alias`, `flag_alias`...: another name for an entry of a table
 *
 * @param vp  Table
 * @param str `<alias> <name>`
 * @param extra  Not used
 * @param player Who does it
 * @param cmd    Name of the parameter
 */
CF_Result cf_alias(int *vp, char *str, long extra, dbref player, char *cmd)
{
	HASHTAB *htab = (HASHTAB *)vp;
	int *cp = NULL;
	char *p = NULL;
	char *tokst = NULL;
	char *alias_start = NULL;
	char *alias_end = NULL;
	char *orig_start = NULL;
	char *orig_end = NULL;
	int upcase = 0;

	if ((str == NULL) || (htab == NULL))
	{
		cf_log(player, "CNF", "SYNTX", cmd, "Alias configuration requires valid input");
		return CF_Failure;
	}

	if (!_cf_alias_ensure_hashtab(htab))
	{
		cf_log(player, "CNF", "SYNTX", cmd, "Invalid hash table for alias");
		return CF_Failure;
	}

	alias_start = strtok_r(str, " \t=,", &tokst);

	if (alias_start == NULL)
	{
		cf_log(player, "CNF", "SYNTX", cmd, "Alias requires name");
		return CF_Failure;
	}

	orig_start = strtok_r(NULL, " \t=,", &tokst);

	if (orig_start == NULL)
	{
		cf_log(player, "CNF", "SYNTX", cmd, "Alias %s requires original entry", alias_start);
		return CF_Failure;
	}

	alias_end = alias_start + strlen(alias_start);
	while ((alias_end > alias_start) && isspace((unsigned char)alias_end[-1]))
	{
		alias_end--;
	}
	*alias_end = '\0';

	orig_end = orig_start + strlen(orig_start);
	while ((orig_end > orig_start) && isspace((unsigned char)orig_end[-1]))
	{
		orig_end--;
	}
	*orig_end = '\0';

	if ((*alias_start == '\0') || (*orig_start == '\0'))
	{
		cf_log(player, "CNF", "SYNTX", cmd, "Alias and original names cannot be empty");
		return CF_Failure;
	}

	upcase = 0;

	for (p = orig_start; *p; p++)
	{
		*p = tolower(*p);
	}

	cp = hashfind(orig_start, htab);

	if (cp == NULL)
	{
		upcase++;

		for (p = orig_start; *p; p++)
		{
			*p = toupper(*p);
		}

		cp = hashfind(orig_start, htab);

		if (cp == NULL)
		{
			cf_log(player, "CNF", "NFND", cmd, "%s %s not found", (char *)extra, orig_start);
			return CF_Failure;
		}
	}

	if (upcase)
	{
		for (p = alias_start; *p; p++)
		{
			*p = toupper(*p);
		}
	}
	else
	{
		for (p = alias_start; *p; p++)
		{
			*p = tolower(*p);
		}
	}

	if (htab->flags & HT_KEYREF)
	{
		p = alias_start;
		alias_start = XSTRDUP(p, "alias");

		if (hashadd(alias_start, cp, htab, HASH_ALIAS) != CF_Success)
		{
			/* The table did not keep this name */
			XFREE(alias_start);
			return CF_Failure;
		}

		return CF_Success;
	}

	return hashadd(alias_start, cp, htab, HASH_ALIAS);
}

/**
 * @brief Find a text added by `infotext`
 *
 * @param name     Its name
 * @param prev_out Gets the entry before it in the list, or NULL. Can be NULL
 * @return The entry, or NULL
 */
static LINKEDLIST *_conf_infotext_find(const char *name, LINKEDLIST **prev_out)
{
	LINKEDLIST *prev = NULL;
	LINKEDLIST *cur = mushconf.infotext_list;

	while (cur != NULL)
	{
		if (!strcasecmp(name, cur->name))
		{
			if (prev_out)
			{
				*prev_out = prev;
			}
			return cur;
		}

		prev = cur;
		cur = cur->next;
	}

	if (prev_out)
	{
		*prev_out = NULL;
	}

	return NULL;
}

/**
 * @brief Parameter `infotext`: a line of the answer of INFO, or nothing to remove it
 *
 * @param str `<name> <text>`
 * @param vp     Where to write the value
 * @param extra  What the table of the parameters gives
 * @param player Who does it
 * @param cmd    Name of the parameter
 */
CF_Result cf_infotext(int *vp, char *str, long extra, dbref player, char *cmd)
{
	LINKEDLIST *prev = NULL;
	LINKEDLIST *itp = NULL;
	char *fvalue = NULL, *tokst = NULL;
	char *fname = NULL;

	(void)vp;
	(void)extra;
	(void)player;
	(void)cmd;

	fname = strtok_r(str, " \t=,", &tokst);

	if (!fname || (*fname == '\0'))
	{
		return CF_Partial;
	}

	if (tokst)
	{
		for (fvalue = tokst; *fvalue && ((*fvalue == ' ') || (*fvalue == '\t')); fvalue++)
		{
			/* noop */
		}
	}
	else
	{
		fvalue = NULL;
	}

	itp = _conf_infotext_find(fname, &prev);

	if (!fvalue || !*fvalue)
	{
		if (itp)
		{
			if (prev)
			{
				prev->next = itp->next;
			}
			else
			{
				mushconf.infotext_list = itp->next;
			}

			XFREE(itp->name);
			XFREE(itp->value);
			XFREE(itp);
		}

		return CF_Partial;
	}

	if (itp)
	{
		XFREE(itp->value);
		itp->value = XSTRDUP(fvalue, "itp->value");
		return CF_Partial;
	}

	itp = (LINKEDLIST *)XMALLOC(sizeof(LINKEDLIST), "itp");
	itp->name = XSTRDUP(fname, "itp->name");
	itp->value = XSTRDUP(fvalue, "itp->value");
	itp->next = mushconf.infotext_list;
	mushconf.infotext_list = itp;
	return CF_Partial;
}

/**
 * @brief Parameter that sends a type of messages of the log to its own file
 *
 * @param str `<type> <file>`
 * @param vp     Where to write the value
 * @param extra  What the table of the parameters gives
 * @param player Who does it
 * @param cmd    Name of the parameter
 */
CF_Result cf_divert_log(int *vp, char *str, long extra, dbref player, char *cmd)
{
	char *type_str = NULL, *file_str = NULL, *tokst = NULL;
	int f = 0, fd = 0;
	FILE *fptr = NULL;
	LOGFILETAB *lp = NULL, *target = NULL;
	struct stat info;

	(void)extra;
	(void)player;

	type_str = strtok_r(str, " \t", &tokst);
	/* The path goes on to the end of the line: it can have spaces */
	file_str = tokst ? tokst + strspn(tokst, " \t") : NULL;

	if (!type_str || !file_str || !*file_str)
	{
		cf_log(player, "CNF", "SYNTX", cmd, "Missing pathname to log to.");
		return CF_Failure;
	}

	f = search_nametab(GOD, (NAMETAB *)extra, type_str);

	if (f <= 0)
	{
		cf_log(player, "CNF", "NFND", cmd, "%s %s not found", "Log diversion", str);
		return CF_Failure;
	}

	for (lp = logfds_table; lp->log_flag; lp++)
	{
		if (lp->log_flag == f)
		{
			target = lp;
		}

		if (lp->filename && !strcmp(file_str, lp->filename))
		{
			fptr = lp->fileptr;
		}
	}

	if (!target)
	{
		cf_log(player, "CNF", "NFND", cmd, "%s %s not found", "Logfile table corruption", type_str);
		return CF_Failure;
	}

	if (target->filename != NULL)
	{
		log_write(LOG_STARTUP, "CNF", "DIVT", "Log type %s already diverted: %s", type_str, target->filename);
		return CF_Failure;
	}

	if (!fptr)
	{
		/* Keep what the server wrote before it stopped, as for the main log */
		if (stat(file_str, &info) == 0 && S_ISREG(info.st_mode) && info.st_size > 0)
		{
			char *archive = log_archive_name(file_str);

			copy_file(file_str, archive, 1);
			XFREE(archive);
		}

		fptr = fopen(file_str, "w");

		if (!fptr)
		{
			log_write(LOG_STARTUP, "CNF", "DIVT", "Cannot open logfile: %s", file_str);
			return CF_Failure;
		}

		fd = fileno(fptr);
		if (fd == -1)
		{
			log_write(LOG_STARTUP, "CNF", "DIVT", "Cannot get fd for logfile: %s", file_str);
			fclose(fptr);
			return CF_Failure;
		}
#ifdef FNDELAY
		if (fcntl(fd, F_SETFL, FNDELAY) == -1)
		{
			log_write(LOG_STARTUP, "CNF", "DIVT", "Cannot make nonblocking: %s", file_str);
			fclose(fptr);
			return CF_Failure;
		}
#else
		if (fcntl(fd, F_SETFL, O_NDELAY) == -1)
		{
			log_write(LOG_STARTUP, "CNF", "DIVT", "Cannot make nonblocking: %s", file_str);
			fclose(fptr);
			return CF_Failure;
		}
#endif
	}

	target->fileptr = fptr;
	target->filename = XSTRDUP(file_str, "tp->filename");
	*vp |= f;
	return CF_Success;
}

/**
 * @brief Parameters `permit_site`, `forbid_site`...: rule for some addresses
 *
 * @param vp    List of rules, a `SITE **`
 * @param str   `<address>/<bits>`, or `<address> <mask>`
 * @param extra Flags of the rule
 * @param player Who does it
 * @param cmd    Name of the parameter
 */
CF_Result cf_site(int *vp, char *str, long extra, dbref player, char *cmd)
{
	SITE **site_list = (SITE **)vp;
	SITE *site = NULL, *last = NULL, *head = NULL;
	char *addr_txt = NULL, *mask_txt = NULL, *tokst = NULL, *endp = NULL;
	struct in6_addr address, mask;
	long bits = 0;

	if (str == NULL)
	{
		cf_log(player, "CNF", "SYNTX", cmd, "Missing site address and mask.");
		return CF_Failure;
	}

	bool prefix = (mask_txt = strchr(str, '/')) != NULL;

	if (prefix)
	{
		addr_txt = str;
		*mask_txt++ = '\0';
	}
	else
	{
		addr_txt = strtok_r(str, " \t=,", &tokst);
		mask_txt = addr_txt ? strtok_r(NULL, " \t=,", &tokst) : NULL;

		if (!mask_txt)
		{
			cf_log(player, "CNF", "SYNTX", cmd, "Missing host address or mask.");
			return CF_Failure;
		}
	}

	/* An IPv4 address written as IPv6 has two possible numbers of bits */
	if (!address_read(addr_txt, &address) || (address_is_ipv4(&address) && strchr(addr_txt, ':')))
	{
		cf_log(player, "CNF", "SYNTX", cmd, "Malformed host address: %s", addr_txt);
		return CF_Failure;
	}

	const bool ipv4 = address_is_ipv4(&address);
	const int most = ipv4 ? 32 : 128;

	if (prefix)
	{
		bits = strtol(mask_txt, &endp, 10);

		if ((bits < 0) || (bits > most) || (*endp != '\0'))
		{
			cf_log(player, "CNF", "SYNTX", cmd, "Invalid CIDR mask: %s (expected 0-%d)", mask_txt, most);
			return CF_Failure;
		}

		mask = address_prefix((int)bits + 128 - most);
	}
	else if (!ipv4)
	{
		cf_log(player, "CNF", "SYNTX", cmd, "An IPv6 address needs a number of bits, as in 2001:db8::/32");
		return CF_Failure;
	}
	else if (!address_read(mask_txt, &mask) || !address_is_ipv4(&mask))
	{
		cf_log(player, "CNF", "SYNTX", cmd, "Malformed mask address: %s", mask_txt);
		return CF_Failure;
	}
	else
	{
		/* The part before the IPv4 address counts too */
		memset(mask.s6_addr, 0xff, IPV4_START);
	}

	const struct in6_addr network = address_mask(&address, &mask);

	// The mask applies to this address too: say so when the rule covers more than what was typed
	if (!address_equal(&network, &address))
	{
		char addr_buf[INET6_ADDRSTRLEN], mask_buf[INET6_ADDRSTRLEN], network_buf[INET6_ADDRSTRLEN];

		address_text(&address, addr_buf);
		address_text(&network, network_buf);

		if (ipv4)
		{
			inet_ntop(AF_INET, mask.s6_addr + IPV4_START, mask_buf, sizeof(mask_buf));
			cf_log(player, "CNF", "SITE", cmd, "Warning: %s with mask %s applies to the whole network %s. For this address only, use mask 255.255.255.255.", addr_buf, mask_buf, network_buf);
		}
		else
		{
			cf_log(player, "CNF", "SITE", cmd, "Warning: %s/%ld applies to the whole network %s. For this address only, use /128.", addr_buf, bits, network_buf);
		}
	}

	head = *site_list;

	site = (SITE *)XMALLOC(sizeof(SITE), "site");
	if (!site)
	{
		return CF_Failure;
	}

	site->address = network;
	site->mask = mask;
	site->everybody = ipv4 && !memcmp(mask.s6_addr + IPV4_START, &(struct in_addr){0}, sizeof(struct in_addr));
	site->flag = (long)extra;
	site->next = NULL;

	if (mushstate.initializing)
	{
		if (head == NULL)
		{
			*site_list = site;
		}
		else
		{
			for (last = head; last->next != NULL; last = last->next)
				;
			last->next = site;
		}
	}
	else
	{
		site->next = head;
		*site_list = site;
	}

	return CF_Success;
}

/**
 * @brief Change who can write or read a parameter
 *
 * @param tp     Parameter
 * @param player Who changes it
 * @param vp     Not NULL for reading, NULL for writing
 * @param ap     Permissions
 * @param cmd    Name of the parameter being set
 * @param extra  Not used
 */
static CF_Result _cf_cf_access(CONF *tp, dbref player, int *vp, char *ap, char *cmd, long extra)
{
	const char *access_type = ((long)vp) ? "read" : "write";

	(void)extra;

	if (tp->flags & CA_STATIC)
	{
		notify(player, NOPERM_MESSAGE);

		if (db)
		{
			char *name = log_getname(player);
			log_write(LOG_CONFIGMODS, "CFG", "PERM", "%s tried to change %s access to static param: %s", name, access_type, tp->pname);
			XFREE(name);
		}
		else
		{
			log_write(LOG_CONFIGMODS, "CFG", "PERM", "System tried to change %s access to static param: %s", access_type, tp->pname);
		}

		return CF_Failure;
	}

	if ((long)vp)
	{
		return cf_modify_bits(&tp->rperms, ap, extra, player, cmd);
	}
	else
	{
		return cf_modify_bits(&tp->flags, ap, extra, player, cmd);
	}
}

/**
 * @brief Parameters `config_access` and `config_read_access`
 *
 * @param vp  Not NULL for reading, NULL for writing
 * @param str `<parameter> <permissions>`
 * @param extra  What the table of the parameters gives
 * @param player Who does it
 * @param cmd    Name of the parameter
 */
CF_Result cf_cf_access(int *vp, char *str, long extra, dbref player, char *cmd)
{
	CONF *tp = NULL, *ctab = NULL;
	MODULE *mp = NULL;
	char *directive_name = NULL, *perms_str = NULL;
	char *str_copy = NULL;

	if (str == NULL)
	{
		cf_log(player, "CNF", "SYNTX", cmd, "Missing directive name and permissions.");
		return CF_Failure;
	}

	str_copy = XSTRDUP(str, "str_copy");
	directive_name = str_copy;

	for (perms_str = directive_name; *perms_str && !isspace((unsigned char)*perms_str); perms_str++)
		;

	if (*perms_str)
	{
		*perms_str++ = '\0';
		while (*perms_str && isspace((unsigned char)*perms_str))
			perms_str++;
	}
	else
	{
		perms_str = "";
	}

	for (tp = conftable; tp->pname; tp++)
	{
		if (!strcmp(tp->pname, directive_name))
		{
			CF_Result result = _cf_cf_access(tp, player, vp, perms_str, cmd, extra);
			XFREE(str_copy);
			return result;
		}
	}

	for (mp = mushstate.modules_list; mp != NULL; mp = mp->next)
	{
		if ((ctab = (CONF *)dlsym_format(mp->handle, "mod_%s_%s", mp->modname, "conftable")) != NULL)
		{
			for (tp = ctab; tp->pname; tp++)
			{
				if (!strcmp(tp->pname, directive_name))
				{
					CF_Result result = _cf_cf_access(tp, player, vp, perms_str, cmd, extra);
					XFREE(str_copy);
					return result;
				}
			}
		}
	}

	cf_log(player, "CNF", "NFND", cmd, "%s %s not found", "Config directive", directive_name);
	XFREE(str_copy);
	return CF_Failure;
}

/**
 * @brief Show who can change each parameter: \@list config_permissions
 *
 * @param player Who asks
 */
void list_cf_access(dbref player)
{
	CONF *tp = NULL, *ctab = NULL;
	MODULE *mp = NULL;

	if (!Good_obj(player))
	{
		return;
	}

	notify(player, "Attribute                      Permission");
	notify(player, "------------------------------ ------------------------------------------------");

	for (tp = conftable; tp->pname; tp++)
	{
		if (God(player) || check_access(player, tp->flags))
		{
			listset_nametab(player, access_nametab, tp->flags, true, "%-30.30s ", tp->pname);
		}
	}

	for (mp = mushstate.modules_list; mp != NULL; mp = mp->next)
	{
		ctab = (CONF *)dlsym_format(mp->handle, "mod_%s_%s", mp->modname, "conftable");
		if (ctab != NULL)
		{
			for (tp = ctab; tp->pname; tp++)
			{
				if (God(player) || check_access(player, tp->flags))
				{
					listset_nametab(player, access_nametab, tp->flags, true, "%-30.30s ", tp->pname);
				}
			}
		}
	}
	notify(player, "-------------------------------------------------------------------------------");
}

/**
 * @brief Show who can read each parameter: \@list config_read_perms
 *
 * @param player Who asks
 */
void list_cf_read_access(dbref player)
{
	CONF *tp = NULL, *ctab = NULL;
	MODULE *mp = NULL;
	char *buff = NULL;

	if (!Good_obj(player))
	{
		return;
	}

	notify(player, "Attribute                      Permission");
	notify(player, "------------------------------ ------------------------------------------------");

	buff = XMALLOC(SBUF_SIZE, "buff");

	for (tp = conftable; tp->pname; tp++)
	{
		if (God(player) || check_access(player, tp->rperms))
		{
			XSNPRINTF(buff, SBUF_SIZE, "%-30.30s ", tp->pname);
			listset_nametab(player, access_nametab, tp->rperms, true, "%s", buff);
		}
	}

	for (mp = mushstate.modules_list; mp != NULL; mp = mp->next)
	{
		ctab = (CONF *)dlsym_format(mp->handle, "mod_%s_%s", mp->modname, "conftable");
		if (ctab != NULL)
		{
			for (tp = ctab; tp->pname; tp++)
			{
				if (God(player) || check_access(player, tp->rperms))
				{
					XSNPRINTF(buff, SBUF_SIZE, "%-30.30s ", tp->pname);
					listset_nametab(player, access_nametab, tp->rperms, true, "%s", buff);
				}
			}
		}
	}

	XFREE(buff);
	notify(player, "-------------------------------------------------------------------------------");
}

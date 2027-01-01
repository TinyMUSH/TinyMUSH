/**
 * @file cmd_help.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Help, news, and +help retrieval and display commands
 * @ingroup cmd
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

#include <ctype.h>
#include <string.h>
#include <fcntl.h>
#include <libgen.h>
#include <errno.h>
#include <unistd.h>

/**
 * @brief Write in the index the topics of an entry of a help file
 *
 * @param wfp     Index
 * @param pos     End of the entry in the help file
 * @param entries Topics
 * @return 0 if it worked, -1 if not
 */
static int helpmkindx_dump_entries(FILE *wfp, long pos, help_indx_list *entries)
{
	int truepos;
	int truelen;
	int depth;
	help_indx_list *prev_ep, *ep;

	/*
	 *  if we have more than one entry, the one on the top of the chain
	 *  is going to have the actual pos we want to use to index with
	 */
	truepos = (long)entries->entry.pos;
	truelen = (int)(pos - entries->entry.pos);
	prev_ep = 0;
	depth = 0;

	for (ep = entries; ep; ep = ep->next)
	{
		ep->entry.pos = (long)truepos;
		ep->entry.len = truelen;

		if (fwrite(&ep->entry, sizeof(help_indx), 1, wfp) < 1)
		{
			return (-1);
		}

		if (prev_ep)
		{
			XFREE(prev_ep);
		}

		if (depth++)
		{ /* don't want to try to free the top of the chain */
			prev_ep = ep;
		}
	}

	/*
	 *  no attempt is made to free the last remaining struct as its actually the
	 *  one on the top of the chain, ie. the statically allocated struct.
	 */
	return (0);
}

/**
 * @brief Path of the index of a help file
 *
 * It is next to the text, except for a text that several games share: each game keeps its own index.
 *
 * @param helpfile Path of the text, without its extension
 * @return Path, to free
 */
char *helpindex_path(const char *helpfile)
{
	size_t len = strlen(mushconf.common_txthome);

	if (len && !strncmp(helpfile, mushconf.common_txthome, len) && helpfile[len] == '/')
	{
		const char *name = strrchr(helpfile, '/') + 1;

		return XASPRINTF("path", "%s/%s.indx", mushconf.txthome, name);
	}

	return XASPRINTF("path", "%s.indx", helpfile);
}

/**
 * @brief Make the index of a help file
 *
 * @param player   Who gets the messages
 * @param confcmd  Name of the parameter
 * @param helpfile File, without `.txt`
 * @return 0 if it worked, -1 if not
 */
int helpmkindx(dbref player, char *confcmd, char *helpfile)
{
	long pos;
	int i, n, lineno, ntopics, actualdata;
	char *src, *dst;
	char *s, *topic;
	char *line = XMALLOC(LINE_SIZE + 1, "line");
	help_indx_list *entries, *ep;
	FILE *rfp, *wfp;
	src = XASPRINTF("src", "%s.txt", helpfile);
	dst = helpindex_path(helpfile);
	cf_log(player, "HLP", "INDX", confcmd, "Indexing %s", basename(src));

	if ((rfp = fopen(src, "r")) == NULL)
	{
		cf_log(player, "HLP", "INDX", confcmd, "can't open %s for reading", src);
		XFREE(line);
		XFREE(src);
		XFREE(dst);
		return -1;
	}

	if ((wfp = fopen(dst, "w")) == NULL)
	{
		cf_log(player, "HLP", "INDX", confcmd, "can't open %s for writing", dst);
		fclose(rfp);
		XFREE(line);
		XFREE(src);
		XFREE(dst);
		return -1;
	}

	pos = 0L;
	lineno = 0;
	ntopics = 0;
	actualdata = 0;

	/* create initial entry storage */
	entries = (help_indx_list *)XMALLOC(sizeof(help_indx_list), "entries");
	XMEMSET(entries, 0, sizeof(help_indx_list));

	while (fgets(line, LINE_SIZE, rfp) != NULL)
	{
		++lineno;
		n = strlen(line);

		if ((n > 0) && (line[n - 1] != '\n'))
		{
			cf_log(player, "HLP", "INDX", confcmd, "line %d: line too long (max %d bytes)", lineno, LINE_SIZE);
		}

		if (line[0] == '&')
		{
			++ntopics;

			if ((ntopics > 1) && actualdata)
			{
				/* we've hit the next topic, time to write the ones we've been building */
				actualdata = 0;

				if (helpmkindx_dump_entries(wfp, pos, entries))
				{
					cf_log(player, "HLP", "INDX", confcmd, "error writing %s", dst);
					fclose(rfp);
					fclose(wfp);
					XFREE(line);
					XFREE(src);
					XFREE(dst);
					XFREE(entries);
					return -1;
				}

				XMEMSET(entries, 0, sizeof(help_indx_list));
			}

			if (entries->entry.pos)
			{
				/* we're already working on an entry... time to start nesting */
				ep = entries;
				entries = (help_indx_list *)XMALLOC(sizeof(help_indx_list), "entries");
				XMEMSET(entries, 0, sizeof(help_indx_list));
				entries->next = ep;
			}

			for (topic = &line[1]; (*topic == ' ' || *topic == '\t') && *topic != '\0'; topic++)
				;

			for (i = -1, s = topic; *s != '\n' && *s != '\0'; s++)
			{
				if (i >= TOPIC_NAME_LEN - 1)
				{
					break;
				}

				if (*s != ' ' || entries->entry.topic[i] != ' ')
				{
					entries->entry.topic[++i] = *s;
				}
			}

			entries->entry.topic[++i] = '\0';
			entries->entry.pos = pos + (long)n;
		}
		else if (n > 1)
		{
			/* a non blank line.  we can flush entries to the .indx file the next time we run into a topic line... */
			actualdata = 1;
		}

		pos += n;
	}

	if (helpmkindx_dump_entries(wfp, pos, entries))
	{
		cf_log(player, "HLP", "INDX", confcmd, "error writing %s", dst);
		if (fclose(rfp) != 0)
		{
			log_write(LOG_PROBLEMS, "HLP", "INDX", "Error closing source file %s", src);
		}

		if (fclose(wfp) != 0)
		{
			log_write(LOG_PROBLEMS, "HLP", "INDX", "Error closing destination file %s", dst);
		}

		XFREE(line);
		XFREE(src);
		XFREE(dst);
		XFREE(entries);
		return -1;
	}

	if (fclose(rfp) != 0)
	{
		log_write(LOG_PROBLEMS, "HLP", "INDX", "Error closing source file %s", src);
	}

	if (fclose(wfp) != 0)
	{
		log_write(LOG_PROBLEMS, "HLP", "INDX", "Error closing destination file %s", dst);
	}

	cf_log(player, "HLP", "INDX", confcmd, "%d topics indexed", ntopics);
	XFREE(line);
	XFREE(src);
	XFREE(dst);
	XFREE(entries);
	return 0;
}
/**
 * @brief Help of a module, which completes one of the help files
 */
typedef struct
{
	int number; /*!< Number of the help file */
	char *path; /*!< Path of the text, without its extension */
} MODULE_HELP;

static MODULE_HELP *module_helps = NULL; /*!< Help of the modules that are loaded */
static int module_help_count = 0;		 /*!< How many there are */

/**
 * @brief Path of a text of the help, without its extension: the files of the commands, then those of the modules
 *
 * @param number 0 for the first one
 * @return Path, or NULL after the last one
 */
const char *help_text_path(int number)
{
	if (number < mushstate.helpfiles)
	{
		return mushstate.hfiletab[number];
	}

	number -= mushstate.helpfiles;
	return number < module_help_count ? module_helps[number].path : NULL;
}

/**
 * @brief Number of the help file that a text belongs to
 *
 * @param number Same number as for help_text_path()
 */
static int help_text_owner(int number)
{
	return number < mushstate.helpfiles ? number : module_helps[number - mushstate.helpfiles].number;
}

/**
 * @brief Read the index of a text, and add its titles
 *
 * @param htab Topics of the help file
 * @param file Path of the text, without its extension
 * @param topics Titles that were added, in the order of the text
 * @param count How many there are
 */
static void helpindex_read(HASHTAB *htab, const char *file, char ***topics, int *count)
{
	char *path = helpindex_path(file);
	FILE *fp = tf_fopen(path, O_RDONLY);
	help_indx entry;
	int size = *count;

	if (!fp)
	{
		log_write(LOG_PROBLEMS, "HLP", "RINDX", "Can't open %s for reading.", path);
		XFREE(path);
		return;
	}

	while (fread((char *)&entry, sizeof(help_indx), 1, fp) == 1)
	{
		struct help_entry *htab_entry = (struct help_entry *)XMALLOC(sizeof(struct help_entry), "htab_entry");

		for (char *p = entry.topic; *p; p++)
		{
			*p = tolower((unsigned char)*p);
		}

		htab_entry->pos = entry.pos;
		htab_entry->len = entry.len;
		htab_entry->file = file;

		if (hashadd(entry.topic, (int *)htab_entry, htab, 0) != 0)
		{
			log_write(LOG_ALWAYS, "HLP", "RINDX", "Topic already exists: %s", entry.topic);
			XFREE(htab_entry);
			continue;
		}

		if (*count == size)
		{
			size += 500;
			*topics = (char **)XREALLOC(*topics, size * sizeof(char *), "topics");
		}

		(*topics)[(*count)++] = XSTRDUP(entry.topic, "topic");
	}

	tf_fclose(fp);
	XFREE(path);
}

/**
 * @brief Add the abbreviations of a title: its first letters, except those that another title already has
 *
 * @param htab  Table
 * @param topic Title
 */
static void add_abbreviations(HASHTAB *htab, char *topic)
{
	int *entry = hashfind(topic, htab);

	for (char *p = topic + strlen(topic) - 1; p > topic; p--)
	{
		*p = '\0';

		if (!isspace((unsigned char)p[-1]) && hashadd(topic, entry, htab, HASH_ALIAS) != 0)
		{
			break;
		}
	}
}

/**
 * @brief Read the topics of a help file, with those of the modules that complete it
 *
 * All the titles come first: an abbreviation never hides a title.
 */
static void help_topics_read(int number)
{
	HASHTAB *htab = &mushstate.hfile_hashes[number];
	char **topics = NULL;
	int count = 0;

	/* Clean out our hash table, before we throw it away */
	for (char *p = hash_firstkey(htab); p; p = hash_nextkey(htab))
	{
		if (!(hashfindflags(p, htab) & HASH_ALIAS))
		{
			struct help_entry *htab_entry = (struct help_entry *)hashfind(p, htab);

			XFREE(htab_entry);
		}
	}

	hashflush(htab, 0);

	for (int i = 0; help_text_path(i); i++)
	{
		if (help_text_owner(i) == number)
		{
			helpindex_read(htab, help_text_path(i), &topics, &count);
		}
	}

	for (int i = 0; i < count; i++)
	{
		add_abbreviations(htab, topics[i]);
		XFREE(topics[i]);
	}

	XFREE(topics);
	hashreset(htab);
}

/**
 * @brief Make and read the indexes of all the help files
 *
 * @param player Who gets the messages, or NOTHING
 */
void helpindex_load(dbref player)
{
	if (!mushstate.hfiletab)
	{
		if ((player != NOTHING) && !Quiet(player))
			notify(player, "No indexed files have been configured.");

		return;
	}

	/* @readcache: the texts can have changed since the start, and the places of the pages with them */
	if (player != NOTHING)
	{
		for (int i = 0; help_text_path(i); i++)
		{
			helpmkindx(NOTHING, (char *)"@readcache", (char *)(uintptr_t)help_text_path(i));
		}
	}

	for (int i = 0; i < mushstate.helpfiles; i++)
	{
		help_topics_read(i);
	}

	if ((player != NOTHING) && !Quiet(player))
	{
		notify(player, "Indexed file cache updated.");
	}
}

/**
 * @brief Find the help of the modules
 *
 * The help file "help" is completed by "help_mail" if the module mail is loaded and has this text. It is the same for
 * the others, such as "wizhelp".
 */
static void find_module_helps(void)
{
	for (int i = 0; i < mushstate.helpfiles; i++)
	{
		for (MODULE *mp = mushstate.modules_list; mp; mp = mp->next)
		{
			char *name = XASPRINTF("name", "%s_%s", mushstate.hfiletab[i], mp->modname);
			const char *base = strrchr(name, '/');
			char *path = find_text_file(base ? base + 1 : name, ".txt");

			/* A help file can be in another directory than the texts of the game */
			if (access(path, R_OK) != 0)
			{
				XFREE(path);
				path = find_text_file(name, ".txt");
			}

			if (access(path, R_OK) == 0)
			{
				path[strlen(path) - strlen(".txt")] = '\0';

				if (helpmkindx(GOD, (char *)"module", path) == 0)
				{
					module_helps = (MODULE_HELP *)XREALLOC(module_helps, (module_help_count + 1) * sizeof(MODULE_HELP), "module_helps");
					module_helps[module_help_count].number = i;
					module_helps[module_help_count++].path = XSTRDUP(path, "path");
				}
			}

			XFREE(path);
			XFREE(name);
		}
	}
}

/** @brief Prepare the help files when the server starts */
void helpindex_init(void)
{
	/*
	 * We do not need to do hashinits here, as this will already have
	 * * been done by the add_helpfile() calls.
	 */
	find_module_helps();
	helpindex_load(NOTHING);
}

/** @brief Name of the command that shows a help file, or NULL */
static const char *help_command(int hf_num)
{
	for (const char *name = hash_firstkey(&mushstate.command_htab); name; name = hash_nextkey(&mushstate.command_htab))
	{
		CMDENT *cmdp = (CMDENT *)hashfind((char *)(uintptr_t)name, &mushstate.command_htab);

		if (cmdp && cmdp->info.one_arg == do_help && (cmdp->extra & ~HELP_RAWHELP) == hf_num && *name != '_')
		{
			return cmdp->cmdname;
		}
	}

	return NULL;
}

/**
 * @brief Make a link of a part of a line, if it is a topic
 *
 * @param links   Links
 * @param line    Line
 * @param start   Start of the part
 * @param end     End of the part
 * @param command Command of this help file
 * @param htab    Table
 */
static void add_topic(TEXT_LINKS *links, const char *line, const char *start, const char *end, const char *command, HASHTAB *htab)
{
	char topic[SBUF_SIZE];
	size_t size = 0;

	while (start < end && isspace((unsigned char)*start))
	{
		start++;
	}

	while (end > start && (isspace((unsigned char)end[-1]) || end[-1] == '.'))
	{
		end--;
	}

	if (start == end || (size_t)(end - start) >= sizeof(topic))
	{
		return;
	}

	for (; start + size < end; size++)
	{
		topic[size] = (char)tolower((unsigned char)start[size]);
	}

	topic[size] = '\0';

	if (hashfind(topic, htab))
	{
		char *text = XASPRINTF("text", "%s %s", command, topic);

		add_link(links, (size_t)(start - line), (size_t)(end - line), text);
		XFREE(text);
	}
}

/**
 * @brief Show a line of the help, with links to the topics that it names
 *
 * They are after "See also:", with commas between them, and in any place as 'help topic'.
 *
 * @param list The lines of "See also:", which go on until an empty line
 * @param player  Who asks
 * @param line    Line
 * @param command Command of this help file
 * @param htab    Its index
 */
static void show_help_line(dbref player, const char *line, const char *command, HASHTAB *htab, bool *list)
{
	static const char also[] = "See also:";
	TEXT_LINKS links = {0};
	const char *at = line + strspn(line, " \t");

	if (!command)
	{
		notify(player, line);
		return;
	}

	if (!*at)
	{
		*list = false;
	}
	else if (!strncasecmp(at, also, sizeof(also) - 1))
	{
		*list = true;
		at += sizeof(also) - 1;
	}

	if (*list)
	{
		while (*at)
		{
			size_t size = strcspn(at, ",");

			add_topic(&links, line, at, at + size, command, htab);
			at += size + (at[size] == ',');
		}
	}
	else
	{
		size_t size = strlen(command);

		for (at = strchr(line, '\''); at; at = strchr(at + 1, '\''))
		{
			const char *end = strchr(at + 1, '\'');

			if (end && !strncasecmp(at + 1, command, size) && at[1 + size] == ' ')
			{
				add_topic(&links, line, at + 1 + size, end, command, htab);
				at = end;
			}
		}
	}

	notify_links(player, line, &links);
}

/**
 * @brief Show one page of a help file
 *
 * @param player  Who does it
 * @param entry   Page
 * @param htab    Table
 * @param eval    Evaluate the text
 * @param command Command of this help file
 */
static void show_help_page(dbref player, const struct help_entry *entry, HASHTAB *htab, int eval, const char *command)
{
	bool list = false;
	FILE *fp;
	char *p, *line, *result = NULL, *str, *bp, *filename;

	filename = XASPRINTF("filename", "%s.txt", entry->file);

	if ((fp = tf_fopen(filename, O_RDONLY)) == NULL)
	{
		notify(player, "Sorry, that function is temporarily unavailable.");
		log_write(LOG_PROBLEMS, "HLP", "OPEN", "Can't open %s for reading.", filename);
		XFREE(filename);
		return;
	}

	if (fseek(fp, entry->pos, 0) < 0L)
	{
		notify(player, "Sorry, that function is temporarily unavailable.");
		log_write(LOG_PROBLEMS, "HLP", "SEEK", "Seek error in file %s.", filename);
		XFREE(filename);
		tf_fclose(fp);
		return;
	}

	XFREE(filename);

	line = XMALLOC(LBUF_SIZE, "line");

	if (eval)
	{
		result = XMALLOC(LBUF_SIZE, "result");
	}

	for (;;)
	{
		if (fgets(line, LBUF_SIZE - 1, fp) == NULL)
		{
			break;
		}

		if (line[0] == '&')
		{
			break;
		}

		if ((p = strchr(line, '\n')))
		{
			*p = '\0';
		}

		if (eval)
		{
			str = line;
			bp = result;
			eval_expression_string(result, &bp, 0, player, player, EV_NO_COMPRESS | EV_FIGNORE | EV_EVAL, &str, (char **)NULL, 0);
			show_help_line(player, result, command, htab, &list);
		}
		else
		{
			show_help_line(player, line, command, htab, &list);
		}
	}

	tf_fclose(fp);
	XFREE(line);

	if (eval)
	{
		XFREE(result);
	}
}

/**
 * @brief Complete the page "Modules" with the page "Module \<name>" of each module that is loaded
 *
 * This is for the help files where the modules have such a page. The other modules are only named.
 *
 * @param player  Who does it
 * @param htab    Table
 * @param eval    Evaluate the text
 * @param command Command of this help file
 */
static void show_module_pages(dbref player, HASHTAB *htab, int eval, const char *command)
{
	char *others = XMALLOC(LBUF_SIZE, "others"), *end = others;
	bool any = false;

	for (MODULE *mp = mushstate.modules_list; mp; mp = mp->next)
	{
		char *title = XASPRINTF("title", "module %s", mp->modname);
		const struct help_entry *entry = (struct help_entry *)hashfind(title, htab);

		if (entry)
		{
			show_help_page(player, entry, htab, eval, command);
			any = true;
		}
		else
		{
			XSAFESPRINTF(others, &end, " %s", mp->modname);
		}

		XFREE(title);
	}

	*end = '\0';

	if (any && *others)
	{
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Other modules, without a page here:%s", others);
	}

	XFREE(others);
}

/**
 * @brief Show a topic, or the list of those that look like it
 *
 * @param player  Who asks
 * @param topic   Topic
 * @param htab    Index
 * @param eval    Evaluate the text
 * @param command Command of this help file
 */
static void help_write(dbref player, char *topic, HASHTAB *htab, int eval, const char *command)
{
	char *p, *result;
	struct help_entry *htab_entry;
	char matched = 0;
	char *topic_list, *buffp;

	if (*topic == '\0')
	{
		topic = (char *)"help";
	}
	else
		for (p = topic; *p; p++)
		{
			*p = tolower((unsigned char)*p);
		}

	htab_entry = (struct help_entry *)hashfind(topic, htab);

	if (!htab_entry && strpbrk(topic, "*?\\"))
	{
		matched = 0;

		for (result = hash_firstkey(htab); result != NULL; result = hash_nextkey(htab))
		{
			if (!(hashfindflags(result, htab) & HASH_ALIAS) && quick_wild(topic, result))
			{
				if (matched == 0)
				{
					matched = 1;
					topic_list = XMALLOC(LBUF_SIZE, "topic_list");
					buffp = topic_list;
				}

				XSAFELBSTR(result, topic_list, &buffp);
				XSAFELBCHR(' ', topic_list, &buffp);
				XSAFELBCHR(' ', topic_list, &buffp);
			}
		}

		if (matched == 0)
		{
			notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "No entry for '%s'.", topic);
		}
		else
		{
			notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "Here are the entries which match '%s':", topic);
			*buffp = '\0';
			notify(player, topic_list);
			XFREE(topic_list);
		}

		return;
	}
	else if (!htab_entry)
	{
		SUGGESTIONS names;
		char *text = XMALLOC(LBUF_SIZE, "text"), *end = text;

		suggest_start(&names, topic);

		for (const char *name = hash_firstkey(htab); name; name = hash_nextkey(htab))
		{
			if (!(hashfindflags((char *)(uintptr_t)name, htab) & HASH_ALIAS))
			{
				suggest_name(&names, name);
			}
		}

		XSAFESPRINTF(text, &end, "No entry for '%s'.", topic);
		suggest_write(&names, text, &end);
		*end = '\0';
		notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME_ALL | MSG_F_DOWN, "%s", text);
		XFREE(text);
		return;
	}

	show_help_page(player, htab_entry, htab, eval, command);

	/* The abbreviations of a title have their own entry, for the same page */
	const struct help_entry *modules = (struct help_entry *)hashfind((char *)"modules", htab);

	if (modules && modules->pos == htab_entry->pos && !strcmp(modules->file, htab_entry->file))
	{
		show_module_pages(player, htab, eval, command);
	}
}

/**
 * @brief Write entry into a buffer for a function
 *
 * @param player Who does it
 * @param hf_num Number of the help file
 * @param eval   Evaluate the text
 * @param topic  Topic
 * @param buff   Buffer of the result
 * @param bufc   Where to write next in it
 */
void help_helper(dbref player, int hf_num, int eval, char *topic, char *buff, char **bufc)
{
	char *tbuf = NULL;
	char *tname = XMALLOC(LBUF_SIZE, "tname");
	char *p, *q, *line, *result = NULL, *str, *bp;
	struct help_entry *htab_entry;
	int entry_offset, count;
	FILE *fp;

	if (hf_num >= mushstate.helpfiles)
	{
		log_write(LOG_BUGS, "BUG", "HELP", "Unknown help file number: %d", hf_num);
		XSAFELBSTR((char *)"#-1 NOT FOUND", buff, bufc);
		XFREE(tname);
		XFREE(tbuf);
		return;
	}

	if (!topic || !*topic)
	{
		XSTRCPY(tname, (char *)"help");
	}
	else
	{
		for (p = topic, q = tname; *p; p++, q++)
		{
			*q = tolower((unsigned char)*p);
		}

		*q = '\0';
	}

	htab_entry = (struct help_entry *)hashfind(tname, &mushstate.hfile_hashes[hf_num]);

	if (!htab_entry)
	{
		XSAFELBSTR((char *)"#-1 NOT FOUND", buff, bufc);
		XFREE(tname);
		XFREE(tbuf);
		return;
	}

	entry_offset = htab_entry->pos;
	tbuf = XASPRINTF("tbuf", "%s.txt", htab_entry->file);

	if ((fp = tf_fopen(tbuf, O_RDONLY)) == NULL)
	{
		log_write(LOG_PROBLEMS, "HLP", "OPEN", "Can't open %s for reading.", tbuf);
		XSAFELBSTR((char *)"#-1 ERROR", buff, bufc);
		XFREE(tname);
		XFREE(tbuf);
		return;
	}

	if (fseek(fp, entry_offset, 0) < 0L)
	{
		log_write(LOG_PROBLEMS, "HLP", "SEEK", "Seek error in file %s.", tbuf);
		tf_fclose(fp);
		XSAFELBSTR((char *)"#-1 ERROR", buff, bufc);
		XFREE(tname);
		XFREE(tbuf);
		return;
	}

	line = XMALLOC(LBUF_SIZE, "line");

	if (eval)
	{
		result = XMALLOC(LBUF_SIZE, "result");
	}

	count = 0;

	for (;;)
	{
		if (fgets(line, LBUF_SIZE - 1, fp) == NULL)
		{
			break;
		}

		if (line[0] == '&')
		{
			break;
		}

		if ((p = strchr(line, '\n')))
		{
			*p = '\0';
		}

		if (count > 0)
		{
			XSAFECRLF(buff, bufc);
		}

		if (eval)
		{
			str = line;
			bp = result;
			eval_expression_string(result, &bp, 0, player, player, EV_NO_COMPRESS | EV_FIGNORE | EV_EVAL, &str, (char **)NULL, 0);
			XSAFELBSTR(result, buff, bufc);
		}
		else
		{
			XSAFELBSTR(line, buff, bufc);
		}

		count++;
	}

	tf_fclose(fp);
	XFREE(line);

	if (eval)
	{
		XFREE(result);
	}
	XFREE(tname);
	XFREE(tbuf);
}

/**
 * @brief Write the names of the topics of a text with a line that has a pattern
 *
 * @param file Path of the text, without its extension
 * @param pattern Text, which can have wildcards
 * @param separator Between two names
 * @param first True if no name was written before
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 */
static void help_search_text(const char *file, const char *pattern, const char *separator, bool *first, char *buff, char **bufc)
{
	const bool wild = strpbrk(pattern, "*?\\") != NULL;
	char *path = XASPRINTF("path", "%s.txt", file);
	FILE *fp = tf_fopen(path, O_RDONLY);
	bool names = false, found = false;

	if (!fp)
	{
		log_write(LOG_PROBLEMS, "HLP", "OPEN", "Can't open %s for reading.", path);
		XSAFELBSTR("#-1 ERROR", buff, bufc);
		XFREE(path);
		return;
	}

	char *line = XMALLOC(LBUF_SIZE, "line"), *topic = XMALLOC(LBUF_SIZE, "topic"), *wanted = XASPRINTF("wanted", "*%s*", pattern);

	while (fgets(line, LBUF_SIZE - 1, fp))
	{
		line[strcspn(line, "\r\n")] = '\0';

		if (*line == '&')
		{
			/* Several names can follow each other: the first one is enough */
			if (!names)
			{
				XSTRCPY(topic, line + 1 + strspn(line + 1, " \t"));
				found = false;
			}

			names = true;
			continue;
		}

		names = false;

		if (!found && *topic && (wild ? quick_wild(wanted, line) : strcasestr(line, pattern) != NULL))
		{
			found = true;

			if (!*first)
			{
				XSAFELBSTR(separator, buff, bufc);
			}

			*first = false;
			topic[strlen(topic) - (topic[strlen(topic) - 1] == ' ')] = '\0';
			XSAFELBSTR(topic, buff, bufc);
		}
	}

	tf_fclose(fp);
	XFREE(wanted);
	XFREE(topic);
	XFREE(line);
	XFREE(path);
}

/**
 * @brief Write the names of the topics of a help file, and of the modules, with a line that has a pattern
 *
 * @param hf_num Number of the help file
 * @param pattern Text, which can have wildcards
 * @param separator Between two names
 * @param buff Output buffer
 * @param bufc Output buffer tracker
 */
void help_search(int hf_num, const char *pattern, const char *separator, char *buff, char **bufc)
{
	bool first = true;

	if (hf_num >= mushstate.helpfiles)
	{
		log_write(LOG_BUGS, "BUG", "HELP", "Unknown help file number: %d", hf_num);
		XSAFELBSTR("#-1 ERROR", buff, bufc);
		return;
	}

	for (int i = 0; help_text_path(i); i++)
	{
		if (help_text_owner(i) == hf_num)
		{
			help_search_text(help_text_path(i), pattern, separator, &first, buff, bufc);
		}
	}
}

/** @brief Display information from new-format news and help files */
void do_help(dbref player, dbref cause, int key, char *message)
{
	int hf_num = key & ~HELP_RAWHELP;

	if (hf_num >= mushstate.helpfiles)
	{
		log_write(LOG_BUGS, "BUG", "HELP", "Unknown help file number: %d", hf_num);
		notify(player, "No such indexed file found.");
		return;
	}

	help_write(player, message, &mushstate.hfile_hashes[hf_num], (key & HELP_RAWHELP) ? 0 : 1, wants_links(player) ? help_command(hf_num) : NULL);
}

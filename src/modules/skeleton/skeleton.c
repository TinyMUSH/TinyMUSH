/**
 * @file skeleton.c
 * @brief Skeleton module - complete template for new modules
 * @ingroup modules
 * @version 1.0
 *
 * A working module with a configuration parameter, a command, a function and a
 * hash table.
 *
 * To use as a template:
 * 1. cp -r src/modules/skeleton src/modules/mymodule
 * 2. Rename skeleton files to your module name
 * 3. sed -i 's/skeleton/mymodule/g; s/SKELETON/MYMODULE/g' mymodule.h mymodule.c CMakeLists.txt help.txt wizhelp.txt
 * 4. Add the directory to modules.cmake, then build and install
 * 5. Add "module mymodule" to netmush.conf
 *
 * See README.md, and docs/Code/MODULES.md for the complete guide.
 */

#include "config.h"

#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"

#include "skeleton.h"

#include <ctype.h>
#include <stdarg.h>
#include <string.h>

MODULE_FUNCTIONS(skeleton);

/* ============================================================================
 * MODULE CONFIGURATION
 * ============================================================================
 */

/**
 * Module version information.
 * Update these values when you release a new version.
 */
/* Version of your own module. Those of the distribution call use_server_version() in their init function instead */
MODVER mod_skeleton_version = {
    .version = "1.0.0.0",
    .author = "TinyMUSH development team",
    .email = "tinymush@googlegroups.com",
    .url = "https://github.com/TinyMUSH/",
    .description = "Skeleton module - template for new modules",
    .copyright = "Copyright (C) 1989-2027 TinyMUSH development team",
};

/**
 * Global configuration storage.
 * This holds all runtime configuration for the module.
 */
struct mod_skeleton_confstorage mod_skeleton_config;

/**
 * Hash table for storing module data.
 * Used for efficient lookups of module-specific information.
 */
HASHTAB mod_skeleton_data_htab;

/**
 * Module hash table list.
 * The server finds this table by its name: mod_\<name>_hashtable for the tables
 * whose keys are strings, mod_\<name>_nhashtable when they are numbers.
 */
MODHASHES mod_skeleton_hashtable[] = {
    {"Skeleton data", &mod_skeleton_data_htab, 100, 8},
    {NULL, NULL, 0, 0}};

/**
 * Configuration table.
 * Maps configuration file directives to module parameters.
 * Add new entries for each configuration parameter your module supports.
 *
 * Format:
 * {(char *)"config_name", config_type, set_permission, read_permission,
 *  &config_variable, [extra_param]}
 *
 * Config types:
 *   cf_bool     - Boolean (yes/no)
 *   cf_int      - Integer
 *   cf_string   - String
 *   cf_const    - Read-only constant
 *   cf_option   - Option from name table
 *   cf_modify_bits - Bitfield modification
 */
CONF mod_skeleton_conftable[] = {
    {(char *)"skeleton_enabled", cf_bool, CA_GOD, CA_PUBLIC, &mod_skeleton_config.enabled, (long)"Enable skeleton module"},
    {NULL, NULL, 0, 0, NULL, 0}};

/* ============================================================================
 * MODULE COMMAND TABLE
 * ============================================================================
 *
 * Define all commands provided by this module.
 * Each command entry specifies the command name, permissions, switches,
 * parsing style, and the handler function.
 */
CMDENT mod_skeleton_cmdtable[] = {
    {(char *)"skeleton", NULL, CA_NO_SLAVE | CA_NO_GUEST, 0, CS_ONE_ARG | CS_INTERP, NULL, NULL, NULL, {.one_arg = mod_do_skeleton_command}},
    {(char *)NULL, NULL, 0, 0, 0, NULL, NULL, NULL, {NULL}}};


/* ============================================================================
 * MODULE FUNCTION TABLE
 * ============================================================================
 * Define all softcode functions provided by this module.
 * Each function entry specifies the function name, handler, argument style,
 * permissions, and any extra data.
 */
FUN mod_skeleton_functable[] = {
    {"SKELETON", mod_do_skeleton_function, 0, FN_VARARGS, CA_PUBLIC, NULL},
    {NULL, NULL, 0, 0, 0, NULL}};

/* ============================================================================
 * MODULE COMMANDS AND FUNCTIONS
 * ============================================================================
 */

/**
 * Skeleton command handler.
 * This is a simple example command that demonstrates basic structure.
 * Replace with your actual command implementation.
 */

void mod_do_skeleton_command(dbref player, dbref cause, int key, char *arg1)
{
    /* Check if module is enabled */
    if (!mod_skeleton_config.enabled)
    {
        notify(player, "The skeleton module is not enabled.");
        return;
    }

    /* Example: simple command that echoes back */
    if (!arg1 || !*arg1)
    {
        notify(player, "Usage: skeleton <message>");
        return;
    }

    /* Notify the player */
    notify_check(player, player, MSG_PUP_ALWAYS | MSG_ME, "Skeleton says: %s", arg1);

    /* Debug output if enabled */
    log_write(LOG_ALWAYS, "MOD", "SKEL", "Command received from %s: %s", Name(player), arg1);
}

/**
 * Example softcode function.
 * Demonstrates how to implement a user-callable function (different from commands).
 * Replace with your actual function logic.
 */
void mod_do_skeleton_function(char *buff, char **bufc, dbref player, dbref caller, dbref cause, char *fargs[], int nfargs, char *cargs[], int ncargs)
{
    /* Check if module is enabled */
    if (!mod_skeleton_config.enabled)
    {
        XSAFELBSTR("#-1 SKELETON DISABLED", buff, bufc);
        return;
    }

    XSAFESPRINTF(buff, bufc, "dbref: #%d, caller #%d, nfargs: %d, ncargs: %d", player, caller, nfargs, ncargs);

    if (nfargs > 0)
    {
        XSAFELBSTR(", fargs:", buff, bufc);
        for (int i = 0; i < nfargs; i++)
        {
            XSAFELBCHR(' ', buff, bufc);
            XSAFELBSTR(fargs[i], buff, bufc);
        }
    }

    if (ncargs > 0)
    {
        XSAFELBSTR(", cargs:", buff, bufc);
        for (int i = 0; i < ncargs; i++)
        {
            XSAFELBCHR(' ', buff, bufc);
            XSAFELBSTR(cargs[i], buff, bufc);
        }
    }

    log_write(LOG_ALWAYS, "MOD", "SKEL", "dbref: #%d, caller #%d, nfargs: %d, ncargs: %d", player, caller, nfargs, ncargs);

    return;
}

/* ============================================================================
 * MODULE INITIALIZATION
 * ============================================================================
 */

/**
 * Module initialization function.
 * Called once when the server starts and loads the module.
 * Initialize all module resources, hash tables, and default configuration here.
 *
 * IMPORTANT: This function MUST be named mod_\<modulename>_init()
 */
void mod_skeleton_init(void)
{
    /* Initialize configuration to default values */
    mod_skeleton_config.enabled = 1;

    /* Initialize hash tables */
    register_hashtables(mod_skeleton_hashtable, NULL);

    /* Register commands and functions */
    register_commands(mod_skeleton_cmdtable);
    register_functions(mod_skeleton_functable);

    /* Log module initialization */
    log_write(LOG_ALWAYS, "MOD", "SKEL", "Module SKELETON initialized");
}

/* ============================================================================
 * UTILITY FUNCTIONS
 * ============================================================================
 */

/**
 * Helper function to get data from the module's hash table.
 * Example utility function demonstrating hash table usage.
 */
int *mod_skeleton_get_data(char *key)
{
    if (!key)
        return NULL;

    return hashfind(key, &mod_skeleton_data_htab);
}

/**
 * Helper function to store data in the module's hash table.
 * Example utility function demonstrating hash table usage.
 */
CF_Result mod_skeleton_set_data(char *key, int *data)
{
    if (!key || !data)
        return CF_Failure;

    return hashadd(key, data, &mod_skeleton_data_htab, 0);
}

/**
 * Helper function to delete data from the module's hash table.
 * Frees the entry from the hash table.
 */
bool mod_skeleton_delete_data(char *key)
{
    if (!key)
        return false;

    hashdelete(key, &mod_skeleton_data_htab);
    return true;
}

/**
 * List all entries in the module's hash table.
 * Demonstrates iterating over hash table entries.
 * Useful for diagnostics and admin commands.
 */
void mod_skeleton_list_data(dbref player)
{
    int *hp;
    int count = 0;

    if (!player)
        return;

    notify(player, "\n=== Skeleton Module Data ===");

    for (hp = hash_firstentry(&mod_skeleton_data_htab); hp; hp = hash_nextentry(&mod_skeleton_data_htab))
    {
        count++;
    }

    raw_notify(player, "Total entries: %d", count);
    log_write(LOG_ALWAYS, "MOD", "SKEL", "Listed %d hash table entries\n", count);
}

/**
 * Reset module configuration to default values.
 * Useful during development and debugging.
 */
void mod_skeleton_reset_defaults(void)
{
    mod_skeleton_config.enabled = 1;

    log_write(LOG_ALWAYS, "MOD", "SKEL", "Configuration reset to defaults");
}

/* ============================================================================
 * END OF SKELETON MODULE
 * ============================================================================
 */

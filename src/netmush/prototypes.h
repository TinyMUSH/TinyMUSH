/**
 * @file prototypes.h
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief All the public functions of the server, one header for each group of files
 * @ingroup headers
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#pragma once

#include <stdint.h>
#include <stdlib.h>
#include <stdarg.h>
#include <stdio.h>
#include <netinet/in.h>
#include <sys/time.h>

#include "typedefs.h"
#include "ansi.h"

#include "core_prototypes.h"
#include "conf_prototypes.h"
#include "net_prototypes.h"
#include "ansi_prototypes.h"
#include "db_prototypes.h"
#include "object_prototypes.h"
#include "player_prototypes.h"
#include "eval_prototypes.h"
#include "functions_prototypes.h"
#include "queue_prototypes.h"
#include "command_prototypes.h"
#include "cmd_prototypes.h"

#include "object_fields.h"
#include "permissions.h" /* After all the others: it uses their functions */

/**
 * @file core_object_lists.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Lists of objects or attributes, on a stack
 * @ingroup core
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

/*
 * ---------------------------------------------------------------------------
 * * Object list management routines:
 * * olist_push, olist_pop, olist_add, olist_first, olist_next
 */

/** @brief Create a new object list at the top of the object list stack */
void olist_push(void)
{
	OLSTK *ol;
	ol = (OLSTK *)XMALLOC(sizeof(OLSTK), "ol");
	ol->next = mushstate.olist;
	mushstate.olist = ol;
	ol->head = NULL;
	ol->tail = NULL;
	ol->cblock = NULL;
	ol->count = 0;
	ol->citm = 0;
}

/** @brief Pop one entire list off the object list stack */
void olist_pop(void)
{
	OLSTK *ol;
	OBLOCK *op, *onext;
	ol = mushstate.olist->next;

	for (op = mushstate.olist->head; op != NULL; op = onext)
	{
		onext = op->next;
		XFREE(op);
	}

	XFREE(mushstate.olist);
	mushstate.olist = ol;
}

/** @brief Add an entry to the object list */
void olist_add(dbref item)
{
	OBLOCK *op;

	if (!mushstate.olist->head)
	{
		op = (OBLOCK *)XMALLOC(LBUF_SIZE, "op");
		mushstate.olist->head = mushstate.olist->tail = op;
		mushstate.olist->count = 0;
		op->next = NULL;
	}
	else if ((size_t)mushstate.olist->count >= OBLOCK_SIZE)
	{
		op = (OBLOCK *)XMALLOC(LBUF_SIZE, "op");
		mushstate.olist->tail->next = op;
		mushstate.olist->tail = op;
		mushstate.olist->count = 0;
		op->next = NULL;
	}
	else
	{
		op = mushstate.olist->tail;
	}

	op->data[mushstate.olist->count++] = item;
}

/** @brief Return the first entry in the object list */
dbref olist_first(void)
{
	if (!mushstate.olist->head)
	{
		return NOTHING;
	}

	if ((mushstate.olist->head == mushstate.olist->tail) && (mushstate.olist->count == 0))
	{
		return NOTHING;
	}

	mushstate.olist->cblock = mushstate.olist->head;
	mushstate.olist->citm = 0;
	return mushstate.olist->cblock->data[mushstate.olist->citm++];
}

/**
 * @brief Next object of the list, after olist_first()
 *
 * @return The object, or NOTHING at the end
 */
dbref olist_next(void)
{
	dbref thing;

	if (!mushstate.olist->cblock)
	{
		return NOTHING;
	}

	if ((mushstate.olist->cblock == mushstate.olist->tail) && (mushstate.olist->citm >= mushstate.olist->count))
	{
		return NOTHING;
	}

	thing = mushstate.olist->cblock->data[mushstate.olist->citm++];

	if (mushstate.olist->citm >= OBLOCK_SIZE)
	{
		mushstate.olist->cblock = mushstate.olist->cblock->next;
		mushstate.olist->citm = 0;
	}

	return thing;
}

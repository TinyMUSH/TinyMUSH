
/**
 * @file db_serialization.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief UDB object serialization shared by both backends: load/store bundled attributes and walk them efficiently.
 * @ingroup db
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms of the Artistic License,
 *            as specified in the COPYING file.
 *
 * @note Why not just write the attributes individually to disk? When synchronous
 *       writes are expensive, coalescing many attribute writes into a single
 *       operation yields a big speedup, especially for flatfile import/export.
 *       Sequential reads of a bundled object also get an implicit prefetch win.
 *
 *       While this was written decades ago, even an unoptimized sequence would
 *       likely be acceptable on modern hardware. If you want to feel the pain,
 *       dust off a retro box and benchmark it yourself.
 */

#include "config.h"

#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"
#include "db_storage.h"

#include <stdbool.h>
#include <string.h>
#include <limits.h>

/* With more attributes, it is faster to keep the object in a pipeline than to search its record each time */
#define PEEK_ATTRIBUTES 64

/* An object that is read again and again also gets a pipeline: PEEK_READS times, with less than PEEK_DISTANCE reads of others
 * in between. With more objects than pipelines, in turn, the distance is longer: they would only push each other out. */
#define PEEK_READS 16
#define PEEK_DISTANCE (4 * NUM_OBJPIPES)
#define PEEK_OBJECTS 1024 /* A power of 2 */

/** @brief Free an object of the cache, and its attributes */
static void objfree(UDB_OBJECT *o)
{
    int i;
    UDB_ATTRIB *a;

    if (!o->atrs)
    {
        XFREE(o);
        return;
    }

    a = o->atrs;

    for (i = 0; i < o->at_count; i++)
    {
        XFREE(a[i].data);
    }

    XFREE(a);
    XFREE(o);
}

/**
 * @brief Read the record of an object
 *
 * @param data Record
 * @param size Size of the record
 * @return UDB_OBJECT*, or NULL if the record is damaged
 */
static UDB_OBJECT *unroll_obj(const char *data, int size)
{
    UDB_OBJECT *o = NULL;
    unsigned int name = 0;
    int count = 0, left = size - OBJ_HEADER_SIZE;

    if (left < 0)
    {
        return NULL;
    }

    XMEMCPY(&name, data, sizeof(unsigned int));
    XMEMCPY(&count, data + sizeof(unsigned int), sizeof(int));
    data += OBJ_HEADER_SIZE;

    if (count < 0 || count > left / (int)ATTR_HEADER_SIZE)
    {
        return NULL;
    }

    o = (UDB_OBJECT *)XMALLOC(sizeof(UDB_OBJECT), "o");
    o->name = name;
    o->dirty = 0;
    o->at_count = 0;
    o->atrs = count ? (UDB_ATTRIB *)XMALLOC(count * sizeof(UDB_ATTRIB), "o->atrs") : NULL;

    while (o->at_count < count)
    {
        UDB_ATTRIB *a = &o->atrs[o->at_count];

        /* The sizes come from the disk: each text must be inside of the record, and complete */
        if (left < (int)ATTR_HEADER_SIZE)
        {
            break;
        }

        XMEMCPY(&a->size, data, sizeof(int));
        XMEMCPY(&a->attrnum, data + sizeof(int), sizeof(int));
        data += ATTR_HEADER_SIZE;
        left -= ATTR_HEADER_SIZE;

        if (a->size <= 0 || a->size > left || data[a->size - 1] != '\0')
        {
            break;
        }

        a->data = (char *)XMALLOC(a->size, "a->data");
        XMEMCPY(a->data, data, a->size);
        data += a->size;
        left -= a->size;
        o->at_count++;
    }

    if (o->at_count < count)
    {
        objfree(o);
        return NULL;
    }

    return o;
}

/** @brief Rollup an object structure into a single buffer for a write to disk */
static char *rollup_obj(UDB_OBJECT *o)
{
    int i;
    UDB_ATTRIB *a;
    char *dptr, *data;
    dptr = data = (char *)XMALLOC(obj_siz(o), "data");
    /*
     * Mark the object as clean
     */
    o->dirty = 0;

    /*
     * Write out the object header
     */

    if (XMEMCPY((void *)dptr, (void *)&(o->name), sizeof(unsigned int)) == NULL)
    {
        return NULL;
    }

    dptr += sizeof(unsigned int);

    if (XMEMCPY((void *)dptr, (void *)&(o->at_count), sizeof(int)) == NULL)
    {
        return NULL;
    }

    dptr += sizeof(int);
    /*
     * Now do the attributes, one at a time.
     */
    a = o->atrs;

    for (i = 0; i < o->at_count; i++)
    {
        /*
         * Attribute size.
         */
        if (XMEMCPY((void *)dptr, (void *)&(a[i].size), sizeof(int)) == NULL)
        {
            return NULL;
        }

        dptr += sizeof(int);

        /*
         * Attribute number
         */

        if (XMEMCPY((void *)dptr, (void *)&(a[i].attrnum), sizeof(int)) == NULL)
        {
            return NULL;
        }

        dptr += sizeof(int);

        /*
         * Attribute data
         */

        if (XMEMCPY((void *)dptr, (void *)a[i].data, a[i].size) == NULL)
        {
            return NULL;
        }

        dptr += a[i].size;
    }

    /*
     * That's all she wrote.
     */
    return data;
}

/** @brief Return the size, on disk, the thing is going to take up */
int obj_siz(UDB_OBJECT *o)
{
    int i;
    int siz;
    siz = OBJ_HEADER_SIZE;

    for (i = 0; i < o->at_count; i++)
    {
        siz += (((o->atrs)[i]).size + ATTR_HEADER_SIZE);
    }

    return (siz);
}

/**
 * @brief Place of an attribute in an object in memory, or -1
 *
 * @param anam            Attribute
 * @param obj             Object
 * @param insertion_point Gets the place where it should be, or NULL
 */
static int find_attrib_slot(int anam, UDB_OBJECT *obj, int *insertion_point)
{
    if (!obj || obj->at_count <= 0 || !obj->atrs)
    {
        if (insertion_point)
        {
            *insertion_point = 0;
        }
        return -1;
    }

    int lo = 0;
    int hi = obj->at_count - 1;
    UDB_ATTRIB *a = obj->atrs;

    while (lo <= hi)
    {
        int mid = ((hi - lo) >> 1) + lo;

        if (a[mid].attrnum == anam)
        {
            return mid;
        }

        if (a[mid].attrnum > anam)
        {
            hi = mid - 1;
        }
        else
        {
            lo = mid + 1;
        }
    }

    if (insertion_point)
    {
        *insertion_point = lo;
    }

    return -1;
}

/**
 * @brief Text of an attribute of an object in memory
 *
 * @param anam Attribute
 * @param obj  Object
 * @return Text of the object, not to free, or NULL
 */
static char *obj_get_attrib(int anam, UDB_OBJECT *obj)
{
    if (!obj->atrs || obj->at_count <= 0)
    {
        return NULL;
    }

    int idx = find_attrib_slot(anam, obj, NULL);
    return (idx >= 0) ? (char *)obj->atrs[idx].data : NULL;
}

/**
 * @brief Change an attribute of an object in memory
 *
 * @param anam  Attribute
 * @param obj   Object
 * @param value Text, which now belongs to the object
 */
static void obj_set_attrib(int anam, UDB_OBJECT *obj, char *value)
{
    int insert_at = 0;
    UDB_ATTRIB *a;

    /*
     * Demands made elsewhere insist that we cope with the case of an
     * * empty object.
     */

    if (obj->atrs == NULL)
    {
        a = (UDB_ATTRIB *)XMALLOC(sizeof(UDB_ATTRIB), "a");
        obj->atrs = a;
        obj->at_count = 1;
        a[0].attrnum = anam;
        a[0].data = (char *)value;
        a[0].size = strlen(value) + 1;
        return;
    }
    int idx = find_attrib_slot(anam, obj, &insert_at);

    if (idx >= 0)
    {
        a = obj->atrs;
        XFREE(a[idx].data);
        a[idx].data = (char *)value;
        a[idx].size = strlen(value) + 1;
        return;
    }

    a = (UDB_ATTRIB *)XREALLOC(obj->atrs, (obj->at_count + 1) * sizeof(UDB_ATTRIB), "a");

    if (insert_at < obj->at_count)
    {
        XMEMMOVE((void *)(a + insert_at + 1), (void *)(a + insert_at), (obj->at_count - insert_at) * sizeof(UDB_ATTRIB));
    }

    a[insert_at].data = value;
    a[insert_at].attrnum = anam;
    a[insert_at].size = strlen(value) + 1;
    obj->at_count++;
    obj->atrs = a;
}

/**
 * @brief Remove an attribute of an object in memory
 *
 * @param anam Attribute
 * @param obj  Object
 */
static void obj_del_attrib(int anam, UDB_OBJECT *obj)
{
    if (!obj->at_count || !obj->atrs)
    {
        return;
    }

    if (obj->at_count < 0)
    {
        abort();
    }

    int idx = find_attrib_slot(anam, obj, NULL);

    if (idx < 0)
    {
        return;
    }

    UDB_ATTRIB *a = obj->atrs;
    XFREE(a[idx].data);
    obj->at_count--;

    if (idx != obj->at_count)
    {
        XMEMCPY((void *)(a + idx), (void *)(a + idx + 1), (obj->at_count - idx) * sizeof(UDB_ATTRIB));
    }

    if (obj->at_count == 0)
    {
        XFREE(obj->atrs);
        obj->atrs = NULL;
    }
}

/* Now let's define the functions that the cache actually uses. These
 * 'pipeline' attribute writes using a pair of object structures. When
 * the object which is being read or written to changes, we have to
 * dump the current object, and bring in the new one. */

/** @brief Read the attributes of an object, which can have none */
static UDB_OBJECT *read_obj(unsigned int obj)
{
    UDB_DATA key, data;
    UDB_OBJECT *object = NULL;

    key.dptr = &obj;
    key.dsize = sizeof(int);
    data = db_get(key, DBTYPE_ATTRIBUTE);

    if (data.dptr)
    {
        object = unroll_obj(data.dptr, data.dsize);
        XFREE(data.dptr);

        if (!object)
        {
            log_write(LOG_PROBLEMS, "ERR", "CACHE", "The attributes of object #%u are damaged, and ignored", obj);
        }
    }

    if (!object)
    {
        object = (UDB_OBJECT *)XMALLOC(sizeof(UDB_OBJECT), "object");
        object->name = obj;
        object->at_count = 0;
        object->atrs = NULL;
    }

    object->dirty = 0;
    return object;
}

/** @brief Return the pipeline of an object, or NULL if it has none */
static UDB_OBJECT *find_objpipe(unsigned int obj)
{
    for (int i = 0; i < NUM_OBJPIPES; i++)
    {
        if (mushstate.objpipes[i] && mushstate.objpipes[i]->name == obj)
        {
            mushstate.objpipes[i]->counter = mushstate.objc;
            mushstate.objc++;
            return mushstate.objpipes[i];
        }
    }

    return NULL;
}

/** @brief Return an object pipeline */
static UDB_OBJECT *get_free_objpipe(unsigned int obj)
{
    UDB_DATA key, data;
    UDB_OBJECT *object;
    int i, j = 0;

    /*
     * Try to see if it's already in a pipeline first
     */

    if ((object = find_objpipe(obj)) != NULL)
    {
        return object;
    }

    /*
     * Look for an empty pipeline
     */

    for (i = 0; i < NUM_OBJPIPES; i++)
    {
        if (!mushstate.objpipes[i])
        {
            mushstate.objpipes[i] = read_obj(obj);
            mushstate.objpipes[i]->counter = mushstate.objc;
            mushstate.objc++;
            return mushstate.objpipes[i];
        }

        if (mushstate.objpipes[i]->counter < mushstate.objpipes[j]->counter)
        {
            j = i;
        }
    }

    /*
     * We got here, so we have to push the oldest object out. If it's
     * * dirty, write it first
     */

    if (mushstate.objpipes[j]->dirty)
    {
        data.dptr = rollup_obj(mushstate.objpipes[j]);
        data.dsize = obj_siz(mushstate.objpipes[j]);
        key.dptr = &mushstate.objpipes[j]->name;
        key.dsize = sizeof(int);
        db_lock();
        db_put(key, data, DBTYPE_ATTRIBUTE);
        db_unlock();
        XFREE(data.dptr);
    }

    objfree(mushstate.objpipes[j]);
    mushstate.objpipes[j] = read_obj(obj);
    mushstate.objpipes[j]->counter = mushstate.objc;
    mushstate.objc++;
    return mushstate.objpipes[j];
}

/** @brief Tell if an object without a pipeline is read so often that it needs one */
static bool is_read_often(unsigned int obj)
{
    static struct
    {
        unsigned int obj;  /* Object */
        unsigned int last; /* Value of the clock at its last read */
        int reads;         /* Reads that were close to one another */
    } objects[PEEK_OBJECTS], *o;
    static unsigned int clock = 0;

    o = &objects[obj & (PEEK_OBJECTS - 1)];
    clock++;

    if (o->obj != obj || clock - o->last > PEEK_DISTANCE)
    {
        o->obj = obj;
        o->reads = 0;
    }

    o->last = clock;

    if (++o->reads < PEEK_READS)
    {
        return false;
    }

    o->reads = 0;
    return true;
}

/**
 * @brief Read an attribute in the record of its object, if the database can show it: the other attributes are not copied
 *
 * @param anum  Attribute
 * @param obj   Object without a pipeline
 * @param value Gets a copy of the text, or NULL if there is no such attribute
 * @return false if the object needs a pipeline
 */
static bool peek_attrib(int anum, unsigned int obj, char **value)
{
    UDB_DATA record;
    const char *data;
    int count = 0, left;

    *value = NULL;

    if (is_read_often(obj) || !db_peek((UDB_DATA){&obj, sizeof(obj)}, DBTYPE_ATTRIBUTE, &record))
    {
        return false;
    }

    if (!record.dptr)
    {
        return true;
    }

    data = record.dptr;

    if ((left = record.dsize - OBJ_HEADER_SIZE) < 0)
    {
        return false;
    }

    XMEMCPY(&count, data + sizeof(unsigned int), sizeof(int));

    if (count < 0 || count > PEEK_ATTRIBUTES)
    {
        return false;
    }

    data += OBJ_HEADER_SIZE;

    /* Sorted by number. read_obj() says it in the log if the record is damaged */
    for (int size = 0, number = 0; count > 0; count--, data += size, left -= size)
    {
        if ((left -= ATTR_HEADER_SIZE) < 0)
        {
            return false;
        }

        XMEMCPY(&size, data, sizeof(int));
        XMEMCPY(&number, data + sizeof(int), sizeof(int));
        data += ATTR_HEADER_SIZE;

        if (size <= 0 || size > left || data[size - 1] != '\0')
        {
            return false;
        }

        if (number >= anum)
        {
            *value = (number == anum) ? XSTRDUP(data, "value") : NULL;
            return true;
        }
    }

    return true;
}

/**
 * @brief Read an attribute
 *
 * @param anum Attribute
 * @param obj  Object
 * @return Copy of the text, to free with XFREE(), or NULL
 */
char *pipe_get_attrib(int anum, unsigned int obj)
{
    UDB_OBJECT *object;
    char *value, *tmp;

    if ((object = find_objpipe(obj)) == NULL)
    {
        if (peek_attrib(anum, obj, &value))
        {
            return value;
        }

        object = get_free_objpipe(obj);
    }

    value = obj_get_attrib(anum, object);

    if (value)
    {
        tmp = XSTRDUP(value, "tmp");
        return tmp;
    }
    else
    {
        return NULL;
    }
}

/**
 * @brief Write an attribute. It goes to the database later
 *
 * @param anum  Attribute
 * @param obj   Object
 * @param value Text. It is copied
 */
void pipe_set_attrib(int anum, unsigned int obj, char *value)
{
    UDB_OBJECT *object;
    char *newvalue;
    /*
     * Write the damn thing
     */
    object = get_free_objpipe(obj);
    object->dirty = 1;
    newvalue = XSTRDUP(value, "newvalue");
    obj_set_attrib(anum, object, newvalue);
    return;
}

/**
 * @brief Delete an attribute. It goes to the database later
 *
 * @param anum Attribute
 * @param obj  Object
 */
void pipe_del_attrib(int anum, unsigned int obj)
{
    UDB_OBJECT *object;
    /*
     * Write the damn thing
     */
    object = get_free_objpipe(obj);
    object->dirty = 1;
    obj_del_attrib(anum, object);
    return;
}

/** @brief Write to the database the objects of the cache that changed */
void attrib_sync(void)
{
    UDB_DATA key, data;
    int i;

    /*
     * Make sure dirty objects are written to disk
     */

    for (i = 0; i < NUM_OBJPIPES; i++)
    {
        if (mushstate.objpipes[i] && mushstate.objpipes[i]->dirty)
        {
            data.dptr = rollup_obj(mushstate.objpipes[i]);
            data.dsize = obj_siz(mushstate.objpipes[i]);
            key.dptr = &mushstate.objpipes[i]->name;
            key.dsize = sizeof(int);
            mushstate.objpipes[i]->dirty = (db_put(key, data, DBTYPE_ATTRIBUTE) != 0);
            XFREE(data.dptr);
        }
    }
}

/** @brief The last writes were lost: write again the objects that are still in memory */
void attrib_set_dirty(void)
{
    for (int i = 0; i < NUM_OBJPIPES; i++)
    {
        if (mushstate.objpipes[i])
        {
            mushstate.objpipes[i]->dirty = 1;
        }
    }
}

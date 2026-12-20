#include "balist.h"
#include "baerr.h"
#include "balibtyp.h"

#include <string.h>

RwSList *_rwSListCreate(RwInt32 size, RwUInt32 hint)
{
    RwSList *sList;

    sList = (RwSList *)RwMalloc(sizeof(RwSList), hint);
    if (sList == NULL)
    {
        RWERROR((E_RW_NOMEM, sizeof(RwSList)));
        return NULL;
    }

    // room for 20 entries to start with; the list grows by a quarter when it fills up
    sList->numElementsFilled = 0;
    sList->numElementsAlloced = 20;
    sList->entrySize = size;

    sList->listElements = (RwUInt8 *)RwMalloc(size * 20, hint);
    if (sList->listElements == NULL)
    {
        RWERROR((E_RW_NOMEM, sList->numElementsAlloced * sList->entrySize));
        RwFree(sList);
        return NULL;
    }

    return sList;
}

void _rwSListEmpty(RwSList *sList)
{
    sList->numElementsFilled = 0;
}

void *_rwSListGetNewEntry(RwSList *sList, RwUInt32 hint)
{
    void *pData;

    if (sList->numElementsFilled >= sList->numElementsAlloced)
    {
        RwUInt8 *cpNew;

        cpNew = (RwUInt8 *)RwRealloc(sList->listElements,
                                     (sList->numElementsAlloced + (sList->numElementsAlloced / 4)) * sList->entrySize,
                                     hint);
        if (cpNew == NULL)
        {
            RWERROR((E_RW_NOMEM, (sList->numElementsAlloced + (sList->numElementsAlloced / 4)) * sList->entrySize));
            return NULL;
        }

        sList->listElements = cpNew;
        sList->numElementsAlloced += sList->numElementsAlloced / 4;
    }

    pData = &sList->listElements[sList->numElementsFilled * sList->entrySize];
    sList->numElementsFilled++;

    return pData;
}

void *_rwSListGetNewEntries(RwSList *sList, RwInt32 count, RwUInt32 hint)
{
    void *pData;

    if ((sList->numElementsFilled + count) >= sList->numElementsAlloced)
    {
        RwUInt8 *cpNew;

        cpNew = (RwUInt8 *)RwRealloc(
            sList->listElements,
            (sList->numElementsAlloced + count + (sList->numElementsAlloced / 4)) * sList->entrySize, hint);
        if (cpNew == NULL)
        {
            RWERROR(
                (E_RW_NOMEM, (sList->numElementsAlloced + count + (sList->numElementsAlloced / 4)) * sList->entrySize));
            return NULL;
        }

        sList->listElements = cpNew;
        sList->numElementsAlloced = sList->numElementsAlloced + count + (sList->numElementsAlloced / 4);
    }

    pData = &sList->listElements[sList->numElementsFilled * sList->entrySize];
    sList->numElementsFilled += count;

    return pData;
}

RwBool _rwSListDestroyEntry(RwSList *sList, RwInt32 entry)
{
    RwInt32 nAfter;
    RwUInt8 *listElements;

    // Move the entries after this one down by one
    nAfter = sList->numElementsFilled - entry;
    listElements = &sList->listElements[sList->entrySize * entry];

    while (nAfter > 1)
    {
        memcpy(listElements, listElements + sList->entrySize, sList->entrySize);
        listElements += sList->entrySize;
        nAfter--;
    }

    sList->numElementsFilled--;

    return TRUE;
}

void _rwSListDestroyEndEntries(RwSList *sList, RwInt32 amount)
{
    sList->numElementsFilled -= amount;
}

void *_rwSListGetArray(RwSList *sList)
{
    if (sList->numElementsFilled)
    {
        return sList->listElements;
    }

    return NULL;
}

RwBool _rwSListReleaseArray(RwSList *sList)
{
    return TRUE;
}

RwBool _rwSListDestroy(RwSList *sList)
{
    if (sList->listElements && sList->numElementsAlloced)
    {
        RwFree(sList->listElements);
        sList->listElements = NULL;
        sList->numElementsAlloced = 0;
    }

    RwFree(sList);

    return TRUE;
}

RwBool _rwSListDestroyArray(RwUInt8 *array)
{
    RwFree(array);

    return TRUE;
}

RwInt32 _rwSListGetNumEntries(const RwSList *sList)
{
    return sList->numElementsFilled;
}

void *_rwSListToArray(RwSList *sList)
{
    RwUInt8 *cpNew;

    if (sList->numElementsFilled)
    {
        cpNew = sList->listElements;
    }
    else
    {
        cpNew = NULL;

        if (sList->listElements)
        {
            RwFree(sList->listElements);
            sList->listElements = NULL;
        }
    }

    RwFree(sList);

    return cpNew;
}

void *_rwSListGetEntry(RwSList *sList, RwInt32 entry)
{
    return &sList->listElements[sList->entrySize * entry];
}

void *_rwSListGetBegin(RwSList *sList)
{
    return sList->listElements;
}

void *_rwSListGetEnd(RwSList *sList)
{
    return &sList->listElements[sList->entrySize * sList->numElementsFilled];
}

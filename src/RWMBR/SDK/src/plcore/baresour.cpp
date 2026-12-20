#include "baresour.h"
#include "baerr.h"
#include "rwdbgerr.h"

#include <stddef.h>

// RenderWare's (not in the DWARF)
#define rwLinkListGetLastLLLink(list) ((list)->link.prev)
#define rwLinkListEmpty(list) (((list)->link.next) == (&(list)->link))

RwModuleInfo resourcesModule;

static rwResources *ResourcesInit(rwResources *res, RwUInt32 size)
{
    res->maxSize = size;
    rwLinkListInitialize(&res->entriesA);
    rwLinkListInitialize(&res->entriesB);
    res->freeEntries = &res->entriesB;
    res->usedEntries = &res->entriesA;
    res->currentSize = 0;
    res->reusageSize = 0;

    return res;
}

void *_rwResourcesOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    RwUInt32 arenaSize;

    resourcesModule.globalsOffset = offset;

    arenaSize = RWSRCGLOBAL(resArenaInitSize);

    if (!ResourcesInit(&RWRESOURCESGLOBAL(res), arenaSize))
    {
        return NULL;
    }

    resourcesModule.numInstances++;

    return instance;
}

void *_rwResourcesClose(void *instance, RwInt32 offset, RwInt32 size)
{
    RwResourcesEmptyArena();

    resourcesModule.numInstances--;

    return instance;
}

RwBool RwResourcesFreeResEntry(RwResEntry *entry)
{
    if (entry->destroyNotify)
    {
        entry->destroyNotify(entry);
    }

    if (entry->ownerRef)
    {
        *entry->ownerRef = NULL;
    }

    // RwFree in both branches, as in the original: its line table has the two calls on different lines (233 and 246)
    // and the shared blx at line 0, the mark of BranchFolding merging two copies' tails
    if (entry->link.next)
    {
        rwLinkListRemoveLLLink(&entry->link);
        RWRESOURCESGLOBAL(res.currentSize) -= entry->size;
        RwFree(entry);
    }
    else
    {
        RwFree(entry);
    }

    return TRUE;
}

void _rwResourcesPurge()
{
    RwLinkList *freeEntries, *usedEntries;

    freeEntries = RWRESOURCESGLOBAL(res.freeEntries);
    usedEntries = RWRESOURCESGLOBAL(res.usedEntries);

    // move the free entries to the end of the used list, then swap the lists: everything ends up free again
    if (!rwLinkListEmpty(freeEntries))
    {
        if (rwLinkListEmpty(usedEntries))
        {
            usedEntries->link.next = freeEntries->link.next;
            usedEntries->link.next->prev = &usedEntries->link;
            usedEntries->link.prev = freeEntries->link.prev;
            usedEntries->link.prev->next = &usedEntries->link;
        }
        else
        {
            RwLLLink *first, *last;

            last = usedEntries->link.prev;
            first = freeEntries->link.next;

            last->next = first;
            first->prev = last;

            last = freeEntries->link.prev;

            last->next = &usedEntries->link;
            usedEntries->link.prev = last;
        }

        rwLinkListInitialize(freeEntries);
    }

    RWRESOURCESGLOBAL(res.usedEntries) = freeEntries;
    RWRESOURCESGLOBAL(res.freeEntries) = usedEntries;
    RWRESOURCESGLOBAL(res.reusageSize) = 0;
}

RwResEntry *RwResourcesAllocateResEntry(void *owner, RwResEntry **ownerRef, RwInt32 size,
                                        RwResEntryDestroyNotify destroyNotify)
{
    RwResEntry *entry;
    RwBool exhaustedOptions = FALSE;

    while (!exhaustedOptions)
    {
        RwLLLink *end, *cur;

        if ((RWRESOURCESGLOBAL(res.currentSize) + size) <= RWRESOURCESGLOBAL(res.maxSize))
        {
            entry = (RwResEntry *)RwMalloc(sizeof(RwResEntry) + size, 0);
            if (!entry)
            {
                RWERROR((E_RW_NOMEM, sizeof(RwResEntry) + size));
                return NULL;
            }
        }
        else
        {
            entry = NULL;
        }

        if (entry)
        {
            rwLinkListAddLLLink(RWRESOURCESGLOBAL(res.usedEntries), &entry->link);
            entry->owner = owner;
            entry->size = size;
            entry->ownerRef = ownerRef;
            entry->destroyNotify = destroyNotify;
            RWRESOURCESGLOBAL(res.currentSize) += size;

            if (ownerRef)
            {
                *ownerRef = entry;
            }

            return entry;
        }

        cur = rwLinkListGetLastLLLink(RWRESOURCESGLOBAL(res.freeEntries));
        end = rwLinkListGetTerminator(RWRESOURCESGLOBAL(res.freeEntries));
        if (cur != end)
        {
            entry = rwLLLinkGetData(cur, RwResEntry, link);
            RwResourcesFreeResEntry(entry);
        }
        else
        {
            cur = rwLinkListGetLastLLLink(RWRESOURCESGLOBAL(res.usedEntries));
            end = rwLinkListGetTerminator(RWRESOURCESGLOBAL(res.usedEntries));
            if (cur != end)
            {
                entry = rwLLLinkGetData(cur, RwResEntry, link);
                RWRESOURCESGLOBAL(res.reusageSize) += entry->size;
                RwResourcesFreeResEntry(entry);
            }
            else
            {
                exhaustedOptions = TRUE;
            }
        }
    }

    if (ownerRef)
    {
        *ownerRef = NULL;
    }

    RWERROR((E_RW_INSUFFICIENTRESOURCES, size));
    return NULL;
}

RwBool RwResourcesSetArenaSize(RwUInt32 size)
{
    rwResources *res;

    if (resourcesModule.numInstances)
    {
        res = &RWRESOURCESGLOBAL(res);

        res->maxSize = size;

        while (res->currentSize > res->maxSize)
        {
            RwLLLink *end, *cur;

            // free the least recently used entry: from the free list first, else from the used one
            end = rwLinkListGetTerminator(res->freeEntries);
            cur = rwLinkListGetLastLLLink(res->freeEntries);

            if (cur != end)
            {
                RwResEntry *entry = rwLLLinkGetData(cur, RwResEntry, link);

                RwResourcesFreeResEntry(entry);
            }
            else
            {
                end = rwLinkListGetTerminator(res->usedEntries);
                cur = rwLinkListGetLastLLLink(res->usedEntries);

                if (cur == end)
                {
                    return FALSE;
                }

                {
                    RwResEntry *entry = rwLLLinkGetData(cur, RwResEntry, link);

                    RwResourcesFreeResEntry(entry);
                }
            }
        }
    }
    else
    {
        RWSRCGLOBAL(resArenaInitSize) = size;
    }

    return TRUE;
}

RwInt32 RwResourcesGetArenaSize()
{
    return RWRESOURCESGLOBAL(res.maxSize);
}

RwInt32 RwResourcesGetArenaUsage()
{
    RwLLLink *cur, *end;
    RwInt32 usage = RWRESOURCESGLOBAL(res.reusageSize);

    cur = rwLinkListGetFirstLLLink(RWRESOURCESGLOBAL(res.usedEntries));
    end = rwLinkListGetTerminator(RWRESOURCESGLOBAL(res.usedEntries));
    while (cur != end)
    {
        RwResEntry *entry = rwLLLinkGetData(cur, RwResEntry, link);

        usage += entry->size;
        cur = rwLLLinkGetNext(cur);
    }

    return usage;
}

RwBool RwResourcesEmptyArena()
{
    RwLLLink *cur, *end;

    rwLinkListGetLastLLLink(&RWRESOURCESGLOBAL(res.entriesA))->next =
        rwLinkListGetFirstLLLink(&RWRESOURCESGLOBAL(res.entriesB));

    cur = rwLinkListGetFirstLLLink(&RWRESOURCESGLOBAL(res.entriesA));
    end = rwLinkListGetTerminator(&RWRESOURCESGLOBAL(res.entriesB));

    while (cur != end)
    {
        RwResEntry *entry = rwLLLinkGetData(cur, RwResEntry, link);

        cur = rwLLLinkGetNext(cur);
        RwResourcesFreeResEntry(entry);
    }

    rwLinkListInitialize(&RWRESOURCESGLOBAL(res.entriesA));
    rwLinkListInitialize(&RWRESOURCESGLOBAL(res.entriesB));
    RWRESOURCESGLOBAL(res.reusageSize) = 0;

    return TRUE;
}

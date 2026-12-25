#include "bamemory.h"
#include "balibtyp.h"

#include <stdlib.h>
#include <string.h>

// RenderWare's (not in the DWARF): the free list's flags
#define rwFREELISTFLAG_STATIC 0x00000001
#define rwFREELISTFLAG_FREEBLOCKS 0x00000002

#define rwLinkListEmpty(list) (((list)->link.next) == (&(list)->link))

static RwBool FreeListsEnabled = TRUE;

static RwLinkList _freeListList;
static RwFreeList *_masterFreeListPtr;
static RwFreeList _masterFreeList;

void _rwFreeListEnable(RwBool enabled)
{
    FreeListsEnabled = enabled;
}

static RwFreeList *FreeListCreate(RwUInt32 entrySize, RwUInt32 entriesPerBlock, RwUInt32 alignment, RwUInt32 blocks,
                                  RwFreeList *freeList);

static RwBool _rwFreeListModuleOpen()
{
    rwLinkListInitialize(&_freeListList);

    _masterFreeListPtr = FreeListCreate(sizeof(RwFreeList), 16, sizeof(RwUInt32), 0, &_masterFreeList);
    if (!_masterFreeListPtr)
    {
        return FALSE;
    }

    rwLinkListRemoveLLLink(&_masterFreeListPtr->link);

    return TRUE;
}

static void _rwFreeListModuleClose()
{
    RwFreeList *freeList;
    RwLLLink *lastLink, *link;

    lastLink = rwLinkListGetTerminator(&_freeListList);
    link = rwLinkListGetFirstLLLink(&_freeListList);

    // destroying a free list unlinks it, so the loop always takes the list's first
    while (link != lastLink)
    {
        freeList = rwLLLinkGetData(link, RwFreeList, link);
        RwFreeListDestroy(freeList);
        link = rwLinkListGetFirstLLLink(&_freeListList);
    }

    RwFreeListDestroy(_masterFreeListPtr);
    _masterFreeListPtr = NULL;
}

static void _RwFreeListFree(RwFreeList *freeList);

static RwFreeList *FreeListCreate(RwUInt32 entrySize, RwUInt32 entriesPerBlock, RwUInt32 alignment, RwUInt32 blocks,
                                  RwFreeList *freeList)
{
    RwUInt32 alignedBlockSize;
    RwUInt32 heapSize;

    if (!FreeListsEnabled)
    {
        blocks = 0;
    }

    if (!alignment)
    {
        alignment = sizeof(RwUInt32);
    }

    if (freeList)
    {
        freeList->flags = rwFREELISTFLAG_STATIC | rwFREELISTFLAG_FREEBLOCKS;
    }
    else
    {
        freeList = _masterFreeListPtr ? (RwFreeList *)RwFreeListAlloc(_masterFreeListPtr, 0)
                                      : (RwFreeList *)RwMalloc(sizeof(RwFreeList), 0);

        if (!freeList)
        {
            return NULL;
        }

        freeList->flags = rwFREELISTFLAG_FREEBLOCKS;
    }

    alignedBlockSize = (entrySize + alignment - 1) & ~(alignment - 1);
    heapSize = ((entriesPerBlock + 15) >> 3) & ~1;

    freeList->entrySize = alignedBlockSize;
    freeList->entriesPerBlock = entriesPerBlock;
    freeList->heapSize = heapSize;
    freeList->alignment = alignment;
    rwLinkListInitialize(&freeList->blockList);

    if (blocks)
    {
        do
        {
            void *block =
                RwMalloc(sizeof(RwLLLink) + heapSize + alignment + (alignedBlockSize * entriesPerBlock) - 1, 0);

            if (!block)
            {
                _RwFreeListFree(freeList);
                return NULL;
            }

            {
                RwLLLink *link = (RwLLLink *)block;

                link->next = NULL;
                link->prev = NULL;
                rwLinkListAddLLLink(&freeList->blockList, link);
                memset(((RwUInt8 *)block) + sizeof(RwLLLink), 0, heapSize);
            }
        } while (--blocks);
    }

    rwLinkListAddLLLink(&_freeListList, &freeList->link);

    return freeList;
}

RwFreeList *RwFreeListCreate(RwInt32 entrySize, RwInt32 entriesPerBlock, RwInt32 alignment)
{
    return FreeListCreate(entrySize, entriesPerBlock, alignment, 1, NULL);
}

RwFreeList *RwFreeListCreateAndPreallocateSpace(RwInt32 entrySize, RwInt32 entriesPerBlock, RwInt32 alignment,
                                                RwInt32 numBlocksToPreallocate,
                                                RwFreeList *inPlaceSpaceForFreeListStruct)
{
    return FreeListCreate(entrySize, entriesPerBlock, alignment, numBlocksToPreallocate, inPlaceSpaceForFreeListStruct);
}

static void _RwFreeListFree(RwFreeList *freeList)
{
    RwLLLink *link;
    RwLLLink *lastLink;

    lastLink = rwLinkListGetTerminator(&freeList->blockList);
    link = rwLinkListGetFirstLLLink(&freeList->blockList);

    while (link != lastLink)
    {
        rwLinkListRemoveLLLink(link);
        RwFree(link);
        link = rwLinkListGetFirstLLLink(&freeList->blockList);
    }

    if (!(freeList->flags & rwFREELISTFLAG_STATIC))
    {
        if (freeList == _masterFreeListPtr || !_masterFreeListPtr)
        {
            RwFree(freeList);
        }
        else
        {
            RwFreeListFree(_masterFreeListPtr, freeList);
        }
    }
}

RwBool RwFreeListDestroy(RwFreeList *freeList)
{
#ifdef SAMP_BUILD
    if (!freeList)
        return FALSE;
#endif
    rwLinkListRemoveLLLink(&freeList->link);
    _RwFreeListFree(freeList);

    return TRUE;
}

void RwFreeListSetFlags(RwFreeList *freeList, RwUInt32 flags)
{
    freeList->flags |= flags & ~rwFREELISTFLAG_STATIC;
}

RwUInt32 RwFreeListGetFlags(RwFreeList *freeList)
{
    return freeList->flags;
}

void *_rwFreeListAllocReal(RwFreeList *freeList)
{
    RwUInt8 heapElement, mask;
    void *freeEntry = NULL;
    RwUInt32 i, j;
    RwUInt32 heapEntries;
    RwUInt8 *heap;
    RwLLLink *link, *lastLink;
    RwUInt32 checkEntries;

    heapEntries = freeList->heapSize;
    link = rwLinkListGetFirstLLLink(&freeList->blockList);
    lastLink = rwLinkListGetTerminator(&freeList->blockList);

    while (link != lastLink)
    {
        heap = ((RwUInt8 *)link) + sizeof(RwLLLink);
        checkEntries = freeList->entriesPerBlock;

        for (i = 0; i < heapEntries; i++)
        {
            heapElement = heap[i];

            if (heapElement != 0xff)
            {
                for (j = 0; (j < 8) && checkEntries; j++, checkEntries--)
                {
                    mask = (RwUInt8)(0x80 >> j);

                    if (!(heapElement & mask))
                    {
                        heap[i] = heapElement | mask;

                        {
                            RwUInt8 *aligned = (RwUInt8 *)(((uintptr_t)(heap + heapEntries + freeList->alignment - 1)) &
                                                           ~((uintptr_t)freeList->alignment - 1));

                            freeEntry = aligned + ((i << 3) + j) * freeList->entrySize;
                        }
                        break;
                    }
                }

                if (freeEntry)
                {
                    return freeEntry;
                }
            }
            else
            {
                checkEntries -= 8;
            }
        }

        link = rwLLLinkGetNext(link);
    }

    {
        void *dataBlock;
        RwLLLink *link;

        dataBlock = RwMalloc(sizeof(RwLLLink) + heapEntries + (freeList->entriesPerBlock * freeList->entrySize) +
                                 freeList->alignment - 1,
                             0);
        if (!dataBlock)
        {
            return NULL;
        }

        link = (RwLLLink *)dataBlock;
        heap = ((RwUInt8 *)dataBlock) + sizeof(RwLLLink);
        memset(heap, 0, heapEntries);
        rwLinkListAddLLLink(&freeList->blockList, link);
        heap[0] = 0x80;

        {
            RwUInt8 *aligned = (RwUInt8 *)(((uintptr_t)(heap + heapEntries + freeList->alignment - 1)) &
                                           ~((uintptr_t)freeList->alignment - 1));

            return aligned;
        }
    }
}

static RwBool FreeListBlockIsEmpty(RwUInt8 *heap, RwUInt32 heapEntries)
{
    RwUInt32 i;
    RwUInt32 sum;

    sum = 0;
    for (i = 0; i < heapEntries; i++)
    {
        sum += heap[i];
    }

    return sum == 0;
}

RwFreeList *_rwFreeListFreeReal(RwFreeList *freeList, void *entry)
{
#ifdef SAMP_BUILD
    if (!freeList || !entry)
        return NULL;
#endif
    RwUInt32 heapEntries;
    void *dataBlock;
    RwLLLink *link, *lastLink;

    link = rwLinkListGetFirstLLLink(&freeList->blockList);
    lastLink = rwLinkListGetTerminator(&freeList->blockList);
    heapEntries = freeList->heapSize;

    while (link != lastLink)
    {
#ifdef SAMP_BUILD
        RwUInt8 *heapPtr = ((RwUInt8 *)link) + sizeof(RwLLLink);
        RwUInt32 align = freeList->alignment ? freeList->alignment : 1;
        dataBlock = (void *)(((uintptr_t)(heapPtr + heapEntries + align - 1)) & ~((uintptr_t)align - 1));

        if ((RwUInt8 *)entry >= (RwUInt8 *)dataBlock &&
            (RwUInt8 *)entry < ((RwUInt8 *)dataBlock) + (freeList->entriesPerBlock * freeList->entrySize))
#else
        dataBlock = ((RwUInt8 *)link) + sizeof(RwLLLink) + heapEntries;

        if ((RwUInt8 *)entry >= (RwUInt8 *)dataBlock &&
            (RwUInt8 *)entry <= ((RwUInt8 *)dataBlock) + (freeList->entriesPerBlock * freeList->entrySize))
#endif
        {
            RwUInt8 *heap = ((RwUInt8 *)link) + sizeof(RwLLLink);
            RwUInt32 entryIndex = ((RwUInt8 *)entry - (RwUInt8 *)dataBlock) / freeList->entrySize;
            RwUInt32 heapElement = entryIndex >> 3;
            RwUInt8 mask = (RwUInt8)(0x80 >> (entryIndex & 7));

            heap[heapElement] &= ~mask;

            if (freeList->flags & rwFREELISTFLAG_FREEBLOCKS)
            {
                if (FreeListBlockIsEmpty(heap, heapEntries))
                {
                    if (link != rwLinkListGetFirstLLLink(&freeList->blockList) || rwLLLinkGetNext(link) != lastLink)
                    {
                        rwLinkListRemoveLLLink(link);
                        RwFree(link);
                    }
                }
            }

            return freeList;
        }

        link = rwLLLinkGetNext(link);
    }

    return NULL;
}

RwInt32 RwFreeListPurge(RwFreeList *freeList)
{
    RwUInt32 heapEntries;
    RwLLLink *link, *lastLink, *nextLink;
    RwUInt32 blocksFreed = 0;

    heapEntries = freeList->heapSize;
    lastLink = rwLinkListGetTerminator(&freeList->blockList);
    link = rwLinkListGetFirstLLLink(&freeList->blockList);

    for (; link != lastLink; link = nextLink)
    {
        RwUInt8 *heap = ((RwUInt8 *)link) + sizeof(RwLLLink);

        rwLinkListRemoveLLLink(link);

        // the last block is always kept
        if (rwLinkListEmpty(&freeList->blockList))
        {
            rwLinkListAddLLLink(&freeList->blockList, link);
            break;
        }

        nextLink = rwLLLinkGetNext(link);

        if (FreeListBlockIsEmpty(heap, heapEntries))
        {
            RwFree(link);
            blocksFreed++;
        }
        else
        {
            rwLinkListAddLLLink(&freeList->blockList, link);
        }
    }

    return blocksFreed * freeList->entrySize;
}

RwFreeList *RwFreeListForAllUsed(RwFreeList *freeList, RwFreeListCallBack fpCallBack, void *pData)
{
#ifdef SAMP_BUILD
    if (!freeList)
        return NULL;
#endif
    RwUInt32 heapEntries;
    RwLLLink *link, *lastLink, *nextLink;

    link = rwLinkListGetFirstLLLink(&freeList->blockList);
    lastLink = rwLinkListGetTerminator(&freeList->blockList);
    heapEntries = freeList->heapSize;

    while (link != lastLink)
    {
        RwUInt8 *heapCopy, *heap;
        RwUInt32 heapElement;
        RwUInt8 mask;
        RwUInt32 i;

        heapCopy = (RwUInt8 *)RwMalloc(heapEntries, 0);
        if (!heapCopy)
        {
            return NULL;
        }

        heap = ((RwUInt8 *)link) + sizeof(RwLLLink);
        memcpy(heapCopy, heap, heapEntries);
        nextLink = rwLLLinkGetNext(link);

        for (i = 0; i < heapEntries; i++)
        {
            heapElement = heapCopy[i];

            if (heapElement)
            {
                RwUInt32 j;

                mask = 0x80;
                for (j = 0; j < 8; j++)
                {
                    if (heapElement & mask)
                    {
                        RwUInt8 *aligned = (RwUInt8 *)(((uintptr_t)(heap + heapEntries + freeList->alignment - 1)) &
                                                       ~((uintptr_t)freeList->alignment - 1));
                        RwUInt8 *entry = aligned + ((i << 3) + j) * freeList->entrySize;

                        fpCallBack(entry, pData);
                    }

                    mask >>= 1;
                }
            }
        }

        RwFree(heapCopy);
        link = nextLink;
    }

    return freeList;
}

RwInt32 RwFreeListPurgeAllFreeLists()
{
    RwInt32 memoryFreed = 0;
    RwLLLink *cur, *end;

    cur = rwLinkListGetFirstLLLink(&_freeListList);
    end = rwLinkListGetTerminator(&_freeListList);

    while (cur != end)
    {
        RwFreeList *const freeList = rwLLLinkGetData(cur, RwFreeList, link);
        const RwInt32 thisMemoryFreed = RwFreeListPurge(freeList);

        if (thisMemoryFreed > 0)
        {
            memoryFreed += thisMemoryFreed;
        }

        cur = rwLLLinkGetNext(cur);
    }

    return memoryFreed;
}

static void *FakeCalloc(size_t numObj, size_t sizeObj)
{
    size_t totalSize = numObj * sizeObj;
    void *newMem = malloc(totalSize);

    if (newMem)
    {
        memset(newMem, 0, totalSize);
    }

    return newMem;
}

RwBool _rwMemoryOpen(const RwMemoryFunctions *memFuncs)
{
    if (!_rwFreeListModuleOpen())
    {
        return FALSE;
    }

    if (memFuncs)
    {
        RWSRCGLOBAL(memoryFuncs) = *memFuncs;
    }
    else
    {
        RWSRCGLOBAL(memoryFuncs).rwmalloc = malloc;
        RWSRCGLOBAL(memoryFuncs).rwfree = free;
        RWSRCGLOBAL(memoryFuncs).rwrealloc = realloc;
        RWSRCGLOBAL(memoryFuncs).rwcalloc = FakeCalloc;
    }

    return TRUE;
}

void _rwMemoryClose()
{
    _rwFreeListModuleClose();
}

RwMemoryFunctions *RwOsGetMemoryInterface()
{
    return &RWSRCGLOBAL(memoryFuncs);
}

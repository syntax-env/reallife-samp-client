#pragma once

#include <stddef.h>
#include "../../os/mbr/ostypes.h"
#include "batypes.h"

enum RwMemoryHintDuration
{
    rwMEMHINTDUR_NADURATION,
    rwMEMHINTDUR_FUNCTION = 65536,
    rwMEMHINTDUR_FRAME = 131072,
    rwMEMHINTDUR_EVENT = 196608,
    rwMEMHINTDUR_GLOBAL = 262144,
    rwMEMHINTDUR_MASK = 16711680,
    rwMEMHINTDURFORCEENUMSIZEINT = 2147483647,
};

typedef struct RwMemoryFunctions RwMemoryFunctions;

struct RwMemoryFunctions
{
    void *(*rwmalloc)(size_t);
    void (*rwfree)(void *);
    void *(*rwrealloc)(void *, size_t);
    void *(*rwcalloc)(size_t, size_t);
};

typedef struct RwFreeList RwFreeList;

struct RwFreeList
{
    RwUInt32 entrySize;
    RwUInt32 entriesPerBlock;
    RwUInt32 heapSize;
    RwUInt32 alignment;
    RwLinkList blockList;
    RwUInt32 flags;
    RwLLLink link;
};

typedef void (*RwFreeListCallBack)(void *, void *);

typedef void *(*RwMemoryAllocFn)(RwFreeList *);

typedef RwFreeList *(*RwMemoryFreeFn)(RwFreeList *, void *);

// functions (defined in bamemory.cpp)
// static RwBool FreeListsEnabled;

void _rwFreeListEnable(RwBool enabled);

// static RwLinkList _freeListList;

// static RwFreeList _masterFreeList;

// static RwFreeList *_masterFreeListPtr;

RwFreeList *RwFreeListCreate(RwInt32 entrySize, RwInt32 entriesPerBlock, RwInt32 alignment);

RwFreeList *RwFreeListCreateAndPreallocateSpace(RwInt32 entrySize, RwInt32 entriesPerBlock, RwInt32 alignment,
                                                RwInt32 numBlocksToPreallocate,
                                                RwFreeList *inPlaceSpaceForFreeListStruct);

RwBool RwFreeListDestroy(RwFreeList *freeList);

void RwFreeListSetFlags(RwFreeList *freeList, RwUInt32 flags);

RwUInt32 RwFreeListGetFlags(RwFreeList *freeList);

void *_rwFreeListAllocReal(RwFreeList *freeList);

RwFreeList *_rwFreeListFreeReal(RwFreeList *freeList, void *entry);

RwInt32 RwFreeListPurge(RwFreeList *freeList);

RwFreeList *RwFreeListForAllUsed(RwFreeList *freeList, RwFreeListCallBack fpCallBack, void *pData);

RwInt32 RwFreeListPurgeAllFreeLists();

RwBool _rwMemoryOpen(const RwMemoryFunctions *memFuncs);

void _rwMemoryClose();

RwMemoryFunctions *RwOsGetMemoryInterface();

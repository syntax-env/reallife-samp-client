#pragma once

#include "../../../os/mbr/ostypes.h"

typedef struct rxHeapFreeBlock rxHeapFreeBlock;

typedef struct rxHeapSuperBlockDescriptor rxHeapSuperBlockDescriptor;

typedef struct RxHeap RxHeap;

typedef struct rxHeapBlockHeader rxHeapBlockHeader;

struct rxHeapFreeBlock
{
    RwUInt32 size;
    rxHeapBlockHeader *ptr;
};

struct rxHeapSuperBlockDescriptor
{
    void *start;
    RwUInt32 size;
    rxHeapSuperBlockDescriptor *next;
};

struct RxHeap
{
    RwUInt32 superBlockSize;
    rxHeapSuperBlockDescriptor *head;
    rxHeapBlockHeader *headBlock;
    rxHeapFreeBlock *freeBlocks;
    RwUInt32 entriesAlloced;
    RwUInt32 entriesUsed;
    RwBool dirty;
};

struct rxHeapBlockHeader
{
    rxHeapBlockHeader *prev;
    rxHeapBlockHeader *next;
    RwUInt32 size;
    rxHeapFreeBlock *freeEntry;
    RwUInt32 pad[4];
};

// functions (defined in p2heap.cpp)
void RxHeapFree(RxHeap *heap, void *block);
void *RxHeapAlloc(RxHeap *heap, RwUInt32 size);
void *RxHeapRealloc(RxHeap *heap, void *block, RwUInt32 newSize, RwBool allowCopy);
RwBool _rxHeapReset(RxHeap *heap);
void RxHeapDestroy(RxHeap *heap);
RxHeap *RxHeapCreate(RwUInt32 size);

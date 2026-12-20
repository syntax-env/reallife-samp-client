#pragma once

#include "batype.h"

typedef struct RwSList RwSList;

struct RwSList
{
    RwUInt8 *listElements;
    RwInt32 numElementsFilled;
    RwInt32 numElementsAlloced;
    RwInt32 entrySize;
};

// balist.cpp's functions (RenderWare's singly linked list helpers)
RwSList *_rwSListCreate(RwInt32 size, RwUInt32 hint);
void *_rwSListGetNewEntry(RwSList *sList, RwUInt32 hint);
void _rwSListDestroyEndEntries(RwSList *sList, RwInt32 amount);
RwBool _rwSListDestroy(RwSList *sList);
RwInt32 _rwSListGetNumEntries(const RwSList *sList);
void *_rwSListGetEntry(RwSList *sList, RwInt32 entry);
void *_rwSListGetBegin(RwSList *sList);
void *_rwSListGetEnd(RwSList *sList);

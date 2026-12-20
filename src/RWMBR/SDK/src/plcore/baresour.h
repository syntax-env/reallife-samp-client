#pragma once

#include "../../os/mbr/ostypes.h"
#include "batypes.h"
#include "balibtyp.h"
#include "batype.h"

typedef struct RwResEntry RwResEntry;

typedef void (*RwResEntryDestroyNotify)(RwResEntry *);

struct RwResEntry
{
    RwLLLink link;
    RwInt32 size;
    void *owner;
    RwResEntry **ownerRef;
    RwResEntryDestroyNotify destroyNotify;
};

typedef struct rwResources rwResources;

struct rwResources
{
    RwInt32 maxSize;
    RwInt32 currentSize;
    RwInt32 reusageSize;
    void *memHeap;
    RwLinkList entriesA;
    RwLinkList entriesB;
    RwLinkList *freeEntries;
    RwLinkList *usedEntries;
};

typedef struct rwResourcesGlobals rwResourcesGlobals;

struct rwResourcesGlobals
{
    rwResources res;
};

// functions (defined in baresour.cpp)
extern "C" RwModuleInfo resourcesModule;

// RenderWare's (macros, not in the DWARF)
#define RWRESOURCESGLOBAL(var) \
    (RWPLUGINOFFSET(rwResourcesGlobals, RwEngineInstance, resourcesModule.globalsOffset)->var)
#define RwResourcesUseResEntry(_ntry) \
    ((((_ntry)->link.next) ? (rwLinkListRemoveLLLink(&((_ntry)->link)), \
                              rwLinkListAddLLLink(RWRESOURCESGLOBAL(res.usedEntries), &((_ntry)->link))) \
                           : NULL), \
     (_ntry))

void *_rwResourcesOpen(void *instance, RwInt32 offset, RwInt32 size);

void *_rwResourcesClose(void *instance, RwInt32 offset, RwInt32 size);

RwBool RwResourcesFreeResEntry(RwResEntry *entry);

void _rwResourcesPurge();

RwResEntry *RwResourcesAllocateResEntry(void *owner, RwResEntry **ownerRef, RwInt32 size,
                                        RwResEntryDestroyNotify destroyNotify);

RwBool RwResourcesSetArenaSize(RwUInt32 size);

RwInt32 RwResourcesGetArenaSize();

RwInt32 RwResourcesGetArenaUsage();

RwBool RwResourcesEmptyArena();

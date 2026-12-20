#pragma once

#include "../../os/mbr/ostypes.h"
#include "bastream.h"
#include "bamemory.h"

typedef RwStream *(*RwPluginDataChunkWriteCallBack)(RwStream *, RwInt32, const void *, RwInt32, RwInt32);

typedef RwStream *(*RwPluginDataChunkReadCallBack)(RwStream *, RwInt32, void *, RwInt32, RwInt32);

typedef RwInt32 (*RwPluginDataChunkGetSizeCallBack)(const void *, RwInt32, RwInt32);

typedef RwBool (*RwPluginDataChunkAlwaysCallBack)(void *, RwInt32, RwInt32);

typedef RwBool (*RwPluginDataChunkRightsCallBack)(void *, RwInt32, RwInt32, RwUInt32);

typedef void *(*RwPluginObjectConstructor)(void *, RwInt32, RwInt32);

typedef void *(*RwPluginObjectCopy)(void *, const void *, RwInt32, RwInt32);

typedef void *(*RwPluginObjectDestructor)(void *, RwInt32, RwInt32);

typedef void *(*RwPluginErrorStrCallBack)(void *);

typedef struct RwPluginRegistry RwPluginRegistry;

typedef struct RwPluginRegEntry RwPluginRegEntry;

struct RwPluginRegistry
{
    RwInt32 sizeOfStruct;
    RwInt32 origSizeOfStruct;
    RwInt32 maxSizeOfStruct;
    RwInt32 staticAlloc;
    RwPluginRegEntry *firstRegEntry;
    RwPluginRegEntry *lastRegEntry;
};

struct RwPluginRegEntry
{
    RwInt32 offset;
    RwInt32 size;
    RwUInt32 pluginID;
    RwPluginDataChunkReadCallBack readCB;
    RwPluginDataChunkWriteCallBack writeCB;
    RwPluginDataChunkGetSizeCallBack getSizeCB;
    RwPluginDataChunkAlwaysCallBack alwaysCB;
    RwPluginDataChunkRightsCallBack rightsCB;
    RwPluginObjectConstructor constructCB;
    RwPluginObjectDestructor destructCB;
    RwPluginObjectCopy copyCB;
    RwPluginErrorStrCallBack errStrCB;
    RwPluginRegEntry *nextRegEntry;
    RwPluginRegEntry *prevRegEntry;
    RwPluginRegistry *parentRegistry;
};

// functions (defined in batkreg.cpp)
// static RwFreeList toolkitRegEntriesSpace;

// static RwFreeList *toolkitRegEntries;

// static RwPluginRegistry **toolkitNonFLRegList;

// static RwUInt32 numRegToolkits;

// static RwInt32 _rwPluginRegFreeListBlockSize;

// static RwInt32 _rwPluginRegListPreallocBlocks;

void RwPluginRegistrySetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);

RwBool _rwPluginRegistryOpen();

RwBool _rwPluginRegistryClose();

RwBool _rwPluginRegistrySetStaticPluginsSize(RwPluginRegistry *reg, RwInt32 size);

RwBool _rwPluginRegistryGetPluginOffset(const RwPluginRegistry *reg, RwUInt32 pluginID);

RwInt32 _rwPluginRegistryAddPlugin(RwPluginRegistry *reg, RwInt32 size, RwUInt32 pluginID,
                                   RwPluginObjectConstructor constructCB, RwPluginObjectDestructor destructCB,
                                   RwPluginObjectCopy copyCB);

const RwPluginRegistry *_rwPluginRegistryInitObject(const RwPluginRegistry *reg, void *object);

const RwPluginRegistry *_rwPluginRegistryDeInitObject(const RwPluginRegistry *reg, void *object);

const RwPluginRegistry *_rwPluginRegistryCopyObject(const RwPluginRegistry *reg, void *dstObject,
                                                    const void *srcObject);

// defined in batkbin.cpp
RwInt32 _rwPluginRegistryAddPluginStream(RwPluginRegistry *reg, RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                         RwPluginDataChunkWriteCallBack writeCB,
                                         RwPluginDataChunkGetSizeCallBack getSizeCB);
RwInt32 _rwPluginRegistryAddPlgnStrmlwysCB(RwPluginRegistry *reg, RwUInt32 pluginID,
                                           RwPluginDataChunkAlwaysCallBack alwaysCB);
RwInt32 _rwPluginRegistryAddPlgnStrmRightsCB(RwPluginRegistry *reg, RwUInt32 pluginID,
                                             RwPluginDataChunkRightsCallBack rightsCB);
const RwPluginRegistry *_rwPluginRegistryReadDataChunks(const RwPluginRegistry *reg, RwStream *stream, void *object);
const RwPluginRegistry *_rwPluginRegistryInvokeRights(const RwPluginRegistry *reg, RwUInt32 id, void *obj,
                                                      RwUInt32 extraData);
RwInt32 _rwPluginRegistryGetSize(const RwPluginRegistry *reg, const void *object);
const RwPluginRegistry *_rwPluginRegistryWriteDataChunks(const RwPluginRegistry *reg, RwStream *stream,
                                                         const void *object);
const RwPluginRegistry *_rwPluginRegistrySkipDataChunks(const RwPluginRegistry *reg, RwStream *stream);

#pragma once

#include "../os/mbr/ostypes.h"
#include "../src/batextur.h"
#include "../src/pipe/p2/p2core.h"
#include "../src/plcore/bacolor.h"
#include "../src/plcore/bamemory.h"
#include "../src/plcore/batypes.h"
#include "../src/plcore/bastream.h"
#include "../src/plcore/batkreg.h"

typedef struct rpMaterialGlobals rpMaterialGlobals;

struct rpMaterialGlobals
{
    RwFreeList *matFreeList;
};

typedef struct RpMaterialChunkInfo RpMaterialChunkInfo;

typedef struct RpMaterialChunkInfo _rpMaterial;

struct RpMaterialChunkInfo
{
    RwInt32 flags;
    RwRGBA color;
    RwInt32 unused;
    RwBool textured;
    RwSurfaceProperties surfaceProps;
};

typedef struct RpMaterial RpMaterial;

struct RpMaterial
{
    RwTexture *texture;
    RwRGBA color;
    RxPipeline *pipeline;
    RwSurfaceProperties surfaceProps;
    RwInt16 refCount;
    RwInt16 pad;
};

#define RpMaterialSetColor(_material, _color) (((_material)->color = *(_color)), (_material))
#define RpMaterialSetSurfaceProperties(_material, _surfProps) (((_material)->surfaceProps = *(_surfProps)), (_material))

typedef RpMaterial *(*RpMaterialCallBack)(RpMaterial *, void *);

// functions (defined in bamateri.cpp)
// static RwPluginRegistry materialTKList;

// static RwSurfaceProperties defaultSurfaceProperties;

void _rpMaterialSetDefaultSurfaceProperties(const RwSurfaceProperties *surfaceProps);

// static RwInt32 _rpMaterialFreeListBlockSize;

// static RwInt32 _rpMaterialFreeListPreallocBlocks;

// static RwFreeList _rpMaterialFreeList;

void RpMaterialSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);

void *_rpMaterialOpen(void *instance, RwInt32 offset, RwInt32 size);

void *_rpMaterialClose(void *instance, RwInt32 offset, RwInt32 size);

RpMaterial *RpMaterialCreate();

RwBool RpMaterialDestroy(RpMaterial *material);

RpMaterial *RpMaterialClone(RpMaterial *material);

RpMaterial *RpMaterialSetTexture(RpMaterial *material, RwTexture *texture);

RwInt32 RpMaterialRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                                 RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);

RwInt32 RpMaterialRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                       RwPluginDataChunkWriteCallBack writeCB,
                                       RwPluginDataChunkGetSizeCallBack getSizeCB);

RwInt32 RpMaterialSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB);

RwInt32 RpMaterialSetStreamRightsCallBack(RwUInt32 pluginID, RwPluginDataChunkRightsCallBack rightsCB);

RwInt32 RpMaterialGetPluginOffset(RwUInt32 pluginID);

RwBool RpMaterialValidatePlugins(const RpMaterial *material);

RpMaterialChunkInfo *_rpMaterialChunkInfoRead(RwStream *stream, RpMaterialChunkInfo *materialChunkInfo,
                                              RwInt32 *bytesRead);

RpMaterial *RpMaterialStreamRead(RwStream *stream);

RwUInt32 RpMaterialStreamGetSize(const RpMaterial *material);

const RpMaterial *RpMaterialStreamWrite(const RpMaterial *material, RwStream *stream);
#define RpMaterialGetColor(_material) (&((_material)->color))
#define RpMaterialGetTexture(_material) ((_material)->texture)

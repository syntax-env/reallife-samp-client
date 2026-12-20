#pragma once

#include "../../../os/mbr/ostypes.h"
#include "../../../src/pipe/p2/p2core.h"
#include "../../../include/mbr/rpskin.h"
#include "../../hanim/rphanim.h"
#include "../../../src/plcore/bamatrix.h"
#include "../../../src/plcore/baresour.h"
#include "../../../src/plcore/bastream.h"
#include "../../../world/baclump.h"
#include "../../../world/bageomet.h"
#include "../../../world/bamesh.h"
#include "../../../world/pipe/p2/mbr/openglpipe.h"

struct SkinPlatformData
{
    RwUInt32 maxWeights;
};

struct SkinGlobalPlatform
{
    RxPipeline *pipelines[4];
    const void *lastHierarchyUsed;
    RwUInt32 lastRenderFrame;
};

// functions (defined in skinmbr.cpp)
extern "C" int UseGpuSkinning;

bool UseSkinning(const RpGeometry *geometry);

// static RxOpenGLAllInOneReinstanceCallBack openglDefaultReinstanceCB;

RwBool _rpSkinPipelinesDestroy();

extern "C" RpGeometry *_rpSkinInitialize(RpGeometry *geometry);

extern "C" RpGeometry *_rpSkinDeinitialize(RpGeometry *geometry);

RwInt32 _rpSkinGeometryNativeSize(const RpGeometry *geometry);

RwStream *_rpSkinGeometryNativeWrite(RwStream *stream, const RpGeometry *geometry);

RwStream *_rpSkinGeometryNativeRead(RwStream *stream, RpGeometry *geometry);

RxPipeline *_rpSkinOpenGLPipelineCreate(const RpSkinType type, RxOpenGLAllInOneRenderCallBack renderCB);

RwMatrix *_rpSkinOpenGLPrepareAtomicMatrix(RpAtomic *atomic, RpSkin *skin, RpHAnimHierarchy *hierarchy);

RwUInt32 _rpSkinOpenGLSkinPlatformGetMaxWeights(const RpSkin *skin);

static void SetBones(const RpHAnimHierarchy *hierarchy, const RwMatrix *matrixArray);

static RwBool openglSkinAllInOneAtomicInstanceCB(void *object, RxOpenGLMeshInstanceData *instanceData,
                                                 const RwBool instanceDLandVA, const RwBool reinstance);

static RwBool openglSkinAllInOneAtomicReinstanceCB(void *object, RwResEntry *resEntry, const RpMeshHeader *meshHeader,
                                                   const RwBool instanceDLandVA,
                                                   RxOpenGLAllInOneInstanceCallBack instanceCB);

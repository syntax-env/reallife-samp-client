#pragma once

#include "../../../os/mbr/ostypes.h"
#include "../../../src/baframe.h"
#include "../../../src/batextur.h"
#include "../../../src/plcore/baimmedi.h"
#include "../../../world/pipe/p2/mbr/openglpipe.h"

struct MatFXBumpMapData
{
    RwFrame *frame;
    RwTexture *texture;
    RwTexture *bumpTexture;
    RwReal coef;
    RwReal invBumpWidth;
};

struct MatFXDualData
{
    RwTexture *texture;
    RwBlendFunction srcBlendMode;
    RwBlendFunction dstBlendMode;
};

typedef void (*_rpMatFXOpenGLEnvMapRenderCB)(RxOpenGLMeshInstanceData *, RwTexture *, const RwUInt32, const void *);

typedef void (*_rpMatFXOpenGLBumpMapRenderCB)(RxOpenGLMeshInstanceData *, RwTexture *, const RwUInt32, const void *,
                                              const void *);

typedef void (*_rpMatFXOpenGLDualRenderCB)(RxOpenGLMeshInstanceData *, RwTexture *, const RwUInt32, const void *);

typedef void (*_rpMatFXOpenGLUVAnimRenderCB)(RxOpenGLMeshInstanceData *, RwTexture *, const RwUInt32, const void *);

// defined in effectPipesMBR.cpp
extern "C" _rpMatFXOpenGLEnvMapRenderCB _rpMatFXOpenGLEnvMapRender;
extern "C" _rpMatFXOpenGLBumpMapRenderCB _rpMatFXOpenGLBumpMapRender;
extern "C" _rpMatFXOpenGLDualRenderCB _rpMatFXOpenGLDualRender;
extern "C" _rpMatFXOpenGLUVAnimRenderCB _rpMatFXOpenGLUVAnimRender;

void _rpMatFXOpenGLAllInOneRenderCB(RwResEntry *repEntry, void *object, const RwUInt8 type, const RwUInt32 flags);
RxPipeline *_rpMatFXOpenGLAtomicPipelineCreate();
void _rpMatFXOpenGLDefaultRender(RxOpenGLMeshInstanceData *instanceData, RwTexture *baseTexture, const RwUInt32 flags);

struct RpAtomic;
struct RpWorldSector;

RwBool _rpMatFXPipelinesCreate();
RwBool _rpMatFXPipelinesDestroy();
RpAtomic *_rpMatFXPipelineAtomicSetup(RpAtomic *atomic);
RpWorldSector *_rpMatFXPipelineWorldSectorSetup(RpWorldSector *worldSector);
RwTexture *_rpMatFXSetupBumpMapTexture(const RwTexture *baseTexture, const RwTexture *effectTexture);
RwBool _rpMatFXSetupDualRenderState(MatFXDualData *dualData, RwRenderState nState);

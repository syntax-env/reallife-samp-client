// Partial: declarations are added as decompiled units need them.
#pragma once

#include "p2core.h"
#include "p2renderstate.h"
#include "../../plcore/bamemory.h"
#include "../../plcore/balibtyp.h"
#include "../../plcore/batype.h"

struct rwPipeGlobals
{
    RwFreeList *pipesFreeList;
    RxRenderStateVector defaultRenderState;
    RwLinkList allPipelines;
    RwUInt32 maxNodesPerPipe;
    RxPipeline *currentAtomicPipeline;
    RxPipeline *currentWorldSectorPipeline;
    RxPipeline *currentMaterialPipeline;
    RxPipeline *genericAtomicPipeline;
    RxPipeline *genericWorldSectorPipeline;
    RxPipeline *genericMaterialPipeline;
    RxPipeline *platformAtomicPipeline;
    RxPipeline *platformWorldSectorPipeline;
    RxPipeline *platformMaterialPipeline;
};

typedef struct rwPipeGlobals rwPipeGlobals;

// defined in bapipe.cpp
extern "C" RwInt32 _rxPipelineGlobalsOffset;

// RenderWare's (a macro, not in the DWARF)
#define RXPIPELINEGLOBAL(var) (RWPLUGINOFFSET(rwPipeGlobals, RwEngineInstance, _rxPipelineGlobalsOffset)->var)

// defined in bapipe.cpp
void *_rwRenderPipelineOpen(void *instance, RwInt32 offset, RwInt32 size);
void *_rwRenderPipelineClose(void *instance, RwInt32 offset, RwInt32 size);
RwBool _rwPipeAttach();
void _rwPipeInitForCamera(const struct RwCamera *camera);

// Partial: from the DWARF; declarations are added as decompiled units need them.
#pragma once

#include "../../../driver/mbr/drvmodel.h"
#include "mbr/pip2model.h"
#include "p2core.h"
#include "p2renderstate.h"
#include "p2stdcls.h"
#include "../../plcore/baimmedi.h"
#include "../../plcore/balibtyp.h"
#include "../../plcore/bamatrix.h"
#include "../../plcore/batype.h"

enum RwIm3DTransformFlags
{
    rwIM3D_VERTEXUV = 1,
    rwIM3D_ALLOPAQUE,
    rwIM3D_NOCLIP = 4,
    rwIM3D_VERTEXXYZ = 8,
    rwIM3D_VERTEXRGBA = 16,
    rwIM3DTRANSFORMFLAGSFORCEENUMSIZEINT = 2147483647,
};

typedef struct rwIm3DPool rwIm3DPool;

typedef struct rwImmediGlobals rwImmediGlobals;

typedef struct rwIm3DRenderPipelines rwIm3DRenderPipelines;

typedef struct _rwIm3DPoolStash _rwIm3DPoolStash;

struct _rwIm3DPoolStash
{
    RwUInt32 flags;
    RwMatrix *ltm;
    RwUInt32 numVerts;
    RxObjSpace3DVertex *objVerts;
    RxCamSpace3DVertex *camVerts;
    RxScrSpace2DVertex *devVerts;
    RxMeshStateVector *meshState;
    RxRenderStateVector *renderState;
    RxPipeline *pipeline;
    RwPrimitiveType primType;
    RxVertexIndex *indices;
    RwUInt32 numIndices;
};

struct rwIm3DPool
{
    RwUInt16 numElements;
    RwUInt16 pad;
    void *elements;
    RwInt32 stride;
    _rwIm3DPoolStash stash;
};

struct rwIm3DRenderPipelines
{
    RxPipeline *triList;
    RxPipeline *triFan;
    RxPipeline *triStrip;
    RxPipeline *lineList;
    RxPipeline *polyLine;
    RxPipeline *pointList;
};

struct rwImmediGlobals
{
    RxPipeline *im3DTransformPipeline;
    rwIm3DRenderPipelines im3DRenderPipelines;
    RxPipeline *platformIm3DTransformPipeline;
    rwIm3DRenderPipelines platformIm3DRenderPipelines;
    rwIm3DPool curPool;
};

void *RwIm3DTransform(RxObjSpace3DVertex *pVerts, RwUInt32 numVerts, RwMatrix *ltm, RwUInt32 flags);
RwBool RwIm3DEnd();
RwBool RwIm3DRenderPrimitive(RwPrimitiveType primType);
RwBool RwIm3DRenderIndexedPrimitive(RwPrimitiveType primType, RwImVertexIndex *indices, RwInt32 numIndices);

// The vertex macros: RenderWare's, with the temporaries the DWARF records (tempRGBA, tempV3d in CPlaneTrail::Render).
// The colour goes through a 32-bit unsigned value before its byte: CLines::RenderLineWithClipping passes floats and
// masks each converted channel (uxtb, uxtb16, uxth), which a direct float-to-byte conversion doesn't
#define RwIm3DVertexSetRGBA(vert, r, g, b, a) \
    do \
    { \
        RwRGBA tempRGBA; \
        tempRGBA.red = (RwUInt8)(RwUInt32)(r); \
        tempRGBA.green = (RwUInt8)(RwUInt32)(g); \
        tempRGBA.blue = (RwUInt8)(RwUInt32)(b); \
        tempRGBA.alpha = (RwUInt8)(RwUInt32)(a); \
        (vert)->color = tempRGBA; \
    } while (0)

#define RwIm3DVertexSetPos(vert, imx, imy, imz) \
    do \
    { \
        RwV3d tempV3d; \
        tempV3d.x = (imx); \
        tempV3d.y = (imy); \
        tempV3d.z = (imz); \
        (vert)->position = tempV3d; \
    } while (0)

#define RwIm3DVertexSetU(vert, imu) ((vert)->texCoords.u = (imu))
#define RwIm3DVertexSetV(vert, imv) ((vert)->texCoords.v = (imv))

// defined in baim3d.cpp
extern "C" RwModuleInfo _rwIm3DModule;
extern "C" rwImmediGlobals *_rwIm3DGlobals;

// RenderWare's (a macro, not in the DWARF)
#define RWIM3DGLOBAL(var) (RWPLUGINOFFSET(rwImmediGlobals, RwEngineInstance, _rwIm3DModule.globalsOffset)->var)

RwBool RwIm3DRenderTriangle(RwInt32 vert1, RwInt32 vert2, RwInt32 vert3);
RwBool RwIm3DRenderLine(RwInt32 vert1, RwInt32 vert2);
RxPipeline *RwIm3DGetTransformPipeline();
RxPipeline *RwIm3DGetRenderPipeline(RwPrimitiveType primType);
RxPipeline *RwIm3DSetTransformPipeline(RxPipeline *pipeline);
RxPipeline *RwIm3DSetRenderPipeline(RxPipeline *pipeline, RwPrimitiveType primType);
rwIm3DPool *_rwIm3DGetPool();
void *_rwIm3DClose(void *instance, RwInt32 offset, RwInt32 size);
void *_rwIm3DOpen(void *instance, RwInt32 offset, RwInt32 size);

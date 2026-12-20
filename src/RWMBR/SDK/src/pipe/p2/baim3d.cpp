#include "baim3d.h"
#include "bapipe.h"
#include "p2heap.h"
#include "mbr/im3dpipe.h"
#include "../../baframe.h"
#include "../../plcore/baerr.h"
#include "../../plcore/rwdbgerr.h"

#include <string.h>

RwModuleInfo _rwIm3DModule;

rwImmediGlobals *_rwIm3DGlobals;

void *RwIm3DTransform(RwIm3DVertex *pVerts, RwUInt32 numVerts, RwMatrix *ltm, RwUInt32 flags)
{
    RxPipeline *result;

    // original bug: 65536 vertices pass, and numElements (16 bits) then holds 0
    if (numVerts > 65536)
    {
        RWERROR((E_RX_TOOMANYVERTS));
        return NULL;
    }

    RWIM3DGLOBAL(curPool).numElements = (RwUInt16)numVerts;
    RWIM3DGLOBAL(curPool).elements = (void *)pVerts;
    RWIM3DGLOBAL(curPool).stride = sizeof(RwIm3DVertex);

    RWIM3DGLOBAL(curPool).stash.ltm = ltm;
    RWIM3DGLOBAL(curPool).stash.flags = flags | rwIM3D_VERTEXXYZ | rwIM3D_VERTEXRGBA;

    result = RxPipelineExecute(RWIM3DGLOBAL(im3DTransformPipeline), (void *)&RWIM3DGLOBAL(curPool), TRUE);

    if (result == NULL)
    {
        return NULL;
    }

    return pVerts;
}

RwBool RwIm3DEnd()
{
    RwBool im3dactive = (RWIM3DGLOBAL(curPool).elements != NULL);

    if (!im3dactive)
    {
        return FALSE;
    }

    memset(&RWIM3DGLOBAL(curPool), 0, sizeof(rwIm3DPool));

    return TRUE;
}

RwBool RwIm3DRenderIndexedPrimitive(RwPrimitiveType primType, RwImVertexIndex *indices, RwInt32 numIndices)
{
    RwBool im3dactive = (RWIM3DGLOBAL(curPool).elements != NULL);

    if (im3dactive)
    {
        _rwIm3DPoolStash *stash = &RWIM3DGLOBAL(curPool).stash;

        stash->pipeline = NULL;
        stash->primType = primType;
        stash->indices = indices;
        stash->numIndices = numIndices;

        switch (primType)
        {
        case rwPRIMTYPETRILIST:
        {
            stash->pipeline = RWIM3DGLOBAL(im3DRenderPipelines).triList;
            stash->numIndices = (numIndices / 3) * 3;
            break;
        }
        case rwPRIMTYPETRIFAN:
        {
            stash->pipeline = RWIM3DGLOBAL(im3DRenderPipelines).triFan;
            break;
        }
        case rwPRIMTYPETRISTRIP:
        {
            stash->pipeline = RWIM3DGLOBAL(im3DRenderPipelines).triStrip;
            break;
        }
        case rwPRIMTYPELINELIST:
        {
            stash->pipeline = RWIM3DGLOBAL(im3DRenderPipelines).lineList;
            stash->numIndices = (numIndices / 2) * 2;
            break;
        }
        case rwPRIMTYPEPOLYLINE:
        {
            stash->pipeline = RWIM3DGLOBAL(im3DRenderPipelines).polyLine;
            break;
        }
        default:
        {
            RWERROR((E_RX_INVALIDPRIMTYPE, primType));
            break;
        }
        }

        if (RxPipelineExecute(stash->pipeline, (void *)stash, FALSE))
        {
            return TRUE;
        }
    }
    else
    {
        RWERROR((E_RX_IM3DNOTACTIVE));
    }

    return FALSE;
}

RwBool RwIm3DRenderPrimitive(RwPrimitiveType primType)
{
    RwBool im3dactive = (RWIM3DGLOBAL(curPool).elements != NULL);
    RxHeap *heap = RxHeapGetGlobalHeap();

    if (im3dactive)
    {
        _rwIm3DPoolStash *stash = &RWIM3DGLOBAL(curPool).stash;

        stash->pipeline = NULL;
        stash->primType = primType;
        stash->indices = NULL;
        stash->numIndices = RWIM3DGLOBAL(curPool).numElements;

        switch (primType)
        {
        case rwPRIMTYPETRILIST:
        {
            stash->pipeline = RWIM3DGLOBAL(im3DRenderPipelines).triList;
            break;
        }
        case rwPRIMTYPETRIFAN:
        {
            stash->pipeline = RWIM3DGLOBAL(im3DRenderPipelines).triFan;
            break;
        }
        case rwPRIMTYPETRISTRIP:
        {
            stash->pipeline = RWIM3DGLOBAL(im3DRenderPipelines).triStrip;
            break;
        }
        case rwPRIMTYPELINELIST:
        {
            stash->pipeline = RWIM3DGLOBAL(im3DRenderPipelines).lineList;
            break;
        }
        case rwPRIMTYPEPOLYLINE:
        {
            stash->pipeline = RWIM3DGLOBAL(im3DRenderPipelines).polyLine;
            break;
        }
        default:
        {
            RWERROR((E_RX_INVALIDPRIMTYPE, primType));
            break;
        }
        }

        if (RxPipelineExecute(stash->pipeline, (void *)stash, FALSE))
        {
            return TRUE;
        }
    }
    else
    {
        RWERROR((E_RX_IM3DNOTACTIVE));
    }

    return FALSE;
}

RwBool RwIm3DRenderTriangle(RwInt32 vert1, RwInt32 vert2, RwInt32 vert3)
{
    RwBool im3dactive = (RWIM3DGLOBAL(curPool).elements != NULL);
    RxHeap *heap = RxHeapGetGlobalHeap();

    if (im3dactive)
    {
        _rwIm3DPoolStash *stash = &RWIM3DGLOBAL(curPool).stash;

        stash->pipeline = RWIM3DGLOBAL(im3DRenderPipelines).triList;
        stash->primType = rwPRIMTYPETRILIST;
        stash->indices = NULL;
        stash->numIndices = 3;

        stash->indices = (RxVertexIndex *)RxHeapAlloc(heap, 3 * sizeof(RxVertexIndex));

        stash->indices[0] = (RxVertexIndex)vert1;
        stash->indices[1] = (RxVertexIndex)vert2;
        stash->indices[2] = (RxVertexIndex)vert3;

        if (RxPipelineExecute(stash->pipeline, (void *)stash, FALSE))
        {
            RxHeapFree(heap, stash->indices);
            return TRUE;
        }

        RxHeapFree(heap, stash->indices);
    }
    else
    {
        RWERROR((E_RX_IM3DNOTACTIVE));
    }

    return FALSE;
}

RwBool RwIm3DRenderLine(RwInt32 vert1, RwInt32 vert2)
{
    RwBool im3dactive;
    RxHeap *heap;

    heap = RxHeapGetGlobalHeap();

    im3dactive = (RWIM3DGLOBAL(curPool).elements != NULL);

    if (im3dactive)
    {
        _rwIm3DPoolStash *stash = &RWIM3DGLOBAL(curPool).stash;

        stash->pipeline = RWIM3DGLOBAL(im3DRenderPipelines).lineList;
        stash->primType = rwPRIMTYPELINELIST;
        stash->indices = NULL;
        stash->numIndices = 2;

        stash->indices = (RxVertexIndex *)RxHeapAlloc(heap, 2 * sizeof(RxVertexIndex));

        stash->indices[0] = (RxVertexIndex)vert1;
        stash->indices[1] = (RxVertexIndex)vert2;

        if (RxPipelineExecute(stash->pipeline, (void *)stash, FALSE))
        {
            RxHeapFree(heap, stash->indices);
            return TRUE;
        }

        RxHeapFree(heap, stash->indices);
    }
    else
    {
        RWERROR((E_RX_IM3DNOTACTIVE));
    }

    return FALSE;
}

RxPipeline *RwIm3DGetTransformPipeline()
{
    return RWIM3DGLOBAL(im3DTransformPipeline);
}

RxPipeline *RwIm3DGetRenderPipeline(RwPrimitiveType primType)
{
    RxPipeline *result;

    switch (primType)
    {
    case rwPRIMTYPETRILIST:
    {
        result = RWIM3DGLOBAL(im3DRenderPipelines).triList;
        break;
    }
    case rwPRIMTYPETRIFAN:
    {
        result = RWIM3DGLOBAL(im3DRenderPipelines).triFan;
        break;
    }
    case rwPRIMTYPETRISTRIP:
    {
        result = RWIM3DGLOBAL(im3DRenderPipelines).triStrip;
        break;
    }
    case rwPRIMTYPELINELIST:
    {
        result = RWIM3DGLOBAL(im3DRenderPipelines).lineList;
        break;
    }
    case rwPRIMTYPEPOLYLINE:
    {
        result = RWIM3DGLOBAL(im3DRenderPipelines).polyLine;
        break;
    }
    case rwPRIMTYPEPOINTLIST:
    {
        result = RWIM3DGLOBAL(im3DRenderPipelines).pointList;
        break;
    }
    default:
    {
        RWERROR((E_RX_INVALIDPRIMTYPE, primType));
        result = NULL;
        break;
    }
    }

    return result;
}

RxPipeline *RwIm3DSetTransformPipeline(RxPipeline *pipeline)
{
    if (pipeline == NULL)
    {
        // Something here read `pipeline` and left no code: the original's store address is computed once before the
        // branch, with no row of its own (a SimplifyCFG hoist from both arms), and at -O0 that needs this arm to start
        // like the other one, with `pipeline`'s load (a plain `X = P` arm starts with RwEngineInstance's). EarlyCSE then
        // gives both stores one pointer and InstCombine merges them (the row-less store); that needs this arm first and
        // the read before the store. Neither binary shows what the read was (a `(void)` compare, `pipeline == X` and
        // `__builtin_assume` give the same code); an empty test fits this arm's three code-less lines (1003-1005),
        // e.g. a debug-only body compiled out. Maintainer's choice, unconfirmed (#484).
        if (pipeline != RWIM3DGLOBAL(im3DTransformPipeline))
        {
        }

        RWIM3DGLOBAL(im3DTransformPipeline) = RWIM3DGLOBAL(platformIm3DTransformPipeline);
    }
    else
    {
        RWIM3DGLOBAL(im3DTransformPipeline) = pipeline;
    }

    return RWIM3DGLOBAL(im3DTransformPipeline);
}

RxPipeline *RwIm3DSetRenderPipeline(RxPipeline *pipeline, RwPrimitiveType primType)
{
    if (pipeline != NULL)
    {
        switch (primType)
        {
        case rwPRIMTYPETRILIST:
        {
            RWIM3DGLOBAL(im3DRenderPipelines).triList = pipeline;
            break;
        }
        case rwPRIMTYPETRIFAN:
        {
            RWIM3DGLOBAL(im3DRenderPipelines).triFan = pipeline;
            break;
        }
        case rwPRIMTYPETRISTRIP:
        {
            RWIM3DGLOBAL(im3DRenderPipelines).triStrip = pipeline;
            break;
        }
        case rwPRIMTYPELINELIST:
        {
            RWIM3DGLOBAL(im3DRenderPipelines).lineList = pipeline;
            break;
        }
        case rwPRIMTYPEPOLYLINE:
        {
            RWIM3DGLOBAL(im3DRenderPipelines).polyLine = pipeline;
            break;
        }
        case rwPRIMTYPEPOINTLIST:
        {
            RWIM3DGLOBAL(im3DRenderPipelines).pointList = pipeline;
            break;
        }
        default:
        {
            RWERROR((E_RX_INVALIDPRIMTYPE, primType));
            return NULL;
        }
        }
    }
    else
    {
        switch (primType)
        {
        case rwPRIMTYPETRILIST:
        {
            RWIM3DGLOBAL(im3DRenderPipelines).triList = RWIM3DGLOBAL(platformIm3DRenderPipelines).triList;
            pipeline = RWIM3DGLOBAL(im3DRenderPipelines).triList;
            break;
        }
        case rwPRIMTYPETRIFAN:
        {
            RWIM3DGLOBAL(im3DRenderPipelines).triFan = RWIM3DGLOBAL(platformIm3DRenderPipelines).triFan;
            pipeline = RWIM3DGLOBAL(im3DRenderPipelines).triFan;
            break;
        }
        case rwPRIMTYPETRISTRIP:
        {
            RWIM3DGLOBAL(im3DRenderPipelines).triStrip = RWIM3DGLOBAL(platformIm3DRenderPipelines).triStrip;
            pipeline = RWIM3DGLOBAL(platformIm3DRenderPipelines).triStrip;
            break;
        }
        case rwPRIMTYPELINELIST:
        {
            RWIM3DGLOBAL(im3DRenderPipelines).lineList = RWIM3DGLOBAL(platformIm3DRenderPipelines).lineList;
            pipeline = RWIM3DGLOBAL(platformIm3DRenderPipelines).lineList;
            break;
        }
        case rwPRIMTYPEPOLYLINE:
        {
            RWIM3DGLOBAL(im3DRenderPipelines).polyLine = RWIM3DGLOBAL(platformIm3DRenderPipelines).polyLine;
            pipeline = RWIM3DGLOBAL(platformIm3DRenderPipelines).polyLine;
            break;
        }
        case rwPRIMTYPEPOINTLIST:
        {
            RWIM3DGLOBAL(im3DRenderPipelines).pointList = RWIM3DGLOBAL(platformIm3DRenderPipelines).pointList;
            pipeline = RWIM3DGLOBAL(platformIm3DRenderPipelines).pointList;
            break;
        }
        default:
        {
            RWERROR((E_RX_INVALIDPRIMTYPE, primType));
            return NULL;
        }
        }
    }

    return pipeline;
}

rwIm3DPool *_rwIm3DGetPool()
{
    rwIm3DPool *pool = &RWIM3DGLOBAL(curPool);

    return pool;
}

void *_rwIm3DClose(void *instance, RwInt32 offset, RwInt32 size)
{
    _rwIm3DDestroyPlatformRenderPipelines(&RWIM3DGLOBAL(platformIm3DRenderPipelines));
    _rwIm3DDestroyPlatformTransformPipeline(&RWIM3DGLOBAL(platformIm3DTransformPipeline));

    _rwIm3DModule.numInstances--;

    return instance;
}

void *_rwIm3DOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    RwBool success = TRUE;

    _rwIm3DModule.globalsOffset = offset;

    _rwIm3DGlobals = RWPLUGINOFFSET(rwImmediGlobals, RwEngineInstance, offset);

    _rwIm3DModule.numInstances++;

    memset(_rwIm3DGlobals, 0, sizeof(rwImmediGlobals));

    success = _rwIm3DCreatePlatformTransformPipeline(
        &RWPLUGINOFFSET(rwImmediGlobals, RwEngineInstance, offset)->platformIm3DTransformPipeline);

    if (success)
    {
        success = _rwIm3DCreatePlatformRenderPipelines(&RWIM3DGLOBAL(platformIm3DRenderPipelines));
    }

    if (!success)
    {
        _rwIm3DClose(instance, offset, size);
        return NULL;
    }

    return instance;
}

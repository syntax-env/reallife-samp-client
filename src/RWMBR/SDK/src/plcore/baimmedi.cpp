#include "baimmedi.h"
#include "baerr.h"
#include "balibtyp.h"
#include "rwdbgerr.h"

RwReal RwIm2DGetNearScreenZ()
{
    return RWSRCGLOBAL(dOpenDevice).zBufferNear;
}

RwReal RwIm2DGetFarScreenZ()
{
    return RWSRCGLOBAL(dOpenDevice).zBufferFar;
}

RwBool RwRenderStateSet(RwRenderState state, void *value)
{
    if (RWSRCGLOBAL(curCamera))
    {
        return RWSRCGLOBAL(dOpenDevice).fpRenderStateSet(state, value);
    }

    RWERROR((E_RW_NOCAMERA));
    return FALSE;
}

RwBool RwRenderStateGet(RwRenderState state, void *value)
{
    return RWSRCGLOBAL(dOpenDevice).fpRenderStateGet(state, value);
}

RwBool RwIm2DRenderLine(RwIm2DVertex *vertices, RwInt32 numVertices, RwInt32 vert1, RwInt32 vert2)
{
    return RWSRCGLOBAL(dOpenDevice).fpIm2DRenderLine(vertices, numVertices, vert1, vert2);
}

RwBool RwIm2DRenderTriangle(RwIm2DVertex *vertices, RwInt32 numVertices, RwInt32 vert1, RwInt32 vert2, RwInt32 vert3)
{
    return RWSRCGLOBAL(dOpenDevice).fpIm2DRenderTriangle(vertices, numVertices, vert1, vert2, vert3);
}

RwBool RwIm2DRenderPrimitive(RwPrimitiveType primType, RwIm2DVertex *vertices, RwInt32 numVertices)
{
    return RWSRCGLOBAL(dOpenDevice).fpIm2DRenderPrimitive(primType, vertices, numVertices);
}

RwBool RwIm2DRenderIndexedPrimitive(RwPrimitiveType primType, RwIm2DVertex *vertices, RwInt32 numVertices,
                                    RwImVertexIndex *indices, RwInt32 numIndices)
{
    RwBool result;  // unused (no location in the DWARF)
    RwIm2DRenderIndexedPrimitiveFunction fpIm2DRenderIndexedPrimitive =
        RWSRCGLOBAL(dOpenDevice).fpIm2DRenderIndexedPrimitive;

    return fpIm2DRenderIndexedPrimitive(primType, vertices, numVertices, indices, numIndices);
}

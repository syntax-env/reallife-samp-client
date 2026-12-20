// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../../RWMBR/SDK/world/baclump.h"
#include "../../RWMBR/SDK/plugin/hanim/rphanim.h"
#include "../../RWMBR/SDK/src/baframe.h"
#include "../../RWMBR/SDK/driver/mbr/drvmodel.h"
#include "../../RWMBR/SDK/src/plcore/baimmedi.h"
#include "../../RWMBR/SDK/include/mbr/rpskin.h"

// Defined in handy.cpp; that this header declares it is unconfirmed
RpHAnimHierarchy *GetAnimHierarchyFromSkinClump(RpClump *pClump);
RpAtomic *GetFirstAtomic(RpClump *pClump);
RpAtomic *Get2DEffectAtomic(RpClump *pClump);
RwObject *GetFirstObject(RwFrame *pFrame);
RwObject *GetSecondObject(RwFrame *pFrame);
RwFrame *GetFirstChild(RwFrame *pFrame);
RpHAnimHierarchy *GetAnimHierarchyFromFrame(RwFrame *pFrame);
RpHAnimHierarchy *GetAnimHierarchyFromClump(RpClump *pClump);
RpAtomic *AtomicRemoveAnimFromSkinCB(RpAtomic *pAtomic, void *data);

inline void DESTROYATOMIC(RpAtomic *pAtomic)
{
    RwFrame *pFrame = RpAtomicGetFrame(pAtomic);
    if (pFrame)
    {
        RpAtomicSetFrame(pAtomic, NULL);
        RwFrameDestroy(pFrame);
    }
    RpAtomicDestroy(pAtomic);
}

// defined in handy.cpp; that this header declares them is unconfirmed
RpClump *RpClumpGetBoundingSphere(RpClump *pClump, RwSphere *pSphere, bool bUseLTM);
RwBool RwIm2DRenderPrimitive_BUGFIX(RwPrimitiveType primType, RwIm2DVertex *vertices, RwInt32 numVertices);
RwBool RwIm2DRenderIndexedPrimitive_BUGFIX(RwPrimitiveType primType, RwIm2DVertex *vertices, RwInt32 numVertices,
                                           RwImVertexIndex *indices, RwInt32 numIndices);
RwBool RwIm2DRenderLine_BUGFIX(RwIm2DVertex *vertices, RwInt32 numVertices, RwInt32 vert1, RwInt32 vert2);

inline RpAtomic *GETATOMICFROMCLUMP(RpClump *pClump)
{
    return GetFirstAtomic(pClump);
}

inline RpHAnimHierarchy *GETANIMHIERARCHYFROMCLUMP(RpClump *pClump)
{
    return GetAnimHierarchyFromClump(pClump);
}

inline RpSkin *GETSKINFROMATOMIC(RpAtomic *pAtomic)
{
    return RpSkinGeometryGetSkin(RpAtomicGetGeometry(pAtomic));
}

inline RpHAnimHierarchy *GETANIMHIERARCHYFROMATOMIC(RpAtomic *pAtomic)
{
    return RpSkinAtomicGetHAnimHierarchy(pAtomic);
}

inline RpHAnimHierarchy *GETANIMHIERARCHYFROMSKINCLUMP(RpClump *pClump)
{
    return GetAnimHierarchyFromSkinClump(pClump);
}

inline bool IsClumpSkinned(RpClump *pClump)
{
    RpAtomic *pAtomic = GetFirstAtomic(pClump);
    if (pAtomic)
    {
        RpSkin *pSkin = RpSkinGeometryGetSkin(RpAtomicGetGeometry(pAtomic));
        return pSkin != NULL;
    }
    return false;
}

#include <string.h>

#include "../../include/mbr/rpskin.h"
#include "../../os/mbr/ostypes.h"
#include "../hanim/rphanim.h"
#include "skin.h"
#include "bsplit.h"
#include "mbr/skinmbr.h"
#include "mbr/skinmbrmatfx.h"
#include "../matfx/rpmatfx.h"
#include "../../src/plcore/babinary.h"
#include "../../src/plcore/badevice.h"
#include "../../src/plcore/bamatrix.h"
#include "../../src/plcore/bamemory.h"
#include "../../src/plcore/bastream.h"
#include "../../src/pipe/p2/p2core.h"
#include "../../world/baclump.h"
#include "../../world/bageomet.h"

#define rwID_TOONPLUGIN MAKECHUNKID(rwVENDORID_CRITERIONTK, 0x2E)

static RwBool MatfxPluginIsAttached()
{
    return RwEngineGetPluginOffset(rwID_MATERIALEFFECTSPLUGIN) != -1;
}

static RwBool ToonPluginIsAttached()
{
    return RwEngineGetPluginOffset(rwID_TOONPLUGIN) != -1;
}

static RpAtomic *SkinAtomicAttachBestPipeForAttachedPlugins(RpAtomic *atomic, RpSkinType type)
{
    if (!MatfxPluginIsAttached() && type == rpSKINTYPEMATFX)
        type = rpSKINTYPEGENERIC;
    else if (!ToonPluginIsAttached() && type == rpSKINTYPETOON)
        type = rpSKINTYPEGENERIC;

    return _rpSkinPipelinesAttach(atomic, type);
}

static RpAtomic *SkinAtomicSetup(RpAtomic *atomic, RpSkinType type)
{
    RpGeometry *geometry;

    geometry = RpAtomicGetGeometry(atomic);

    if (geometry)
    {
        RpSkin *skin;

        skin = RpSkinGeometryGetSkin(geometry);

        if (skin)
        {
            RpAtomic *success;

            success = SkinAtomicAttachBestPipeForAttachedPlugins(atomic, type);
        }
    }

    return atomic;
}

static void SkinFindMaxWeights(RpSkin *skin, RwMatrixWeights *matrixWeights, RwUInt32 numVertices)
{
    RwUInt32 i;

    skin->vertexMaps.maxWeights = 1;

    for (i = 0; i < numVertices; i++)
    {
        RwUInt32 j;

        // a vertex's four weights are tested by their bits; the first zero one ends its list
        for (j = skin->vertexMaps.maxWeights; j < 4; j++)
        {
            if (!((RwUInt32 *)&matrixWeights[i])[j])
                break;

            skin->vertexMaps.maxWeights++;

            if (skin->vertexMaps.maxWeights == 4)
                return;
        }
    }
}

static void SkinFindNumUsedBones(RpSkin *skin, RwUInt32 *indices, RwMatrixWeights *weights, RwUInt8 *usedBoneList,
                                 RwUInt32 *numUsedBones, RwUInt32 numVertices)
{
    RwUInt32 i;

    *numUsedBones = 0;

    for (i = 0; i < numVertices; i++)
    {
        RwUInt32 j;

        for (j = 0; j < skin->vertexMaps.maxWeights; j++)
        {
            if (((RwUInt32 *)&weights[i])[j])
            {
                RwUInt32 k;
                RwUInt32 index;
                RwBool newBone;

                // a vertex's matrix index packs its four bone indices a byte each
                index = indices[i] >> (j * 8);
                newBone = TRUE;

                for (k = 0; k < *numUsedBones; k++)
                {
                    if (usedBoneList[k] == (RwUInt8)index)
                    {
                        newBone = FALSE;
                        break;
                    }
                }

                if (newBone)
                {
                    usedBoneList[*numUsedBones] = (RwUInt8)index;
                    (*numUsedBones)++;
                }
            }
        }
    }
}

static RwBool SkinCreateSkinData(RpSkin *skin, RwUInt32 numBones, RwUInt32 numUsedBones, RwUInt32 numVertices,
                                 RwUInt8 *usedBoneList, RwMatrixWeights *vertexWeights, RwUInt32 *vertexIndices,
                                 RwMatrix *inverseMatrices)
{
    RwUInt32 size;

    // the 15 bytes leave room to align the matrices to 16
    size =
        (sizeof(RwMatrix) * numBones + (sizeof(RwUInt32) + sizeof(RwMatrixWeights)) * numVertices + numUsedBones) + 15;

    skin->unaligned = (SkinUnaligned *)RwMalloc(size, 0);
    if (skin->unaligned == NULL)
        return FALSE;

    memset(skin->unaligned, 0, size);

    skin->boneData.numBones = numBones;
    skin->boneData.numUsedBones = numUsedBones;
    skin->boneData.usedBoneList = (RwUInt8 *)skin->unaligned;
    skin->boneData.invBoneToSkinMat =
        (RwMatrix *)(((uintptr_t)(skin->boneData.usedBoneList + numUsedBones) + 15) & ~15);
    skin->vertexMaps.matrixIndices = (RwUInt32 *)(skin->boneData.invBoneToSkinMat + numBones);
    skin->vertexMaps.matrixWeights = (RwMatrixWeights *)(skin->vertexMaps.matrixIndices + numVertices);

    if (numUsedBones)
        memcpy(skin->boneData.usedBoneList, usedBoneList, numUsedBones);

    if (inverseMatrices && skin->boneData.numBones)
    {
        RwUInt32 iBone;

        for (iBone = skin->boneData.numBones; iBone > 0; iBone--)
            skin->boneData.invBoneToSkinMat[iBone - 1] = inverseMatrices[iBone - 1];
    }

    if (vertexIndices)
    {
        RwUInt32 size;

        size = sizeof(RwUInt32) * numVertices;
        memcpy(skin->vertexMaps.matrixIndices, vertexIndices, size);
    }

    if (vertexWeights)
    {
        RwUInt32 size;

        size = sizeof(RwMatrixWeights) * numVertices;
        memcpy(skin->vertexMaps.matrixWeights, vertexWeights, size);
    }

    return TRUE;
}

static RpSkin *SkinCreate(RwUInt32 numVertices, RwUInt32 numBones, RwUInt32 numBonesUsed, RwUInt32 maxWeights,
                          RwMatrixWeights *vertexWeights, RwUInt32 *vertexIndices, RwMatrix *inverseMatrices)
{
    RwUInt8 usedBoneList[256];
    RpSkin *skin;

    skin = (RpSkin *)RwFreeListAlloc(_rpSkinGlobals.freeList, 0);
    memset(skin, 0, sizeof(RpSkin));

    if (!maxWeights)
        SkinFindMaxWeights(skin, vertexWeights, numVertices);

    if (!numBonesUsed)
        SkinFindNumUsedBones(skin, vertexIndices, vertexWeights, usedBoneList, &numBonesUsed, numVertices);

    if (!SkinCreateSkinData(skin, numBones, numBonesUsed, numVertices, usedBoneList, vertexWeights, vertexIndices,
                            inverseMatrices))
    {
        RwFreeListFree(_rpSkinGlobals.freeList, skin);
        return NULL;
    }

    return skin;
}

static RwInt32 _rpSkinFreeListBlockSize = 20;
static RwInt32 _rpSkinFreeListPreallocBlocks = 1;
static RwFreeList _rpSkinFreeList;

extern "C" void RpSkinSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rpSkinFreeListBlockSize = blockSize;
    _rpSkinFreeListPreallocBlocks = numBlocksToPrealloc;
}

static void *SkinOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    if (_rpSkinGlobals.module.numInstances == 0)
    {
        RwUInt32 pipes;
        RwBool success;
        RwUInt32 size;

        pipes = rpSKINPIPELINESKINGENERIC;

        if (MatfxPluginIsAttached())
            pipes |= rpSKINPIPELINESKINMATFX;

        if (ToonPluginIsAttached())
            pipes |= rpSKINPIPELINESKINTOON;

        success = _rpSkinPipelinesCreate(pipes);

        _rpSkinGlobals.freeList =
            RwFreeListCreateAndPreallocateSpace(sizeof(RpSkin), _rpSkinFreeListBlockSize, sizeof(RwUInt32),
                                                _rpSkinFreeListPreallocBlocks, &_rpSkinFreeList);

        size = sizeof(RwMatrix) * 256 + 15;
        _rpSkinGlobals.matrixCache.unaligned = (SkinUnaligned)RwMalloc(size, 0);
        memset(_rpSkinGlobals.matrixCache.unaligned, 0, size);
        _rpSkinGlobals.matrixCache.aligned = (RwMatrix *)(((uintptr_t)_rpSkinGlobals.matrixCache.unaligned + 15) & ~15);
    }

    _rpSkinGlobals.module.numInstances++;

    return instance;
}

static void *SkinClose(void *instance, RwInt32 offset, RwInt32 size)
{
    _rpSkinGlobals.module.numInstances--;

    if (_rpSkinGlobals.module.numInstances == 0)
    {
        RwBool success;

        success = _rpSkinPipelinesDestroy();

        RwFreeListDestroy(_rpSkinGlobals.freeList);
        _rpSkinGlobals.freeList = NULL;

        RwFree(_rpSkinGlobals.matrixCache.unaligned);
        _rpSkinGlobals.matrixCache.unaligned = NULL;
    }

    return instance;
}

static void *SkinGeometryConstructor(void *object, RwInt32 offset, RwInt32 size)
{
    *RPSKINGEOMETRYGETDATA(object) = NULL;

    return object;
}

static void *SkinGeometryDestructor(void *object, RwInt32 offset, RwInt32 size)
{
    RpGeometry *geometry;
    RpSkin *skin;

    geometry = (RpGeometry *)object;
    skin = *RPSKINGEOMETRYGETDATA(geometry);

    if (skin)
    {
        _rpSkinDeinitialize(geometry);
        RpSkinDestroy(skin);
        *RPSKINGEOMETRYGETDATA(geometry) = NULL;
    }

    return object;
}

static void *SkinGeometryCopy(void *dstObject, const void *srcObject, RwInt32 offset, RwInt32 size)
{
    return dstObject;
}

static void *SkinAtomicConstructor(void *object, RwInt32 offset, RwInt32 size)
{
    RpAtomic *atomic = (RpAtomic *)object;
    SkinAtomicData *atomicData = RPSKINATOMICGETDATA(atomic);

    atomicData->hierarchy = NULL;

    return object;
}

static void *SkinAtomicDestructor(void *object, RwInt32 offset, RwInt32 size)
{
    RpAtomic *atomic = (RpAtomic *)object;
    SkinAtomicData *atomicData = RPSKINATOMICGETDATA(atomic);

    if (atomicData->hierarchy)
        atomicData->hierarchy = NULL;

    return object;
}

static void *SkinAtomicCopy(void *dstObject, const void *srcObject, RwInt32 offset, RwInt32 size)
{
    const RpAtomic *srcAtomic = (const RpAtomic *)srcObject;
    const SkinAtomicData *srcAtomicData = RPSKINATOMICGETCONSTDATA(srcAtomic);

    RpAtomic *dstAtomic = (RpAtomic *)dstObject;
    SkinAtomicData *dstAtomicData = RPSKINATOMICGETDATA(dstAtomic);

    dstAtomicData->hierarchy = srcAtomicData->hierarchy;

    return dstObject;
}

static RwBool SkinAtomicAlways(void *object, RwInt32 offset, RwInt32 size)
{
    RpSkinType type;
    RpAtomic *atomic;

    atomic = (RpAtomic *)object;
    type = rpSKINTYPEGENERIC;

    // matfx's atomic data starts with its enabled flag (RpMatFXAtomicQueryEffects, read through the plugin offset)
    if (MatfxPluginIsAttached())
    {
        if (*((RwUInt8 *)atomic + RpAtomicGetPluginOffset(rwID_MATERIALEFFECTSPLUGIN)))
            type = rpSKINTYPEMATFX;
    }

    SkinAtomicSetup(atomic, type);

    return TRUE;
}

static RwBool SkinAtomicRights(void *object, RwInt32 offset, RwInt32 size, RwUInt32 extraData)
{
    RpAtomic *atomic;
    RpSkinType type;

    atomic = (RpAtomic *)object;
    type = (RpSkinType)extraData;

    SkinAtomicSetup(atomic, type);

    return TRUE;
}

static RwInt32 SkinGeometrySize(const void *object, RwInt32 offset, RwInt32 bytes)
{
    const RpGeometry *geometry;
    const RpSkin *skin;
    RwInt32 size = 0;

    geometry = (const RpGeometry *)object;
    skin = *RPSKINGEOMETRYGETCONSTDATA(geometry);

    if (skin != NULL)
    {
        if (!(RpGeometryGetFlags(geometry) & rpGEOMETRYNATIVE))
        {
            RwUInt32 numVertices;

            numVertices = RpGeometryGetNumVertices(geometry);

            size = sizeof(RwUInt32);
            size += skin->boneData.numUsedBones;
            size += sizeof(RwUInt32) * numVertices;
            size += sizeof(RwMatrixWeights) * numVertices;
            size += sizeof(RwMatrix) * skin->boneData.numBones;
            size += _rpSkinSplitDataStreamGetSize(skin);
        }
        else
        {
            size = _rpSkinGeometryNativeSize(geometry);
        }
    }

    return size;
}

static RwStream *SkinGeometryWrite(RwStream *stream, RwInt32 binaryLength, const void *object, RwInt32 offsetInObject,
                                   RwInt32 sizeInObject)
{
    const RpGeometry *geometry;
    const RpSkin *skin;

    geometry = (const RpGeometry *)object;
    skin = *RPSKINGEOMETRYGETCONSTDATA(geometry);

    if (skin != NULL)
    {
        RwUInt32 skinInfo;
        RwUInt32 numVertices;
        RwStream *success;

        if (RpGeometryGetFlags(geometry) & rpGEOMETRYNATIVE)
        {
            success = _rpSkinGeometryNativeWrite(stream, geometry);
        }
        else
        {
            numVertices = RpGeometryGetNumVertices(geometry);

            skinInfo = ((RwUInt8)skin->vertexMaps.maxWeights << 16) | ((RwUInt8)skin->boneData.numUsedBones << 8) |
                       (RwUInt8)skin->boneData.numBones;

            if (!RwStreamWriteInt32(stream, (RwInt32 *)&skinInfo, sizeof(RwUInt32)))
                return NULL;

            if (!RwStreamWrite(stream, skin->boneData.usedBoneList, skin->boneData.numUsedBones))
                return NULL;

            if (!RwStreamWriteInt32(stream, (const RwInt32 *)skin->vertexMaps.matrixIndices,
                                    sizeof(RwUInt32) * numVertices))
                return NULL;

            if (!RwStreamWriteReal(stream, (const RwReal *)skin->vertexMaps.matrixWeights,
                                   sizeof(RwMatrixWeights) * numVertices))
                return NULL;

            if (!RwStreamWriteReal(stream, (const RwReal *)skin->boneData.invBoneToSkinMat,
                                   sizeof(RwMatrix) * skin->boneData.numBones))
                return NULL;

            success = _rpSkinSplitDataStreamWrite(stream, skin);
        }

        if (!success)
            return NULL;
    }

    return stream;
}

static RwStream *SkinGeometryRead(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offsetInObject,
                                  RwInt32 sizeInObject)
{
    RpGeometry *geometry;

    geometry = (RpGeometry *)object;

    if (!(RpGeometryGetFlags(geometry) & rpGEOMETRYNATIVE))
    {
        RwUInt32 skinInfo;
        RwUInt32 maxWeights;
        RwUInt32 numBones;
        RwUInt32 numUsedBones;
        RwUInt32 numVertices;
        RpSkin *skin;
        RwStream *success;

        if (!RwStreamReadInt32(stream, (RwInt32 *)&skinInfo, sizeof(RwUInt32)))
            return NULL;

        // skinInfo packs the bone, used bone and weight counts a byte each
        numBones = skinInfo & 0xFF;
        numUsedBones = (skinInfo >> 8) & 0xFF;
        maxWeights = (skinInfo >> 16) & 0xFF;
        numVertices = RpGeometryGetNumVertices(geometry);

        // a zero maxWeights marks the older layout: no used-bone list, each bone's matrix after a word to skip, and the
        // weight and used-bone counts worked out after reading
        if (maxWeights)
        {
            skin = SkinCreate(numVertices, numBones, numUsedBones, maxWeights, NULL, NULL, NULL);
            if (!skin)
                return NULL;

            if (RwStreamRead(stream, skin->boneData.usedBoneList, numUsedBones) != numUsedBones)
                return NULL;
        }
        else
        {
            skin = SkinCreate(numVertices, numBones, numBones, 4, NULL, NULL, NULL);
            if (!skin)
                return NULL;
        }

        {
            RwUInt32 size;

            size = sizeof(RwUInt32) * numVertices;
            success = RwStreamReadInt32(stream, (RwInt32 *)skin->vertexMaps.matrixIndices, size);
            RwMemNative32(skin->vertexMaps.matrixIndices, size);
            if (!success)
                return NULL;
        }

        if (!RwStreamReadReal(stream, (RwReal *)skin->vertexMaps.matrixWeights, sizeof(RwMatrixWeights) * numVertices))
            return NULL;

        if (!maxWeights)
        {
            RwUInt32 i;

            for (i = 0; i < skin->boneData.numBones; i++)
            {
                if (!RwStreamSkip(stream, sizeof(RwInt32)))
                    return NULL;

                success = RwStreamReadReal(stream, (RwReal *)&skin->boneData.invBoneToSkinMat[i], sizeof(RwMatrix));
                if (!success)
                    return NULL;
            }

            SkinFindMaxWeights(skin, skin->vertexMaps.matrixWeights, numVertices);
            SkinFindNumUsedBones(skin, skin->vertexMaps.matrixIndices, skin->vertexMaps.matrixWeights,
                                 skin->boneData.usedBoneList, &skin->boneData.numUsedBones, numVertices);
        }
        else
        {
            skin->vertexMaps.maxWeights = maxWeights;

            if (!RwStreamReadReal(stream, (RwReal *)skin->boneData.invBoneToSkinMat,
                                  sizeof(RwMatrix) * skin->boneData.numBones))
                return NULL;

            if (!_rpSkinSplitDataStreamRead(stream, skin))
                return NULL;
        }

        RpSkinGeometrySetSkin(geometry, skin);
    }
    else
    {
        if (!_rpSkinGeometryNativeRead(stream, geometry))
            return NULL;
    }

    return stream;
}

static RwStream *SkinAtomicRead(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offsetInObject,
                                RwInt32 sizeInObject)
{
    RpAtomic *atomic;
    RpGeometry *geometry;
    RpSkin *skin;
    RwStream *success;

    atomic = (RpAtomic *)object;
    geometry = RpAtomicGetGeometry(atomic);
    skin = RpSkinGeometryGetSkin(geometry);

    // older files keep the skin in the atomic's extension: read it into the geometry when that has none
    if (skin == NULL)
    {
        RwUInt32 numBones;
        RwUInt32 numVertices;
        RwUInt32 iBone;

        if (!RwStreamReadInt32(stream, (RwInt32 *)&numBones, sizeof(RwInt32)))
            return NULL;

        numVertices = RpGeometryGetNumVertices(geometry);

        skin = SkinCreate(numVertices, numBones, numBones, 4, NULL, NULL, NULL);

        if (!RwStreamSkip(stream, sizeof(RwInt32)))
            return NULL;

        if (!RwStreamReadInt32(stream, (RwInt32 *)skin->vertexMaps.matrixIndices, sizeof(RwUInt32) * numVertices))
            return NULL;

        if (!RwStreamReadReal(stream, (RwReal *)skin->vertexMaps.matrixWeights, sizeof(RwMatrixWeights) * numVertices))
            return NULL;

        for (iBone = 0; iBone < skin->boneData.numBones; iBone++)
        {
            if (!RwStreamSkip(stream, sizeof(RwInt32) * 3))
                return NULL;

            success = RwStreamReadReal(stream, (RwReal *)&skin->boneData.invBoneToSkinMat[iBone], sizeof(RwMatrix));
            if (!success)
                return NULL;
        }

        SkinFindMaxWeights(skin, skin->vertexMaps.matrixWeights, numVertices);
        SkinFindNumUsedBones(skin, skin->vertexMaps.matrixIndices, skin->vertexMaps.matrixWeights,
                             skin->boneData.usedBoneList, &skin->boneData.numUsedBones, numVertices);

        RpSkinGeometrySetSkin(geometry, skin);
    }
    else
    {
        success = RwStreamSkip(stream, sizeInObject);
        if (!success)
            return NULL;
    }

    return stream;
}

static RwStream *SkinAtomicWrite(RwStream *stream, RwInt32 binaryLength, const void *object, RwInt32 offsetInObject,
                                 RwInt32 sizeInObject)
{
    return stream;
}

static RwInt32 SkinAtomicGetSize(const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    return 0;
}

RwMatrix *_rpSkinGetAlignedMatrixCache()
{
    return _rpSkinGlobals.matrixCache.aligned;
}

extern "C" RwBool RpSkinPluginAttach()
{
    RwInt32 success;

    _rpSkinGlobals.engineOffset = RwEngineRegisterPlugin(0, rwID_SKINPLUGIN, SkinOpen, SkinClose);

    _rpSkinGlobals.atomicOffset = RpAtomicRegisterPlugin(sizeof(SkinAtomicData), rwID_SKINPLUGIN, SkinAtomicConstructor,
                                                         SkinAtomicDestructor, SkinAtomicCopy);

    success = RpAtomicRegisterPluginStream(rwID_SKINPLUGIN, SkinAtomicRead, SkinAtomicWrite, SkinAtomicGetSize);

    success = RpAtomicSetStreamAlwaysCallBack(rwID_SKINPLUGIN, SkinAtomicAlways);

    success = RpAtomicSetStreamRightsCallBack(rwID_SKINPLUGIN, SkinAtomicRights);

    _rpSkinGlobals.geometryOffset = RpGeometryRegisterPlugin(sizeof(RpSkin *), rwID_SKINPLUGIN, SkinGeometryConstructor,
                                                             SkinGeometryDestructor, SkinGeometryCopy);

    success = RpGeometryRegisterPluginStream(rwID_SKINPLUGIN, SkinGeometryRead, SkinGeometryWrite, SkinGeometrySize);

    return TRUE;
}

extern "C" RpAtomic *RpSkinAtomicSetHAnimHierarchy(RpAtomic *atomic, RpHAnimHierarchy *hierarchy)
{
    SkinAtomicData *atomicData = RPSKINATOMICGETDATA(atomic);

    atomicData->hierarchy = hierarchy;

    return atomic;
}

extern "C" RpHAnimHierarchy *RpSkinAtomicGetHAnimHierarchy(const RpAtomic *atomic)
{
    const SkinAtomicData *atomicData = RPSKINATOMICGETCONSTDATA(atomic);

    return atomicData->hierarchy;
}

extern "C" RpSkin *RpSkinGeometryGetSkin(RpGeometry *geometry)
{
    RpSkin *skin;

    skin = *RPSKINGEOMETRYGETDATA(geometry);

    return skin;
}

extern "C" RpGeometry *RpSkinGeometrySetSkin(RpGeometry *geometry, RpSkin *skin)
{
    RpSkin *oldSkin;

    oldSkin = *RPSKINGEOMETRYGETDATA(geometry);

    if (oldSkin != skin)
    {
        if (oldSkin)
            _rpSkinDeinitialize(geometry);

        *RPSKINGEOMETRYGETDATA(geometry) = skin;

        if (skin)
        {
            if (!_rpSkinInitialize(geometry))
                return NULL;
        }
    }

    return geometry;
}

extern "C" RpSkin *RpSkinCreate(RwUInt32 numVertices, RwUInt32 numBones, RwMatrixWeights *vertexWeights,
                                RwUInt32 *vertexIndices, RwMatrix *inverseMatrices)
{
    RpSkin *skin;

    skin = SkinCreate(numVertices, numBones, 0, 0, vertexWeights, vertexIndices, inverseMatrices);

    return skin;
}

extern "C" RpSkin *RpSkinDestroy(RpSkin *skin)
{
    if (skin->unaligned)
        RwFree(skin->unaligned);

#ifdef SAMP_BUILD
    if (_rpSkinGlobals.freeList)
#endif
    RwFreeListFree(_rpSkinGlobals.freeList, skin);

    return NULL;
}

extern "C" RwUInt32 RpSkinGetNumBones(RpSkin *skin)
{
    return skin->boneData.numBones;
}

extern "C" const RwMatrixWeights *RpSkinGetVertexBoneWeights(RpSkin *skin)
{
    return skin->vertexMaps.matrixWeights;
}

extern "C" const RwUInt32 *RpSkinGetVertexBoneIndices(RpSkin *skin)
{
    return skin->vertexMaps.matrixIndices;
}

extern "C" const RwMatrix *RpSkinGetSkinToBoneMatrices(RpSkin *skin)
{
    return skin->boneData.invBoneToSkinMat;
}

extern "C" RwBool RpSkinIsSplit(RpSkin *skin)
{
    RwBool result;

    result = skin->skinSplitData.numMeshes ? TRUE : FALSE;

    return result;
}

extern "C" RpAtomic *RpSkinAtomicSetType(RpAtomic *atomic, RpSkinType type)
{
    return SkinAtomicAttachBestPipeForAttachedPlugins(atomic, type);
}

extern "C" RpSkinType RpSkinAtomicGetType(RpAtomic *atomic)
{
    RxPipeline *pipeline;
    RpSkinType type;

    pipeline = atomic->pipeline;

    // the skin pipelines keep their RpSkinType in pluginData
    if (pipeline->pluginId == rwID_SKINPLUGIN)
        type = (RpSkinType)pipeline->pluginData;
    else
        type = rpNASKINTYPE;

    return type;
}

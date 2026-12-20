#include <string.h>
#include "../../os/mbr/ostypes.h"
#include "skin.h"
#include "bsplit.h"
#include "../../src/plcore/babinary.h"
#include "../../src/plcore/bastream.h"

extern "C" RwUInt8 *_rpSkinGetMeshBoneRemapIndices(RpSkin *skin)
{
    return skin->skinSplitData.matrixRemapIndices;
}

extern "C" RwUInt8 *_rpSkinGetMeshBoneRLECount(RpSkin *skin)
{
    return skin->skinSplitData.meshRLECount;
}

extern "C" RwUInt8 *_rpSkinGetMeshBoneRLE(RpSkin *skin)
{
    return skin->skinSplitData.meshRLE;
}

extern "C" RpSkin *_rpSkinSplitDataCreate(RpSkin *skin, RwUInt32 boneLimit, RwUInt32 numMatrices, RwUInt32 numMeshes,
                                          RwUInt32 numRLE)
{
    RwUInt32 size;
    SkinSplitData *skinSplitData;

    skinSplitData = &skin->skinSplitData;

    _rpSkinSplitDataDestroy(skin);

    // one buffer: the matrix remap indices, then two bytes per mesh (the RLE counts) and two per RLE entry
    size = sizeof(RwUInt8) * (numMatrices + numMeshes * 2 + numRLE * 2);
    skinSplitData->matrixRemapIndices = (RwUInt8 *)RwMalloc(size, 0);
    if (skinSplitData->matrixRemapIndices == NULL)
        return NULL;

    memset(skinSplitData->matrixRemapIndices, 0, size);

    skinSplitData->boneLimit = boneLimit;
    skinSplitData->numMeshes = numMeshes;
    skinSplitData->numRLE = numRLE;
    skinSplitData->meshRLECount = &skinSplitData->matrixRemapIndices[numMatrices];
    skinSplitData->meshRLE = &skinSplitData->meshRLECount[numMeshes * 2];

    return skin;
}

extern "C" RwBool _rpSkinSplitDataDestroy(RpSkin *skin)
{
    SkinSplitData *skinSplitData;

    skinSplitData = &skin->skinSplitData;

    if (skinSplitData->matrixRemapIndices)
        RwFree(skinSplitData->matrixRemapIndices);

    skinSplitData->boneLimit = 0;
    skinSplitData->numMeshes = 0;
    skinSplitData->numRLE = 0;
    skinSplitData->matrixRemapIndices = NULL;
    skinSplitData->meshRLECount = NULL;
    skinSplitData->meshRLE = NULL;

    return TRUE;
}

RwStream *_rpSkinSplitDataStreamWrite(RwStream *stream, const RpSkin *skin)
{
    RwInt32 streamSize;
    const SkinSplitData *skinSplitData;

    skinSplitData = &skin->skinSplitData;

    if (!RwStreamWriteInt32(stream, (const RwInt32 *)&skinSplitData->boneLimit, sizeof(RwInt32)))
        return NULL;

    if (!RwStreamWriteInt32(stream, (const RwInt32 *)&skinSplitData->numMeshes, sizeof(RwInt32)))
        return NULL;

    if (!RwStreamWriteInt32(stream, (const RwInt32 *)&skinSplitData->numRLE, sizeof(RwInt32)))
        return NULL;

    if (skinSplitData->numMeshes)
    {
        streamSize = skin->boneData.numBones + (skinSplitData->numMeshes + skinSplitData->numRLE) * 2;
        if (!RwStreamWrite(stream, skinSplitData->matrixRemapIndices, streamSize))
            return NULL;
    }

    return stream;
}

RwStream *_rpSkinSplitDataStreamRead(RwStream *stream, RpSkin *skin)
{
    RwInt32 streamSize, numMeshes, numRLE, boneLimit;
    SkinSplitData *skinSplitData;

    skinSplitData = &skin->skinSplitData;

    if (!RwStreamReadInt32(stream, &boneLimit, sizeof(RwInt32)))
        return NULL;

    if (!RwStreamReadInt32(stream, &numMeshes, sizeof(RwInt32)))
        return NULL;

    if (!RwStreamReadInt32(stream, &numRLE, sizeof(RwInt32)))
        return NULL;

    if (numMeshes > 0)
    {
        if (!_rpSkinSplitDataCreate(skin, boneLimit, skin->boneData.numBones, numMeshes, numRLE))
            return NULL;

        streamSize = skin->boneData.numBones + (skinSplitData->numMeshes + skinSplitData->numRLE) * 2;
        if (!RwStreamRead(stream, skinSplitData->matrixRemapIndices, streamSize))
        {
            // original bug: frees the split data's address (inside the skin), not its buffer
            RwFree(skinSplitData);
            return NULL;
        }
    }

    return stream;
}

RwInt32 _rpSkinSplitDataStreamGetSize(const RpSkin *skin)
{
    RwUInt32 streamSize;

    streamSize = sizeof(RwInt32) * 3;

    if (skin->skinSplitData.numMeshes)
        streamSize += skin->boneData.numBones + (skin->skinSplitData.numMeshes + skin->skinSplitData.numRLE) * 2;

    return streamSize;
}

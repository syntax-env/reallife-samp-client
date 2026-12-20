#pragma once

#include "../../os/mbr/ostypes.h"
#include "../../include/mbr/rpskin.h"

struct RwStream;

// functions (defined in bsplit.cpp)
extern "C" RwUInt8 *_rpSkinGetMeshBoneRemapIndices(RpSkin *skin);

extern "C" RwUInt8 *_rpSkinGetMeshBoneRLECount(RpSkin *skin);

extern "C" RwUInt8 *_rpSkinGetMeshBoneRLE(RpSkin *skin);

extern "C" RpSkin *_rpSkinSplitDataCreate(RpSkin *skin, RwUInt32 boneLimit, RwUInt32 numMatrices, RwUInt32 numMeshes,
                                          RwUInt32 numRLE);

extern "C" RwBool _rpSkinSplitDataDestroy(RpSkin *skin);

RwStream *_rpSkinSplitDataStreamWrite(RwStream *stream, const RpSkin *skin);

RwStream *_rpSkinSplitDataStreamRead(RwStream *stream, RpSkin *skin);

RwInt32 _rpSkinSplitDataStreamGetSize(const RpSkin *skin);

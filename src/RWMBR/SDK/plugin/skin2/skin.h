#pragma once

#include "../../include/mbr/rpskin.h"
#include "../../os/mbr/ostypes.h"
#include "../hanim/rphanim.h"
#include "mbr/skinmbr.h"
#include "../../src/plcore/balibtyp.h"
#include "../../src/plcore/bamatrix.h"
#include "../../src/plcore/bamemory.h"

// A four-weight skin whose largest fourth weight reaches this keeps its weights as 16-bit values, else 8-bit
// (native.cpp's stream layout, skinmbr.cpp's instancing) (name ours, not the original's (unconfirmed))
#define rpSKINPRECISEWEIGHTMIN 0.07f

enum SkinPipeline
{
    rpNASKINPIPELINE,
    rpSKINPIPELINESKINGENERIC,
    rpSKINPIPELINESKINMATFX,
    rpSKINPIPELINESKINTOON = 4,
    rpSKINPIPELINEFORCEENUMSIZEINT = 2147483647,
};

typedef void *SkinUnaligned;

typedef struct SkinPlatformData SkinPlatformData;

typedef struct SkinGlobalPlatform SkinGlobalPlatform;

typedef struct SkinSplitData SkinSplitData;

struct SkinSplitData
{
    RwUInt32 boneLimit;
    RwUInt32 numMeshes;
    RwUInt32 numRLE;
    RwUInt8 *matrixRemapIndices;
    RwUInt8 *meshRLECount;
    RwUInt8 *meshRLE;
};

typedef struct SkinBoneData SkinBoneData;

struct SkinBoneData
{
    RwUInt32 numBones;
    RwUInt32 numUsedBones;
    RwUInt8 *usedBoneList;
    RwMatrix *invBoneToSkinMat;
};

typedef struct SkinVertexMaps SkinVertexMaps;

struct SkinVertexMaps
{
    RwUInt32 maxWeights;
    RwUInt32 *matrixIndices;
    RwMatrixWeights *matrixWeights;
};

struct RpSkin
{
    SkinBoneData boneData;
    SkinVertexMaps vertexMaps;
    SkinPlatformData platformData;
    SkinSplitData skinSplitData;
    SkinUnaligned *unaligned;
};

typedef struct SkinAtomicData SkinAtomicData;

struct SkinAtomicData
{
    RpHAnimHierarchy *hierarchy;
};

typedef struct SkinMatrixCache SkinMatrixCache;

struct SkinMatrixCache
{
    RwMatrix *aligned;
    SkinUnaligned unaligned;
};

typedef struct SkinGlobals SkinGlobals;

struct SkinGlobals
{
    RwInt32 engineOffset;
    RwInt32 atomicOffset;
    RwInt32 geometryOffset;
    SkinMatrixCache matrixCache;
    RwUInt32 numMatrices;
    RwFreeList *freeList;
    RwModuleInfo module;
    SkinGlobalPlatform platform;
    SkinSplitData *skinSplitData;
};

// defined in mbr/skinmbr.cpp
extern "C" SkinGlobals _rpSkinGlobals;

#define rwID_SKINPLUGIN MAKECHUNKID(rwVENDORID_CRITERIONTK, 0x16)

#define RPSKINATOMICGETDATA(atomic) ((SkinAtomicData *)(((RwUInt8 *)(atomic)) + _rpSkinGlobals.atomicOffset))
#define RPSKINATOMICGETCONSTDATA(atomic) \
    ((const SkinAtomicData *)(((const RwUInt8 *)(atomic)) + _rpSkinGlobals.atomicOffset))
#define RPSKINGEOMETRYGETDATA(geometry) ((RpSkin **)(((RwUInt8 *)(geometry)) + _rpSkinGlobals.geometryOffset))
#define RPSKINGEOMETRYGETCONSTDATA(geometry) \
    ((const RpSkin *const *)(((const RwUInt8 *)(geometry)) + _rpSkinGlobals.geometryOffset))

// functions (defined in rpskin.cpp)
RwMatrix *_rpSkinGetAlignedMatrixCache();

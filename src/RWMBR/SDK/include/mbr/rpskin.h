#pragma once

#include "../../os/mbr/ostypes.h"

typedef struct RwMatrixWeights RwMatrixWeights;

struct RwMatrixWeights
{
    RwReal w0;
    RwReal w1;
    RwReal w2;
    RwReal w3;
};

typedef struct RpSkin RpSkin;

enum RpSkinType
{
    rpNASKINTYPE,
    rpSKINTYPEGENERIC,
    rpSKINTYPEMATFX,
    rpSKINTYPETOON,
    rpSKINTYPEFORCEENUMSIZEINT = 2147483647,
};

typedef RpSkinType RpSkinType;

enum RpSkinOpenGLPipeline
{
    rpNASKINOPENGLPIPELINE,
    rpSKINOPENGLPIPELINEGENERIC,
    rpSKINOPENGLPIPELINEMATFX,
    rpSKINOPENGLPIPELINETOON,
    rpSKINOPENGLPIPELINEMATFXTOON,
    rpSKINOPENGLPIPELINEMAX,
    rpSKINOPENGLPIPELINEFORCEENUMSIZEINT = 2147483647,
};

typedef RpSkinOpenGLPipeline RpSkinOpenGLPipeline;

struct RpAtomic;
struct RpGeometry;
struct RpHAnimHierarchy;
struct RwMatrixTag;

// defined in RWMBR/SDK/plugin/skin2/rpskin.cpp, with C linkage
extern "C" RpHAnimHierarchy *RpSkinAtomicGetHAnimHierarchy(const RpAtomic *atomic);
extern "C" RpSkin *RpSkinGeometryGetSkin(RpGeometry *geometry);
extern "C" RwUInt32 RpSkinGetNumBones(RpSkin *skin);
extern "C" const RwMatrixWeights *RpSkinGetVertexBoneWeights(RpSkin *skin);
extern "C" RpAtomic *RpSkinAtomicSetHAnimHierarchy(RpAtomic *atomic, RpHAnimHierarchy *hierarchy);
extern "C" const RwMatrixTag *RpSkinGetSkinToBoneMatrices(RpSkin *skin);
extern "C" RpGeometry *RpSkinGeometrySetSkin(RpGeometry *geometry, RpSkin *skin);
extern "C" RpSkin *RpSkinCreate(RwUInt32 numVertices, RwUInt32 numBones, RwMatrixWeights *vertexWeights,
                                RwUInt32 *vertexIndices, RwMatrixTag *inverseMatrices);
extern "C" RpSkin *RpSkinDestroy(RpSkin *skin);
extern "C" const RwUInt32 *RpSkinGetVertexBoneIndices(RpSkin *skin);
extern "C" RwBool RpSkinIsSplit(RpSkin *skin);
extern "C" RpAtomic *RpSkinAtomicSetType(RpAtomic *atomic, RpSkinType type);
extern "C" RpSkinType RpSkinAtomicGetType(RpAtomic *atomic);
extern "C" RwBool RpSkinPluginAttach();
extern "C" void RpSkinSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);

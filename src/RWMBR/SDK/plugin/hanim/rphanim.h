#pragma once

#include "../../include/mbr/rtquat.h"
#include "../../os/mbr/ostypes.h"
#include "../../src/baframe.h"
#include "../../src/plcore/bamatrix.h"
#include "../../src/plcore/bamemory.h"
#include "../../src/plcore/batypes.h"
#include "../../tool/anim/rtanim.h"
#include "../../src/plcore/bastream.h"

typedef struct RpHAnimAtomicGlobalVars RpHAnimAtomicGlobalVars;

struct RpHAnimAtomicGlobalVars
{
    RwInt32 engineOffset;
    RwFreeList *HAnimFreeList;
};

typedef struct RpHAnimKeyFrame RpHAnimKeyFrame;

struct RpHAnimKeyFrame
{
    RpHAnimKeyFrame *prevFrame;
    RwReal time;
    // only in the 64-bit build: the arm64 DWARF has padding on line 116, between time (114) and q (118), which armv7's
    // lacks; which macro the original tested is unconfirmed
#if defined(__aarch64__) || defined(__x86_64__)
    RwUInt32 padding;
#endif
    RtQuat q;
    RwV3d t;
};

typedef struct RpHAnimInterpFrame RpHAnimInterpFrame;

struct RpHAnimInterpFrame
{
    RpHAnimKeyFrame *keyFrame1;
    RpHAnimKeyFrame *keyFrame2;
    RtQuat q;
    RwV3d t;
};

typedef struct RpHAnimHierarchy RpHAnimHierarchy;

typedef struct RpHAnimNodeInfo RpHAnimNodeInfo;

struct RpHAnimNodeInfo
{
    RwInt32 nodeID;
    RwInt32 nodeIndex;
    RwInt32 flags;
    RwFrame *pFrame;
};

enum RpHAnimHierarchyFlag
{
    rpHANIMHIERARCHYSUBHIERARCHY = 1,
    rpHANIMHIERARCHYNOMATRICES,
    rpHANIMHIERARCHYUPDATEMODELLINGMATRICES = 4096,
    rpHANIMHIERARCHYUPDATELTMS = 8192,
    rpHANIMHIERARCHYLOCALSPACEMATRICES = 16384,
    rpHANIMHIERARCHYFLAGFORCEENUMSIZEINT = 2147483647,
};

typedef RpHAnimHierarchyFlag RpHAnimHierarchyFlag;

struct RpHAnimHierarchy
{
    RwInt32 flags;
    RwInt32 numNodes;
    RwMatrix *pMatrixArray;
    void *pMatrixArrayUnaligned;
    RpHAnimNodeInfo *pNodeInfo;
    RwFrame *parentFrame;
    RpHAnimHierarchy *parentHierarchy;
    RwInt32 rootParentOffset;
    RtAnimInterpolator *currentAnim;
};

typedef struct RpHAnimFrameExtension RpHAnimFrameExtension;

struct RpHAnimFrameExtension
{
    RwInt32 id;
    RpHAnimHierarchy *hierarchy;
};

typedef RtAnimAnimation RpHAnimAnimation;

// RenderWare's (defines, not in the DWARF)
#define rwID_HANIMPLUGIN MAKECHUNKID(rwVENDORID_CRITERIONTK, 0x1E)
#define rpHANIMSTREAMCURRENTVERSION 0x100
#define rpHANIMSTDKEYFRAMETYPEID 0x1

// functions (defined in rphanim.cpp)
extern "C" RpHAnimAtomicGlobalVars RpHAnimAtomicGlobals;

void RpHAnimHierarchySetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);

RwBool RpHAnimPluginAttach();

RpHAnimHierarchy *RpHAnimHierarchyCreate(RwInt32 numNodes, RwUInt32 *nodeFlags, RwInt32 *nodeIDs,
                                         RpHAnimHierarchyFlag flags, RwInt32 maxInterpKeyFrameSize);

RpHAnimHierarchy *RpHAnimHierarchyDestroy(RpHAnimHierarchy *hierarchy);

RpHAnimHierarchy *RpHAnimHierarchyCreateSubHierarchy(RpHAnimHierarchy *parentHierarchy, RwInt32 startNode,
                                                     RpHAnimHierarchyFlag flags, RwInt32 maxInterpKeyFrameSize);

RpHAnimHierarchy *RpHAnimHierarchyCreateFromHierarchy(RpHAnimHierarchy *hierarchy, RpHAnimHierarchyFlag flags,
                                                      RwInt32 maxInterpKeyFrameSize);

RpHAnimHierarchy *RpHAnimHierarchyAttach(RpHAnimHierarchy *hierarchy);

RpHAnimHierarchy *RpHAnimHierarchyDetach(RpHAnimHierarchy *hierarchy);

RpHAnimHierarchy *RpHAnimHierarchyAttachFrameIndex(RpHAnimHierarchy *hierarchy, RwInt32 nodeIndex);

RpHAnimHierarchy *RpHAnimHierarchyDetachFrameIndex(RpHAnimHierarchy *hierarchy, RwInt32 nodeIndex);

RwMatrix *RpHAnimHierarchyGetMatrixArray(RpHAnimHierarchy *hierarchy);

RwBool RpHAnimFrameSetHierarchy(RwFrame *frame, RpHAnimHierarchy *hierarchy);

RpHAnimHierarchy *RpHAnimFrameGetHierarchy(RwFrame *frame);

RwBool RpHAnimFrameSetID(RwFrame *frame, RwInt32 id);

RwInt32 RpHAnimFrameGetID(RwFrame *frame);

RwInt32 RpHAnimIDGetIndex(RpHAnimHierarchy *hierarchy, RwInt32 ID);

RwBool RpHAnimHierarchyUpdateMatrices(RpHAnimHierarchy *hierarchy);

// functions (defined in stdkey_hanim.cpp)
void RpHAnimKeyFrameApply(void *pMatrix, void *pVoidIFrame);

void RpHAnimKeyFrameInterpolate(void *pVoidOut, void *pVoidIn1, void *pVoidIn2, RwReal time, void *customData);

void RpHAnimKeyFrameBlend(void *pVoidOut, void *pVoidIn1, void *pVoidIn2, RwReal fAlpha);

RtAnimAnimation *RpHAnimKeyFrameStreamRead(RwStream *stream, RtAnimAnimation *pAnimation);

RwBool RpHAnimKeyFrameStreamWrite(const RtAnimAnimation *pAnimation, RwStream *stream);

RwInt32 RpHAnimKeyFrameStreamGetSize(const RtAnimAnimation *animation);

void RpHAnimKeyFrameMulRecip(void *pVoidFrame, void *pVoidStart);

void RpHAnimKeyFrameAdd(void *pVoidOut, void *pVoidIn1, void *pVoidIn2);

// RenderWare's node flags (defines, not in the DWARF); the values are the ones CHandObject::PreRender tests
#define rpHANIMPOPPARENTMATRIX 0x01
#define rpHANIMPUSHPARENTMATRIX 0x02

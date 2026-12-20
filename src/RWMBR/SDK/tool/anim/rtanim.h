#pragma once

#include "../../os/mbr/ostypes.h"
#include "../../src/plcore/bastream.h"
#include "../../src/plcore/bamemory.h"

typedef struct RtAnimAnimation RtAnimAnimation;

typedef void (*RtAnimKeyFrameApplyCallBack)(void *, void *);

typedef void (*RtAnimKeyFrameBlendCallBack)(void *, void *, void *, RwReal);

typedef void (*RtAnimKeyFrameInterpolateCallBack)(void *, void *, void *, RwReal, void *);

typedef void (*RtAnimKeyFrameAddCallBack)(void *, void *, void *);

typedef void (*RtAnimKeyFrameMulRecipCallBack)(void *, void *);

typedef RtAnimAnimation *(*RtAnimKeyFrameStreamReadCallBack)(RwStream *, RtAnimAnimation *);

typedef RwBool (*RtAnimKeyFrameStreamWriteCallBack)(const RtAnimAnimation *, RwStream *);

typedef RwInt32 (*RtAnimKeyFrameStreamGetSizeCallBack)(const RtAnimAnimation *);

typedef struct RtAnimInterpolatorInfo RtAnimInterpolatorInfo;

struct RtAnimInterpolatorInfo
{
    RwInt32 typeID;
    RwInt32 interpKeyFrameSize;
    RwInt32 animKeyFrameSize;
    RtAnimKeyFrameApplyCallBack keyFrameApplyCB;
    RtAnimKeyFrameBlendCallBack keyFrameBlendCB;
    RtAnimKeyFrameInterpolateCallBack keyFrameInterpolateCB;
    RtAnimKeyFrameAddCallBack keyFrameAddCB;
    RtAnimKeyFrameMulRecipCallBack keyFrameMulRecipCB;
    RtAnimKeyFrameStreamReadCallBack keyFrameStreamReadCB;
    RtAnimKeyFrameStreamWriteCallBack keyFrameStreamWriteCB;
    RtAnimKeyFrameStreamGetSizeCallBack keyFrameStreamGetSizeCB;
    RwInt32 customDataSize;
};

struct RtAnimAnimation
{
    RtAnimInterpolatorInfo *interpInfo;
    RwInt32 numFrames;
    RwInt32 flags;
    RwReal duration;
    void *pFrames;
    void *customData;
};

typedef struct RtAnimKeyFrameHeader RtAnimKeyFrameHeader;

struct RtAnimKeyFrameHeader
{
    void *prevFrame;
    RwReal time;
    // only in the 64-bit build: the arm64 DWARF has padding on line 288, after time (285), which armv7's lacks; which
    // macro the original tested is unconfirmed
#if defined(__aarch64__) || defined(__x86_64__)
    RwUInt32 padding;
#endif
};

typedef struct RtAnimInterpFrameHeader RtAnimInterpFrameHeader;

struct RtAnimInterpFrameHeader
{
    RtAnimKeyFrameHeader *keyFrame1;
    RtAnimKeyFrameHeader *keyFrame2;
};

typedef struct RtAnimInterpolator RtAnimInterpolator;

typedef RtAnimInterpolator *(*RtAnimCallBack)(RtAnimInterpolator *, void *);

struct RtAnimInterpolator
{
    RtAnimAnimation *pCurrentAnim;
    RwReal currentTime;
    void *pNextFrame;
    RtAnimCallBack pAnimCallBack;
    void *pAnimCallBackData;
    RwReal animCallBackTime;
    RtAnimCallBack pAnimLoopCallBack;
    void *pAnimLoopCallBackData;
    RwInt32 maxInterpKeyFrameSize;
    RwInt32 currentInterpKeyFrameSize;
    RwInt32 currentAnimKeyFrameSize;
    RwInt32 numNodes;
    RwBool isSubInterpolator;
    RwInt32 offsetInParent;
    RtAnimInterpolator *parentAnimation;
    RtAnimKeyFrameApplyCallBack keyFrameApplyCB;
    RtAnimKeyFrameBlendCallBack keyFrameBlendCB;
    RtAnimKeyFrameInterpolateCallBack keyFrameInterpolateCB;
    RtAnimKeyFrameAddCallBack keyFrameAddCB;
};

// functions (defined in rtanim.cpp)
extern "C" bool RunUVAnim;

void Set360UVAnimHack(bool val);

extern "C" RwFreeList *RtAnimAnimationFreeList;

extern "C" RwFreeList RtAnimAnimationFreeListSpace;

extern "C" RwInt32 RtAnimInterpolatorInfoBlockNumEntries;

extern "C" RtAnimInterpolatorInfo RtAnimInterpolatorInfoBlock[16];

// static RwInt32 _rtAnimAnimationFreeListBlockSize;

// static RwInt32 _rtAnimAnimationFreeListPreallocBlocks;

void RtAnimAnimationFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);

static void *AnimOpen(void *instance, RwInt32 offset, RwInt32 size);

static void *AnimClose(void *instance, RwInt32 offset, RwInt32 size);

RwBool RtAnimInitialize();

RwBool RtAnimRegisterInterpolationScheme(RtAnimInterpolatorInfo *interpInfo);

RtAnimInterpolatorInfo *RtAnimGetInterpolatorInfo(RwInt32 typeID);

RtAnimAnimation *RtAnimAnimationCreate(RwInt32 typeID, RwInt32 numFrames, RwInt32 flags, RwReal duration);

RwBool RtAnimAnimationDestroy(RtAnimAnimation *animation);

RtAnimAnimation *RtAnimAnimationRead(const RwChar *filename);

RwBool RtAnimAnimationWrite(const RtAnimAnimation *animation, const RwChar *filename);

RtAnimAnimation *RtAnimAnimationStreamRead(RwStream *stream);

RwBool RtAnimAnimationStreamWrite(const RtAnimAnimation *animation, RwStream *stream);

RwInt32 RtAnimAnimationStreamGetSize(const RtAnimAnimation *animation);

RwUInt32 RtAnimAnimationGetNumNodes(const RtAnimAnimation *animation);

RtAnimInterpolator *RtAnimInterpolatorCreate(RwInt32 numNodes, RwInt32 maxInterpKeyFrameSize);

void RtAnimInterpolatorDestroy(RtAnimInterpolator *anim);

RwBool RtAnimInterpolatorSetCurrentAnim(RtAnimInterpolator *animI, RtAnimAnimation *anim);

RwBool RtAnimInterpolatorSetKeyFrameCallBacks(RtAnimInterpolator *anim, RwInt32 keyFrameTypeID);

void RtAnimInterpolatorSetAnimLoopCallBack(RtAnimInterpolator *anim, RtAnimCallBack callBack, void *data);

void RtAnimInterpolatorSetAnimCallBack(RtAnimInterpolator *anim, RtAnimCallBack callBack, RwReal time, void *data);

RwBool RtAnimInterpolatorCopy(RtAnimInterpolator *outAnim, RtAnimInterpolator *inAnim);

RwBool RtAnimInterpolatorSubAnimTime(RtAnimInterpolator *interp, RwReal time);

RwBool RtAnimInterpolatorAddAnimTime(RtAnimInterpolator *interp, RwReal time);

RwBool RtAnimInterpolatorSetCurrentTime(RtAnimInterpolator *anim, RwReal time);

RwBool RtAnimAnimationMakeDelta(RtAnimAnimation *animation, RwInt32 numNodes, RwReal time);

RwBool RtAnimInterpolatorBlend(RtAnimInterpolator *outAnim, RtAnimInterpolator *inAnim1, RtAnimInterpolator *inAnim2,
                               RwReal alpha);

RwBool RtAnimInterpolatorAddTogether(RtAnimInterpolator *outAnim, RtAnimInterpolator *inAnim1,
                                     RtAnimInterpolator *inAnim2);

RtAnimInterpolator *RtAnimInterpolatorCreateSubInterpolator(RtAnimInterpolator *parentAnim, RwInt32 startNode,
                                                            RwInt32 numNodes, RwInt32 maxInterpKeyFrameSize);

RwBool RtAnimInterpolatorBlendSubInterpolator(RtAnimInterpolator *outAnim, RtAnimInterpolator *inAnim1,
                                              RtAnimInterpolator *inAnim2, RwReal alpha);

RwBool RtAnimInterpolatorAddSubInterpolator(RtAnimInterpolator *outAnim, RtAnimInterpolator *mainAnim,
                                            RtAnimInterpolator *subAnim);

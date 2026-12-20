// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../../os/mbr/ostypes.h"
#include "../../src/plcore/bamatrix.h"
#include "../../tool/anim/rtanim.h"
#include "../../src/plcore/balibtyp.h"

// RenderWare's (not in the DWARF): a material's animation slots, and the UV channels (matrices) they animate
#define RP_UVANIM_MAXSLOTS 8
#define RP_UVANIM_APPLIEDCHANNELS 2

// names ours, not the original's (unconfirmed): an animation's name size (as streamed), and the interpolation
// schemes' type ids
#define rpUVANIMNAMELENGTH 32
#define rpUVANIMLINEARKEYFRAMETYPEID 0x1c0
#define rpUVANIMPARAMKEYFRAMETYPEID 0x1c1

typedef struct RpUVAnimMaterialGlobalVars RpUVAnimMaterialGlobalVars;

struct RpUVAnimMaterialGlobalVars
{
    RwInt32 engineOffset;
};

typedef struct _rpUVAnimCustomData _rpUVAnimCustomData;

struct _rpUVAnimCustomData
{
    RwChar name[rpUVANIMNAMELENGTH];
    RwUInt32 nodeToUVChannelMap[8];
    RwUInt32 refCount;
};

typedef RtAnimAnimation RpUVAnim;

typedef RtAnimInterpolator RpUVAnimInterpolator;

enum RpUVAnimKeyFrameType
{
    rpUVANIMLINEARKEYFRAMES,
    rpUVANIMPARAMKEYFRAMES,
    rpUVANIMFORCEENUMSIZEINT = 2147483647,
};

typedef RpUVAnimKeyFrameType RpUVAnimKeyFrameType;

typedef struct RpUVAnimLinearKeyFrameData RpUVAnimLinearKeyFrameData;

struct RpUVAnimLinearKeyFrameData
{
    RwReal uv[6];
};

typedef struct RpUVAnimParamKeyFrameData RpUVAnimParamKeyFrameData;

struct RpUVAnimParamKeyFrameData
{
    RwReal theta;
    RwReal s0;
    RwReal s1;
    RwReal skew;
    RwReal x;
    RwReal y;
};

typedef union RpUVAnimKeyFrameData RpUVAnimKeyFrameData;

union RpUVAnimKeyFrameData
{
    RpUVAnimLinearKeyFrameData linear;
    RpUVAnimParamKeyFrameData param;
};

typedef struct RpUVAnimKeyFrame RpUVAnimKeyFrame;

struct RpUVAnimKeyFrame
{
    RpUVAnimKeyFrame *prevFrame;
    RwReal time;
    RpUVAnimKeyFrameData data;
};

typedef struct RpUVAnimInterpFrame RpUVAnimInterpFrame;

struct RpUVAnimInterpFrame
{
    RpUVAnimKeyFrame *keyFrame1;
    RpUVAnimKeyFrame *keyFrame2;
    RpUVAnimKeyFrameData data;
};

typedef struct RpUVAnimMaterialExtension RpUVAnimMaterialExtension;

struct RpUVAnimMaterialExtension
{
    RwMatrix *uv[RP_UVANIM_APPLIEDCHANNELS];
    RtAnimInterpolator *interp[RP_UVANIM_MAXSLOTS];
};

// defined in linear.cpp and param.cpp
RpUVAnimLinearKeyFrameData *RpUVAnimLinearKeyFrameDataInitFromMatrix(RpUVAnimLinearKeyFrameData *data,
                                                                     const RwMatrix *matrix);
RpUVAnimParamKeyFrameData *RpUVAnimParamKeyFrameDataInitFromMatrix(RpUVAnimParamKeyFrameData *data,
                                                                   const RwMatrix *matrix);

// defined in rpuvanim.cpp
extern RtAnimInterpolatorInfo _rpUVAnimLinearInterpolatorInfo;
extern RtAnimInterpolatorInfo _rpUVAnimParamInterpolatorInfo;
_rpUVAnimCustomData *_rpUVAnimCustomDataStreamRead(RwStream *stream);
const _rpUVAnimCustomData *_rpUVAnimCustomDataStreamWrite(const _rpUVAnimCustomData *customData, RwStream *stream);
RwUInt32 _rpUVAnimCustomDataStreamGetSize(const _rpUVAnimCustomData *customData);
extern RwModuleInfo rpUVAnimModule;
extern RpUVAnimMaterialGlobalVars RpUVAnimMaterialGlobals;
extern const RwV3d rpUVAnimPivot;
extern const RwV3d rpUVAnimInvPivot;

RwBool RpUVAnimPluginAttach();
void RpUVAnimSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
RpUVAnim *RpUVAnimCreate(const RwChar *name, RwUInt32 numNodes, RwUInt32 numFrames, RwReal duration,
                         RwUInt32 *nodeIndexToUVChannelMap, RpUVAnimKeyFrameType keyframeType);
RwBool RpUVAnimDestroy(RpUVAnim *anim);
RpUVAnim *RpUVAnimAddRef(RpUVAnim *anim);
const RwChar *RpUVAnimGetName(const RpUVAnim *anim);
RpUVAnimKeyFrame *RpUVAnimKeyFrameInit(const RtAnimAnimation *animation, RpUVAnimKeyFrame *keyFrame,
                                       RpUVAnimKeyFrame *prevFrame, RwReal time, const RwMatrix *matrix);
RtAnimAnimation *RpUVAnimKeyFrameStreamRead(RwStream *stream, RtAnimAnimation *pAnimation);
RwBool RpUVAnimKeyFrameStreamWrite(const RtAnimAnimation *pAnimation, RwStream *stream);
RwInt32 RpUVAnimKeyFrameStreamGetSize(const RtAnimAnimation *animation);
void RpUVAnimLinearKeyFrameApply(void *pMatrix, void *pVoidIFrame);
void RpUVAnimLinearKeyFrameInterpolate(void *pVoidOut, void *pVoidIn1, void *pVoidIn2, RwReal time, void *customData);
void RpUVAnimLinearKeyFrameBlend(void *pVoidOut, void *pVoidIn1, void *pVoidIn2, RwReal fAlpha);
void RpUVAnimLinearKeyFrameMulRecip(void *pVoidFrame, void *pVoidStart);
void RpUVAnimLinearKeyFrameAdd(void *pVoidOut, void *pVoidIn1, void *pVoidIn2);
void RpUVAnimParamKeyFrameApply(void *pMatrix, void *pVoidIFrame);
void RpUVAnimParamKeyFrameInterpolate(void *pVoidOut, void *pVoidIn1, void *pVoidIn2, RwReal time, void *customData);
void RpUVAnimParamKeyFrameBlend(void *pVoidOut, void *pVoidIn1, void *pVoidIn2, RwReal fAlpha);
void RpUVAnimParamKeyFrameMulRecip(void *pVoidFrame, void *pVoidStart);
void RpUVAnimParamKeyFrameAdd(void *pVoidOut, void *pVoidIn1, void *pVoidIn2);

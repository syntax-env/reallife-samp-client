#include "RpAnimBlend.h"
#include "AnimBlendClumpData.h"
#include "../../RWMBR/SDK/tool/anim/rtanim.h"

// defined in RwStuff/NodeNamePlugin.cpp (its header isn't in the DWARF)
void SetFrameNodeName(RwFrame *pFrame, const char *pName);
const char *GetFrameNodeName(RwFrame *pFrame);
// defined in Effects (fxManager.h)
void TestMatrix(RwMatrix *pTempMatrix);
// defined in RWMBR/SDK/plugin/hanim/stdkey_hanim.cpp
void RpHAnimKeyFrameBlend(void *pVoidOut, void *pVoidIn1, void *pVoidIn2, RwReal fAlpha);
RtAnimAnimation *RpHAnimKeyFrameStreamRead(RwStream *stream, RtAnimAnimation *pAnimation);
RwBool RpHAnimKeyFrameStreamWrite(const RtAnimAnimation *pAnimation, RwStream *stream);
RwInt32 RpHAnimKeyFrameStreamGetSize(const RtAnimAnimation *animation);
void RpHAnimKeyFrameMulRecip(void *pVoidFrame, void *pVoidStart);
void RpHAnimKeyFrameAdd(void *pVoidOut, void *pVoidIn1, void *pVoidIn2);

#define rwID_ANIMBLENDPLUGIN 0x253f2fb

RwInt32 ClumpOffset;

const char *RpAnimBlendFrameGetName(RwFrame *pFrame)
{
    return GetFrameNodeName(pFrame);
}

RwFrame *RpAnimBlendFrameSetName(RwFrame *pFrame, char *pName)
{
    SetFrameNodeName(pFrame, pName);
    return pFrame;
}

static void *AnimBlendClumpDestroy(void *object, RwInt32 offset, RwInt32 size)
{
    CAnimBlendClumpData *pAnimBlendClump = *RPANIMBLENDCLUMPDATA(object);

    if (pAnimBlendClump)
    {
        RpAnimBlendClumpRemoveAllAssociations((RpClump *)object);
        delete pAnimBlendClump;
        *RPANIMBLENDCLUMPDATA(object) = NULL;
    }

    return object;
}

static void *AnimBlendClumpCreate(void *object, RwInt32 offset, RwInt32 size)
{
    *RWPLUGINOFFSET(CAnimBlendClumpData *, object, offset) = NULL;
    return object;
}

void RpAnimBlendAllocateData(RpClump *pClump)
{
    *RPANIMBLENDCLUMPDATA(pClump) = new CAnimBlendClumpData;
}

static void *AnimBlendClumpCopy(void *dst, const void *src, RwInt32 offset, RwInt32 size)
{
    return NULL;
}

void RtAnimBlendKeyFrameApply(void *result, void *voidIFrame)
{
    RpHAnimBlendInterpFrame *iFrame = (RpHAnimBlendInterpFrame *)voidIFrame;
    RwMatrix *pMatrix = (RwMatrix *)result;

    if (iFrame->q.imag.x < -1.01 || iFrame->q.imag.x > 1.01 || iFrame->q.imag.y < -1.01 || iFrame->q.imag.y > 1.01 ||
        iFrame->q.imag.z < -1.01 || iFrame->q.imag.z > 1.01 || iFrame->q.real < -1.01 || iFrame->q.real > 1.01)
    {
        iFrame->q.imag.x = iFrame->q.imag.y = iFrame->q.imag.z = iFrame->q.real = 0.0f;
    }

    RtQuatUnitConvertToMatrix(&iFrame->q, pMatrix);

    pMatrix->pos.x = iFrame->t.x;
    pMatrix->pos.y = iFrame->t.y;
    pMatrix->pos.z = iFrame->t.z;
    TestMatrix(pMatrix);
}

void RpAnimBlendKeyFrameInterpolate(void *pVoidOut, void *pVoidIn1, void *pVoidIn2, RwReal time, void *customData)
{
    RpHAnimBlendInterpFrame *pOut = (RpHAnimBlendInterpFrame *)pVoidOut;

    pOut->q.imag.x = 0.0f;
    pOut->q.imag.y = 0.0f;
    pOut->q.imag.z = 0.0f;
    pOut->q.real = 1.0f;
    pOut->t.x = 0.0f;
    pOut->t.y = 0.0f;
    pOut->t.z = 0.0f;
}

RwBool RpAnimBlendPluginAttach()
{
    ClumpOffset = RpClumpRegisterPlugin(sizeof(CAnimBlendClumpData *), rwID_ANIMBLENDPLUGIN, AnimBlendClumpCreate,
                                        AnimBlendClumpDestroy, AnimBlendClumpCopy);

    if (ClumpOffset < 0)
        return FALSE;

    RtAnimInterpolatorInfo interpInfo;

    interpInfo.typeID = rwID_ANIMBLENDPLUGIN;
    interpInfo.interpKeyFrameSize = sizeof(RpHAnimBlendInterpFrame);
    interpInfo.animKeyFrameSize = sizeof(RpHAnimKeyFrame);
    interpInfo.keyFrameApplyCB = RtAnimBlendKeyFrameApply;
    interpInfo.keyFrameBlendCB = RpHAnimKeyFrameBlend;
    interpInfo.keyFrameInterpolateCB = RpAnimBlendKeyFrameInterpolate;
    interpInfo.keyFrameAddCB = RpHAnimKeyFrameAdd;
    interpInfo.keyFrameMulRecipCB = RpHAnimKeyFrameMulRecip;
    interpInfo.keyFrameStreamReadCB = RpHAnimKeyFrameStreamRead;
    interpInfo.keyFrameStreamWriteCB = RpHAnimKeyFrameStreamWrite;
    interpInfo.keyFrameStreamGetSizeCB = RpHAnimKeyFrameStreamGetSize;
    interpInfo.customDataSize = 0;

    RtAnimRegisterInterpolationScheme(&interpInfo);

    return TRUE;
}

RpHAnimAnimation *RpAnimBlendCreateAnimationForHierarchy(RpHAnimHierarchy *pHierarchy)
{
    RtAnimAnimation *pAnimation;

    if (pHierarchy == NULL)
        return NULL;

    const int32 numNodes = pHierarchy->numNodes;

    pAnimation = RtAnimAnimationCreate(rwID_ANIMBLENDPLUGIN, 0, 0, 0.0f);

    if (pAnimation == NULL)
        return NULL;

    pAnimation->numFrames = numNodes * 2;

    return pAnimation;
}

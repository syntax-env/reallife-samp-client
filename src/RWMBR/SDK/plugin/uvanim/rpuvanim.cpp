#include <string.h>
#include "../../os/mbr/ostypes.h"
#include "rpuvanim.h"
#include "../../src/plcore/babinary.h"
#include "../../src/plcore/badevice.h"
#include "../../src/plcore/balibtyp.h"
#include "../../src/plcore/bamemory.h"
#include "../../src/plcore/bastream.h"
#include "../../src/plcore/batype.h"
#include "../../src/plcore/batypes.h"
#include "../../tool/anim/rtanim.h"
#include "../../tool/dict/rtdict.h"
#include "../../world/bamateri.h"
#include "../matfx/rpmatfx.h"

// RenderWare's (not in the DWARF)
#define rwID_UVANIMPLUGIN MAKECHUNKID(rwVENDORID_CRITERIONTK, 0x35)
#define rtANIMGETINTERPFRAME(anim, nodeIndex) \
    ((void *)(((RwUInt8 *)&(anim[1])) + ((nodeIndex) * (anim)->currentInterpKeyFrameSize)))
#define MATERIALUVANIMEXTFROMMATERIAL(material) \
    ((RpUVAnimMaterialExtension *)(((RwUInt8 *)(material)) + RpUVAnimMaterialGlobals.engineOffset))
#define MATERIALUVANIMEXTFROMCONSTMATERIAL(material) \
    ((const RpUVAnimMaterialExtension *)(((const RwUInt8 *)(material)) + RpUVAnimMaterialGlobals.engineOffset))

enum MaterialExtStreamFlags
{
    MaterialExtHasChannel0Anim = 1,
    MaterialExtHasChannel1Anim,
    MaterialExtHasChannel2Anim = 4,
    MaterialExtHasChannel3Anim = 8,
    MaterialExtHasChannel4Anim = 16,
    MaterialExtHasChannel5Anim = 32,
    MaterialExtHasChannel6Anim = 64,
    MaterialExtHasChannel7Anim = 128,
    MaterialExtStreamFlagsSizeInt = 2147483647,
};
typedef MaterialExtStreamFlags MaterialExtStreamFlags;

RwModuleInfo rpUVAnimModule;
RpUVAnimMaterialGlobalVars RpUVAnimMaterialGlobals;

static RwInt32 _rpUVAnimCustomDataFreeListBlockSize = 128;
static RwInt32 _rpUVAnimCustomDataFreeListPreallocBlocks = 1;
static RwFreeList *_rpUVAnimCustomDataFreeList;

const RwV3d rpUVAnimPivot = {-0.5f, -0.5f, 0.0f};
const RwV3d rpUVAnimInvPivot = {0.5f, 0.5f, 0.0f};

RtDictSchema _rpUVAnimDictSchema = {
    "UVAnim",
    rwID_UVANIMDICT,
    rwID_ANIMANIMATION,
    0x36000,  // compatibilityVersion: older streams need the compatibility reader (none here)
    NULL,
    NULL,
    (RtDictEntryAddRefCallBack *)RpUVAnimAddRef,
    (RtDictEntryDestroyCallBack *)RpUVAnimDestroy,
    (RtDictEntryGetNameCallBack *)RpUVAnimGetName,
    (RtDictEntryStreamGetSizeCallBack *)RtAnimAnimationStreamGetSize,
    (RtDictEntryStreamReadCallBack *)RtAnimAnimationStreamRead,
    NULL,
    (RtDictEntryStreamWriteCallBack *)RtAnimAnimationStreamWrite,
};

RtAnimInterpolatorInfo _rpUVAnimLinearInterpolatorInfo = {
    rpUVANIMLINEARKEYFRAMETYPEID, sizeof(RpUVAnimInterpFrame),    sizeof(RpUVAnimKeyFrame),
    RpUVAnimLinearKeyFrameApply,  RpUVAnimLinearKeyFrameBlend,    RpUVAnimLinearKeyFrameInterpolate,
    RpUVAnimLinearKeyFrameAdd,    RpUVAnimLinearKeyFrameMulRecip, RpUVAnimKeyFrameStreamRead,
    RpUVAnimKeyFrameStreamWrite,  RpUVAnimKeyFrameStreamGetSize,  sizeof(_rpUVAnimCustomData),
};

RtAnimInterpolatorInfo _rpUVAnimParamInterpolatorInfo = {
    rpUVANIMPARAMKEYFRAMETYPEID, sizeof(RpUVAnimInterpFrame),   sizeof(RpUVAnimKeyFrame),
    RpUVAnimParamKeyFrameApply,  RpUVAnimParamKeyFrameBlend,    RpUVAnimParamKeyFrameInterpolate,
    RpUVAnimParamKeyFrameAdd,    RpUVAnimParamKeyFrameMulRecip, RpUVAnimKeyFrameStreamRead,
    RpUVAnimKeyFrameStreamWrite, RpUVAnimKeyFrameStreamGetSize, sizeof(_rpUVAnimCustomData),
};

RwBool RpMaterialUVAnimExists(const RpMaterial *material);

static void *UVAnimOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    _rpUVAnimCustomDataFreeList = RwFreeListCreateAndPreallocateSpace(
        sizeof(_rpUVAnimCustomData), _rpUVAnimCustomDataFreeListBlockSize, sizeof(RwUInt32),
        _rpUVAnimCustomDataFreeListPreallocBlocks, _rpUVAnimCustomDataFreeList);
    if (!_rpUVAnimCustomDataFreeList)
        instance = NULL;

    RtDictSchemaInit(&_rpUVAnimDictSchema);

    RtAnimRegisterInterpolationScheme(&_rpUVAnimLinearInterpolatorInfo);
    RtAnimRegisterInterpolationScheme(&_rpUVAnimParamInterpolatorInfo);

    rpUVAnimModule.numInstances++;

    return instance;
}

static void *UVAnimClose(void *instance, RwInt32 offset, RwInt32 size)
{
    rpUVAnimModule.numInstances--;

    RtDictSchemaDestruct(&_rpUVAnimDictSchema);

    if (_rpUVAnimCustomDataFreeList)
    {
        RwFreeListDestroy(_rpUVAnimCustomDataFreeList);
        _rpUVAnimCustomDataFreeList = NULL;
    }

    return instance;
}

static void *UVAnimConstructor(void *object, RwInt32 offset, RwInt32 size);
static void *UVAnimDestructor(void *object, RwInt32 offset, RwInt32 size);
static void *UVAnimCopy(void *dstObject, const void *srcObject, RwInt32 offset, RwInt32 size);
static RwStream *UVAnimRead(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offsetInObject,
                            RwInt32 sizeInObject);
static RwStream *UVAnimWrite(RwStream *stream, RwInt32 binaryLength, const void *object, RwInt32 offsetInObject,
                             RwInt32 sizeInObject);
static RwInt32 UVAnimSize(const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject);

RwBool RpUVAnimPluginAttach()
{
    RwInt32 success = 0;

    success = RwEngineRegisterPlugin(0, rwID_UVANIMPLUGIN, UVAnimOpen, UVAnimClose);
    if (success < 0)
        return FALSE;

    RpUVAnimMaterialGlobals.engineOffset = RpMaterialRegisterPlugin(
        sizeof(RpUVAnimMaterialExtension), rwID_UVANIMPLUGIN, UVAnimConstructor, UVAnimDestructor, UVAnimCopy);

    success = RpMaterialRegisterPluginStream(rwID_UVANIMPLUGIN, UVAnimRead, UVAnimWrite, UVAnimSize);

    if (RpUVAnimMaterialGlobals.engineOffset < 0 || success < 0)
        return FALSE;

    return TRUE;
}

void RpUVAnimSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rpUVAnimCustomDataFreeListBlockSize = blockSize;
    _rpUVAnimCustomDataFreeListPreallocBlocks = numBlocksToPrealloc;
}

static void *UVAnimConstructor(void *object, RwInt32 offset, RwInt32 size)
{
    RpUVAnimMaterialExtension *materialExt = MATERIALUVANIMEXTFROMMATERIAL(object);

    memset(materialExt, 0, sizeof(RpUVAnimMaterialExtension));

    return object;
}

static void *UVAnimDestructor(void *object, RwInt32 offset, RwInt32 size)
{
    RpUVAnimMaterialExtension *materialExt = MATERIALUVANIMEXTFROMMATERIAL(object);
    size_t i;

    for (i = 0; i < RP_UVANIM_APPLIEDCHANNELS; i++)
    {
        RwMatrix **matrix = &materialExt->uv[i];
        if (*matrix)
            RwMatrixDestroy(*matrix);
        *matrix = NULL;
    }

    for (i = 0; i < RP_UVANIM_MAXSLOTS; i++)
    {
        RtAnimInterpolator *interp = materialExt->interp[i];
        if (interp)
        {
            RtAnimAnimation *anim = interp->pCurrentAnim;
            RpUVAnimDestroy(anim);
            RtAnimInterpolatorDestroy(interp);
        }
    }

    return object;
}

static void *UVAnimCopy(void *dstObject, const void *srcObject, RwInt32 offset, RwInt32 size)
{
    const RpUVAnimMaterialExtension *srcMaterialExt = MATERIALUVANIMEXTFROMCONSTMATERIAL(srcObject);
    RpUVAnimMaterialExtension *dstMaterialExt = MATERIALUVANIMEXTFROMMATERIAL(dstObject);

    *dstMaterialExt = *srcMaterialExt;

    for (size_t i = 0; i < RP_UVANIM_MAXSLOTS; i++)
    {
        RtAnimInterpolator *interp = dstMaterialExt->interp[i];
        if (interp)
        {
            RtAnimAnimation *anim = interp->pCurrentAnim;
            RpUVAnimAddRef(anim);
        }
    }

    return dstObject;
}

static RpUVAnimMaterialExtension *_rpUVAnimCreateConsistantMatrices(RpUVAnimMaterialExtension *matExt)
{
    RwUInt32 channel;

    for (channel = 0; channel < RP_UVANIM_APPLIEDCHANNELS; channel++)
    {
        RwUInt32 slot = 0;
        RwUInt32 node = 0;
        RwMatrix **matrix = &matExt->uv[channel];
        RwBool needAMatrix = FALSE;

        while (slot < RP_UVANIM_MAXSLOTS)
        {
            RpUVAnimInterpolator *interp = matExt->interp[slot];
            if (interp)
            {
                RpUVAnim *anim = interp->pCurrentAnim;
                if (((_rpUVAnimCustomData *)anim->customData)->nodeToUVChannelMap[node] == channel)
                {
                    needAMatrix = TRUE;
                    break;
                }
                node++;
                if (node >= (RwUInt32)interp->numNodes)
                {
                    node = 0;
                    slot++;
                }
            }
            else
                slot++;
        }

        if (needAMatrix)
        {
            if (!*matrix)
            {
                *matrix = RwMatrixCreate();
                if (!*matrix)
                    return NULL;
            }
        }
        else if (*matrix)
        {
            RwMatrixDestroy(*matrix);
            *matrix = NULL;
        }
    }

    return matExt;
}

static RwStream *UVAnimWrite(RwStream *stream, RwInt32 binaryLength, const void *object, RwInt32 offsetInObject,
                             RwInt32 sizeInObject)
{
    const RpUVAnimMaterialExtension *materialExt = MATERIALUVANIMEXTFROMCONSTMATERIAL(object);
    RwUInt32 size;
    int flags;

    size = sizeof(RwUInt32);
    flags = 0;
    for (size_t i = 0; i < RP_UVANIM_MAXSLOTS; i++)
    {
        RtAnimInterpolator *interp = materialExt->interp[i];
        if (interp)
        {
            flags |= 1 << i;
            size += rpUVANIMNAMELENGTH;
        }
    }

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, size))
        return NULL;

    if (!RwStreamWriteInt32(stream, &flags, sizeof(flags)))
        return NULL;

    for (size_t i = 0; i < RP_UVANIM_MAXSLOTS; i++)
    {
        RtAnimInterpolator *interp = materialExt->interp[i];
        if (interp)
        {
            RtAnimAnimation *anim = interp->pCurrentAnim;
            const RwChar *name = RpUVAnimGetName(anim);
            RwStreamWrite(stream, name, rpUVANIMNAMELENGTH);
        }
    }

    return stream;
}

static RpUVAnim *CreateDummyAnim(const RwChar *name)
{
    RpUVAnim *anim;
    RwUInt32 dummyChannelMap[1] = {0};
    RpUVAnimKeyFrame *first, *last;
    RwMatrix identity;

    anim = RpUVAnimCreate(name, 1, 2, 1.0f, dummyChannelMap, rpUVANIMLINEARKEYFRAMES);
    if (!anim)
        return NULL;

    first = (RpUVAnimKeyFrame *)anim->pFrames;
    last = (RpUVAnimKeyFrame *)((RwUInt8 *)first + anim->interpInfo->animKeyFrameSize);

    RwMatrixSetIdentityMacro(&identity);

    RpUVAnimKeyFrameInit(anim, first, NULL, 0.0f, &identity);
    RpUVAnimKeyFrameInit(anim, last, first, 1.0f, &identity);

    return anim;
}

static RwStream *_rwStreamReadSingleUVAnim(RwStream *stream, RpUVAnim **anim)
{
    RwChar name[rpUVANIMNAMELENGTH];

    if (!RwStreamRead(stream, name, sizeof(name)))
        return NULL;

    {
        RtDictSchema *schema = &_rpUVAnimDictSchema;
        RtDict *dict = RtDictSchemaGetCurrentDict(schema);

        if (dict)
        {
            *anim = (RpUVAnim *)RtDictFindNamedEntry(dict, name);
            if (!*anim)
                *anim = CreateDummyAnim(name);
            else
                RpUVAnimAddRef(*anim);
        }
        else
            *anim = CreateDummyAnim(name);

        if (!*anim)
            return NULL;
    }

    return stream;
}

static RwStream *UVAnimRead(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offsetInObject,
                            RwInt32 sizeInObject)
{
    MaterialExtStreamFlags flags;
    RpUVAnimMaterialExtension *matExt = MATERIALUVANIMEXTFROMMATERIAL(object);

    if (!RwStreamFindChunk(stream, rwID_STRUCT, NULL, NULL))
        return NULL;

    if (!RwStreamReadInt32(stream, (RwInt32 *)&flags, sizeof(RwInt32)))
        return NULL;

    for (size_t i = 0; i < RP_UVANIM_MAXSLOTS; i++)
    {
        if (flags & (1 << i))
        {
            RpUVAnim *anim;

            if (!_rwStreamReadSingleUVAnim(stream, &anim))
                return NULL;

            if (anim)
            {
                RtAnimInterpolator **interp = &matExt->interp[i];

                // arm64 only (lines 742, 750 and 756, which armv7's line table lacks), as in RpMaterialSetUVAnim
#if defined(__aarch64__) || defined(__x86_64__)
                Set360UVAnimHack(true);
#endif
                *interp =
                    RtAnimInterpolatorCreate(RtAnimAnimationGetNumNodes(anim), anim->interpInfo->interpKeyFrameSize);
                if (!*interp || !RtAnimInterpolatorSetCurrentAnim(*interp, anim))
                {
#if defined(__aarch64__) || defined(__x86_64__)
                    Set360UVAnimHack(false);
#endif
                    RpUVAnimDestroy(anim);
                    return NULL;
                }
#if defined(__aarch64__) || defined(__x86_64__)
                Set360UVAnimHack(false);
#endif
            }
        }
    }

    // The original assigns the result (line 763's call at column 14) and returns through a test of it (line 765:
    // arm64's `csel x19, xzr, ne`)
    matExt = _rpUVAnimCreateConsistantMatrices(matExt);

    return matExt ? stream : NULL;
}

static RwInt32 UVAnimSize(const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    if (RpMaterialUVAnimExists((const RpMaterial *)object))
    {
        const RpUVAnimMaterialExtension *matExt = MATERIALUVANIMEXTFROMCONSTMATERIAL(object);
        RwInt32 size;

        size = rwCHUNKHEADERSIZE + sizeof(RwUInt32);
        for (size_t i = 0; i < RP_UVANIM_MAXSLOTS; i++)
        {
            RtAnimInterpolator *interp = matExt->interp[i];
            if (interp)
                size += rpUVANIMNAMELENGTH;
        }

        return size;
    }

    return 0;
}

_rpUVAnimCustomData *_rpUVAnimCustomDataStreamRead(RwStream *stream)
{
    _rpUVAnimCustomData *customData = (_rpUVAnimCustomData *)RwFreeListAlloc(_rpUVAnimCustomDataFreeList, 0);
    if (!customData)
        return NULL;

    if (!RwStreamRead(stream, customData->name, sizeof(customData->name)))
        return NULL;

    if (!RwStreamReadInt32(stream, (RwInt32 *)customData->nodeToUVChannelMap, sizeof(customData->nodeToUVChannelMap)))
        return NULL;

    customData->refCount = 1;

    return customData;
}

const _rpUVAnimCustomData *_rpUVAnimCustomDataStreamWrite(const _rpUVAnimCustomData *customData, RwStream *stream)
{
    if (!RwStreamWrite(stream, customData->name, sizeof(customData->name)))
        return NULL;

    if (!RwStreamWriteInt32(stream, (const RwInt32 *)customData->nodeToUVChannelMap,
                            sizeof(customData->nodeToUVChannelMap)))
        return NULL;

    return customData;
}

RwUInt32 _rpUVAnimCustomDataStreamGetSize(const _rpUVAnimCustomData *customData)
{
    RwUInt32 size = sizeof(customData->name) + sizeof(customData->nodeToUVChannelMap);
    return size;
}

static RpUVAnim *_rpUVAnimInit(RpUVAnim *anim, const RwChar *name, RwUInt32 numNodes, RwUInt32 *nodeToUVChannelMap)
{
    _rpUVAnimCustomData *customData = (_rpUVAnimCustomData *)RwFreeListAlloc(_rpUVAnimCustomDataFreeList, 0);
    if (!customData)
        return NULL;

    strncpy(customData->name, name, sizeof(customData->name));
    customData->name[sizeof(customData->name) - 1] = '\0';
    memcpy(customData->nodeToUVChannelMap, nodeToUVChannelMap, numNodes * sizeof(RwUInt32));
    customData->refCount = 1;

    anim->customData = customData;

    return anim;
}

// Drops a reference and frees the custom data with the last one (the DWARF's `data` is in a block; the free re-reads
// anim->customData, after the free list: arm64's load order). RpUVAnimDestroy destroys the animation when it returns
// TRUE (line 1055, outside this function's lines 936-955).
static RwBool _rpUVAnimDestruct(RpUVAnim *anim)
{
    {
        _rpUVAnimCustomData *data = (_rpUVAnimCustomData *)anim->customData;

        data->refCount--;

        if (data->refCount == 0)
        {
            RwFreeListFree(_rpUVAnimCustomDataFreeList, anim->customData);

            return TRUE;
        }
    }

    return FALSE;
}

RpUVAnim *RpUVAnimCreate(const RwChar *name, RwUInt32 numNodes, RwUInt32 numFrames, RwReal duration,
                         RwUInt32 *nodeIndexToUVChannelMap, RpUVAnimKeyFrameType keyframeType)
{
    RpUVAnim *anim;

    switch (keyframeType)
    {
    case rpUVANIMLINEARKEYFRAMES:
        anim = RtAnimAnimationCreate(_rpUVAnimLinearInterpolatorInfo.typeID, numFrames, 0, duration);
        break;
    case rpUVANIMPARAMKEYFRAMES:
        anim = RtAnimAnimationCreate(_rpUVAnimParamInterpolatorInfo.typeID, numFrames, 0, duration);
        break;
    default:
        return NULL;
    }

    if (!anim)
        return NULL;

    if (!_rpUVAnimInit(anim, name, numNodes, nodeIndexToUVChannelMap))
        return NULL;

    return anim;
}

RwBool RpUVAnimDestroy(RpUVAnim *anim)
{
    if (_rpUVAnimDestruct(anim))
    {
        RtAnimAnimationDestroy(anim);
    }

    return TRUE;
}

RpUVAnim *RpUVAnimAddRef(RpUVAnim *anim)
{
    {
        _rpUVAnimCustomData *data = (_rpUVAnimCustomData *)anim->customData;

        data->refCount++;
    }

    return anim;
}

RpMaterial *RpMaterialUVAnimApplyUpdate(RpMaterial *material)
{
    RpUVAnimMaterialExtension *matExt = MATERIALUVANIMEXTFROMMATERIAL(material);
    RwUInt32 channel;

    for (channel = 0; channel < RP_UVANIM_APPLIEDCHANNELS; channel++)
    {
        RwMatrix *matrix = matExt->uv[channel];
        if (matrix)
            RwMatrixSetIdentityMacro(matrix);
    }

    {
        RwInt32 iSlot;

        for (iSlot = 0; iSlot < RP_UVANIM_MAXSLOTS; iSlot++)
        {
            RtAnimInterpolator *interp = matExt->interp[iSlot];
            if (interp)
            {
                RpUVAnim *anim = interp->pCurrentAnim;
                RwInt32 keyFrameSize = interp->currentInterpKeyFrameSize;
                RtAnimKeyFrameApplyCallBack keyFrameApplyCB = interp->keyFrameApplyCB;
                RwUInt32 *nodeToUVChannelMap = ((_rpUVAnimCustomData *)anim->customData)->nodeToUVChannelMap;

                {
                    RwInt32 iNode;
                    void *nodeInterpFrame = rtANIMGETINTERPFRAME(interp, 0);

                    for (iNode = 0; iNode < interp->numNodes; iNode++)
                    {
                        channel = nodeToUVChannelMap[iNode];
                        if (channel < RP_UVANIM_APPLIEDCHANNELS)
                        {
                            RwMatrix *matrix = matExt->uv[channel];
                            RwMatrix interpMatrix;

                            if (matrix)
                            {
                                if (keyFrameApplyCB == RpUVAnimLinearKeyFrameApply)
                                {
                                    RpUVAnimInterpFrame *iFrame = (RpUVAnimInterpFrame *)nodeInterpFrame;
                                    RpUVAnimLinearKeyFrameData *lkf = &iFrame->data.linear;

                                    interpMatrix.right.x = lkf->uv[0];
                                    interpMatrix.right.y = lkf->uv[1];
                                    interpMatrix.right.z = 0.0f;
                                    interpMatrix.up.x = lkf->uv[2];
                                    interpMatrix.up.y = lkf->uv[3];
                                    interpMatrix.up.z = 0.0f;
                                    interpMatrix.at.x = 0.0f;
                                    interpMatrix.at.y = 0.0f;
                                    interpMatrix.at.z = 0.0f;
                                    interpMatrix.pos.x = lkf->uv[4];
                                    interpMatrix.pos.y = lkf->uv[5];
                                    interpMatrix.pos.z = 0.0f;
                                    RwMatrixUpdate(&interpMatrix);
                                }
                                else if (keyFrameApplyCB == RpUVAnimParamKeyFrameApply)
                                {
                                    RwV3d zAxis = {0.0f, 0.0f, 1.0f};
                                    // read through RpUVAnimKeyFrame, as RpUVAnimParamKeyFrameApply does (data at 12 on
                                    // arm64, where the linear branch's RpUVAnimInterpFrame has it at 16)
                                    RpUVAnimParamKeyFrameData *param =
                                        &((RpUVAnimKeyFrame *)nodeInterpFrame)->data.param;

                                    interpMatrix.right.x = param->s0;
                                    interpMatrix.right.y = param->skew;
                                    interpMatrix.right.z = 0.0f;
                                    interpMatrix.up.x = 0.0f;
                                    interpMatrix.up.y = param->s1;
                                    interpMatrix.up.z = 0.0f;
                                    interpMatrix.at.x = 0.0f;
                                    interpMatrix.at.y = 0.0f;
                                    interpMatrix.at.z = 0.0f;
                                    interpMatrix.pos.x = param->x;
                                    interpMatrix.pos.y = param->y;
                                    interpMatrix.pos.z = 0.0f;
                                    RwMatrixUpdate(&interpMatrix);

                                    RwMatrixTranslate(&interpMatrix, &rpUVAnimPivot, rwCOMBINEPOSTCONCAT);
                                    RwMatrixRotate(&interpMatrix, &zAxis, param->theta / rwPI * 180.0f,
                                                   rwCOMBINEPOSTCONCAT);
                                    RwMatrixTranslate(&interpMatrix, &rpUVAnimInvPivot, rwCOMBINEPOSTCONCAT);
                                }
                                else
                                    keyFrameApplyCB(&interpMatrix, nodeInterpFrame);

                                RwMatrixTransform(matrix, &interpMatrix, rwCOMBINEPRECONCAT);

                                nodeInterpFrame = (RwUInt8 *)nodeInterpFrame + keyFrameSize;
                            }
                        }
                    }
                }
            }
        }
    }

    RpMatFXMaterialSetUVTransformMatrices(material, matExt->uv[0], matExt->uv[1]);

    return material;
}

const RwChar *RpUVAnimGetName(const RpUVAnim *anim)
{
    {
        _rpUVAnimCustomData *data = (_rpUVAnimCustomData *)anim->customData;

        return data->name;
    }
}

RpMaterial *RpMaterialSetUVAnim(RpMaterial *material, RpUVAnim *anim, RwUInt32 slot)
{
    RpUVAnimMaterialExtension *materialExt = MATERIALUVANIMEXTFROMMATERIAL(material);

    {
        RtAnimInterpolator **interp = &materialExt->interp[slot];

        *interp = RtAnimInterpolatorCreate(RtAnimAnimationGetNumNodes(anim), anim->interpInfo->interpKeyFrameSize);
        if (!*interp)
            return NULL;

        // arm64 only: the arm64 line table has these two calls' lines (1273 and 1276, at another indentation: column 3)
        // around the call on 1275; armv7's has neither (docs/symptoms/arm64-per-arch-lines-in-the-line-table.md).
        // The macro the original tested is unconfirmed.
#if defined(__aarch64__) || defined(__x86_64__)
        Set360UVAnimHack(true);
#endif
        RtAnimInterpolatorSetCurrentAnim(*interp, anim);
#if defined(__aarch64__) || defined(__x86_64__)
        Set360UVAnimHack(false);
#endif

        if (!_rpUVAnimCreateConsistantMatrices(materialExt))
        {
            RtAnimInterpolatorDestroy(*interp);
            return NULL;
        }
    }

    RpUVAnimAddRef(anim);

    return material;
}

RpUVAnimInterpolator *RpMaterialUVAnimGetInterpolator(RpMaterial *material, RwUInt32 slot)
{
    RpUVAnimMaterialExtension *materialExt = MATERIALUVANIMEXTFROMMATERIAL(material);

    return materialExt->interp[slot];
}

RpMaterial *RpMaterialUVAnimSetInterpolator(RpMaterial *material, RpUVAnimInterpolator *interp, RwUInt32 slot)
{
    RpUVAnimMaterialExtension *materialExt = MATERIALUVANIMEXTFROMMATERIAL(material);

    materialExt->interp[slot] = interp;

    return material;
}

RpMaterial *RpMaterialUVAnimSetCurrentTime(RpMaterial *material, RwReal time)
{
    RpUVAnimMaterialExtension *materialExt = MATERIALUVANIMEXTFROMMATERIAL(material);

    for (RwUInt32 i = 0; i < RP_UVANIM_MAXSLOTS; i++)
    {
        RpUVAnimInterpolator *interp = materialExt->interp[i];
        if (interp)
            RtAnimInterpolatorSetCurrentTime(interp, time);
    }

    return material;
}

RpMaterial *RpMaterialUVAnimAddAnimTime(RpMaterial *material, RwReal deltaTime)
{
    RpUVAnimMaterialExtension *materialExt = MATERIALUVANIMEXTFROMMATERIAL(material);

    for (RwUInt32 i = 0; i < RP_UVANIM_MAXSLOTS; i++)
    {
        RpUVAnimInterpolator *interp = materialExt->interp[i];
        if (interp)
            RtAnimInterpolatorAddAnimTime(interp, deltaTime);
    }

    return material;
}

RpMaterial *RpMaterialUVAnimSubAnimTime(RpMaterial *material, RwReal deltaTime)
{
    RpUVAnimMaterialExtension *materialExt = MATERIALUVANIMEXTFROMMATERIAL(material);

    for (RwUInt32 i = 0; i < RP_UVANIM_MAXSLOTS; i++)
    {
        RpUVAnimInterpolator *interp = materialExt->interp[i];
        if (interp)
            RtAnimInterpolatorSubAnimTime(interp, deltaTime);
    }

    return material;
}

RwBool RpMaterialUVAnimExists(const RpMaterial *material)
{
    const RpUVAnimMaterialExtension *matExt = MATERIALUVANIMEXTFROMCONSTMATERIAL(material);

    for (RwUInt32 i = 0; i < RP_UVANIM_MAXSLOTS; i++)
    {
        if (matExt->interp[i])
            return TRUE;
    }

    return FALSE;
}

#include "../../os/mbr/ostypes.h"
#include "rpuvanim.h"
#include "../../src/plcore/bamatrix.h"

// RenderWare's (a macro: iFrame and lkf share its line in the DWARF, and the matrix is the cast parameter)
#define RpUVAnimLinearKeyFrameApplyMacro(voidMatrix, voidIFrame) \
    { \
        RpUVAnimInterpFrame *iFrame = (RpUVAnimInterpFrame *)(voidIFrame); \
        RpUVAnimLinearKeyFrameData *lkf = &iFrame->data.linear; \
\
        ((RwMatrix *)(voidMatrix))->right.x = lkf->uv[0]; \
        ((RwMatrix *)(voidMatrix))->right.y = lkf->uv[1]; \
        ((RwMatrix *)(voidMatrix))->right.z = 0.0f; \
        ((RwMatrix *)(voidMatrix))->up.x = lkf->uv[2]; \
        ((RwMatrix *)(voidMatrix))->up.y = lkf->uv[3]; \
        ((RwMatrix *)(voidMatrix))->up.z = 0.0f; \
        ((RwMatrix *)(voidMatrix))->at.x = 0.0f; \
        ((RwMatrix *)(voidMatrix))->at.y = 0.0f; \
        ((RwMatrix *)(voidMatrix))->at.z = 0.0f; \
        ((RwMatrix *)(voidMatrix))->pos.x = lkf->uv[4]; \
        ((RwMatrix *)(voidMatrix))->pos.y = lkf->uv[5]; \
        ((RwMatrix *)(voidMatrix))->pos.z = 0.0f; \
        RwMatrixUpdate((RwMatrix *)(voidMatrix)); \
    }

void RpUVAnimLinearKeyFrameApply(void *pMatrix, void *pVoidIFrame)
{
    RpUVAnimLinearKeyFrameApplyMacro(pMatrix, pVoidIFrame);
}

void RpUVAnimLinearKeyFrameInterpolate(void *pVoidOut, void *pVoidIn1, void *pVoidIn2, RwReal time, void *customData)
{
    RpUVAnimInterpFrame *pOut = (RpUVAnimInterpFrame *)pVoidOut;
    RpUVAnimKeyFrame *pIn1 = (RpUVAnimKeyFrame *)pVoidIn1;
    RpUVAnimKeyFrame *pIn2 = (RpUVAnimKeyFrame *)pVoidIn2;

    RpUVAnimLinearKeyFrameData *kOut = &pOut->data.linear;
    RpUVAnimLinearKeyFrameData *kIn1 = &pIn1->data.linear;
    RpUVAnimLinearKeyFrameData *kIn2 = &pIn2->data.linear;

    RwReal fAlpha = (time - pIn1->time) / (pIn2->time - pIn1->time);

    kOut->uv[0] = kIn1->uv[0] + fAlpha * (kIn2->uv[0] - kIn1->uv[0]);
    kOut->uv[1] = kIn1->uv[1] + fAlpha * (kIn2->uv[1] - kIn1->uv[1]);
    kOut->uv[2] = kIn1->uv[2] + fAlpha * (kIn2->uv[2] - kIn1->uv[2]);
    kOut->uv[3] = kIn1->uv[3] + fAlpha * (kIn2->uv[3] - kIn1->uv[3]);
    kOut->uv[4] = kIn1->uv[4] + fAlpha * (kIn2->uv[4] - kIn1->uv[4]);
    kOut->uv[5] = kIn1->uv[5] + fAlpha * (kIn2->uv[5] - kIn1->uv[5]);
}

void RpUVAnimLinearKeyFrameBlend(void *pVoidOut, void *pVoidIn1, void *pVoidIn2, RwReal fAlpha)
{
    RpUVAnimInterpFrame *pOut = (RpUVAnimInterpFrame *)pVoidOut;
    RpUVAnimInterpFrame *pIn1 = (RpUVAnimInterpFrame *)pVoidIn1;
    RpUVAnimInterpFrame *pIn2 = (RpUVAnimInterpFrame *)pVoidIn2;

    RpUVAnimLinearKeyFrameData *kOut = &pOut->data.linear;
    RpUVAnimLinearKeyFrameData *kIn1 = &pIn1->data.linear;
    RpUVAnimLinearKeyFrameData *kIn2 = &pIn2->data.linear;

    kOut->uv[0] = kIn1->uv[0] + (kIn2->uv[0] - kIn1->uv[0]) * fAlpha;
    kOut->uv[1] = kIn1->uv[1] + (kIn2->uv[1] - kIn1->uv[1]) * fAlpha;
    kOut->uv[2] = kIn1->uv[2] + (kIn2->uv[2] - kIn1->uv[2]) * fAlpha;
    kOut->uv[3] = kIn1->uv[3] + (kIn2->uv[3] - kIn1->uv[3]) * fAlpha;
    kOut->uv[4] = kIn1->uv[4] + (kIn2->uv[4] - kIn1->uv[4]) * fAlpha;
    kOut->uv[5] = kIn1->uv[5] + (kIn2->uv[5] - kIn1->uv[5]) * fAlpha;
}

void RpUVAnimLinearKeyFrameMulRecip(void *pVoidFrame, void *pVoidStart)
{
    RpUVAnimKeyFrame *pAnimFrame = (RpUVAnimKeyFrame *)pVoidFrame;
    RpUVAnimKeyFrame *pStartFrame = (RpUVAnimKeyFrame *)pVoidStart;

    RpUVAnimLinearKeyFrameData *kStart = &pStartFrame->data.linear;
    RpUVAnimLinearKeyFrameData *kNew = &pAnimFrame->data.linear;

    RwReal det;
    RwReal *uvStart = kStart->uv;
    RwReal *uvNew = kNew->uv;

    det = uvStart[0] * uvStart[3] - uvStart[1] * uvStart[2];

    if (det != 0.0f)
    {
        RwReal invDet = 1.0f / det;
        RwReal uvInv[4];
        RwReal uvOrig[4];

        uvInv[0] = uvStart[3] * invDet;
        uvInv[1] = -uvStart[1] * invDet;
        uvInv[2] = -uvStart[2] * invDet;
        // the original takes uvStart[2] again here, not uvStart[0]
        uvInv[3] = -uvStart[2] * invDet;

        uvOrig[0] = uvNew[0];
        uvOrig[1] = uvNew[1];
        uvOrig[2] = uvNew[2];
        uvOrig[3] = uvNew[3];

        uvNew[0] = uvInv[0] * uvOrig[0] + uvInv[1] * uvOrig[2];
        uvNew[1] = uvInv[0] * uvOrig[1] + uvInv[1] * uvOrig[3];
        uvNew[2] = uvInv[2] * uvOrig[0] + uvInv[3] * uvOrig[2];
        uvNew[3] = uvInv[2] * uvOrig[1] + uvInv[3] * uvOrig[3];
    }

    uvNew[4] -= uvStart[4];
    uvNew[5] -= uvStart[5];
}

void RpUVAnimLinearKeyFrameAdd(void *pVoidOut, void *pVoidIn1, void *pVoidIn2)
{
    RpUVAnimInterpFrame *pOut = (RpUVAnimInterpFrame *)pVoidOut;
    RpUVAnimInterpFrame *pIn1 = (RpUVAnimInterpFrame *)pVoidIn1;
    RpUVAnimInterpFrame *pIn2 = (RpUVAnimInterpFrame *)pVoidIn2;

    RpUVAnimLinearKeyFrameData *kOut = &pOut->data.linear;
    RpUVAnimLinearKeyFrameData *kIn1 = &pIn1->data.linear;
    RpUVAnimLinearKeyFrameData *kIn2 = &pIn2->data.linear;

    {
        RwReal *uvA = kIn1->uv, *uvB = kIn2->uv;

        kOut->uv[0] = uvA[0] * uvB[0] + uvA[1] * uvB[2];
        kOut->uv[1] = uvA[0] * uvB[1] + uvA[1] * uvB[3];
        kOut->uv[2] = uvA[2] * uvB[0] + uvA[3] * uvB[2];
        kOut->uv[3] = uvA[2] * uvB[1] + uvA[3] * uvB[3];
        kOut->uv[4] = uvA[4] + uvB[4];
        kOut->uv[5] = uvA[5] + uvB[5];
    }
}

RpUVAnimLinearKeyFrameData *RpUVAnimLinearKeyFrameDataInitFromMatrix(RpUVAnimLinearKeyFrameData *data,
                                                                     const RwMatrix *matrix)
{
    data->uv[0] = matrix->right.x;
    data->uv[1] = matrix->right.y;
    data->uv[2] = matrix->up.x;
    data->uv[3] = matrix->up.y;
    data->uv[4] = matrix->pos.x;
    data->uv[5] = matrix->pos.y;

    return data;
}

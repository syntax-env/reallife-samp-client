#include <math.h>

#include "../../os/mbr/ostypes.h"
#include "rpuvanim.h"
#include "../../src/plcore/bamatrix.h"

// RenderWare's (a macro: zAxis and param share its line in the DWARF, and the matrix is the cast parameter)
#define RpUVAnimParamKeyFrameApplyMacro(voidMatrix, voidIFrame) \
    { \
        RwV3d zAxis = {0.0f, 0.0f, 1.0f}; \
        /* read through RpUVAnimKeyFrame (data at 12 on arm64, 16 in the interpolated frame; 8 in both on armv7) */ \
        RpUVAnimParamKeyFrameData *param = &((RpUVAnimKeyFrame *)(voidIFrame))->data.param; \
\
        ((RwMatrix *)(voidMatrix))->right.x = param->s0; \
        ((RwMatrix *)(voidMatrix))->right.y = param->skew; \
        ((RwMatrix *)(voidMatrix))->right.z = 0.0f; \
        ((RwMatrix *)(voidMatrix))->up.x = 0.0f; \
        ((RwMatrix *)(voidMatrix))->up.y = param->s1; \
        ((RwMatrix *)(voidMatrix))->up.z = 0.0f; \
        ((RwMatrix *)(voidMatrix))->at.x = 0.0f; \
        ((RwMatrix *)(voidMatrix))->at.y = 0.0f; \
        ((RwMatrix *)(voidMatrix))->at.z = 0.0f; \
        ((RwMatrix *)(voidMatrix))->pos.x = param->x; \
        ((RwMatrix *)(voidMatrix))->pos.y = param->y; \
        ((RwMatrix *)(voidMatrix))->pos.z = 0.0f; \
        RwMatrixUpdate((RwMatrix *)(voidMatrix)); \
\
        RwMatrixTranslate((RwMatrix *)(voidMatrix), &rpUVAnimPivot, rwCOMBINEPOSTCONCAT); \
        RwMatrixRotate((RwMatrix *)(voidMatrix), &zAxis, param->theta / rwPI * 180.0f, rwCOMBINEPOSTCONCAT); \
        RwMatrixTranslate((RwMatrix *)(voidMatrix), &rpUVAnimInvPivot, rwCOMBINEPOSTCONCAT); \
    }

void RpUVAnimParamKeyFrameApply(void *pMatrix, void *pVoidIFrame)
{
    RpUVAnimParamKeyFrameApplyMacro(pMatrix, pVoidIFrame);
}

void RpUVAnimParamKeyFrameInterpolate(void *pVoidOut, void *pVoidIn1, void *pVoidIn2, RwReal time, void *customData)
{
    RpUVAnimInterpFrame *pOut = (RpUVAnimInterpFrame *)pVoidOut;
    RpUVAnimKeyFrame *pIn1 = (RpUVAnimKeyFrame *)pVoidIn1;
    RpUVAnimKeyFrame *pIn2 = (RpUVAnimKeyFrame *)pVoidIn2;

    RpUVAnimParamKeyFrameData *kOut = &pOut->data.param;
    RpUVAnimParamKeyFrameData *kIn1 = &pIn1->data.param;
    RpUVAnimParamKeyFrameData *kIn2 = &pIn2->data.param;

    RwReal fAlpha = (time - pIn1->time) / (pIn2->time - pIn1->time);

    {
        RwReal deltaTheta = kIn2->theta - kIn1->theta;

        if (deltaTheta < -rwPI)
            deltaTheta += 2.0f * rwPI;
        else if (deltaTheta > rwPI)
            deltaTheta -= 2.0f * rwPI;

        kOut->theta = kIn1->theta + fAlpha * deltaTheta;
    }

    kOut->s0 = kIn1->s0 + fAlpha * (kIn2->s0 - kIn1->s0);
    kOut->s1 = kIn1->s1 + fAlpha * (kIn2->s1 - kIn1->s1);
    kOut->skew = kIn1->skew + fAlpha * (kIn2->skew - kIn1->skew);
    kOut->x = kIn1->x + fAlpha * (kIn2->x - kIn1->x);
    kOut->y = kIn1->y + fAlpha * (kIn2->y - kIn1->y);
}

void RpUVAnimParamKeyFrameBlend(void *pVoidOut, void *pVoidIn1, void *pVoidIn2, RwReal fAlpha)
{
    RpUVAnimInterpFrame *pOut = (RpUVAnimInterpFrame *)pVoidOut;
    RpUVAnimInterpFrame *pIn1 = (RpUVAnimInterpFrame *)pVoidIn1;
    RpUVAnimInterpFrame *pIn2 = (RpUVAnimInterpFrame *)pVoidIn2;

    RpUVAnimParamKeyFrameData *kOut = &pOut->data.param;
    RpUVAnimParamKeyFrameData *kIn1 = &pIn1->data.param;
    RpUVAnimParamKeyFrameData *kIn2 = &pIn2->data.param;

    {
        RwReal deltaTheta = kIn2->theta - kIn1->theta;

        if (deltaTheta < -rwPI)
            deltaTheta += 2.0f * rwPI;
        else if (deltaTheta > rwPI)
            deltaTheta -= 2.0f * rwPI;

        kOut->theta = kIn1->theta + deltaTheta * fAlpha;
    }

    kOut->s0 = kIn1->s0 + (kIn2->s0 - kIn1->s0) * fAlpha;
    kOut->s1 = kIn1->s1 + (kIn2->s1 - kIn1->s1) * fAlpha;
    kOut->skew = kIn1->skew + (kIn2->skew - kIn1->skew) * fAlpha;
    kOut->x = kIn1->x + (kIn2->x - kIn1->x) * fAlpha;
    kOut->y = kIn1->y + (kIn2->y - kIn1->y) * fAlpha;
}

void RpUVAnimParamKeyFrameMulRecip(void *pVoidFrame, void *pVoidStart)
{
}

void RpUVAnimParamKeyFrameAdd(void *pVoidOut, void *pVoidIn1, void *pVoidIn2)
{
}

RpUVAnimParamKeyFrameData *RpUVAnimParamKeyFrameDataInitFromMatrix(RpUVAnimParamKeyFrameData *data,
                                                                   const RwMatrix *matrix)
{
    RwMatrix m = *matrix;

    {
        RwV3d ZAxis = {0.0f, 0.0f, 1.0f};
        RwReal a = m.right.x;
        RwReal c = m.up.x;

        data->theta = atan2(-c, a);

        RwMatrixTranslate(&m, &rpUVAnimPivot, rwCOMBINEPOSTCONCAT);
        RwMatrixRotate(&m, &ZAxis, data->theta / rwPI * -180.0f, rwCOMBINEPOSTCONCAT);
        RwMatrixTranslate(&m, &rpUVAnimInvPivot, rwCOMBINEPOSTCONCAT);
    }

    data->s0 = m.right.x;
    data->skew = m.right.y;
    data->s1 = m.up.y;
    data->x = m.pos.x;
    data->y = m.pos.y;

    return data;
}

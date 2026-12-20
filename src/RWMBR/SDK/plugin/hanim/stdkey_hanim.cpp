#include "rphanim.h"
#include "../../../../OSWrapper/arch64define.h"
#include "../../src/plcore/babinary.h"
#include "../../src/plcore/bamath.h"
#include "../../src/plcore/bavector.h"

// RenderWare's (macros, not in the DWARF)
#define RtQuatNegate(o, i) \
    { \
        (o)->imag.x = -(i)->imag.x; \
        (o)->imag.y = -(i)->imag.y; \
        (o)->imag.z = -(i)->imag.z; \
        (o)->real = -(i)->real; \
    }

#define RpHAnimKeyFrameTransInterpolate(o, a, s, b) \
    { \
        (o)->x = (a)->x + (s) * ((b)->x - (a)->x); \
        (o)->y = (a)->y + (s) * ((b)->y - (a)->y); \
        (o)->z = (a)->z + (s) * ((b)->z - (a)->z); \
    }

void RpHAnimKeyFrameApply(void *pMatrix, void *pVoidIFrame)
{
    {
        RpHAnimInterpFrame *iFrame = (RpHAnimInterpFrame *)pVoidIFrame;

        RtQuatUnitConvertToMatrix(&iFrame->q, (RwMatrix *)pMatrix);
        ((RwMatrix *)pMatrix)->pos.x = iFrame->t.x;
        ((RwMatrix *)pMatrix)->pos.y = iFrame->t.y;
        ((RwMatrix *)pMatrix)->pos.z = iFrame->t.z;
    }
}

void RpHAnimKeyFrameInterpolate(void *pVoidOut, void *pVoidIn1, void *pVoidIn2, RwReal time, void *customData)
{
    RpHAnimInterpFrame *pOut = (RpHAnimInterpFrame *)pVoidOut;
    RpHAnimKeyFrame *pIn1 = (RpHAnimKeyFrame *)pVoidIn1;
    RpHAnimKeyFrame *pIn2 = (RpHAnimKeyFrame *)pVoidIn2;
    RwReal fAlpha;
    RwReal fCosTheta = (RwV3dDotProduct(&pIn1->q.imag, &pIn2->q.imag) + pIn1->q.real * pIn2->q.real);
    RwReal fBeta;
    RwBool bObtuseTheta;
    RwBool bNearlyZeroTheta;

    fAlpha = ((time - pIn1->time) / (pIn2->time - pIn1->time));

    RpHAnimKeyFrameTransInterpolate(&pOut->t, &pIn1->t, fAlpha, &pIn2->t);

    bObtuseTheta = (fCosTheta < ((RwReal)0));

    if (bObtuseTheta)
    {
        fCosTheta = -fCosTheta;
        RtQuatNegate(&pIn2->q, &pIn2->q);
    }

    bNearlyZeroTheta = (fCosTheta >= (((RwReal)1) - ((RwReal)0.001)));

    fBeta = ((RwReal)1) - fAlpha;

    if (!bNearlyZeroTheta)
    {
        RwReal fTheta;
        RwReal fCosecTheta;

        RwIEEEACosfMacro(fTheta, fCosTheta);
        RwCosecMinusPiToPiMacro(fCosecTheta, fTheta);

        fBeta *= fTheta;
        RwSinMinusPiToPiMacro(fBeta, fBeta);
        fBeta *= fCosecTheta;

        fAlpha *= fTheta;
        RwSinMinusPiToPiMacro(fAlpha, fAlpha);
        fAlpha *= fCosecTheta;
    }

    pOut->q.imag.x = fBeta * pIn1->q.imag.x + fAlpha * pIn2->q.imag.x;
    pOut->q.imag.y = fBeta * pIn1->q.imag.y + fAlpha * pIn2->q.imag.y;
    pOut->q.imag.z = fBeta * pIn1->q.imag.z + fAlpha * pIn2->q.imag.z;
    pOut->q.real = fBeta * pIn1->q.real + fAlpha * pIn2->q.real;
}

void RpHAnimKeyFrameBlend(void *pVoidOut, void *pVoidIn1, void *pVoidIn2, RwReal fAlpha)
{
    RpHAnimInterpFrame *pOut = (RpHAnimInterpFrame *)pVoidOut;
    RpHAnimInterpFrame *pIn1 = (RpHAnimInterpFrame *)pVoidIn1;
    RpHAnimInterpFrame *pIn2 = (RpHAnimInterpFrame *)pVoidIn2;
    RwReal fBeta, fTheta;
    RwReal fCosTheta = (RwV3dDotProduct(&pIn1->q.imag, &pIn2->q.imag) + pIn1->q.real * pIn2->q.real);
    RwBool bObtuseTheta;
    RwBool bNearlyZeroTheta;

    RpHAnimKeyFrameTransInterpolate(&pOut->t, &pIn1->t, fAlpha, &pIn2->t);

    bObtuseTheta = (fCosTheta < ((RwReal)0));

    if (bObtuseTheta)
    {
        fCosTheta = -fCosTheta;
        RtQuatNegate(&pIn2->q, &pIn2->q);
    }

    bNearlyZeroTheta = (fCosTheta >= (((RwReal)1) - ((RwReal)0.001)));

    fBeta = ((RwReal)1) - fAlpha;

    if (!bNearlyZeroTheta)
    {
        RwReal fCosecTheta;

        RwIEEEACosfMacro(fTheta, fCosTheta);
        RwCosecMinusPiToPiMacro(fCosecTheta, fTheta);

        fBeta *= fTheta;
        RwSinMinusPiToPiMacro(fBeta, fBeta);
        fBeta *= fCosecTheta;

        fAlpha *= fTheta;
        RwSinMinusPiToPiMacro(fAlpha, fAlpha);
        fAlpha *= fCosecTheta;
    }

    pOut->q.imag.x = fBeta * pIn1->q.imag.x + fAlpha * pIn2->q.imag.x;
    pOut->q.imag.y = fBeta * pIn1->q.imag.y + fAlpha * pIn2->q.imag.y;
    pOut->q.imag.z = fBeta * pIn1->q.imag.z + fAlpha * pIn2->q.imag.z;
    pOut->q.real = fBeta * pIn1->q.real + fAlpha * pIn2->q.real;
}

RtAnimAnimation *RpHAnimKeyFrameStreamRead(RwStream *stream, RtAnimAnimation *pAnimation)
{
    RwInt32 i;
    RwInt32 temp;
    RpHAnimKeyFrame *pFrames;

    pFrames = (RpHAnimKeyFrame *)pAnimation->pFrames;

    for (i = 0; i < pAnimation->numFrames; i++)
    {
        // per architecture: the arm64 line table reads time (line 347) and q and t (350) apart, around the padding
        // only its RpHAnimKeyFrame has, and divides the offset by the stream's 36 bytes, signed (367); armv7's reads
        // the 8 reals at once (354) and divides by the frame's size (369). Which macro the original tested is
        // unconfirmed
#if defined(__aarch64__) || defined(__x86_64__)
        if (!RwStreamReadReal(stream, &pFrames[i].time, sizeof(RwReal)))
            return NULL;

        if (!RwStreamReadReal(stream, (RwReal *)&pFrames[i].q, sizeof(RwReal) * 7))
            return NULL;
#else
        if (!RwStreamReadReal(stream, (RwReal *)&pFrames[i].time, sizeof(RwReal) * 8))
            return NULL;
#endif

        if (!RwStreamReadInt32(stream, &temp, sizeof(RwInt32)))
            return NULL;

#if defined(__aarch64__) || defined(__x86_64__)
        pFrames[i].prevFrame = &pFrames[temp / 36];
#else
        pFrames[i].prevFrame = &pFrames[temp / sizeof(RpHAnimKeyFrame)];
#endif
    }

    return pAnimation;
}

RwBool RpHAnimKeyFrameStreamWrite(const RtAnimAnimation *pAnimation, RwStream *stream)
{
    RwInt32 i;
    RpHAnimKeyFrame *pFrames;

    pFrames = (RpHAnimKeyFrame *)pAnimation->pFrames;

    for (i = 0; i < pAnimation->numFrames; i++)
    {
        if (!RwStreamWriteReal(stream, (RwReal *)&pFrames[i].time, sizeof(RwReal) * 8))
            return FALSE;

        {
            u_native temp = (u_native)pFrames[i].prevFrame - (u_native)pFrames;

            if (!RwStreamWriteInt32(stream, (RwInt32 *)&temp, sizeof(RwInt32)))
                return FALSE;
        }
    }

    return TRUE;
}

RwInt32 RpHAnimKeyFrameStreamGetSize(const RtAnimAnimation *animation)
{
    RwInt32 size;

    // what RpHAnimKeyFrameStreamWrite writes per frame (8 reals and the previous frame's offset): 36 bytes on both
    // architectures, although arm64's RpHAnimKeyFrame is 48
    size = sizeof(RwReal) * 8 + sizeof(RwInt32);
    size *= animation->numFrames;

    return size;
}

void RpHAnimKeyFrameMulRecip(void *pVoidFrame, void *pVoidStart)
{
    RpHAnimKeyFrame *pAnimFrame = (RpHAnimKeyFrame *)pVoidFrame;
    RpHAnimKeyFrame *pStartFrame = (RpHAnimKeyFrame *)pVoidStart;
    RtQuat qInverse, qFrame;

    RtQuatReciprocal(&qInverse, &pStartFrame->q);

    qFrame = pAnimFrame->q;
    RtQuatMultiply(&pAnimFrame->q, &qInverse, &qFrame);

    RwV3dSub(&pAnimFrame->t, &pAnimFrame->t, &pStartFrame->t);
}

void RpHAnimKeyFrameAdd(void *pVoidOut, void *pVoidIn1, void *pVoidIn2)
{
    RpHAnimInterpFrame *pOut = (RpHAnimInterpFrame *)pVoidOut;
    RpHAnimInterpFrame *pIn1 = (RpHAnimInterpFrame *)pVoidIn1;
    RpHAnimInterpFrame *pIn2 = (RpHAnimInterpFrame *)pVoidIn2;

    RtQuatMultiply(&pOut->q, &pIn1->q, &pIn2->q);

    RwV3dAdd(&pOut->t, &pIn1->t, &pIn2->t);
}

#include "rtslerp.h"
#include <math.h>
#include "../../src/plcore/baerr.h"
#include "../../src/plcore/bamath.h"
#include "../../src/plcore/balibtyp.h"
#include "../../src/plcore/bamatrix.h"
#include "../../src/plcore/bavector.h"

#define RwRealMin2(a, b) (((a) < (b)) ? (a) : (b))

#define RtQuatNegateMacro(o, i) \
    { \
        (o)->real = -(i)->real; \
        (o)->imag.x = -(i)->imag.x; \
        (o)->imag.y = -(i)->imag.y; \
        (o)->imag.z = -(i)->imag.z; \
    }

#define RtQuatScaleMacro(o, i, s) \
    { \
        (o)->real = (i)->real * (s); \
        RwV3dScale(&(o)->imag, &(i)->imag, s); \
    }

#define RtQuatSubMacro(o, a, b) \
    { \
        (o)->real = (a)->real - (b)->real; \
        RwV3dSub(&(o)->imag, &(a)->imag, &(b)->imag); \
    }

#define RtQuatUnitLogMacro(qpLog, qpUnit) \
    { \
        RwReal sin_b, radians, factor; \
        sin_b = _rwSqrt(RwV3dDotProduct(&(qpUnit)->imag, &(qpUnit)->imag)); \
        radians = atan2(sin_b, (qpUnit)->real); \
        factor = (sin_b > ((RwReal)0)) ? (radians / sin_b) : ((RwReal)0); \
        RwV3dScale(&(qpLog)->imag, &(qpUnit)->imag, factor); \
        (qpLog)->real = ((RwReal)0); \
    }

RtSlerp *RtSlerpCreate(RwInt32 nMatRefMask)
{
    RtSlerp *spSlerp;

    spSlerp = (RtSlerp *)RwMalloc(sizeof(RtSlerp), rwMEMHINTDUR_EVENT);
    if (!spSlerp)
    {
        RWERROR((E_RW_NOMEM, sizeof(RtSlerp)));
        return (RtSlerp *)NULL;
    }

    spSlerp->matRefMask = nMatRefMask;

    if (spSlerp->matRefMask & rtSLERPREFSTARTMAT)
    {
        spSlerp->startMat = (RwMatrix *)NULL;
    }
    else
    {
        spSlerp->startMat = RwMatrixCreate();
    }

    if (spSlerp->matRefMask & rtSLERPREFENDMAT)
    {
        spSlerp->endMat = (RwMatrix *)NULL;
    }
    else
    {
        spSlerp->endMat = RwMatrixCreate();
    }

    return spSlerp;
}

RtSlerp *RtSlerpInitialize(RtSlerp *spSlerp, RwMatrix *mpMat1, RwMatrix *mpMat2)
{
    RwV3d vCentre;
    RwMatrix mScratch;

    RwMatrixSetIdentityMacro(&mScratch);

    if (spSlerp->matRefMask & rtSLERPREFSTARTMAT)
    {
        spSlerp->startMat = mpMat1;
    }
    else
    {
        RwMatrixCopy(spSlerp->startMat, mpMat1);
    }

    if (spSlerp->matRefMask & rtSLERPREFENDMAT)
    {
        spSlerp->endMat = mpMat2;
    }
    else
    {
        RwMatrixCopy(spSlerp->endMat, mpMat2);
    }

    RwMatrixInvert(&mScratch, spSlerp->startMat);
    RwMatrixTransform(&mScratch, spSlerp->endMat, rwCOMBINEPOSTCONCAT);

    RwMatrixQueryRotate(&mScratch, &spSlerp->axis, &spSlerp->angle, &vCentre);

    // rotations under 2 degrees interpolate the matrices linearly
    spSlerp->useLerp = (spSlerp->angle < ((RwReal)2));

    return spSlerp;
}

void RtSlerpDestroy(RtSlerp *spSlerp)
{
    if (!(spSlerp->matRefMask & rtSLERPREFSTARTMAT))
    {
        RwMatrixDestroy(spSlerp->startMat);
    }
    if (!(spSlerp->matRefMask & rtSLERPREFENDMAT))
    {
        RwMatrixDestroy(spSlerp->endMat);
    }

    RwFree(spSlerp);
}

RwMatrix *RtSlerpGetMatrix(RtSlerp *spSlerp, RwMatrix *mpResultMat, RwReal nDelta)
{
    if (nDelta <= ((RwReal)0))
    {
        nDelta = ((RwReal)0);

        if (mpResultMat != spSlerp->startMat)
        {
            RwMatrixCopy(mpResultMat, spSlerp->startMat);
        }
    }
    else if (nDelta >= ((RwReal)1))
    {
        nDelta = ((RwReal)1);

        if (mpResultMat != spSlerp->endMat)
        {
            RwMatrixCopy(mpResultMat, spSlerp->endMat);
        }
    }
    else if (spSlerp->useLerp)
    {
        RwMatrix mLerpMat;

        RwMatrixSetIdentityMacro(&mLerpMat);

        RwV3dSub(&mLerpMat.right, &spSlerp->endMat->right, &spSlerp->startMat->right);
        RwV3dSub(&mLerpMat.up, &spSlerp->endMat->up, &spSlerp->startMat->up);
        RwV3dSub(&mLerpMat.at, &spSlerp->endMat->at, &spSlerp->startMat->at);
        RwV3dSub(&mLerpMat.pos, &spSlerp->endMat->pos, &spSlerp->startMat->pos);

        RwV3dScale(&mLerpMat.right, &mLerpMat.right, nDelta);
        RwV3dScale(&mLerpMat.up, &mLerpMat.up, nDelta);
        RwV3dScale(&mLerpMat.at, &mLerpMat.at, nDelta);
        RwV3dScale(&mLerpMat.pos, &mLerpMat.pos, nDelta);

        RwV3dAdd(&mpResultMat->right, &spSlerp->startMat->right, &mLerpMat.right);
        RwV3dAdd(&mpResultMat->up, &spSlerp->startMat->up, &mLerpMat.up);
        RwV3dAdd(&mpResultMat->at, &spSlerp->startMat->at, &mLerpMat.at);
        RwV3dAdd(&mpResultMat->pos, &spSlerp->startMat->pos, &mLerpMat.pos);

        RwV3dNormalize(&mpResultMat->right, &mpResultMat->right);
        RwV3dNormalize(&mpResultMat->up, &mpResultMat->up);
        RwV3dNormalize(&mpResultMat->at, &mpResultMat->at);
    }
    else
    {
        RwV3d vStartPos;
        RwV3d vEndPos;

        vStartPos = spSlerp->startMat->pos;
        vEndPos = spSlerp->endMat->pos;

        RwMatrixCopy(mpResultMat, spSlerp->startMat);
        mpResultMat->pos.x = ((RwReal)0);
        mpResultMat->pos.y = ((RwReal)0);
        mpResultMat->pos.z = ((RwReal)0);

        // The angle on the call's second line, bracketed (378:47 for the axis, 379:35 and :42 for the angle and the *)
        // clang-format off
        RwMatrixRotate(mpResultMat, &spSlerp->axis,
                        (spSlerp->angle) * nDelta, rwCOMBINEPOSTCONCAT);
        // clang-format on

        RwV3dSub(&vEndPos, &vEndPos, &vStartPos);
        RwV3dScale(&vEndPos, &vEndPos, nDelta);
        RwV3dAdd(&mpResultMat->pos, &vStartPos, &vEndPos);
    }

    return mpResultMat;
}

RtSlerp *RtSlerpSetLerp(RtSlerp *spSlerp, RwBool useLerp)
{
    spSlerp->useLerp = useLerp;

    return spSlerp;
}

void RtQuatSetupSlerpCache(RtQuat *qpFrom, RtQuat *qpTo, RtQuatSlerpCache *sCache)
{
    RwReal cosOm;
    RwBool obtuseOm;

    sCache->raFrom = *qpFrom;

    cosOm = RwV3dDotProduct(&qpFrom->imag, &qpTo->imag) + qpFrom->real * qpTo->real;

    obtuseOm = (cosOm < ((RwReal)0));

    if (obtuseOm)
    {
        cosOm = (cosOm < ((RwReal)-1)) ? ((RwReal)1) : -cosOm;
        RtQuatNegateMacro(&sCache->raTo, qpTo);
    }
    else
    {
        cosOm = RwRealMin2(cosOm, ((RwReal)1));
        sCache->raTo = *qpTo;
    }

    RwIEEEACosfMacro(sCache->omega, cosOm);

    sCache->nearlyZeroOm = (cosOm >= ((RwReal)0.99999));

    if (!sCache->nearlyZeroOm)
    {
        const RwReal omega = sCache->omega;
        RwReal cosecOm;

        RwSinMinusPiToPiMacro(cosecOm, omega);
        cosecOm = ((RwReal)1) / cosecOm;

        RtQuatScaleMacro(&sCache->raFrom, &sCache->raFrom, cosecOm);
        RtQuatScaleMacro(&sCache->raTo, &sCache->raTo, cosecOm);
    }
}

void RtQuatSetupSlerpArgandCache(RtQuat *qpFrom, RtQuat *qpTo, RtQuatSlerpArgandCache *sArgandCache)
{
    RwReal cosOm;
    RwBool obtuseOm;
    RtQuat raTo;

    cosOm = RwV3dDotProduct(&qpFrom->imag, &qpTo->imag) + qpFrom->real * qpTo->real;

    obtuseOm = (cosOm < ((RwReal)0));

    if (obtuseOm)
    {
        RtQuatNegateMacro(&raTo, qpTo);
    }
    else
    {
        raTo = *qpTo;
    }

    RtQuatUnitLogMacro(&sArgandCache->logTo, &raTo);
    RtQuatUnitLogMacro(&sArgandCache->logBase, qpFrom);
    RtQuatSubMacro(&sArgandCache->logBase, &sArgandCache->logTo, &sArgandCache->logBase);
}

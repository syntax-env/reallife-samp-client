#include "bamatrix.h"
#include "baerr.h"
#include "balibtyp.h"
#include "batype.h"
#include "bavector.h"

#include <math.h>
#include <stddef.h>

#define RWMATRIXGLOBAL(var) (RWPLUGINOFFSET(rwMatrixGlobals, RwEngineInstance, matrixModule.globalsOffset)->var)

// RenderWare's (macros, not in the DWARF)
#define rwMatrixInitialize(m, t) rwMatrixSetFlags((m), (t))
#define RwMatrixMultiplyMacro(_dst, _src1, _src2) \
    { \
        const RwInt32 matrixIn1Flags = rwMatrixGetFlags(_src1), matrixIn2Flags = rwMatrixGetFlags(_src2), \
                      identityOptimization = matrixIn1Flags & matrixIn2Flags & rwMATRIXINTERNALIDENTITY; \
        { \
            const RwInt32 matrixFlags = matrixIn2Flags & matrixIn1Flags; \
            RWMATRIXGLOBAL(multMatrix)((_dst), (_src1), (_src2)); \
            rwMatrixSetFlags((_dst), matrixFlags); \
        } \
    }

static RwModuleInfo matrixModule;

static void MatrixMultiply(RwMatrix *dstMat, const RwMatrix *matA, const RwMatrix *matB)
{
    dstMat->right.x = matA->right.x * matB->right.x + matA->right.y * matB->up.x + matA->right.z * matB->at.x;
    dstMat->right.y = matA->right.x * matB->right.y + matA->right.y * matB->up.y + matA->right.z * matB->at.y;
    dstMat->right.z = matA->right.x * matB->right.z + matA->right.y * matB->up.z + matA->right.z * matB->at.z;

    dstMat->up.x = matA->up.x * matB->right.x + matA->up.y * matB->up.x + matA->up.z * matB->at.x;
    dstMat->up.y = matA->up.x * matB->right.y + matA->up.y * matB->up.y + matA->up.z * matB->at.y;
    dstMat->up.z = matA->up.x * matB->right.z + matA->up.y * matB->up.z + matA->up.z * matB->at.z;

    dstMat->at.x = matA->at.x * matB->right.x + matA->at.y * matB->up.x + matA->at.z * matB->at.x;
    dstMat->at.y = matA->at.x * matB->right.y + matA->at.y * matB->up.y + matA->at.z * matB->at.y;
    dstMat->at.z = matA->at.x * matB->right.z + matA->at.y * matB->up.z + matA->at.z * matB->at.z;

    dstMat->pos.x = matB->pos.x + (matA->pos.x * matB->right.x + matA->pos.y * matB->up.x + matA->pos.z * matB->at.x);
    dstMat->pos.y = matB->pos.y + (matA->pos.x * matB->right.y + matA->pos.y * matB->up.y + matA->pos.z * matB->at.y);
    dstMat->pos.z = matB->pos.z + (matA->pos.x * matB->right.z + matA->pos.y * matB->up.z + matA->pos.z * matB->at.z);
}

static RwMatrix *MatrixOrthoNormalize(RwMatrix *dst, const RwMatrix *src)
{
    RwV3d right, up, at, pos;
    RwV3d *vpU, *vpV, *vpW;
    // the axes' reciprocal lengths (vInner) and their absolute dot products (vOuter): the DWARF's location lists for the
    // two give them those values (the PC 1.0 build keeps them in one frame slot, #2445)
    RwV3d vInner, vOuter;
    RwReal recip;

    right = src->right;
    up = src->up;
    at = src->at;
    pos = src->pos;

    {
        RwReal length2 = RwV3dDotProduct(&right, &right);
        vInner.x = _rwInvSqrt(length2);
        RwV3dScale(&right, &right, vInner.x);
    }
    {
        RwReal length2 = RwV3dDotProduct(&up, &up);
        vInner.y = _rwInvSqrt(length2);
        RwV3dScale(&up, &up, vInner.y);
    }
    {
        RwReal length2 = RwV3dDotProduct(&at, &at);
        vInner.z = _rwInvSqrt(length2);
        RwV3dScale(&at, &at, vInner.z);
    }

    if (vInner.x <= 0)
    {
        vpU = &up;
        vpV = &at;
        vpW = &right;
    }
    else if (vInner.y <= 0)
    {
        vpU = &at;
        vpV = &right;
        vpW = &up;
    }
    else if (vInner.z <= 0)
    {
        vpU = &right;
        vpV = &up;
        vpW = &at;
    }
    else
    {
        vOuter.x = fabsf(RwV3dDotProduct(&up, &at));
        vOuter.y = fabsf(RwV3dDotProduct(&right, &at));
        vOuter.z = fabsf(RwV3dDotProduct(&right, &up));

        if (vOuter.x < vOuter.y)
        {
            if (vOuter.x < vOuter.z)
            {
                vpU = &up;
                vpV = &at;
                vpW = &right;
            }
            else
            {
                vpU = &right;
                vpV = &up;
                vpW = &at;
            }
        }
        else
        {
            if (vOuter.y < vOuter.z)
            {
                vpU = &at;
                vpV = &right;
                vpW = &up;
            }
            else
            {
                vpU = &right;
                vpV = &up;
                vpW = &at;
            }
        }
    }

    RwV3dCrossProduct(vpW, vpU, vpV);
    {
        RwReal length2 = RwV3dDotProduct(vpW, vpW);
        recip = _rwInvSqrt(length2);
        RwV3dScale(vpW, vpW, recip);
    }

    RwV3dCrossProduct(vpV, vpW, vpU);
    {
        RwReal length2 = RwV3dDotProduct(vpV, vpV);
        recip = _rwInvSqrt(length2);
        RwV3dScale(vpV, vpV, recip);
    }

    dst->right = right;
    dst->up = up;
    dst->at = at;
    dst->pos = pos;
    rwMatrixSetFlags(dst, (rwMatrixGetFlags(dst) & ~(rwMATRIXTYPEMASK | rwMATRIXINTERNALIDENTITY)) |
                              rwMATRIXTYPEORTHONORMAL);

    return dst;
}

static RwMatrix *MatrixInvertOrthoNormalized(RwMatrix *dst, const RwMatrix *src)
{
    dst->right.x = src->right.x;
    dst->right.y = src->up.x;
    dst->right.z = src->at.x;
    dst->up.x = src->right.y;
    dst->up.y = src->up.y;
    dst->up.z = src->at.y;
    dst->at.x = src->right.z;
    dst->at.y = src->up.z;
    dst->at.z = src->at.z;

    dst->pos.x = -(src->pos.x * src->right.x + src->pos.y * src->right.y + src->pos.z * src->right.z);
    dst->pos.y = -(src->pos.x * src->up.x + src->pos.y * src->up.y + src->pos.z * src->up.z);
    dst->pos.z = -(src->pos.x * src->at.x + src->pos.y * src->at.y + src->pos.z * src->at.z);

    rwMatrixSetFlags(dst, rwMATRIXTYPEORTHONORMAL);

    return dst;
}

static RwMatrix *MatrixInvertGeneric(RwMatrix *dst, const RwMatrix *src)
{
    dst->right.x = src->up.y * src->at.z - src->up.z * src->at.y;
    dst->right.y = -(src->right.y * src->at.z - src->right.z * src->at.y);
    dst->right.z = src->right.y * src->up.z - src->right.z * src->up.y;

    {
        RwSplitBits determinant;

        determinant.nReal = dst->right.x * src->right.x + dst->right.y * src->up.x + dst->right.z * src->at.x;

        {
            const RwReal normalize = (determinant.nInt != 0) ? (((RwReal)1) / determinant.nReal) : ((RwReal)1);

            dst->right.x = normalize * dst->right.x;
            dst->right.y = normalize * dst->right.y;
            dst->right.z = normalize * dst->right.z;

            dst->up.x = normalize * -(src->up.x * src->at.z - src->up.z * src->at.x);
            dst->up.y = normalize * (src->right.x * src->at.z - src->right.z * src->at.x);
            dst->up.z = normalize * -(src->right.x * src->up.z - src->right.z * src->up.x);

            dst->at.x = normalize * (src->up.x * src->at.y - src->up.y * src->at.x);
            dst->at.y = normalize * -(src->right.x * src->at.y - src->right.y * src->at.x);
            dst->at.z = normalize * (src->right.x * src->up.y - src->right.y * src->up.x);
        }
    }

    dst->pos.x = -(src->pos.x * dst->right.x + src->pos.y * dst->up.x + src->pos.z * dst->at.x);
    dst->pos.y = -(src->pos.x * dst->right.y + src->pos.y * dst->up.y + src->pos.z * dst->at.y);
    dst->pos.z = -(src->pos.x * dst->right.z + src->pos.y * dst->up.z + src->pos.z * dst->at.z);

    rwMatrixSetFlags(dst, 0);

    return dst;
}

static const RwMatrix *MatrixQueryRotateDegenerateUnitAxis(const RwMatrix *matrix, RwV3d *unitAxis)
{
    RwV3d vTwoSinThetaAxis;
    RwReal recip;

    if (matrix->right.x > matrix->up.y)
    {
        if (matrix->right.x > matrix->at.z)
        {
            vTwoSinThetaAxis.x = matrix->right.x + ((RwReal)1);
            vTwoSinThetaAxis.x = vTwoSinThetaAxis.x * ((RwReal)2);
            vTwoSinThetaAxis.y = matrix->right.y + matrix->up.x;
            vTwoSinThetaAxis.z = matrix->right.z + matrix->at.x;
        }
        else
        {
            vTwoSinThetaAxis.z = matrix->at.z + ((RwReal)1);
            vTwoSinThetaAxis.z = vTwoSinThetaAxis.z * ((RwReal)2);
            vTwoSinThetaAxis.x = matrix->at.x + matrix->right.z;
            vTwoSinThetaAxis.y = matrix->at.y + matrix->up.z;
        }
    }
    else
    {
        if (matrix->up.y > matrix->at.z)
        {
            vTwoSinThetaAxis.y = matrix->up.y + ((RwReal)1);
            vTwoSinThetaAxis.y = vTwoSinThetaAxis.y * ((RwReal)2);
            vTwoSinThetaAxis.z = matrix->up.z + matrix->at.y;
            vTwoSinThetaAxis.x = matrix->up.x + matrix->right.y;
        }
        else
        {
            vTwoSinThetaAxis.z = matrix->at.z + ((RwReal)1);
            vTwoSinThetaAxis.z = vTwoSinThetaAxis.z * ((RwReal)2);
            vTwoSinThetaAxis.x = matrix->at.x + matrix->right.z;
            vTwoSinThetaAxis.y = matrix->at.y + matrix->up.z;
        }
    }

    {
        RwReal length2 = RwV3dDotProduct(&vTwoSinThetaAxis, &vTwoSinThetaAxis);
        recip = _rwInvSqrt(length2);
    }

    RwV3dScale(unitAxis, &vTwoSinThetaAxis, recip);

    return matrix;
}

static const RwMatrix *MatrixQueryRotate(const RwMatrix *matrix, RwV3d *unitAxis, RwReal *angle, RwV3d *center)
{
    RwReal nTwoCosTheta, nTwoSinTheta;
    RwV3d vTwoSinThetaAxis;
    RwReal nRadians;
    RwMatrix mISubMat;
    RwMatrix mISubMatInverse;

    rwMatrixInitialize(&mISubMat, rwMATRIXTYPENORMAL);
    rwMatrixInitialize(&mISubMatInverse, rwMATRIXTYPENORMAL);

    nTwoCosTheta = matrix->right.x + matrix->up.y + matrix->at.z - ((RwReal)1);
    vTwoSinThetaAxis.x = matrix->up.z - matrix->at.y;
    vTwoSinThetaAxis.y = matrix->at.x - matrix->right.z;
    vTwoSinThetaAxis.z = matrix->right.y - matrix->up.x;
    nTwoSinTheta = RwV3dLength(&vTwoSinThetaAxis);

    if (nTwoSinTheta > ((RwReal)0))
    {
        const RwReal recipLength = ((RwReal)1) / nTwoSinTheta;

        unitAxis->x = recipLength * vTwoSinThetaAxis.x;
        unitAxis->y = recipLength * vTwoSinThetaAxis.y;
        unitAxis->z = recipLength * vTwoSinThetaAxis.z;
    }
    else
    {
        unitAxis->x = ((RwReal)0);
        unitAxis->y = ((RwReal)0);
        unitAxis->z = ((RwReal)0);
    }

    nRadians = (RwReal)atan2(nTwoSinTheta, nTwoCosTheta);
    *angle = nRadians * (((RwReal)180) / rwPI);

    if ((nTwoCosTheta <= ((RwReal)0)) && (nTwoSinTheta <= ((RwReal)0.01)))
    {
        MatrixQueryRotateDegenerateUnitAxis(matrix, unitAxis);
    }

    mISubMat.pos.x = mISubMat.pos.y = mISubMat.pos.z = ((RwReal)0);
    mISubMat.right.x = ((RwReal)1) - matrix->right.x;
    mISubMat.right.y = ((RwReal)0) - matrix->right.y;
    mISubMat.right.z = ((RwReal)0) - matrix->right.z;
    mISubMat.up.x = ((RwReal)0) - matrix->up.x;
    mISubMat.up.y = ((RwReal)1) - matrix->up.y;
    mISubMat.up.z = ((RwReal)0) - matrix->up.z;
    mISubMat.at.x = ((RwReal)0) - matrix->at.x;
    mISubMat.at.y = ((RwReal)0) - matrix->at.y;
    mISubMat.at.z = ((RwReal)1) - matrix->at.z;
    rwMatrixSetFlags(&mISubMat, rwMATRIXTYPENORMAL);
    rwMatrixSetFlags(&mISubMatInverse, rwMATRIXTYPENORMAL);

    MatrixInvertGeneric(&mISubMatInverse, &mISubMat);

    *center = mISubMatInverse.pos;
    RwV3dIncrementScaledMacro(center, &mISubMatInverse.right, matrix->pos.x);
    RwV3dIncrementScaledMacro(center, &mISubMatInverse.up, matrix->pos.y);
    RwV3dIncrementScaledMacro(center, &mISubMatInverse.at, matrix->pos.z);

    return matrix;
}

RwBool _rwMatrixSetMultFn(rwMatrixMultFn multMat)
{
    RWMATRIXGLOBAL(multMatrix) = multMat == NULL ? MatrixMultiply : multMat;

    return TRUE;
}

RwBool _rwMatrixSetOptimizations(RwInt32 optimizeFlags)
{
    RWMATRIXGLOBAL(matrixOptimizations) = optimizeFlags;

    return TRUE;
}

RwReal _rwMatrixDeterminant(const RwMatrix *matrix)
{
    RwReal result;
    const RwV3d *mx = &matrix->right;
    const RwV3d *my = &matrix->up;
    const RwV3d *mz = &matrix->at;
    RwV3d cross;

    RwV3dCrossProduct(&cross, my, mz);
    result = RwV3dDotProduct(&cross, mx);

    return result;
}

RwReal _rwMatrixOrthogonalError(const RwMatrix *matrix)
{
    RwReal result;
    const RwV3d *mx = &matrix->right;
    const RwV3d *my = &matrix->up;
    const RwV3d *mz = &matrix->at;
    RwV3d dot;

    dot.x = RwV3dDotProduct(my, mz);
    dot.y = RwV3dDotProduct(mz, mx);
    dot.z = RwV3dDotProduct(my, mx);
    result = RwV3dDotProduct(&dot, &dot);

    return result;
}

RwReal _rwMatrixNormalError(const RwMatrix *matrix)
{
    RwReal result;
    const RwV3d *x = &matrix->right;
    const RwV3d *y = &matrix->up;
    const RwV3d *z = &matrix->at;
    RwV3d dot;

    dot.x = RwV3dDotProduct(x, x) - ((RwReal)1);
    dot.y = RwV3dDotProduct(y, y) - ((RwReal)1);
    dot.z = RwV3dDotProduct(z, z) - ((RwReal)1);
    result = RwV3dDotProduct(&dot, &dot);

    return result;
}

RwReal _rwMatrixIdentityError(const RwMatrix *matrix)
{
    RwReal result;
    const RwV3d *mx = &matrix->right;
    const RwV3d *my = &matrix->up;
    const RwV3d *mz = &matrix->at;
    const RwV3d *mw = &matrix->pos;
    RwReal error_x;
    RwReal error_y;
    RwReal error_z;
    RwReal error_w;

    error_x = mx->x - ((RwReal)1);
    error_x = error_x * error_x + mx->y * mx->y + mx->z * mx->z;

    error_y = my->y - ((RwReal)1);
    error_y = my->x * my->x + error_y * error_y + my->z * my->z;

    error_z = mz->z - ((RwReal)1);
    error_z = error_z * error_z + (mz->x * mz->x + mz->y * mz->y);

    error_w = RwV3dDotProduct(mw, mw);

    result = error_x + error_y + error_z + error_w;

    return result;
}

void *_rwMatrixClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (RWMATRIXGLOBAL(matrixFreeList))
    {
        RwFreeListDestroy(RWMATRIXGLOBAL(matrixFreeList));
        RWMATRIXGLOBAL(matrixFreeList) = NULL;
    }

    matrixModule.numInstances--;

    return instance;
}

static RwInt32 _rwMatrixFreeListBlockSize = 256;
static RwInt32 _rwMatrixFreeListPreallocBlocks = 1;
static RwFreeList _rwMatrixFreeList;

void RwMatrixSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rwMatrixFreeListBlockSize = blockSize;
    _rwMatrixFreeListPreallocBlocks = numBlocksToPrealloc;
}

void *_rwMatrixOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    static const RwMatrixTolerance tolerance = {((RwReal)0.01), ((RwReal)0.01), ((RwReal)0.01)};

    matrixModule.globalsOffset = offset;

    RWMATRIXGLOBAL(matrixFreeList) =
        RwFreeListCreateAndPreallocateSpace(sizeof(RwMatrix), _rwMatrixFreeListBlockSize, sizeof(RwUInt32),
                                            _rwMatrixFreeListPreallocBlocks, &_rwMatrixFreeList);
    if (!RWMATRIXGLOBAL(matrixFreeList))
    {
        return NULL;
    }

    _rwMatrixSetOptimizations(rwMATRIXOPTIMIZE_IDENTITY);
    _rwMatrixSetMultFn(NULL);
    RwEngineSetMatrixTolerances(&tolerance);

    matrixModule.numInstances++;

    return instance;
}

RwBool RwEngineGetMatrixTolerances(RwMatrixTolerance *const tolerance)
{
    const RwBool result = TRUE;
    const RwMatrixTolerance *const source = &RWMATRIXGLOBAL(tolerance);

    *tolerance = *source;

    return result;
}

RwBool RwEngineSetMatrixTolerances(const RwMatrixTolerance *const tolerance)
{
    const RwBool result = TRUE;
    RwMatrixTolerance *const dest = &RWMATRIXGLOBAL(tolerance);

    *dest = *tolerance;

    return result;
}

RwMatrix *RwMatrixOptimize(RwMatrix *matrix, const RwMatrixTolerance *tolerance)
{
    RwUInt32 flags;
    RwBool MatrixIsNormal;
    RwBool MatrixIsOrthogonal;
    RwBool MatrixIsIdentity;

    if (!tolerance)
    {
        tolerance = &RWMATRIXGLOBAL(tolerance);
    }

    MatrixIsNormal = (tolerance->Normal >= _rwMatrixNormalError(matrix));
    MatrixIsOrthogonal = (tolerance->Orthogonal >= _rwMatrixOrthogonalError(matrix));
    MatrixIsIdentity = MatrixIsNormal && MatrixIsOrthogonal && (tolerance->Identity >= _rwMatrixIdentityError(matrix));

    flags = rwMatrixGetFlags(matrix);
    flags = MatrixIsNormal ? (flags | rwMATRIXTYPENORMAL) : (flags & ~rwMATRIXTYPENORMAL);
    flags = MatrixIsOrthogonal ? (flags | rwMATRIXTYPEORTHOGONAL) : (flags & ~rwMATRIXTYPEORTHOGONAL);
    flags = MatrixIsIdentity ? (flags | rwMATRIXINTERNALIDENTITY) : (flags & ~rwMATRIXINTERNALIDENTITY);
    rwMatrixSetFlags(matrix, flags);

    return matrix;
}

RwMatrix *RwMatrixUpdate(RwMatrix *matrix)
{
    rwMatrixSetFlags(matrix, rwMatrixGetFlags(matrix) & ~(rwMATRIXINTERNALIDENTITY | rwMATRIXTYPEORTHONORMAL));

    return matrix;
}

RwMatrix *RwMatrixMultiply(RwMatrix *dst, const RwMatrix *src1, const RwMatrix *src2)
{
    RwMatrixMultiplyMacro(dst, src1, src2);

    return dst;
}

RwMatrix *RwMatrixOrthoNormalize(RwMatrix *dst, const RwMatrix *src)
{
    MatrixOrthoNormalize(dst, src);

    return dst;
}

RwMatrix *RwMatrixRotateOneMinusCosineSine(RwMatrix *matrix, const RwV3d *unitAxis, RwReal oneMinusCosine, RwReal sine,
                                           RwOpCombineType combineOp)
{
    RwMatrix mRotate;
    RwMatrix mLocal;
    RwV3d vLeading;
    RwV3d vScaled;
    RwV3d vCrossed;

    vLeading.x = (((RwReal)1) - (((unitAxis->x) * (unitAxis->x))));
    vLeading.y = (((RwReal)1) - (((unitAxis->y) * (unitAxis->y))));
    vLeading.z = (((RwReal)1) - (((unitAxis->z) * (unitAxis->z))));
    RwV3dScale(&vLeading, &vLeading, oneMinusCosine);
    vCrossed.x = ((unitAxis->y) * (unitAxis->z));
    vCrossed.y = ((unitAxis->z) * (unitAxis->x));
    vCrossed.z = ((unitAxis->x) * (unitAxis->y));
    RwV3dScale(&vCrossed, &vCrossed, oneMinusCosine);
    RwV3dScale(&vScaled, unitAxis, sine);

    mRotate.right.x = (((RwReal)1) - (vLeading.x));
    mRotate.right.y = ((vCrossed.z) + (vScaled.z));
    mRotate.right.z = ((vCrossed.y) - (vScaled.y));

    mRotate.up.x = ((vCrossed.z) - (vScaled.z));
    mRotate.up.y = (((RwReal)1) - (vLeading.y));
    mRotate.up.z = ((vCrossed.x) + (vScaled.x));

    mRotate.at.x = ((vCrossed.y) + (vScaled.y));
    mRotate.at.y = ((vCrossed.x) - (vScaled.x));
    mRotate.at.z = (((RwReal)1) - (vLeading.z));

    mRotate.pos.x = ((RwReal)0);
    mRotate.pos.y = ((RwReal)0);
    mRotate.pos.z = ((RwReal)0);
    rwMatrixSetFlags(&mRotate, rwMATRIXTYPEORTHONORMAL);

    switch (combineOp)
    {
    case rwCOMBINEREPLACE:
        RwMatrixCopy(matrix, &mRotate);
        break;
    case rwCOMBINEPRECONCAT:
        RwMatrixMultiply(&mLocal, &mRotate, matrix);
        RwMatrixCopy(matrix, &mLocal);
        break;
    case rwCOMBINEPOSTCONCAT:
        RwMatrixMultiply(&mLocal, matrix, &mRotate);
        RwMatrixCopy(matrix, &mLocal);
        break;
    default:
        RWERROR((E_RW_BADPARAM, "Invalid combination type"));
        return NULL;
    }

    return matrix;
}

RwMatrix *RwMatrixRotate(RwMatrix *matrix, const RwV3d *axis, RwReal angle, RwOpCombineType combineOp)
{
    RwV3d unitAxis;
    RwReal sinVal, oneMinusCosVal;
    RwReal radians;
    RwReal recip;

    radians = angle * (rwPI / ((RwReal)180));

    {
        RwReal length2 = RwV3dDotProduct(axis, axis);
        recip = _rwInvSqrt(length2);
    }

    unitAxis.x = recip * axis->x;
    unitAxis.y = recip * axis->y;
    unitAxis.z = recip * axis->z;

    sinVal = (RwReal)sin(radians);
    oneMinusCosVal = ((RwReal)1) - (RwReal)cos(radians);

    RwMatrixRotateOneMinusCosineSine(matrix, &unitAxis, oneMinusCosVal, sinVal, combineOp);

    return matrix;
}

RwMatrix *RwMatrixInvert(RwMatrix *dst, const RwMatrix *src)
{
    if (rwMatrixGetFlags(src) & RWMATRIXGLOBAL(matrixOptimizations) & rwMATRIXINTERNALIDENTITY)
    {
        RwMatrixCopy(dst, src);
        return dst;
    }

    if (rwMatrixTestFlags(src, rwMATRIXTYPEMASK) == rwMATRIXTYPEORTHONORMAL)
    {
        MatrixInvertOrthoNormalized(dst, src);
    }
    else
    {
        MatrixInvertGeneric(dst, src);
    }

    return dst;
}

RwMatrix *RwMatrixScale(RwMatrix *matrix, const RwV3d *scale, RwOpCombineType combineOp)
{
    switch (combineOp)
    {
    case rwCOMBINEREPLACE:
        RwMatrixSetIdentityMacro(matrix);
        matrix->right.x = scale->x;
        matrix->up.y = scale->y;
        matrix->at.z = scale->z;
        break;
    case rwCOMBINEPRECONCAT:
        matrix->right.x = matrix->right.x * scale->x;
        matrix->right.y = matrix->right.y * scale->x;
        matrix->right.z = matrix->right.z * scale->x;
        matrix->up.x = matrix->up.x * scale->y;
        matrix->up.y = matrix->up.y * scale->y;
        matrix->up.z = matrix->up.z * scale->y;
        matrix->at.x = matrix->at.x * scale->z;
        matrix->at.y = matrix->at.y * scale->z;
        matrix->at.z = matrix->at.z * scale->z;
        break;
    case rwCOMBINEPOSTCONCAT:
        matrix->right.x = matrix->right.x * scale->x;
        matrix->right.y = matrix->right.y * scale->y;
        matrix->right.z = matrix->right.z * scale->z;
        matrix->up.x = matrix->up.x * scale->x;
        matrix->up.y = matrix->up.y * scale->y;
        matrix->up.z = matrix->up.z * scale->z;
        matrix->at.x = matrix->at.x * scale->x;
        matrix->at.y = matrix->at.y * scale->y;
        matrix->at.z = matrix->at.z * scale->z;
        matrix->pos.x = matrix->pos.x * scale->x;
        matrix->pos.y = matrix->pos.y * scale->y;
        matrix->pos.z = matrix->pos.z * scale->z;
        break;
    default:
        RWERROR((E_RW_BADPARAM, "Invalid combination type"));
        matrix = NULL;
        break;
    }

    rwMatrixSetFlags(matrix, rwMatrixGetFlags(matrix) & ~(rwMATRIXTYPEORTHONORMAL | rwMATRIXINTERNALIDENTITY));

    return matrix;
}

RwMatrix *RwMatrixTranslate(RwMatrix *matrix, const RwV3d *translation, RwOpCombineType combineOp)
{
    switch (combineOp)
    {
    case rwCOMBINEREPLACE:
        RwMatrixSetIdentityMacro(matrix);
        matrix->pos.x = translation->x;
        matrix->pos.y = translation->y;
        matrix->pos.z = translation->z;
        break;
    case rwCOMBINEPRECONCAT:
        matrix->pos.x +=
            translation->x * matrix->right.x + translation->y * matrix->up.x + translation->z * matrix->at.x;
        matrix->pos.y +=
            translation->x * matrix->right.y + translation->y * matrix->up.y + translation->z * matrix->at.y;
        matrix->pos.z +=
            translation->x * matrix->right.z + translation->y * matrix->up.z + translation->z * matrix->at.z;
        break;
    case rwCOMBINEPOSTCONCAT:
        matrix->pos.x = matrix->pos.x + translation->x;
        matrix->pos.y = matrix->pos.y + translation->y;
        matrix->pos.z = matrix->pos.z + translation->z;
        break;
    default:
        RWERROR((E_RW_BADPARAM, "Invalid combination type"));
        matrix = NULL;
        break;
    }

    rwMatrixSetFlags(matrix, rwMatrixGetFlags(matrix) & ~rwMATRIXINTERNALIDENTITY);

    return matrix;
}

RwMatrix *RwMatrixTransform(RwMatrix *matrix, const RwMatrix *transform, RwOpCombineType combineOp)
{
    switch (combineOp)
    {
    case rwCOMBINEREPLACE:
        RwMatrixCopy(matrix, transform);
        break;
    case rwCOMBINEPRECONCAT:
    {
        RwMatrix mTmp;

        RwMatrixMultiply(&mTmp, transform, matrix);
        RwMatrixCopy(matrix, &mTmp);
        break;
    }
    case rwCOMBINEPOSTCONCAT:
    {
        RwMatrix mTmp;

        RwMatrixMultiply(&mTmp, matrix, transform);
        RwMatrixCopy(matrix, &mTmp);
        break;
    }
    default:
        RWERROR((E_RW_BADPARAM, "Invalid combination type"));
        return NULL;
    }

    return matrix;
}

const RwMatrix *RwMatrixQueryRotate(const RwMatrix *matrix, RwV3d *unitAxis, RwReal *angle, RwV3d *center)
{
    MatrixQueryRotate(matrix, unitAxis, angle, center);

    return matrix;
}

RwBool RwMatrixDestroy(RwMatrix *matrix)
{
    RwFreeListFree(RWMATRIXGLOBAL(matrixFreeList), matrix);

    return TRUE;
}

RwMatrix *RwMatrixCreate()
{
    RwMatrix *matrix;

    matrix = (RwMatrix *)RwFreeListAlloc(RWMATRIXGLOBAL(matrixFreeList), 0);
    if (matrix)
    {
        rwMatrixInitialize(matrix, rwMATRIXTYPEORTHONORMAL);
        RwMatrixSetIdentityMacro(matrix);
    }

    return matrix;
}

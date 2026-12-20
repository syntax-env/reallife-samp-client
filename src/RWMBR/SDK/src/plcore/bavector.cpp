#include "bavector.h"
#include "baerr.h"
#include "balibtyp.h"
#include "batype.h"
#include "rwdbgerr.h"

#include <math.h>

#define RWVECTORGLOBAL(var) (RWPLUGINOFFSET(rwVectorGlobals, RwEngineInstance, vectorModule.globalsOffset)->var)

static RwModuleInfo vectorModule;

// names ours, not the original's (unconfirmed)
// The square root tables' entries, and those of each half ([1, 2) and [2, 4))
#define SQRTTABLESIZE 4096
#define SQRTTABLEHALFSIZE 2048
// One step of the top 11 mantissa bits an entry stands for, in a float's bits
#define SQRTTABLESTEP 0x1000

static void SqrtTableDestroy()
{
    if (RWVECTORGLOBAL(SqrtTab))
    {
        RwFree(RWVECTORGLOBAL(SqrtTab));
        RWVECTORGLOBAL(SqrtTab) = NULL;
    }
}

// The square root tables (_rwSqrt, _rwInvSqrt): 4096 entries indexed by the input's low exponent bit and its top 11
// mantissa bits, [2, 4) first (an even exponent) and [1, 2) after it. Each holds the result's bits with the exponent's
// bias taken off, for the caller to add half the input's exponent back.
static RwBool SqrtTableCreate()
{
    RwUInt32 i;
    RwSplitBits *SqrtTab2to4;
    RwSplitBits *SqrtTab1to2;
    RwSplitBits spIn, spOut;

    SqrtTab2to4 = (RwSplitBits *)RwMalloc(SQRTTABLESIZE * sizeof(RwSplitBits), rwMEMHINTDUR_GLOBAL);

    if (!SqrtTab2to4)
    {
        RWERROR((E_RW_NOMEM, SQRTTABLESIZE * sizeof(RwSplitBits)));
        return FALSE;
    }

    SqrtTab1to2 = &SqrtTab2to4[SQRTTABLEHALFSIZE];

    spIn.nReal = 1.0f;

    for (i = 0; i < SQRTTABLEHALFSIZE; i++)
    {
        spOut.nReal = (RwReal)sqrt(spIn.nReal);
        spOut.nInt -= 0x1FC00000;
        SqrtTab1to2[i].nInt = spOut.nInt;
        spIn.nInt += SQRTTABLESTEP;
    }

    for (i = 0; i < SQRTTABLEHALFSIZE; i++)
    {
        spOut.nReal = (RwReal)sqrt(spIn.nReal);
        spOut.nInt -= 0x20000000;
        SqrtTab2to4[i].nInt = spOut.nInt;
        spIn.nInt += SQRTTABLESTEP;
    }

    RWVECTORGLOBAL(SqrtTab) = SqrtTab2to4;

    return TRUE;
}

static void InvSqrtTableDestroy()
{
    if (RWVECTORGLOBAL(InvSqrtTab))
    {
        RwFree(RWVECTORGLOBAL(InvSqrtTab));
        RWVECTORGLOBAL(InvSqrtTab) = NULL;
    }
}

static RwBool InvSqrtTableCreate()
{
    RwUInt32 i;
    RwSplitBits *InvSqrtTab1to2;
    RwSplitBits *InvSqrtTab2to4;
    RwSplitBits spIn, spOut;

    InvSqrtTab2to4 = (RwSplitBits *)RwMalloc(SQRTTABLESIZE * sizeof(RwSplitBits), rwMEMHINTDUR_GLOBAL);

    if (!InvSqrtTab2to4)
    {
        RWERROR((E_RW_NOMEM, SQRTTABLESIZE * sizeof(RwSplitBits)));
        return FALSE;
    }

    InvSqrtTab1to2 = &InvSqrtTab2to4[SQRTTABLEHALFSIZE];

    spIn.nReal = 1.0f;

    for (i = 0; i < SQRTTABLEHALFSIZE; i++)
    {
        spOut.nReal = (RwReal)(1.0f / sqrt(spIn.nReal));
        spOut.nInt -= 0x20000000;
        InvSqrtTab1to2[i].nInt = spOut.nInt;
        spIn.nInt += SQRTTABLESTEP;
    }

    for (i = 0; i < SQRTTABLEHALFSIZE; i++)
    {
        spOut.nReal = (RwReal)(1.0f / sqrt(spIn.nReal));
        spOut.nInt -= 0x1FC00000;
        InvSqrtTab2to4[i].nInt = spOut.nInt;
        spIn.nInt += SQRTTABLESTEP;
    }

    RWVECTORGLOBAL(InvSqrtTab) = InvSqrtTab2to4;

    return TRUE;
}

static RwV3d *VectorMultPoints(RwV3d *pointsOut, const RwV3d *pointsIn, RwInt32 numPoints, const RwMatrix *matrix)
{
    RwV3d *cachedOut = pointsOut;

    while (numPoints-- > 0)
    {
        RwReal scale;
        RwReal imageX, imageY, imageZ;

        scale = pointsIn->x;
        imageX = ((scale) * (matrix->right.x));
        imageY = ((scale) * (matrix->right.y));
        imageZ = ((scale) * (matrix->right.z));

        scale = pointsIn->y;
        imageX = ((imageX) + ((scale) * (matrix->up.x)));
        imageY = ((imageY) + ((scale) * (matrix->up.y)));
        imageZ = ((imageZ) + ((scale) * (matrix->up.z)));

        scale = pointsIn->z;
        imageX = ((imageX) + ((scale) * (matrix->at.x)));
        imageY = ((imageY) + ((scale) * (matrix->at.y)));
        imageZ = ((imageZ) + ((scale) * (matrix->at.z)));

        pointsOut->x = ((imageX) + (matrix->pos.x));
        pointsOut->y = ((imageY) + (matrix->pos.y));
        pointsOut->z = ((imageZ) + (matrix->pos.z));

        pointsIn++;
        pointsOut++;
    }

    return cachedOut;
}

static RwV3d *VectorMultPoint(RwV3d *pointOut, const RwV3d *pointIn, const RwMatrix *matrix)
{
    RwReal scale;
    RwReal imageX;
    RwReal imageY;
    RwReal imageZ;

    scale = pointIn->x;
    imageX = ((scale) * (matrix->right.x));
    imageY = ((scale) * (matrix->right.y));
    imageZ = ((scale) * (matrix->right.z));

    scale = pointIn->y;
    imageX = ((imageX) + ((scale) * (matrix->up.x)));
    imageY = ((imageY) + ((scale) * (matrix->up.y)));
    imageZ = ((imageZ) + ((scale) * (matrix->up.z)));

    scale = pointIn->z;
    imageX = ((imageX) + ((scale) * (matrix->at.x)));
    imageY = ((imageY) + ((scale) * (matrix->at.y)));
    imageZ = ((imageZ) + ((scale) * (matrix->at.z)));

    pointOut->x = ((imageX) + (matrix->pos.x));
    pointOut->y = ((imageY) + (matrix->pos.y));
    pointOut->z = ((imageZ) + (matrix->pos.z));

    return pointOut;
}

static RwV3d *VectorMultVectors(RwV3d *pointsOut, const RwV3d *pointsIn, RwInt32 numPoints, const RwMatrix *matrix)
{
    RwV3d *cachedOut = pointsOut;

    while (numPoints-- > 0)
    {
        RwReal scale;
        RwReal imageX, imageY, imageZ;

        scale = pointsIn->x;
        imageX = ((scale) * (matrix->right.x));
        imageY = ((scale) * (matrix->right.y));
        imageZ = ((scale) * (matrix->right.z));

        scale = pointsIn->y;
        imageX = ((imageX) + ((scale) * (matrix->up.x)));
        imageY = ((imageY) + ((scale) * (matrix->up.y)));
        imageZ = ((imageZ) + ((scale) * (matrix->up.z)));

        scale = pointsIn->z;

        pointsOut->x = (((scale) * (matrix->at.x)) + (imageX));
        pointsOut->y = (((scale) * (matrix->at.y)) + (imageY));
        pointsOut->z = (((scale) * (matrix->at.z)) + (imageZ));

        pointsIn++;
        pointsOut++;
    }

    return cachedOut;
}

static RwV3d *VectorMultVector(RwV3d *pointOut, const RwV3d *pointIn, const RwMatrix *matrix)
{
    RwReal scale;
    RwReal imageX;
    RwReal imageY;
    RwReal imageZ;

    scale = pointIn->x;
    imageX = ((scale) * (matrix->right.x));
    imageY = ((scale) * (matrix->right.y));
    imageZ = ((scale) * (matrix->right.z));

    scale = pointIn->y;
    imageX = ((imageX) + ((scale) * (matrix->up.x)));
    imageY = ((imageY) + ((scale) * (matrix->up.y)));
    imageZ = ((imageZ) + ((scale) * (matrix->up.z)));

    scale = pointIn->z;

    pointOut->x = (((scale) * (matrix->at.x)) + (imageX));
    pointOut->y = (((scale) * (matrix->at.y)) + (imageY));
    pointOut->z = (((scale) * (matrix->at.z)) + (imageZ));

    return pointOut;
}

RwBool _rwVectorSetMultFn(rwVectorMultFn multPoint, rwVectorsMultFn multPoints, rwVectorMultFn multVector,
                          rwVectorsMultFn multVectors)
{
    if (!multPoint)
    {
        multPoint = VectorMultPoint;
    }
    if (!multPoints)
    {
        multPoints = VectorMultPoints;
    }
    if (!multVector)
    {
        multVector = VectorMultVector;
    }
    if (!multVectors)
    {
        multVectors = VectorMultVectors;
    }

    RWVECTORGLOBAL(multPoint) = multPoint;
    RWVECTORGLOBAL(multPoints) = multPoints;
    RWVECTORGLOBAL(multVector) = multVector;
    RWVECTORGLOBAL(multVectors) = multVectors;

    return TRUE;
}

RwReal _rwV3dNormalize(RwV3d *out, const RwV3d *in)
{
    RwReal recip;

    {
        RwReal length2 = RwV3dDotProduct(in, in);
        recip = _rwInvSqrt(length2);
    }

    RwV3dScale(out, in, recip);

    return recip;
}

RwReal RwV3dNormalize(RwV3d *out, const RwV3d *in)
{
    RwReal length = 0.0f;

    {
        RwReal length2 = RwV3dDotProduct(in, in), recip;
        {
            RwReal _tmp = length2;
            length = _rwSqrt(_tmp);
            recip = _rwInvSqrt(_tmp);
        }
        RwV3dScale(out, in, recip);
    }

    if (!(length > 0))
    {
        RWERROR((E_RW_ZEROLENGTH));
    }

    return length;
}

RwReal RwV3dLength(const RwV3d *in)
{
    RwReal length = 0.0f;

    length = _rwSqrt(RwV3dDotProduct(in, in));

    return length;
}

RwReal _rwSqrt(const RwReal num)
{
    RwSplitBits result;

    result.nReal = num;

    if (result.nInt)
    {
        const RwSplitBits *const SqrtTab = RWVECTORGLOBAL(SqrtTab);

        result.nInt += 1 << 11;
        result.nInt = SqrtTab[(result.nUInt & 0xFFF000UL) >> 12].nInt + ((result.nUInt >> 1) & 0x3FC00000);
    }
    else
    {
        return 0.0f;
    }

    return result.nReal;
}

RwReal _rwInvSqrt(const RwReal num)
{
    RwSplitBits result;

    result.nReal = num;

    if (result.nInt)
    {
        const RwSplitBits *const InvSqrtTab = RWVECTORGLOBAL(InvSqrtTab);

        result.nInt += 1 << 11;
        result.nInt = InvSqrtTab[(result.nUInt & 0xFFF000UL) >> 12].nInt + ((~result.nUInt >> 1) & 0x3FC00000);
    }
    else
    {
        return 0.0f;
    }

    return result.nReal;
}

RwReal RwV2dLength(const RwV2d *in)
{
    RwReal length = 0.0f;

    length = _rwSqrt(in->x * in->x + in->y * in->y);

    return length;
}

RwReal RwV2dNormalize(RwV2d *out, const RwV2d *in)
{
    RwReal length = 0.0f;

    {
        RwReal length2 = in->x * in->x + in->y * in->y, recip;
        {
            RwReal _tmp = length2;
            length = _rwSqrt(_tmp);
            recip = _rwInvSqrt(_tmp);
        }
        out->x = in->x * recip;
        out->y = in->y * recip;
    }

    if (!(length > 0))
    {
        RWERROR((E_RW_ZEROLENGTH));
    }

    return length;
}

RwV3d *RwV3dTransformPoint(RwV3d *pointOut, const RwV3d *pointIn, const RwMatrix *matrix)
{
    {
        const RwV3d *__pntsIn = pointIn;
        const RwMatrix *__matrix = matrix;
        RWVECTORGLOBAL(multPoint)(pointOut, __pntsIn, __matrix);
    }

    return pointOut;
}

RwV3d *RwV3dTransformPoints(RwV3d *pointsOut, const RwV3d *pointsIn, RwInt32 numPoints, const RwMatrix *matrix)
{
    {
        const RwV3d *__pntsIn = pointsIn;
        const RwMatrix *__matrix = matrix;
        RWVECTORGLOBAL(multPoints)(pointsOut, __pntsIn, numPoints, __matrix);
    }

    return pointsOut;
}

RwV3d *RwV3dTransformVector(RwV3d *vectorOut, const RwV3d *vectorIn, const RwMatrix *matrix)
{
    {
        const RwV3d *__vecsIn = vectorIn;
        const RwMatrix *__matrix = matrix;
        RWVECTORGLOBAL(multVector)(vectorOut, __vecsIn, __matrix);
    }

    return vectorOut;
}

RwV3d *RwV3dTransformVectors(RwV3d *vectorsOut, const RwV3d *vectorsIn, RwInt32 numPoints, const RwMatrix *matrix)
{
    {
        const RwV3d *__vecsIn = vectorsIn;
        const RwMatrix *__matrix = matrix;
        RWVECTORGLOBAL(multVectors)(vectorsOut, __vecsIn, numPoints, __matrix);
    }

    return vectorsOut;
}

void *_rwVectorClose(void *instance, RwInt32 offset, RwInt32 size)
{
    InvSqrtTableDestroy();
    SqrtTableDestroy();

    vectorModule.numInstances--;

    return instance;
}

void *_rwVectorOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    vectorModule.globalsOffset = offset;

    _rwVectorSetMultFn(NULL, NULL, NULL, NULL);

    if (!SqrtTableCreate())
    {
        return NULL;
    }

    if (!InvSqrtTableCreate())
    {
        return NULL;
    }

    vectorModule.numInstances++;

    return instance;
}

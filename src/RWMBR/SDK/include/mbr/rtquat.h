#pragma once

#include "../../os/mbr/ostypes.h"
#include "../../src/plcore/batypes.h"

typedef struct RtQuat RtQuat;

struct RtQuat
{
    RwV3d imag;
    RwReal real;
};

#include "../../src/plcore/bamatrix.h"

// RenderWare's (macros, not in the DWARF); the bodies are RenderWare 3.7's, which the code matches term by term
#define RtQuatModulusSquaredMacro(q) ((q)->real * (q)->real + RwV3dDotProduct(&(q)->imag, &(q)->imag))

#define RtQuatConvertToMatrixMacro(qpQuat, mpMatrix) \
    { \
        RwReal rS; \
        RwV3d rV; \
        RwV3d square; \
        RwV3d cross; \
        RwV3d rW; \
\
        rS = ((RwReal)2) / RtQuatModulusSquaredMacro((qpQuat)); \
\
        RwV3dScale(&rV, &(qpQuat)->imag, rS); \
        RwV3dScale(&rW, &rV, (qpQuat)->real); \
\
        square.x = (qpQuat)->imag.x * rV.x; \
        square.y = (qpQuat)->imag.y * rV.y; \
        square.z = (qpQuat)->imag.z * rV.z; \
\
        cross.x = (qpQuat)->imag.y * rV.z; \
        cross.y = (qpQuat)->imag.z * rV.x; \
        cross.z = (qpQuat)->imag.x * rV.y; \
\
        (mpMatrix)->right.x = ((RwReal)1) - (square.y + square.z); \
        (mpMatrix)->right.y = cross.z + rW.z; \
        (mpMatrix)->right.z = cross.y - rW.y; \
\
        (mpMatrix)->up.x = cross.z - rW.z; \
        (mpMatrix)->up.y = ((RwReal)1) - (square.z + square.x); \
        (mpMatrix)->up.z = cross.x + rW.x; \
\
        (mpMatrix)->at.x = cross.y + rW.y; \
        (mpMatrix)->at.y = cross.x - rW.x; \
        (mpMatrix)->at.z = ((RwReal)1) - (square.x + square.y); \
\
        (mpMatrix)->pos.x = ((RwReal)0); \
        (mpMatrix)->pos.y = ((RwReal)0); \
        (mpMatrix)->pos.z = ((RwReal)0); \
\
        rwMatrixSetFlags((mpMatrix), (rwMATRIXTYPEORTHOGONAL & ~rwMATRIXINTERNALIDENTITY)); \
    }

#define RtQuatConvertToMatrix(qpQuat, mpMatrix) RtQuatConvertToMatrixMacro(qpQuat, mpMatrix)

#define RtQuatUnitConvertToMatrixMacro(qpQuat, mpMatrix) \
    { \
        const RwReal x = (qpQuat)->imag.x; \
        const RwReal y = (qpQuat)->imag.y; \
        const RwReal z = (qpQuat)->imag.z; \
        const RwReal w = (qpQuat)->real; \
        RwV3d square; \
        RwV3d cross; \
        RwV3d wimag; \
\
        square.x = x * x; \
        square.y = y * y; \
        square.z = z * z; \
\
        cross.x = y * z; \
        cross.y = z * x; \
        cross.z = x * y; \
\
        wimag.x = w * x; \
        wimag.y = w * y; \
        wimag.z = w * z; \
\
        (mpMatrix)->right.x = 1 - 2 * (square.y + square.z); \
        (mpMatrix)->right.y = 2 * (cross.z + wimag.z); \
        (mpMatrix)->right.z = 2 * (cross.y - wimag.y); \
\
        (mpMatrix)->up.x = 2 * (cross.z - wimag.z); \
        (mpMatrix)->up.y = 1 - 2 * (square.x + square.z); \
        (mpMatrix)->up.z = 2 * (cross.x + wimag.x); \
\
        (mpMatrix)->at.x = 2 * (cross.y + wimag.y); \
        (mpMatrix)->at.y = 2 * (cross.x - wimag.x); \
        (mpMatrix)->at.z = 1 - 2 * (square.x + square.y); \
\
        (mpMatrix)->pos.x = 0; \
        (mpMatrix)->pos.y = 0; \
        (mpMatrix)->pos.z = 0; \
\
        rwMatrixSetFlags((mpMatrix), rwMATRIXTYPEORTHONORMAL & ~rwMATRIXINTERNALIDENTITY); \
    }

#define RtQuatUnitConvertToMatrix(qpQuat, mpMatrix) RtQuatUnitConvertToMatrixMacro(qpQuat, mpMatrix)

RwBool RtQuatConvertFromMatrix(RtQuat *const qpQuat, const RwMatrix *const mpMatrix);
RtQuat *RtQuatRotate(RtQuat *quat, const RwV3d *axis, RwReal angle, RwOpCombineType combineOp);
const RtQuat *RtQuatQueryRotate(const RtQuat *quat, RwV3d *unitAxis, RwReal *angle);
RwV3d *RtQuatTransformVectors(RwV3d *vectorsOut, const RwV3d *vectorsIn, const RwInt32 numPoints, const RtQuat *quat);
RwReal RtQuatModulus(RtQuat *q);

#define RtQuatReciprocalMacro(result, src) \
    { \
        RwReal val = RtQuatModulusSquaredMacro(src); \
\
        if (val > (RwReal)0) \
        { \
            val = ((RwReal)1) / val; \
            (result)->real = (src)->real * val; \
            val = -val; \
            RwV3dScale(&(result)->imag, &(src)->imag, val); \
        } \
    }

#define RtQuatReciprocal(result, src) RtQuatReciprocalMacro(result, src)

// assumes the result is neither operand
#define RtQuatMultiplyMacro(qpResult, qpQ1, qpQ2) \
    { \
        (qpResult)->real = (qpQ1)->real * (qpQ2)->real - RwV3dDotProduct(&(qpQ1)->imag, &(qpQ2)->imag); \
        RwV3dCrossProduct(&(qpResult)->imag, &(qpQ1)->imag, &(qpQ2)->imag); \
        RwV3dIncrementScaledMacro(&(qpResult)->imag, &(qpQ2)->imag, (qpQ1)->real); \
        RwV3dIncrementScaledMacro(&(qpResult)->imag, &(qpQ1)->imag, (qpQ2)->real); \
    }

#define RtQuatMultiply(result, q1, q2) RtQuatMultiplyMacro(result, q1, q2)

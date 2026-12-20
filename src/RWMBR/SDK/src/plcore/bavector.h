#pragma once

#include "../../os/mbr/ostypes.h"
#include "bamatrix.h"
#include "batypes.h"

typedef RwV3d *(*rwVectorMultFn)(RwV3d *, const RwV3d *, const RwMatrix *);

typedef RwV3d *(*rwVectorsMultFn)(RwV3d *, const RwV3d *, RwInt32, const RwMatrix *);

typedef struct rwVectorGlobals rwVectorGlobals;

struct rwVectorGlobals
{
    RwSplitBits *SqrtTab;
    RwSplitBits *InvSqrtTab;
    rwVectorMultFn multPoint;
    rwVectorsMultFn multPoints;
    rwVectorMultFn multVector;
    rwVectorsMultFn multVectors;
};

RwBool _rwVectorSetMultFn(rwVectorMultFn multPoint, rwVectorsMultFn multPoints, rwVectorMultFn multVector,
                          rwVectorsMultFn multVectors);
RwReal _rwV3dNormalize(RwV3d *out, const RwV3d *in);
RwReal RwV3dNormalize(RwV3d *out, const RwV3d *in);
RwReal RwV3dLength(const RwV3d *in);
RwReal _rwSqrt(const RwReal num);
RwReal _rwInvSqrt(const RwReal num);
RwReal RwV2dLength(const RwV2d *in);
RwReal RwV2dNormalize(RwV2d *out, const RwV2d *in);
RwV3d *RwV3dTransformPoint(RwV3d *pointOut, const RwV3d *pointIn, const RwMatrix *matrix);
RwV3d *RwV3dTransformPoints(RwV3d *pointsOut, const RwV3d *pointsIn, RwInt32 numPoints, const RwMatrix *matrix);
RwV3d *RwV3dTransformVector(RwV3d *vectorOut, const RwV3d *vectorIn, const RwMatrix *matrix);
RwV3d *RwV3dTransformVectors(RwV3d *vectorsOut, const RwV3d *vectorsIn, RwInt32 numPoints, const RwMatrix *matrix);
void *_rwVectorClose(void *instance, RwInt32 offset, RwInt32 size);
void *_rwVectorOpen(void *instance, RwInt32 offset, RwInt32 size);

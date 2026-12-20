#pragma once

#include "../../os/mbr/ostypes.h"
#include "bamemory.h"
#include "batypes.h"

struct RwMatrixTag;

enum RwOpCombineType
{
    rwCOMBINEREPLACE,
    rwCOMBINEPRECONCAT,
    rwCOMBINEPOSTCONCAT,
    rwOPCOMBINETYPEFORCEENUMSIZEINT = 2147483647,
};

typedef RwOpCombineType RwOpCombineType;

enum RwMatrixType
{
    rwMATRIXTYPENORMAL = 1,
    rwMATRIXTYPEORTHOGONAL,
    rwMATRIXTYPEORTHONORMAL,
    rwMATRIXTYPEMASK = 3,
    rwMATRIXTYPEFORCEENUMSIZEINT = 2147483647,
};

enum RwMatrixFlag
{
    rwMATRIXINTERNALIDENTITY = 131072,
    rwMATRIXFLAGFORCEENUMSIZEINT = 2147483647,
};

enum RwMatrixOptimizations
{
    rwMATRIXOPTIMIZE_IDENTITY = 131072,
    rwMATRIXOPTIMIZATIONSFORCEENUMSIZEINT = 2147483647,
};

struct RwMatrixTag
{
    RwV3d right;
    RwUInt32 flags;
    RwV3d up;
    RwUInt32 pad1;
    RwV3d at;
    RwUInt32 pad2;
    RwV3d pos;
    RwUInt32 pad3;
};

typedef struct RwMatrixTag RwMatrix;

// RenderWare's (macros, not in the DWARF)
#define RwMatrixGetRight(matrix) (&(matrix)->right)
#define RwMatrixGetUp(matrix) (&(matrix)->up)
#define RwMatrixGetAt(matrix) (&(matrix)->at)
#define RwMatrixGetPos(matrix) (&(matrix)->pos)
#define rwMatrixGetFlags(m) ((m)->flags)
#define rwMatrixTestFlags(m, flagsbit) ((m)->flags & (flagsbit))
#define rwMatrixSetFlags(m, flagsbit) ((m)->flags = (flagsbit))
#define RwMatrixSetIdentityMacro(m) \
    { \
        (m)->right.x = (m)->up.y = (m)->at.z = (RwReal)((1.0)); \
        (m)->right.y = (m)->right.z = (m)->up.x = (RwReal)((0.0)); \
        (m)->up.z = (m)->at.x = (m)->at.y = (RwReal)((0.0)); \
        (m)->pos.x = (m)->pos.y = (m)->pos.z = (RwReal)((0.0)); \
        rwMatrixSetFlags((m), rwMatrixGetFlags(m) | (rwMATRIXINTERNALIDENTITY | rwMATRIXTYPEORTHONORMAL)); \
    }

typedef void (*rwMatrixMultFn)(RwMatrix *, const RwMatrix *, const RwMatrix *);

typedef struct RwMatrixTolerance RwMatrixTolerance;

struct RwMatrixTolerance
{
    RwReal Normal;
    RwReal Orthogonal;
    RwReal Identity;
};

typedef struct rwMatrixGlobals rwMatrixGlobals;

struct rwMatrixGlobals
{
    RwFreeList *matrixFreeList;
    RwInt32 matrixOptimizations;
    rwMatrixMultFn multMatrix;
    RwMatrixTolerance tolerance;
};

// functions (defined in bamatrix.cpp)
RwBool _rwMatrixSetMultFn(rwMatrixMultFn multMat);

RwBool _rwMatrixSetOptimizations(RwInt32 optimizeFlags);

RwReal _rwMatrixDeterminant(const RwMatrix *matrix);

RwReal _rwMatrixOrthogonalError(const RwMatrix *matrix);

RwReal _rwMatrixNormalError(const RwMatrix *matrix);

RwReal _rwMatrixIdentityError(const RwMatrix *matrix);

void *_rwMatrixClose(void *instance, RwInt32 offset, RwInt32 size);

// static RwInt32 _rwMatrixFreeListBlockSize;

// static RwInt32 _rwMatrixFreeListPreallocBlocks;

// static RwFreeList _rwMatrixFreeList;

void RwMatrixSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);

void *_rwMatrixOpen(void *instance, RwInt32 offset, RwInt32 size);

RwBool RwEngineGetMatrixTolerances(RwMatrixTolerance *const tolerance);

RwBool RwEngineSetMatrixTolerances(const RwMatrixTolerance *const tolerance);

RwMatrix *RwMatrixOptimize(RwMatrix *matrix, const RwMatrixTolerance *tolerance);

RwMatrix *RwMatrixUpdate(RwMatrix *matrix);

RwMatrix *RwMatrixMultiply(RwMatrix *dst, const RwMatrix *src1, const RwMatrix *src2);

RwMatrix *RwMatrixOrthoNormalize(RwMatrix *dst, const RwMatrix *src);

RwMatrix *RwMatrixRotateOneMinusCosineSine(RwMatrix *matrix, const RwV3d *unitAxis, RwReal oneMinusCosine, RwReal sine,
                                           RwOpCombineType combineOp);

RwMatrix *RwMatrixRotate(RwMatrix *matrix, const RwV3d *axis, RwReal angle, RwOpCombineType combineOp);

RwMatrix *RwMatrixInvert(RwMatrix *dst, const RwMatrix *src);

RwMatrix *RwMatrixScale(RwMatrix *matrix, const RwV3d *scale, RwOpCombineType combineOp);

RwMatrix *RwMatrixTranslate(RwMatrix *matrix, const RwV3d *translation, RwOpCombineType combineOp);

RwMatrix *RwMatrixTransform(RwMatrix *matrix, const RwMatrix *transform, RwOpCombineType combineOp);

const RwMatrix *RwMatrixQueryRotate(const RwMatrix *matrix, RwV3d *unitAxis, RwReal *angle, RwV3d *center);

RwBool RwMatrixDestroy(RwMatrix *matrix);

RwMatrix *RwMatrixCreate();

#define RwMatrixCopy(_target, _source) (*(_target) = *(_source))

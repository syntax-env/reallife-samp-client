#pragma once

#include "../../os/mbr/ostypes.h"
#include "../../src/plcore/batypes.h"
#include "../../include/mbr/rtquat.h"
#include "../../src/plcore/bamatrix.h"
#include "../../src/plcore/bamath.h"

// RenderWare's (not in the DWARF): RtSlerp::matRefMask's bits, which matrices the slerp references rather than
// copies. Macros: rtslerp.cpp names two of them, and its compile unit has no enum for them (an enum would be there)
#define rtSLERPREFNONE 0
#define rtSLERPREFSTARTMAT 1
#define rtSLERPREFENDMAT 2
#define rtSLERPREFALL (rtSLERPREFSTARTMAT | rtSLERPREFENDMAT)

typedef struct RtSlerp RtSlerp;

struct RtSlerp
{
    RwInt32 matRefMask;
    RwMatrix *startMat;
    RwMatrix *endMat;
    RwV3d axis;
    RwReal angle;
    RwBool useLerp;
};

typedef struct RtQuatSlerpCache RtQuatSlerpCache;

struct RtQuatSlerpCache
{
    RtQuat raFrom;
    RtQuat raTo;
    RwReal omega;
    RwBool nearlyZeroOm;
};

typedef struct RtQuatSlerpArgandCache RtQuatSlerpArgandCache;

struct RtQuatSlerpArgandCache
{
    RtQuat logTo;
    RtQuat logBase;
};

RtSlerp *RtSlerpCreate(RwInt32 nMatRefMask);
RtSlerp *RtSlerpInitialize(RtSlerp *spSlerp, RwMatrix *mpMat1, RwMatrix *mpMat2);
void RtSlerpDestroy(RtSlerp *spSlerp);
RwMatrix *RtSlerpGetMatrix(RtSlerp *spSlerp, RwMatrix *mpResultMat, RwReal nDelta);
RtSlerp *RtSlerpSetLerp(RtSlerp *spSlerp, RwBool useLerp);
void RtQuatSetupSlerpCache(RtQuat *qpFrom, RtQuat *qpTo, RtQuatSlerpCache *sCache);
void RtQuatSetupSlerpArgandCache(RtQuat *qpFrom, RtQuat *qpTo, RtQuatSlerpArgandCache *sArgandCache);

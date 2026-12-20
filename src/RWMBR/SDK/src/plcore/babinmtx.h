#pragma once

#include "../../os/mbr/ostypes.h"
#include "batypes.h"
#include "bamatrix.h"
#include "bastream.h"

typedef struct rwStreamMatrix RwMatrixChunkInfo;

typedef struct rwStreamMatrix rwStreamMatrix;

struct rwStreamMatrix
{
    RwV3d right;
    RwV3d up;
    RwV3d at;
    RwV3d pos;
    RwInt32 type;
};

// defined in babinmtx.cpp
RwUInt32 RwMatrixStreamGetSize(const RwMatrix *matrix);
const RwMatrix *RwMatrixStreamWrite(const RwMatrix *matrix, RwStream *stream);
RwMatrixChunkInfo *RwMatrixChunkInfoRead(RwStream *stream, RwMatrixChunkInfo *matrixChunkInfo, RwInt32 *bytesRead);
RwMatrix *RwMatrixStreamRead(RwStream *stream, RwMatrix *matrix);

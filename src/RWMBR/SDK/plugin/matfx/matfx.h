#pragma once

#include "../../src/plcore/balibtyp.h"
#include "../../src/plcore/bamemory.h"

enum RpMatFXMaterialFlags
{
    rpMATFXEFFECTNULL,
    rpMATFXEFFECTBUMPMAP,
    rpMATFXEFFECTENVMAP,
    rpMATFXEFFECTBUMPENVMAP,
    rpMATFXEFFECTDUAL,
    rpMATFXEFFECTUVTRANSFORM,
    rpMATFXEFFECTDUALUVTRANSFORM,
    rpMATFXEFFECTMAX,
    rpMATFXNUMEFFECTS = 6,
    rpMATFXFORCEENUMSIZEINT = 2147483647,
};

typedef RpMatFXMaterialFlags RpMatFXMaterialFlags;

typedef struct RwMatFXInfo RwMatFXInfo;

struct RwMatFXInfo
{
    RwModuleInfo Module;
    RwFreeList *MaterialData;
};

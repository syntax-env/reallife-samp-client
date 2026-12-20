#pragma once

#include "../../../../driver/mbr/drvmodel.h"
#include "../../../plcore/bacolor.h"
#include "../../../plcore/batypes.h"

typedef struct RxObjSpace3DVertex RxObjSpace3DVertex;

struct RxObjSpace3DVertex
{
    RwV3d position;
    RwV3d normal;
    RwRGBA color;
    RwTexCoords texCoords;
};

typedef RxObjSpace3DVertex RxObjSpace3DLitVertex;

typedef RxObjSpace3DLitVertex RwIm3DVertex;

typedef RwIm2DVertex RxScrSpace2DVertex;

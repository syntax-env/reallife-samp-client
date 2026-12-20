#pragma once

#include "plcore/batypes.h"
#include "../os/mbr/ostypes.h"

typedef struct RwBBox RwBBox;

struct RwBBox
{
    RwV3d sup;
    RwV3d inf;
};

// functions (defined in babbox.cpp)
RwBBox *RwBBoxCalculate(RwBBox *boundBox, const RwV3d *verts, RwInt32 numVerts);

RwBBox *RwBBoxInitialize(RwBBox *boundBox, const RwV3d *vertex);

RwBBox *RwBBoxAddPoint(RwBBox *boundBox, const RwV3d *vertex);

RwBool RwBBoxContainsPoint(const RwBBox *boundBox, const RwV3d *vertex);

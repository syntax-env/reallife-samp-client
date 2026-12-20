#pragma once

#include "../os/mbr/ostypes.h"
#include "bamateri.h"
#include "../src/plcore/bastream.h"

typedef struct RpMaterialList RpMaterialList;

struct RpMaterialList
{
    RpMaterial **materials;
    RwInt32 numMaterials;
    RwInt32 space;
};

// functions (defined in bamatlst.cpp)
RpMaterialList *_rpMaterialListDeinitialize(RpMaterialList *matList);

RpMaterialList *_rpMaterialListInitialize(RpMaterialList *matList);

RpMaterial **_rpMaterialListAlloc(RwUInt32 count);

RpMaterialList *_rpMaterialListCopy(RpMaterialList *matListOut, const RpMaterialList *matListIn);

RpMaterial *_rpMaterialListGetMaterial(const RpMaterialList *matList, RwInt32 matIndex);

RpMaterialList *_rpMaterialListSetSize(RpMaterialList *matList, RwInt32 size);

RwInt32 _rpMaterialListAppendMaterial(RpMaterialList *matList, RpMaterial *material);

RwInt32 _rpMaterialListFindMaterialIndex(const RpMaterialList *matList, const RpMaterial *material);

static RwUInt32 MaterialListStreamGetSizeActual(const RpMaterialList *matList);

RwUInt32 _rpMaterialListStreamGetSize(const RpMaterialList *matList);

const RpMaterialList *_rpMaterialListStreamWrite(const RpMaterialList *matList, RwStream *stream);

RpMaterialList *_rpMaterialListStreamRead(RwStream *stream, RpMaterialList *matList);

#pragma once

#include "../os/mbr/ostypes.h"
#include "../src/babbox.h"
#include "../src/pipe/p2/p2core.h"
#include "../src/plcore/bacolor.h"
#include "../src/plcore/baresour.h"
#include "../src/plcore/batypes.h"
#include "bamesh.h"
#include "../src/plcore/batkreg.h"

typedef struct RpVertexNormal RpVertexNormal;

struct RpVertexNormal
{
    RwInt8 x;
    RwInt8 y;
    RwInt8 z;
    RwUInt8 pad;
};

typedef struct RpPolygon RpPolygon;

struct RpPolygon
{
    RwUInt16 matIndex;
    RwUInt16 vertIndex[3];
};

typedef struct RpWorldSector RpWorldSector;

struct RpWorldSector
{
    RwInt32 type;
    RpPolygon *polygons;
    RwV3d *vertices;
    RpVertexNormal *normals;
    RwTexCoords *texCoords[rwMAXTEXTURECOORDS];
    RwRGBA *preLitLum;
    RwResEntry *repEntry;
    RwLinkList collAtomicsInWorldSector;
    RwLinkList noCollAtomicsInWorldSector;
    RwLinkList lightsInWorldSector;
    RwBBox boundingBox;
    RwBBox tightBoundingBox;
    RpMeshHeader *mesh;
    RxPipeline *pipeline;
    RwUInt16 matListWindowBase;
    RwUInt16 numVertices;
    RwUInt16 numPolygons;
    RwUInt16 pad;
};

// RenderWare's (macros, not in the DWARF)
#define rwSECTORATOMIC -1

typedef RpWorldSector *(*RpWorldSectorCallBack)(RpWorldSector *, void *);

typedef struct RpSector RpSector;

struct RpSector
{
    RwInt32 type;
};

typedef struct RpPlaneSector RpPlaneSector;

struct RpPlaneSector
{
    RwInt32 type;
    RwReal value;
    RpSector *leftSubTree;
    RpSector *rightSubTree;
    RwReal leftValue;
    RwReal rightValue;
};

// functions (defined in basector.cpp)
extern "C" RwPluginRegistry sectorTKList;

void *_rpSectorOpen(void *instance, RwInt32 offset, RwInt32 size);

void *_rpSectorClose(void *instance, RwInt32 offset, RwInt32 size);

RwInt32 RpWorldSectorGetNumVertices(const RpWorldSector *sector);

RwInt32 RpWorldSectorGetNumPolygons(const RpWorldSector *sector);

RpWorldSector *RpWorldSectorRender(RpWorldSector *sector);

const RpWorldSector *RpWorldSectorForAllMeshes(const RpWorldSector *sector, RpMeshCallBack fpCallBack, void *pData);

RwInt32 RpWorldSectorRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                                    RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);

RwInt32 RpWorldSectorRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                          RwPluginDataChunkWriteCallBack writeCB,
                                          RwPluginDataChunkGetSizeCallBack getSizeCB);

RwInt32 RpWorldSectorSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB);

RwInt32 RpWorldSectorSetStreamRightsCallBack(RwUInt32 pluginID, RwPluginDataChunkRightsCallBack rightsCB);

RwInt32 RpWorldSectorGetPluginOffset(RwUInt32 pluginID);

RwBool RpWorldSectorValidatePlugins(const RpWorldSector *sector);

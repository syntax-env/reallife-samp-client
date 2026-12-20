#pragma once

#include "../../../OSWrapper/arch64define.h"
#include "../os/mbr/ostypes.h"
#include "../src/plcore/bacolor.h"
#include "../src/plcore/baresour.h"
#include "../src/plcore/batype.h"
#include "../src/plcore/batypes.h"
#include "bamatlst.h"
#include "bamesh.h"
#include "../src/plcore/bamatrix.h"
#include "../src/plcore/bastream.h"
#include "../src/plcore/batkreg.h"
#include "bamateri.h"

enum RpGeometryFlag
{
    rpGEOMETRYTRISTRIP = 1,
    rpGEOMETRYPOSITIONS,
    rpGEOMETRYTEXTURED = 4,
    rpGEOMETRYPRELIT = 8,
    rpGEOMETRYNORMALS = 16,
    rpGEOMETRYLIGHT = 32,
    rpGEOMETRYMODULATEMATERIALCOLOR = 64,
    rpGEOMETRYTEXTURED2 = 128,
    rpGEOMETRYPRELIT2 = 512,
    rpGEOMETRYISLOD = 1024,
    rpGEOMETRYHASLOD = 2048,
    rpGEOMETRYNATIVE = 16777216,
    rpGEOMETRYNATIVEINSTANCE = 33554432,
    rpGEOMETRYFLAGSMASK = 4095,
    rpGEOMETRYNATIVEFLAGSMASK = 251658240,
    rpGEOMETRYFLAGFORCEENUMSIZEINT = 2147483647,
};

typedef RpGeometryFlag RpGeometryFlag;

enum RpGeometryLockMode
{
    rpGEOMETRYLOCKPOLYGONS = 1,
    rpGEOMETRYLOCKVERTICES,
    rpGEOMETRYLOCKNORMALS = 4,
    rpGEOMETRYLOCKPRELIGHT = 8,
    rpGEOMETRYLOCKTEXCOORDS = 16,
    rpGEOMETRYLOCKTEXCOORDS1 = 16,
    rpGEOMETRYLOCKTEXCOORDS2 = 32,
    rpGEOMETRYLOCKTEXCOORDS3 = 64,
    rpGEOMETRYLOCKTEXCOORDS4 = 128,
    rpGEOMETRYLOCKTEXCOORDS5 = 256,
    rpGEOMETRYLOCKTEXCOORDS6 = 512,
    rpGEOMETRYLOCKTEXCOORDS7 = 1024,
    rpGEOMETRYLOCKTEXCOORDS8 = 2048,
    rpGEOMETRYLOCKTEXCOORDSALL = 4080,
    rpGEOMETRYLOCKALL = 4095,
    rpGEOMETRYLOCKMODEFORCEENUMSIZEINT = 2147483647,
};

typedef struct RpGeometry RpGeometry;

typedef struct RpMorphTarget RpMorphTarget;

struct RpMorphTarget
{
    RpGeometry *parentGeom;
    RwSphere boundingSphere;
    RwV3d *verts;
    RwV3d *normals;
};

typedef struct RpTriangle RpTriangle;

struct RpTriangle
{
    RwUInt16 vertIndex[3];
    RwInt16 matIndex;
};

struct RpGeometry
{
    RwObject object;
    RwUInt32 flags;
    RwUInt16 lockedSinceLastInst;
    RwInt16 refCount;
    RwInt32 numTriangles;
    RwInt32 numVertices;
    RwInt32 numMorphTargets;
    RwInt32 numTexCoordSets;
    RpMaterialList matList;
    RpTriangle *triangles;
    RwRGBA *preLitLum;
    RwTexCoords *texCoords[rwMAXTEXTURECOORDS];
    u_native vertexBuffer;
    RpMeshHeader *mesh;
    RwResEntry *repEntry;
    RpMorphTarget *morphTarget;
};

// macros aren't in the DWARF: RenderWare's
#define RpGeometryGetMorphTarget(_geometry, _index) (&((_geometry)->morphTarget[(_index)]))
#define RpGeometryGetTriangles(_geometry) ((_geometry)->triangles)
#define RpGeometryGetNumVertices(_geometry) ((_geometry)->numVertices)
#define RpGeometryGetPreLightColors(_geometry) ((_geometry)->preLitLum)
#define RpGeometryGetVertexTexCoords(_geometry, _uvIndex) ((_geometry)->texCoords[(_uvIndex) - 1])
#define RpMorphTargetGetVertices(_mt) ((_mt)->verts)
#define RpMorphTargetSetBoundingSphere(_mt, _sphere) (((_mt)->boundingSphere = *(_sphere)), (_mt))
// A geometry's streamed format keeps its number of texture coordinate sets in bits 16 to 23 (0: count them from
// rpGEOMETRYTEXTURED and rpGEOMETRYTEXTURED2)
#define rpGEOMETRYTEXCOORDSETS(_num) (((_num) & 0xff) << 16)

typedef struct RpGeometryChunkInfo RpGeometryChunkInfo;

typedef struct RpGeometryChunkInfo _rpGeometry;

struct RpGeometryChunkInfo
{
    RwInt32 format;
    RwInt32 numTriangles;
    RwInt32 numVertices;
    RwInt32 numMorphTargets;
};

typedef void (*RpGeometrySortByMaterialCallBack)(const RpGeometry *, RpGeometry *, RwUInt16 *, RwUInt16);

// functions (defined in bageomet.cpp)
typedef struct _rpTriangle _rpTriangle;

struct _rpTriangle
{
    RwUInt32 vertex01;
    RwUInt32 vertex2Mat;
};

typedef struct _rpMorphTarget _rpMorphTarget;

struct _rpMorphTarget
{
    RwSphere boundingSphere;
    RwBool pointsPresent;
    RwBool normalsPresent;
};

void *_rpGeometryOpen(void *instance, RwInt32 offset, RwInt32 size);

void *_rpGeometryClose(void *instance, RwInt32 offset, RwInt32 size);

RwPluginRegEntry *_rpGeometryGetTKListFirstRegEntry();

RpGeometry *RpGeometryTransform(RpGeometry *geometry, const RwMatrix *matrix);

RpGeometry *RpGeometryCreateSpace(RwReal radius);

const RpMorphTarget *RpMorphTargetCalcBoundingSphere(const RpMorphTarget *morphTarget, RwSphere *boundingSphere);

RwInt32 RpGeometryAddMorphTargets(RpGeometry *geometry, RwInt32 mtcount);

RwInt32 RpGeometryAddMorphTarget(RpGeometry *geometry);

RpGeometry *RpGeometryRemoveMorphTarget(RpGeometry *geometry, RwInt32 morphTargetIndex);

const RpGeometry *RpGeometryTriangleSetVertexIndices(const RpGeometry *geometry, RpTriangle *triangle, RwUInt16 vert1,
                                                     RwUInt16 vert2, RwUInt16 vert3);

RpGeometry *RpGeometryTriangleSetMaterial(RpGeometry *geometry, RpTriangle *triangle, RpMaterial *material);

const RpGeometry *RpGeometryTriangleGetVertexIndices(const RpGeometry *geometry, const RpTriangle *triangle,
                                                     RwUInt16 *vert1, RwUInt16 *vert2, RwUInt16 *vert3);

RpMaterial *RpGeometryTriangleGetMaterial(const RpGeometry *geometry, const RpTriangle *triangle);

RpGeometry *RpGeometryForAllMaterials(RpGeometry *geometry, RpMaterialCallBack fpCallBack, void *pData);

RpGeometry *RpGeometryLock(RpGeometry *geometry, RwInt32 lockMode);

RpGeometry *RpGeometryUnlock(RpGeometry *geometry);

const RpGeometry *RpGeometryForAllMeshes(const RpGeometry *geometry, RpMeshCallBack fpCallBack, void *pData);

RpGeometry *RpGeometryCreate(RwInt32 numVerts, RwInt32 numTriangles, RwUInt32 format);

RpGeometry *_rpGeometryAddRef(RpGeometry *geometry);

RwBool RpGeometryDestroy(RpGeometry *geometry);

RwInt32 RpGeometryRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                                 RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);

RwInt32 RpGeometryRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                       RwPluginDataChunkWriteCallBack writeCB,
                                       RwPluginDataChunkGetSizeCallBack getSizeCB);

RwInt32 RpGeometrySetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB);

RwInt32 RpGeometryGetPluginOffset(RwUInt32 pluginID);

RwBool RpGeometryValidatePlugins(const RpGeometry *geometry);

RwUInt32 RpGeometryStreamGetSize(const RpGeometry *geometry);

const RpGeometry *RpGeometryStreamWrite(const RpGeometry *geometry, RwStream *stream);

RpGeometry *RpGeometryStreamRead(RwStream *stream);

RpGeometryChunkInfo *_rpGeometryChunkInfoRead(RwStream *stream, RpGeometryChunkInfo *geometryChunkInfo,
                                              RwInt32 *bytesRead);

// RenderWare's macro form (no inlined copy in the DWARF)
#define RpGeometryGetMaterial(_geometry, _num) (((_geometry)->matList.materials)[(_num)])
#define RpGeometryGetFlags(_geometry) ((_geometry)->flags)
#define RpGeometryGetNumMorphTargets(_geometry) ((_geometry)->numMorphTargets)
#define RpGeometryGetNumTexCoordSets(_geometry) ((_geometry)->numTexCoordSets)
#define RpGeometrySetFlags(_geometry, _flags) (((_geometry)->flags = (_flags)), (_geometry))

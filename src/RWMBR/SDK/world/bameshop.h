// Partial: from the DWARF; declarations are added as decompiled units need them.
#pragma once

#include "../driver/mbr/drvmodel.h"
#include "../os/mbr/ostypes.h"
#include "../src/plcore/batypes.h"
#include "bamesh.h"

typedef RpMeshHeader *(*RpTriStripMeshCallBack)(RpBuildMesh *, void *);

typedef struct RpTriStripEdge RpTriStripEdge;

typedef struct RpTriStripPolygon RpTriStripPolygon;

struct RpTriStripPolygon
{
    RwLLLink inEndLink;
    RwLLLink inUsedLink;
    RwLLLink inFreeLink;
    RwUInt32 numEdges;
    RpTriStripEdge *edges[3];
    RxVertexIndex vertIndex[3];
    RwUInt32 testFrame;
};

struct RpTriStripEdge
{
    RwLLLink inUsedLink;
    RwLLLink inFreeLink;
    RpTriStripPolygon *poly1;
    RpTriStripPolygon *poly2;
    RxVertexIndex vert1;
    RxVertexIndex vert2;
    RwBool strip;
};

typedef struct RpTriStripMesh RpTriStripMesh;

struct RpTriStripMesh
{
    RwUInt32 numPolygons;
    RwLinkList polygonEndList;
    RwLinkList polygonUsedList;
    RwLinkList polygonFreeList;
    RwLinkList edgeUsedList;
    RwLinkList edgeFreeList;
};

typedef RpTriStripMesh *(*RpTriStripMeshStripCallBack)(RpTriStripMesh *, void *);

typedef struct RpTriStripData RpTriStripData;

struct RpTriStripData
{
    RwBool ignoreWinding;
    RpTriStripMeshStripCallBack stripCB;
    void *data;
};

typedef RwUInt32 (*RpTriStripCostCallBack)(RpTriStripPolygon *, RwUInt32, void *);

typedef struct RpTriStripTunnelData RpTriStripTunnelData;

struct RpTriStripTunnelData
{
    RwReal quality;
    RwUInt32 lengthLimit;
    RpTriStripCostCallBack costCB;
    void *data;
};

typedef struct RpTriStripTunnel RpTriStripTunnel;

struct RpTriStripTunnel
{
    RwUInt32 length;
    RwUInt32 maxLength;
    RpTriStripEdge **edges;
    RpTriStripPolygon **polygons;
};

// functions (defined in bameshop.cpp)
RpMeshHeader *RpBuildMeshGenerateTrivialTriStrip(RpBuildMesh *buildMesh, void *data);

RpMeshHeader *RpBuildMeshGenerateDefaultTriStrip(RpBuildMesh *buildMesh, void *data);

RpMeshHeader *RpBuildMeshGenerateDefaultIgnoreWindingTriStrip(RpBuildMesh *buildMesh, void *data);

RpMeshHeader *RpBuildMeshGeneratePreprocessTriStrip(RpBuildMesh *buildMesh, void *data);

RpMeshHeader *RpBuildMeshGeneratePreprocessIgnoreWindingTriStrip(RpBuildMesh *buildMesh, void *data);

RpMeshHeader *RpBuildMeshGenerateExhaustiveTriStrip(RpBuildMesh *buildMesh, void *data);

RpMeshHeader *RpBuildMeshGenerateExhaustiveIgnoreWindingTriStrip(RpBuildMesh *buildMesh, void *data);

RwUInt32 RpTriStripDefaultCost(RpTriStripPolygon *startPolygon, RwUInt32 testFrame, void *data);

RpTriStripMesh *RpTriStripMeshTunnel(RpTriStripMesh *mesh, void *data);

RpTriStripMesh *RpTriStripMeshQuick(RpTriStripMesh *mesh, void *data);

RpTriStripPolygon *RpTriStripPolygonFollowStrip(RpTriStripPolygon *curr, RpTriStripPolygon *prev);

RpMeshHeader *RpBuildMeshGenerateTriStrip(RpBuildMesh *buildMesh, void *data);

RwBool RpMeshSetTriStripMethod(RpTriStripMeshCallBack callback, void *data);

RwBool RpMeshGetTriStripMethod(RpTriStripMeshCallBack *callback, void **data);

RpMeshHeader *_rpTriListMeshGenerate(RpBuildMesh *buildMesh, void *data);

RpMeshHeader *_rpMeshOptimise(RpBuildMesh *mesh, RwUInt32 flags);

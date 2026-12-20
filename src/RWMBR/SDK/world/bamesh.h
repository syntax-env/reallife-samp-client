#pragma once

#include "../../../OSWrapper/arch64define.h"
#include "../driver/mbr/drvmodel.h"
#include "../os/mbr/ostypes.h"
#include "../src/plcore/bamemory.h"
#include "bamateri.h"
#include "../src/plcore/balibtyp.h"
#include "../src/plcore/bastream.h"
#include "bamatlst.h"

typedef struct RpMeshHeader RpMeshHeader;

enum RpMeshHeaderFlags
{
    rpMESHHEADERTRISTRIP = 1,
    rpMESHHEADERTRIFAN,
    rpMESHHEADERLINELIST = 4,
    rpMESHHEADERPOLYLINE = 8,
    rpMESHHEADERPOINTLIST = 16,
    rpMESHHEADERPRIMMASK = 255,
    rpMESHHEADERUNINDEXED,
    rpMESHHEADERFLAGSFORCEENUMSIZEINT = 2147483647,
};

typedef struct rpMeshGlobals rpMeshGlobals;

struct rpMeshGlobals
{
    RwInt16 nextSerialNum;
    RwFreeList *triStripListEntryFreeList;
    RwUInt8 meshFlagsToPrimType[31];
    RwUInt8 primTypeToMeshFlags[7];
};

typedef struct RpBuildMeshTriangle RpBuildMeshTriangle;

struct RpBuildMeshTriangle
{
    RwUInt16 vertIndex[3];
    RpMaterial *material;
};

typedef struct RpBuildMesh RpBuildMesh;

struct RpBuildMesh
{
    RwUInt32 triangleBufferSize;
    RwUInt32 numTriangles;
    RpBuildMeshTriangle *meshTriangles;
};

typedef struct RpMesh RpMesh;

struct RpMesh
{
    RxVertexIndex *indices;
    RwUInt32 numIndices;
    RpMaterial *material;
    RwUInt32 indexOffset;
};

struct RpMeshHeader
{
    RwUInt32 flags;
    RwUInt16 numMeshes;
    RwUInt16 serialNum;
    RwUInt32 totalIndicesInMesh;
    RwUInt32 firstMeshOffset;
    u_native indexBuffer;
};

typedef RpMesh *(*RpMeshCallBack)(RpMesh *, RpMeshHeader *, void *);

// functions (defined in bamesh.cpp)
typedef struct binMeshHeader binMeshHeader;

struct binMeshHeader
{
    RwUInt32 flags;
    RwUInt32 numMeshes;
    RwUInt32 totalIndicesInMesh;
};

typedef struct binMesh binMesh;

struct binMesh
{
    RwUInt32 numIndices;
    RwInt32 matIndex;
};

typedef struct RpMeshStatic RpMeshStatic;

struct RpMeshStatic
{
    RwFreeList *BuildMeshFreeList;
};

#define rpINDEXBUFFERLENGTH 256  // name ours, not the original's (unconfirmed)

// the indices a mesh streams at a time, as 32-bit values
typedef RwUInt32 RpIndexBuffer[rpINDEXBUFFERLENGTH];

extern "C" RwModuleInfo meshModule;

// RenderWare's (macros, not in the DWARF)
#define RWMESHGLOBAL(var) (RWPLUGINOFFSET(rpMeshGlobals, RwEngineInstance, meshModule.globalsOffset)->var)
#define RpMeshHeaderGetPrimType(_mshHdr) \
    ((RwPrimitiveType)RWMESHGLOBAL(meshFlagsToPrimType)[(_mshHdr)->flags & rpMESHHEADERPRIMMASK])

static void MeshFreeListsDestroy();

static RwBool MeshFreeListsCreate();

void _rpMeshHeaderDestroy(RpMeshHeader *meshHeader);

RpMeshHeader *_rpMeshHeaderCreate(RwUInt32 size);

void *_rpMeshClose(void *instance, RwInt32 offset, RwInt32 size);

void *_rpMeshOpen(void *instance, RwInt32 offset, RwInt32 size);

RpBuildMesh *_rpBuildMeshCreate(RwUInt32 bufferSize);

RwBool _rpBuildMeshDestroy(RpBuildMesh *mesh);

RwBool _rpMeshDestroy(RpMeshHeader *mesh);

RpBuildMesh *_rpBuildMeshAddTriangle(RpBuildMesh *mesh, RpMaterial *material, RwInt32 vert1, RwInt32 vert2,
                                     RwInt32 vert3);

RpMeshHeader *_rpMeshHeaderForAllMeshes(RpMeshHeader *meshHeader, RpMeshCallBack fpCallBack, void *pData);

RwStream *_rpMeshWrite(const RpMeshHeader *meshHeader, const void *object, RwStream *stream,
                       const RpMaterialList *matList);

int GetMeshPriority(const RpMesh *mesh);

int MeshSorter(const void *a, const void *b);

RpMeshHeader *_rpMeshRead(RwStream *stream, const void *object, const RpMaterialList *matList);

RwInt32 _rpMeshSize(const RpMeshHeader *meshHeader, const void *object);

RwInt16 _rpMeshGetNextSerialNumber();

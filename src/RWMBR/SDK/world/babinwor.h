#pragma once

#include "../os/mbr/ostypes.h"
#include "../src/babbox.h"
#include "../src/plcore/batypes.h"
#include "../src/plcore/bastream.h"
#include "basector.h"
#include "baworld.h"

struct RpWorldChunkInfoSector;

typedef struct RpWorldChunkInfoSector RpWorldSectorChunkInfo;

typedef struct RpWorldChunkInfoSector _rpWorldSector;

struct RpWorldChunkInfoSector
{
    RwInt32 matListWindowBase;
    RwInt32 numPolygons;
    RwInt32 numVertices;
    RwV3d inf;
    RwV3d sup;
    RwBool collSectorPresent;
    RwBool unused;
};

typedef struct RpPlaneSectorChunkInfo RpPlaneSectorChunkInfo;

typedef struct RpPlaneSectorChunkInfo _rpPlaneSector;

struct RpPlaneSectorChunkInfo
{
    RwInt32 type;
    RwReal value;
    RwBool leftIsWorldSector;
    RwBool rightIsWorldSector;
    RwReal leftValue;
    RwReal rightValue;
};

typedef struct RpWorldChunkInfo RpWorldChunkInfo;

typedef struct RpWorldChunkInfo _rpWorld;

struct RpWorldChunkInfo
{
    RwBool rootIsWorldSector;
    RwV3d invWorldOrigin;
    RwInt32 numPolygons;
    RwInt32 numVertices;
    RwInt32 numPlaneSectors;
    RwInt32 numWorldSectors;
    RwInt32 colSectorSize;
    RwInt32 format;
    RwBBox boundingBox;
};

typedef struct rpWorldChunkInfo34000 rpWorldChunkInfo34000;

struct rpWorldChunkInfo34000
{
    RwBool rootIsWorldSector;
    RwV3d invWorldOrigin;
    RwSurfaceProperties surfaceProps;
    RwInt32 numPolygons;
    RwInt32 numVertices;
    RwInt32 numPlaneSectors;
    RwInt32 numWorldSectors;
    RwInt32 colSectorSize;
    RwInt32 format;
};

// functions (defined in babinwor.cpp)
RwStream *_rpReadWorldRights(RwStream *s, RwInt32 len, void *obj, RwInt32 off, RwInt32 size);

RwStream *_rpWriteWorldRights(RwStream *s, RwInt32 len, const void *obj, RwInt32 off, RwInt32 size);

RwInt32 _rpSizeWorldRights(const void *obj, RwInt32 off, RwInt32 size);

RwStream *_rpReadSectRights(RwStream *s, RwInt32 len, void *obj, RwInt32 off, RwInt32 size);

RwStream *_rpWriteSectRights(RwStream *s, RwInt32 len, const void *obj, RwInt32 off, RwInt32 size);

RwInt32 _rpSizeSectRights(const void *obj, RwInt32 off, RwInt32 size);

RwUInt32 RpWorldStreamGetSize(const RpWorld *world);

const RpWorld *RpWorldStreamWrite(const RpWorld *world, RwStream *stream);

RpWorld *RpWorldStreamRead(RwStream *stream);

RpWorldSectorChunkInfo *_rpWorldSectorChunkInfoRead(RwStream *stream, RpWorldSectorChunkInfo *worldSectorChunkInfo,
                                                    RwInt32 *bytesRead);

RpPlaneSectorChunkInfo *_rpPlaneSectorChunkInfoRead(RwStream *stream, RpPlaneSectorChunkInfo *planeSectorChunkInfo,
                                                    RwInt32 *bytesRead);

RpWorldChunkInfo *_rpWorldChunkInfoRead(RwStream *stream, RpWorldChunkInfo *worldChunkInfo, RwInt32 *bytesRead);

void *_rpBinaryWorldClose(void *instance, RwInt32 offset, RwInt32 size);

void *_rpBinaryWorldOpen(void *instance, RwInt32 offset, RwInt32 size);

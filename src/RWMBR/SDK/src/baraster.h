#pragma once

#include "../os/mbr/ostypes.h"
#include "plcore/bamemory.h"
#include "plcore/batkreg.h"
#include "plcore/batypes.h"

struct TextureDatabaseEntry;

enum RwRasterLockMode
{
    rwRASTERLOCKWRITE = 1,
    rwRASTERLOCKREAD,
    rwRASTERLOCKNOFETCH = 4,
    rwRASTERLOCKRAW = 8,
    rwRASTERLOCKMODEFORCEENUMSIZEINT = 2147483647,
};

typedef RwRasterLockMode RwRasterLockMode;

enum RwRasterType
{
    rwRASTERTYPENORMAL,
    rwRASTERTYPEZBUFFER,
    rwRASTERTYPECAMERA,
    rwRASTERTYPETEXTURE = 4,
    rwRASTERTYPECAMERATEXTURE,
    rwRASTERTYPEMASK = 7,
    rwRASTERDONTALLOCATE = 128,
    rwRASTERTYPEFORCEENUMSIZEINT = 2147483647,
};

typedef RwRasterType RwRasterType;

enum RwRasterFormat
{
    rwRASTERFORMATDEFAULT,
    rwRASTERFORMAT1555 = 256,
    rwRASTERFORMAT565 = 512,
    rwRASTERFORMAT4444 = 768,
    rwRASTERFORMATLUM8 = 1024,
    rwRASTERFORMAT8888 = 1280,
    rwRASTERFORMAT888 = 1536,
    rwRASTERFORMAT16 = 1792,
    rwRASTERFORMAT24 = 2048,
    rwRASTERFORMAT32 = 2304,
    rwRASTERFORMAT555 = 2560,
    rwRASTERFORMATAUTOMIPMAP = 4096,
    rwRASTERFORMATPAL8 = 8192,
    rwRASTERFORMATPAL4 = 16384,
    rwRASTERFORMATMIPMAP = 32768,
    rwRASTERFORMATPIXELFORMATMASK = 3840,
    rwRASTERFORMATMASK = 65280,
    rwRASTERFORMATFORCEENUMSIZEINT = 2147483647,
};

typedef RwRasterFormat RwRasterFormat;

enum RwRasterPrivateFlag
{
    rwRASTERSKIPRENDER = 1,
    rwRASTERPIXELLOCKEDREAD,
    rwRASTERPIXELLOCKEDWRITE = 4,
    rwRASTERFORCEZOFF = 16,
    rwRASTERCAMERANORMALS = 32,
    rwRASTERDETAILTEXTURE = 64,
    rwRASTERENHANCEDDETAIL = 128,
    rwRASTERMAINTAINCPU = 256,
    rwRASTERDECALZ = 512,
    rwRASTERNOALPHATEST = 1024,
    rwRASTERPRIVATEFLAGFORCEENUMSIZEINT = 2147483647,
};

typedef struct RwRaster RwRaster;

struct RwRaster
{
    RwRaster *parent;
    RwUInt8 *cpPixels;
    RwUInt8 *palette;
    RwInt32 width;
    RwInt32 height;
    RwInt32 depth;
    RwInt32 stride;
    RwInt16 nOffsetX;
    RwInt16 nOffsetY;
    RwUInt8 cType;
    RwUInt8 cFlags;
    RwUInt8 cFormat;
    RwInt32 originalWidth;
    RwInt32 originalHeight;
    TextureDatabaseEntry *dbEntry;
    RwUInt16 privateFlags;
};

// macros aren't in the DWARF: RenderWare's
#define RwRasterGetFormatMacro(_raster) ((((_raster)->cFormat) & (rwRASTERFORMATMASK >> 8)) << 8)
#define RwRasterGetFormat(_raster) RwRasterGetFormatMacro(_raster)
#define RwRasterGetStride(_raster) ((_raster)->stride)

typedef struct rwRasterGlobals rwRasterGlobals;

struct rwRasterGlobals
{
    RwRaster *rasterStack[10];
    RwInt32 rasterSP;
    RwRaster dummyRaster;
    RwFreeList *rasterFreeList;
};

// functions (defined in baraster.cpp)
// static RwPluginRegistry rasterTKList;

RwInt32 RwRasterGetPluginOffset(RwUInt32 pluginID);

RwRaster *RwRasterGetCurrentContext();

RwRaster *RwRasterRenderScaled(RwRaster *raster, RwRect *rect);

RwRaster *RwRasterGetOffset(RwRaster *raster, RwInt16 *xOffset, RwInt16 *yOffset);

RwRaster *RwRasterUnlock(RwRaster *raster);

RwBool RwRasterClear(RwInt32 pixelValue);

RwBool RwRasterValidatePlugins(const RwRaster *raster);

RwRaster *RwRasterRenderFast(RwRaster *raster, RwInt32 x, RwInt32 y);

RwBool RwRasterClearRect(RwRect *rect, RwInt32 pixelValue);

RwRaster *RwRasterRender(RwRaster *raster, RwInt32 x, RwInt32 y);

RwRaster *RwRasterUnlockPalette(RwRaster *raster);

RwBool RwRasterDestroy(RwRaster *raster);

RwRaster *RwRasterPushContext(RwRaster *raster);

RwInt32 RwRasterRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                               RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);

RwUInt8 *RwRasterLockPalette(RwRaster *raster, RwInt32 lockMode);

RwRaster *RwRasterPopContext();

RwInt32 RwRasterGetNumLevels(RwRaster *raster);

RwRaster *RwRasterShowRaster(RwRaster *raster, void *dev, RwUInt32 flags);

RwRaster *RwRasterSubRaster(RwRaster *subRaster, RwRaster *raster, RwRect *rect);

RwRaster *RwRasterCreate(RwInt32 width, RwInt32 height, RwInt32 depth, RwInt32 flags);

RwUInt8 *RwRasterLock(RwRaster *raster, RwUInt8 level, RwInt32 lockMode);

void *_rwRasterClose(void *instance, RwInt32 offset, RwInt32 size);

// static RwInt32 _rwRasterFreeListBlockSize;

// static RwInt32 _rwRasterFreeListPreallocBlocks;

// static RwFreeList _rwRasterFreeList;

void RwRasterSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);

void *_rwRasterOpen(void *instance, RwInt32 offset, RwInt32 size);

// RenderWare's (macros, not in the DWARF)
#define RwRasterGetWidth(_raster) ((_raster)->width)
#define RwRasterGetHeight(_raster) ((_raster)->height)
#define RwRasterGetDepth(_raster) ((_raster)->depth)
#define rwRASTERLOCKREADWRITE (rwRASTERLOCKREAD | rwRASTERLOCKWRITE)

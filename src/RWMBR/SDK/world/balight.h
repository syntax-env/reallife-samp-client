#pragma once

#include "../os/mbr/ostypes.h"
#include "../src/batypehf.h"
#include "../src/plcore/bacolor.h"
#include "../src/plcore/bamemory.h"
#include "../src/plcore/batypes.h"
#include "basector.h"
#include "../src/plcore/bastream.h"
#include "../src/plcore/batkreg.h"

typedef struct RpLightChunkInfo RpLightChunkInfo;

typedef struct RpLightChunkInfo _rpLight;

struct RpLightChunkInfo
{
    RwReal radius;
    RwReal red;
    RwReal green;
    RwReal blue;
    RwReal minusCosAngle;
    RwUInt32 typeAndFlags;  // the RpLightType in the upper 16 bits, the RpLightFlags in the lower ones
};

enum RpLightType
{
    rpNALIGHTTYPE,
    rpLIGHTDIRECTIONAL,
    rpLIGHTAMBIENT,
    rpLIGHTPOINT = 128,
    rpLIGHTSPOT,
    rpLIGHTSPOTSOFT,
    rpLIGHTTYPEFORCEENUMSIZEINT = 2147483647,
};

typedef RpLightType RpLightType;

enum RpLightFlag
{
    rpLIGHTLIGHTATOMICS = 1,
    rpLIGHTLIGHTWORLD,
    rpLIGHTFLAGFORCEENUMSIZEINT = 2147483647,
};

typedef RpLightFlag RpLightFlag;

enum rpLightPrivateFlag
{
    rpLIGHTPRIVATENOCHROMA = 1,
    rpLIGHTPRIVATEFLAGFORCEENUMSIZEINT = 2147483647,
};

typedef struct rpLightGlobals rpLightGlobals;

struct rpLightGlobals
{
    RwFreeList *lightFreeList;
};

typedef struct RpLight RpLight;

struct RpLight
{
    RwObjectHasFrame object;
    RwReal radius;
    RwRGBAReal color;
    RwReal minusCosAngle;
    RwLinkList WorldSectorsInLight;
    RwLLLink inWorld;
    RwUInt16 lightFrame;
    RwUInt8 isMainLight;
    RwUInt8 pad;
};

typedef RpLight *(*RpLightCallBack)(RpLight *, void *);

typedef struct RpLightTie RpLightTie;

struct RpLightTie
{
    RwLLLink lightInWorldSector;
    RpLight *light;
    RwLLLink WorldSectorInLight;
    RpWorldSector *sect;
};

// RenderWare's (macros, not in the DWARF)
#define rpLIGHT 3
#define RpLightGetFrame(_light) ((RwFrame *)rwObjectGetParent((_light)))
#define RpLightGetFlags(_light) ((_light)->object.object.flags)
#define RpLightSetFlags(_light, _flags) ((_light)->object.object.flags = (RwUInt8)(_flags))
#define RpLightGetType(_light) ((RpLightType)rwObjectGetSubType((_light)))
#define RpLightSetFrame(_light, _frame) (_rwObjectHasFrameSetFrame((_light), (_frame)), (_light))

// functions (defined in balight.cpp)
RpLight *RpLightSetRadius(RpLight *light, RwReal radius);

RpLight *RpLightSetColor(RpLight *light, const RwRGBAReal *color);

RwReal RpLightGetConeAngle(const RpLight *light);

RpLight *RpLightSetConeAngle(RpLight *light, RwReal angle);

RwInt32 RpLightRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                              RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);

RwInt32 RpLightRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                    RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB);

RwInt32 RpLightSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB);

RwInt32 RpLightGetPluginOffset(RwUInt32 pluginID);

RwBool RpLightValidatePlugins(const RpLight *light);

RwUInt32 RpLightStreamGetSize(const RpLight *light);

const RpLight *RpLightStreamWrite(const RpLight *light, RwStream *stream);

RpLight *RpLightStreamRead(RwStream *stream);

RpLightChunkInfo *_rpLightChunkInfoRead(RwStream *stream, RpLightChunkInfo *lightChunkInfo, RwInt32 *bytesRead);

RwBool RpLightDestroy(RpLight *light);

RpLight *RpLightCreate(RwInt32 type);

void *_rpLightClose(void *instance, RwInt32 offset, RwInt32 size);

void RpLightSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);

void *_rpLightOpen(void *instance, RwInt32 offset, RwInt32 size);

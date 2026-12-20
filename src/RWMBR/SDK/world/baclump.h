#pragma once

#include "../os/mbr/ostypes.h"
#include "../src/batypehf.h"
#include "../src/pipe/p2/p2core.h"
#include "../src/plcore/bamemory.h"
#include "../src/plcore/baresour.h"
#include "../src/plcore/batype.h"
#include "../src/plcore/batypes.h"
#include "bageomet.h"
#include "basector.h"
#include "../src/babinfrm.h"
#include "../src/bacamera.h"
#include "../src/baframe.h"
#include "../src/plcore/bastream.h"
#include "../src/plcore/batkreg.h"
#include "balight.h"

/* RwObject types (macros in the SDK, so not in the DWARF) */
#define rpATOMIC 1
#define rpCLUMP 2

enum RpInterpolatorFlag
{
    rpINTERPOLATORDIRTYINSTANCE = 1,
    rpINTERPOLATORDIRTYSPHERE,
    rpINTERPOLATORNOFRAMEDIRTY = 4,
    rpINTERPOLATORFLAGFORCEENUMSIZEINT = 2147483647,
};

enum RpAtomicFlag
{
    rpATOMICCOLLISIONTEST = 1,
    rpATOMICRENDER = 4,
    rpATOMICFLAGFORCEENUMSIZEINT = 2147483647,
};

enum RpAtomicSetGeomFlag
{
    rpATOMICSAMEBOUNDINGSPHERE = 1,
    rpATOMICSETGEOMFLAGFORCEENUMSIZEINT = 2147483647,
};

enum RpAtomicPrivateFlag
{
    rpATOMICPRIVATEWORLDBOUNDDIRTY = 1,
    rpATOMICPRIVATEFLAGFORCEENUMSIZEINT = 2147483647,
};

typedef struct rpClumpGlobals rpClumpGlobals;

struct rpClumpGlobals
{
    RwFreeList *atomicFreeList;
    RwFreeList *clumpFreeList;
};

typedef struct RpAtomic RpAtomic;

typedef struct RpInterpolator RpInterpolator;

struct RpInterpolator
{
    RwInt32 flags;
    RwInt16 startMorphTarget;
    RwInt16 endMorphTarget;
    RwReal time;
    RwReal recipTime;
    RwReal position;
};

typedef struct RpClump RpClump;

typedef RpClump *(*RpClumpCallBack)(RpClump *, void *);

struct RpClump
{
    RwObject object;
    RwLinkList atomicList;
    RwLinkList lightList;
    RwLinkList cameraList;
    RwLLLink inWorldLink;
    RpClumpCallBack callback;
    RwUInt16 renderFrame;
    RwUInt16 pad;
};

typedef RpAtomic *(*RpAtomicCallBackRender)(RpAtomic *);

struct RpAtomic
{
    RwObjectHasFrame object;
    RwResEntry *repEntry;
    RpGeometry *geometry;
    RwSphere boundingSphere;
    RwSphere worldBoundingSphere;
    RpClump *clump;
    RwLLLink inClumpLink;
    RpAtomicCallBackRender renderCallBack;
    RpInterpolator interpolator;
    RwUInt16 renderFrame;
    RwUInt16 pad;
    RwLinkList llWorldSectorsInAtomic;
    RxPipeline *pipeline;
};

typedef RpAtomic *(*RpAtomicCallBack)(RpAtomic *, void *);

typedef struct RpTie RpTie;

struct RpTie
{
    RwLLLink lAtomicInWorldSector;
    RpAtomic *apAtom;
    RwLLLink lWorldSectorInAtomic;
    RpWorldSector *worldSector;
};

typedef struct RpClumpChunkInfo RpClumpChunkInfo;

typedef struct RpClumpChunkInfo _rpClump;

struct RpClumpChunkInfo
{
    RwInt32 numAtomics;
    RwInt32 numLights;
    RwInt32 numCameras;
};

// functions (defined in baclump.cpp)
RwStream *_rpReadAtomicRights(RwStream *s, RwInt32 len, void *obj, RwInt32 off, RwInt32 size);

RwStream *_rpWriteAtomicRights(RwStream *s, RwInt32 len, const void *obj, RwInt32 off, RwInt32 size);

RwInt32 _rpSizeAtomicRights(const void *obj, RwInt32 off, RwInt32 size);

RpAtomic *AtomicDefaultRenderCallBack(RpAtomic *atomic);

void _rpAtomicResyncInterpolatedSphere(RpAtomic *atomic);

const RwSphere *RpAtomicGetWorldBoundingSphere(RpAtomic *atomic);

void *_rpClumpClose(void *instance, RwInt32 offset, RwInt32 size);

void RpAtomicSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);

void RpClumpSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);

void *_rpClumpOpen(void *instance, RwInt32 offset, RwInt32 size);

RwBool _rpClumpRegisterExtensions();

RwInt32 RpClumpGetNumAtomics(RpClump *clump);

RwInt32 RpClumpGetNumLights(RpClump *clump);

RwInt32 RpClumpGetNumCameras(RpClump *clump);

RpClump *RpClumpCreateSpace(const RwV3d *position, RwReal radius);

RpClump *RpClumpRender(RpClump *clump);

RpClump *RpClumpForAllAtomics(RpClump *clump, RpAtomicCallBack callback, void *pData);

RpClump *RpClumpForAllCameras(RpClump *clump, RwCameraCallBack callback, void *pData);

RpClump *RpClumpForAllLights(RpClump *clump, RpLightCallBack callback, void *pData);

RpAtomic *RpAtomicCreate();

RpAtomic *RpAtomicSetGeometry(RpAtomic *atomic, RpGeometry *geometry, RwUInt32 flags);

RwBool RpAtomicDestroy(RpAtomic *atomic);

#define RpAtomicGetFrameMacro(_atomic) ((RwFrame *)rwObjectGetParent(_atomic))
#define RpAtomicGetFrame(_atomic) RpAtomicGetFrameMacro(_atomic)
#define RpAtomicGetClumpMacro(_atomic) ((_atomic)->clump)
#define RpAtomicGetClump(_atomic) RpAtomicGetClumpMacro(_atomic)
// a macro here (no inlined function in the DWARF) that hands back the atomic (unconfirmed)
#define RpAtomicSetPipeline(_atomic, _pipeline) ((_atomic)->pipeline = (_pipeline), (_atomic))

RpClump *RpLightGetClump(const RpLight *light);

RpClump *RwCameraGetClump(const RwCamera *camera);

RpAtomic *RpAtomicClone(RpAtomic *atomic);

RpClump *RpClumpClone(RpClump *clump);

RpClump *RpClumpSetCallBack(RpClump *clump, RpClumpCallBack callback);

RpClumpCallBack RpClumpGetCallBack(const RpClump *clump);

RpClump *RpClumpCreate();

RwBool RpClumpDestroy(RpClump *clump);

RpClump *RpClumpAddAtomic(RpClump *clump, RpAtomic *atomic);

RpClump *RpClumpRemoveAtomic(RpClump *clump, RpAtomic *atomic);

RpClump *RpClumpAddLight(RpClump *clump, RpLight *light);

RpClump *RpClumpRemoveLight(RpClump *clump, RpLight *light);

RpClump *RpClumpAddCamera(RpClump *clump, RwCamera *camera);

RpClump *RpClumpRemoveCamera(RpClump *clump, RwCamera *camera);

RwUInt32 RpAtomicStreamGetSize(RpAtomic *atomic);

RwUInt32 RpClumpStreamGetSize(RpClump *clump);

RpAtomic *RpAtomicStreamWrite(RpAtomic *atomic, RwStream *stream);

RpClump *RpClumpStreamWrite(RpClump *clump, RwStream *stream);

RpAtomic *RpAtomicStreamRead(RwStream *stream);

RpClump *RpClumpStreamRead(RwStream *stream);

RpClumpChunkInfo *_rpClumpChunkInfoRead(RwStream *stream, RpClumpChunkInfo *clumpChunkInfo, RwInt32 *bytesRead);

RwInt32 RpAtomicRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                               RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);

RwInt32 RpClumpRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                              RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);

RwInt32 RpAtomicRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                     RwPluginDataChunkWriteCallBack writeCB,
                                     RwPluginDataChunkGetSizeCallBack getSizeCB);

RwInt32 RpAtomicSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB);

RwInt32 RpAtomicSetStreamRightsCallBack(RwUInt32 pluginID, RwPluginDataChunkRightsCallBack rightsCB);

RwInt32 RpClumpRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                    RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB);

RwInt32 RpClumpSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB);

RwInt32 RpAtomicGetPluginOffset(RwUInt32 pluginID);

RwInt32 RpClumpGetPluginOffset(RwUInt32 pluginID);

RwBool RpAtomicValidatePlugins(const RpAtomic *atomic);

RwBool RpClumpValidatePlugins(const RpClump *clump);

RpAtomic *RpAtomicSetFrame(RpAtomic *atomic, RwFrame *frame);

RwBool RpAtomicInstance(RpAtomic *atomic);

// RenderWare's macro form (no inlined copy in the DWARF)
#define RpAtomicGetGeometry(_atomic) ((_atomic)->geometry)
void _rpAtomicResyncInterpolatedSphere(RpAtomic *atomic);
#define RpAtomicGetBoundingSphere(_atomic) \
    ((((_atomic)->interpolator.flags & rpINTERPOLATORDIRTYSPHERE) ? _rpAtomicResyncInterpolatedSphere(_atomic), \
      0                                                           : 0), \
     &((_atomic)->boundingSphere))
#define RpClumpGetFrame(_clump) ((RwFrame *)rwObjectGetParent((_clump)))
#define RpClumpSetFrame(_clump, _frame) (rwObjectSetParent((_clump), (_frame)), (_clump))
#define RpAtomicGetFlags(_atomic) (((const RwObject *)(_atomic))->flags)
#define RpAtomicSetFlags(_atomic, _flags) (((RwObject *)(_atomic))->flags = (RwUInt8)(_flags))
#define RpAtomicGetRenderCallBack(_atomic) ((_atomic)->renderCallBack)
#define RpAtomicRender(_atomic) ((_atomic)->renderCallBack(_atomic))
#define RpAtomicSetRenderCallBack(_atomic, _callback) \
    do \
    { \
        (_atomic)->renderCallBack = (_callback); \
        if (!(_atomic)->renderCallBack) \
            (_atomic)->renderCallBack = AtomicDefaultRenderCallBack; \
    } while (0)

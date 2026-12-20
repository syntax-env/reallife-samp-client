#pragma once

#include "plcore/balibtyp.h"

#include "../os/mbr/ostypes.h"
#include "babbox.h"
#include "baraster.h"
#include "batypehf.h"
#include "plcore/bamatrix.h"
#include "plcore/bamemory.h"
#include "plcore/batypes.h"
#include "plcore/bacolor.h"
#include "plcore/batkreg.h"

enum RwCameraClearMode
{
    rwCAMERACLEARIMAGE = 1,
    rwCAMERACLEARZ,
    rwCAMERACLEARSTENCIL = 4,
    rwCAMERACLEARMODEFORCEENUMSIZEINT = 2147483647,
};

enum RwCameraProjection
{
    rwNACAMERAPROJECTION,
    rwPERSPECTIVE,
    rwPARALLEL,
    rwCAMERAPROJECTIONFORCEENUMSIZEINT = 2147483647,
};

typedef RwCameraProjection RwCameraProjection;

enum RwFrustumTestResult
{
    rwSPHEREOUTSIDE,
    rwSPHEREBOUNDARY,
    rwSPHEREINSIDE,
    rwFRUSTUMTESTRESULTFORCEENUMSIZEINT = 2147483647,
};

typedef RwFrustumTestResult RwFrustumTestResult;

typedef struct rwCameraGlobals rwCameraGlobals;

struct rwCameraGlobals
{
    RwFreeList *cameraFreeList;
};

typedef struct RwCamera RwCamera;

typedef RwCamera *(*RwCameraBeginUpdateFunc)(RwCamera *);

typedef RwCamera *(*RwCameraEndUpdateFunc)(RwCamera *);

typedef struct RwFrustumPlane RwFrustumPlane;

struct RwFrustumPlane
{
    RwPlane plane;
    RwUInt8 closestX;
    RwUInt8 closestY;
    RwUInt8 closestZ;
    RwUInt8 pad;
};

struct RwCamera
{
    RwObjectHasFrame object;
    RwCameraProjection projectionType;
    RwCameraBeginUpdateFunc beginUpdate;
    RwCameraEndUpdateFunc endUpdate;
    RwMatrix viewMatrix;
    RwRaster *frameBuffer;
    RwRaster *zBuffer;
    RwV2d viewWindow;
    RwV2d recipViewWindow;
    RwV2d viewOffset;
    RwReal nearPlane;
    RwReal farPlane;
    RwReal fogPlane;
    RwReal zScale;
    RwReal zShift;
    RwUInt16 renderFrame;
    RwUInt16 pad;
    RwFrustumPlane frustumPlanes[6];
    RwBBox frustumBoundBox;
    RwV3d frustumCorners[8];
};

// RenderWare's (macros, not in the DWARF)
#define RwCameraGetFrame(_camera) ((RwFrame *)rwObjectGetParent((_camera)))
#define RwCameraGetNearClipPlane(_camera) ((_camera)->nearPlane)
#define RwCameraGetFarClipPlane(_camera) ((_camera)->farPlane)
#define RwCameraGetViewWindow(_camera) (&((_camera)->viewWindow))
#define RwCameraGetRaster(_camera) ((_camera)->frameBuffer)
#define RwCameraSetRaster(_camera, _raster) (((_camera)->frameBuffer = (_raster)), (_camera))
#define RwCameraGetZRaster(_camera) ((_camera)->zBuffer)
#define RwCameraSetZRaster(_camera, _raster) (((_camera)->zBuffer = (_raster)), (_camera))
#define RwCameraSetFrame(_camera, _frame) (_rwObjectHasFrameSetFrame((_camera), (_frame)), (_camera))
#define RwCameraGetCurrentCamera() ((RwCamera *)RWSRCGLOBAL(curCamera))
#define rwCAMERA 4

typedef RwCamera *(*RwCameraCallBack)(RwCamera *, void *);

// functions (defined in bacamera.cpp)
extern "C" RwPluginRegistry cameraTKList;

void *_rwCameraClose(void *instance, RwInt32 offset, RwInt32 size);

void RwCameraSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);

void *_rwCameraOpen(void *instance, RwInt32 offset, RwInt32 size);

RwCamera *RwCameraEndUpdate(RwCamera *camera);

RwCamera *RwCameraBeginUpdate(RwCamera *camera);

RwCamera *RwCameraSetViewOffset(RwCamera *camera, const RwV2d *offset);

RwCamera *RwCameraSetNearClipPlane(RwCamera *camera, RwReal nearClip);

RwCamera *RwCameraSetFarClipPlane(RwCamera *camera, RwReal farClip);

RwFrustumTestResult RwCameraFrustumTestSphere(const RwCamera *camera, const RwSphere *sphere);

RwCamera *RwCameraClear(RwCamera *camera, RwRGBA *color, RwInt32 clearMode);

RwCamera *RwCameraShowRaster(RwCamera *camera, void *dev, RwUInt32 flags);

RwCamera *RwCameraSetProjection(RwCamera *camera, RwCameraProjection projection);

RwCamera *RwCameraSetViewWindow(RwCamera *camera, const RwV2d *viewWindow);

RwInt32 RwCameraRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                               RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);

RwInt32 RwCameraGetPluginOffset(RwUInt32 pluginID);

RwBool RwCameraValidatePlugins(const RwCamera *camera);

RwBool RwCameraDestroy(RwCamera *camera);

RwCamera *RwCameraCreate();

RwCamera *RwCameraClone(RwCamera *camera);

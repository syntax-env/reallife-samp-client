#pragma once

#include "../../driver/mbr/drvmodel.h"
#include "../../os/mbr/ostypes.h"
#include "baimmedi.h"

enum RwCoreDeviceSystemFn
{
    rwDEVICESYSTEMOPEN,
    rwDEVICESYSTEMCLOSE,
    rwDEVICESYSTEMSTART,
    rwDEVICESYSTEMSTOP,
    rwDEVICESYSTEMREGISTER,
    rwDEVICESYSTEMGETNUMMODES,
    rwDEVICESYSTEMGETMODEINFO,
    rwDEVICESYSTEMUSEMODE,
    rwDEVICESYSTEMFOCUS,
    rwDEVICESYSTEMINITPIPELINE,
    rwDEVICESYSTEMGETMODE,
    rwDEVICESYSTEMSTANDARDS,
    rwDEVICESYSTEMGETTEXMEMSIZE,
    rwDEVICESYSTEMGETNUMSUBSYSTEMS,
    rwDEVICESYSTEMGETSUBSYSTEMINFO,
    rwDEVICESYSTEMGETCURRENTSUBSYSTEM,
    rwDEVICESYSTEMSETSUBSYSTEM,
    rwDEVICESYSTEMFINALIZESTART,
    rwDEVICESYSTEMINITIATESTOP,
    rwDEVICESYSTEMGETMAXTEXTURESIZE,
    rwDEVICESYSTEMRXPIPELINEREQUESTPIPE,
    rwDEVICESYSTEMGETMETRICBLOCK,
    rwDEVICESYSTEMGETID,
    rwDEVICESYSTEMDD = 4096,
    rwCOREDEVICESYSTEMFNFORCEENUMSIZEINT = 2147483647,
};

typedef RwBool (*RwStandardFunc)(void *, void *, RwInt32);

typedef struct RwEngineOpenParams RwEngineOpenParams;

struct RwEngineOpenParams
{
    void *displayID;
};

typedef RwBool (*RwSystemFunc)(RwInt32, void *, void *, RwInt32);

typedef RwBool (*RwRenderStateSetFunction)(RwRenderState, void *);

typedef RwBool (*RwRenderStateGetFunction)(RwRenderState, void *);

typedef RwBool (*RwIm2DRenderLineFunction)(RwIm2DVertex *, RwInt32, RwInt32, RwInt32);

typedef RwBool (*RwIm2DRenderTriangleFunction)(RwIm2DVertex *, RwInt32, RwInt32, RwInt32, RwInt32);

typedef RwBool (*RwIm2DRenderPrimitiveFunction)(RwPrimitiveType, RwIm2DVertex *, RwInt32);

typedef RwBool (*RwIm2DRenderIndexedPrimitiveFunction)(RwPrimitiveType, RwIm2DVertex *, RwInt32, RwImVertexIndex *,
                                                       RwInt32);

typedef RwBool (*RwIm3DRenderLineFunction)(RwInt32, RwInt32);

typedef RwBool (*RwIm3DRenderTriangleFunction)(RwInt32, RwInt32, RwInt32);

typedef RwBool (*RwIm3DRenderPrimitiveFunction)(RwPrimitiveType);

typedef RwBool (*RwIm3DRenderIndexedPrimitiveFunction)(RwPrimitiveType, RwImVertexIndex *, RwInt32);

typedef struct RwDevice RwDevice;

struct RwDevice
{
    RwReal gammaCorrection;
    RwSystemFunc fpSystem;
    RwReal zBufferNear;
    RwReal zBufferFar;
    RwRenderStateSetFunction fpRenderStateSet;
    RwRenderStateGetFunction fpRenderStateGet;
    RwIm2DRenderLineFunction fpIm2DRenderLine;
    RwIm2DRenderTriangleFunction fpIm2DRenderTriangle;
    RwIm2DRenderPrimitiveFunction fpIm2DRenderPrimitive;
    RwIm2DRenderIndexedPrimitiveFunction fpIm2DRenderIndexedPrimitive;
    RwIm3DRenderLineFunction fpIm3DRenderLine;
    RwIm3DRenderTriangleFunction fpIm3DRenderTriangle;
    RwIm3DRenderPrimitiveFunction fpIm3DRenderPrimitive;
    RwIm3DRenderIndexedPrimitiveFunction fpIm3DRenderIndexedPrimitive;
};

typedef struct RwMetrics RwMetrics;

typedef struct RwSubSystemInfo RwSubSystemInfo;

struct RwSubSystemInfo
{
    RwChar name[80];
};

enum RwVideoModeFlag
{
    rwVIDEOMODEEXCLUSIVE = 1,
    rwVIDEOMODEINTERLACE,
    rwVIDEOMODEFFINTERLACE = 4,
    rwVIDEOMODEFSAA0 = 8,
    rwVIDEOMODEFSAA1 = 16,
    rwVIDEOMODEFLAGFORCEENUMSIZEINT = 2147483647,
};

typedef RwVideoModeFlag RwVideoModeFlag;

typedef struct RwVideoMode RwVideoMode;

struct RwVideoMode
{
    RwInt32 width;
    RwInt32 height;
    RwInt32 depth;
    RwVideoModeFlag flags;
};

enum RwEngineInitFlag
{
    rwENGINEINITFREELISTS,
    rwENGINEINITNOFREELISTS,
    rwENGINEINITFLAGFORCEENUMSIZEINT = 2147483647,
};

struct RwMemoryFunctions;

// defined in badevice.cpp
RwUInt32 _rwGetNumEngineInstances();
RwBool RwEngineInit(const RwMemoryFunctions *memFuncs, RwUInt32 openFlags, RwUInt32 resArenaSize);
RwBool RwEngineOpen(RwEngineOpenParams *initParams);
RwBool RwEngineStart();
RwBool RwEngineStop();
RwBool RwEngineClose();
RwBool RwEngineTerm();

#include "batkreg.h"

RwInt32 RwEngineGetVersion();
RwInt32 RwEngineRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor initCB,
                               RwPluginObjectDestructor termCB);
RwInt32 RwEngineGetPluginOffset(RwUInt32 pluginID);

// defined in RWMBR/SDK/src/badevice.cpp (RenderWare's public header declares them with the device types)
RwVideoMode *RwEngineGetVideoModeInfo(RwVideoMode *modeinfo, RwInt32 modeIndex);
RwInt32 RwEngineGetCurrentVideoMode();

// defined in badevice.cpp
RwBool _rwDeviceSystemRequest(RwDevice *device, RwInt32 requestID, void *pOut, void *pInOut, RwInt32 numIn);

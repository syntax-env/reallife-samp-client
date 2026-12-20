#pragma once

#include "../os/mbr/ostypes.h"
#include "bacamera.h"
#include "plcore/bastream.h"
#include "plcore/batkreg.h"
#include "plcore/batypes.h"

typedef struct rwStreamCamera RwCameraChunkInfo;

typedef struct rwStreamCamera rwStreamCamera;

struct rwStreamCamera
{
    RwV2d viewWindow;
    RwV2d viewOffset;
    RwReal nearPlane;
    RwReal farPlane;
    RwReal fogPlane;
    RwUInt32 projection;
};

// functions (defined in babincam.cpp)
RwInt32 RwCameraRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                     RwPluginDataChunkWriteCallBack writeCB,
                                     RwPluginDataChunkGetSizeCallBack getSizeCB);

RwInt32 RwCameraSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB);

RwUInt32 RwCameraStreamGetSize(const RwCamera *camera);

const RwCamera *RwCameraStreamWrite(const RwCamera *camera, RwStream *stream);

RwCamera *RwCameraStreamRead(RwStream *stream);

RwCameraChunkInfo *RwCameraChunkInfoRead(RwStream *stream, RwCameraChunkInfo *cameraChunkInfo, RwInt32 *bytesRead);

#pragma once

#include "../../os/mbr/ostypes.h"
#include "../../src/bacamera.h"
#include "../../src/baimage.h"

typedef RwCamera *(*RtTileRenderCallBack)(RwCamera *, RwInt32, RwInt32, void *);
typedef RwImage *(*RtTileArchiveCallBack)(RwImage *, RwInt32, RwInt32, void *);

// defined in tool/tilerd/rttilerd.cpp
RwCamera *RtTileRender(RwCamera *camera, RwInt32 iWidth, RwInt32 iHeight, RwInt32 tWidth, RwInt32 tHeight,
                       RtTileRenderCallBack renderCallBack, RtTileArchiveCallBack archiveCallBack, void *pData);
RwImage *RtTileDefaultArchive(RwImage *image, RwInt32 x, RwInt32 y, void *pData);

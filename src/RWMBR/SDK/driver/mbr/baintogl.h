#pragma once

#include "../../os/mbr/ostypes.h"
#include "../../src/plcore/baimmedi.h"
#include "../../src/plcore/badevice.h"

class RQRenderTarget;
class RQTexture;

typedef struct
{
    RQTexture *tex;
    RwTextureAddressMode addressModeU;
    RwTextureAddressMode addressModeV;
    RwTextureFilterMode filterMode;
    RwInt32 lockRefCount;
    RwUInt8 dxtFormat;
    RwUInt8 cube;
    RwUInt8 alpha;
    RQRenderTarget *rt;
} _rwGlRasterExt;

// defined in baintogl.cpp
extern "C" RwInt32 RasterExtOffset;

#define RASTEREXTFROMRASTER(_raster) ((_rwGlRasterExt *)(((RwUInt8 *)(_raster)) + RasterExtOffset))

// defined in baintogl.cpp
RwDevice *_rwDeviceGetHandle();

// defined in bawines2.cpp
RwBool _rwDeviceRegisterPlugin();

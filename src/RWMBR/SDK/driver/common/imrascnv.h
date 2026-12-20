#pragma once

#include "../../os/mbr/ostypes.h"
#include "../../src/baimage.h"
#include "../../src/plcore/bacolor.h"

enum rwImageAlphaType
{
    rwIMAGEALPHA_OPAQUE = 1,
    rwIMAGEALPHA_MASKED,
    rwIMAGEALPHA_SMOOTH,
    rwIMAGEALPHATYPEFORCEENUMSIZEINT = 2147483647,
};

typedef rwImageAlphaType rwImageAlphaType;

typedef void (*mipmapPixFn)(RwRGBA *, const RwUInt8 *, const RwImage *, RwInt32);

void _rwRGBAFromImage8(RwRGBA *colOut, const RwUInt8 *pixel, const RwImage *image, RwInt32 size);
void _rwRGBAFromImage32(RwRGBA *colOut, const RwUInt8 *pixel, const RwImage *image, RwInt32 size);
rwImageAlphaType _rwImageFindAlphaType(RwImage *image);
RwInt32 _rwImageFindNearestPaletteColor(RwRGBA *palette, RwRGBA *color, RwInt32 palSize);
RwImage *_rwImageSetFromRaster8888(RwImage *image, RwUInt8 *rasPixels, RwInt32 rasStride);
RwImage *_rwImageSetFromRaster888(RwImage *image, RwUInt8 *rasPixels, RwInt32 rasStride);
RwImage *_rwImageSetFromRaster4444(RwImage *image, RwUInt8 *rasPixels, RwInt32 rasStride);
RwImage *_rwImageSetFromRaster1555(RwImage *image, RwUInt8 *rasPixels, RwInt32 rasStride);
RwImage *_rwImageSetFromRaster565(RwImage *image, RwUInt8 *rasPixels, RwInt32 rasStride);
RwBool _rwMipmapRasterSetFromImage8888(RwUInt8 *rasPixels, RwInt32 rasStride, RwImage *image, RwInt32 level);
RwBool _rwMipmapRasterSetFromImage888(RwUInt8 *rasPixels, RwInt32 rasStride, RwImage *image, RwInt32 level);
RwBool _rwMipmapRasterSetFromImage4444(RwUInt8 *rasPixels, RwInt32 rasStride, RwImage *image, RwInt32 level);
RwBool _rwMipmapRasterSetFromImage1555(RwUInt8 *rasPixels, RwInt32 rasStride, RwImage *image, RwInt32 level);
RwBool _rwMipmapRasterSetFromImage565(RwUInt8 *rasPixels, RwInt32 rasStride, RwImage *image, RwInt32 level);
RwBool _rwRasterSetFromImage8888(RwUInt8 *rasPixels, RwInt32 rasStride, RwImage *image);
RwBool _rwRasterSetFromImage888(RwUInt8 *rasPixels, RwInt32 rasStride, RwImage *image);
RwBool _rwRasterSetFromImage4444(RwUInt8 *rasPixels, RwInt32 rasStride, RwImage *image);
RwBool _rwRasterSetFromImage1555(RwUInt8 *rasPixels, RwInt32 rasStride, RwImage *image);
RwBool _rwRasterSetFromImage565(RwUInt8 *rasPixels, RwInt32 rasStride, RwImage *image);

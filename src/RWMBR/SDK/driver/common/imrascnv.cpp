// Image and raster pixel conversions shared by the drivers.
#include "imrascnv.h"
#include "../../src/plcore/batypes.h"

void _rwRGBAFromImage8(RwRGBA *colOut, const RwUInt8 *pixel, const RwImage *image, RwInt32 size)
{
    RwInt32 red, green, blue, alpha;
    RwInt32 y, x;
    RwRGBA *palette = image->palette;
    RwInt32 useSize = 1 << size;
    // Lines 109-112 of the original: the four sums are zeroed as statements (no rows of their own).
    red = 0;
    green = 0;
    blue = 0;
    alpha = 0;
    for (y = 0; y < useSize; y++)
    {
        const RwUInt8 *cur = pixel;

        for (x = 0; x < useSize; x++)
        {
            // cur is bumped (LSR folds it into pixel + x, so it keeps no location); indexing it with x gives
            // other phis and registers for the four sums.
            const RwRGBA *colIn = &palette[*cur++];

            red += colIn->red;
            green += colIn->green;
            blue += colIn->blue;
            alpha += colIn->alpha;
        }

        pixel += image->stride;
    }

    size *= 2;

    colOut->red = (RwUInt8)(red >> size);
    colOut->green = (RwUInt8)(green >> size);
    colOut->blue = (RwUInt8)(blue >> size);
    colOut->alpha = (RwUInt8)(alpha >> size);
}

void _rwRGBAFromImage32(RwRGBA *colOut, const RwUInt8 *pixel, const RwImage *image, RwInt32 size)
{
    RwInt32 red, green, blue, alpha;
    RwInt32 y, x;
    RwInt32 useSize = 1 << size;

    red = 0;
    green = 0;
    blue = 0;
    alpha = 0;
    for (y = 0; y < useSize; y++)
    {
        const RwRGBA *cur = (const RwRGBA *)pixel;

        for (x = 0; x < useSize; x++)
        {
            red += cur->red;
            green += cur->green;
            blue += cur->blue;
            alpha += cur->alpha;
            cur++;
        }

        pixel += image->stride;
    }

    size *= 2;

    colOut->red = (RwUInt8)(red >> size);
    colOut->green = (RwUInt8)(green >> size);
    colOut->blue = (RwUInt8)(blue >> size);
    colOut->alpha = (RwUInt8)(alpha >> size);
}

// The box filters that average a mip level's texel from the image, indexed by the image's depth - 1 (8 and 32 bits)
static const mipmapPixFn mipmapPixFns[32] = {
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, _rwRGBAFromImage8,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, _rwRGBAFromImage32,
};

rwImageAlphaType _rwImageFindAlphaType(RwImage *image)
{
    // Locals as the DWARF declares them (y, x; masked; width, height, stride); the loops walk pointers (cpInCur,
    // rpInCur), so the counters stay 32-bit on arm64
    RwInt32 y, x;
    RwBool masked = FALSE;
    RwInt32 width, height, stride;

    width = image->width;
    height = image->height;
    stride = image->stride;

    switch (image->depth)
    {
    case 4:
    case 8:
    {
        RwUInt8 *imagePixels = image->cpPixels;
        RwRGBA *palette = image->palette;

        for (y = 0; y < height; y++)
        {
            RwUInt8 *cpInCur = imagePixels;

            for (x = 0; x < width; x++)
            {
                // 0xf0 and up counts as opaque here (32-bit images need 0xff), 0x0f and below as masked out
                if (palette[*cpInCur].alpha < 0xf0)
                {
                    if (palette[*cpInCur].alpha > 0x0f)
                        return rwIMAGEALPHA_SMOOTH;
                    masked = TRUE;
                }
                cpInCur++;
            }
            imagePixels += stride;
        }
        break;
    }
    case 32:
    {
        RwUInt8 *imagePixels = image->cpPixels;

        for (y = 0; y < height; y++)
        {
            RwRGBA *rpInCur = (RwRGBA *)imagePixels;

            for (x = 0; x < width; x++)
            {
                if (rpInCur->alpha != 0xff)
                {
                    if (rpInCur->alpha > 0x0f)
                        return rwIMAGEALPHA_SMOOTH;
                    masked = TRUE;
                }
                rpInCur++;
            }
            imagePixels += stride;
        }
        break;
    }
    }

    if (masked)
        return rwIMAGEALPHA_MASKED;

    return rwIMAGEALPHA_OPAQUE;
}

RwInt32 _rwImageFindNearestPaletteColor(RwRGBA *palette, RwRGBA *color, RwInt32 palSize)
{
    // The DWARF has the three on one line; i goes last for the loop header's phi order (the preheader sets i first,
    // which keeps BranchFolding from hoisting nearestColor's zero over the guard)
    RwInt32 nearestColor, nearestError, i;

    nearestError = 0x7fffffff;
    nearestColor = 0;

    for (i = 0; i < palSize; i++)
    {
        RwRGBA colorError;
        RwInt32 error;

        colorError.red = color->red - palette->red;
        colorError.green = color->green - palette->green;
        colorError.blue = color->blue - palette->blue;
        colorError.alpha = color->alpha - palette->alpha;

        // the colour channels weighted by their share of luminance (30/59/11)
        error = colorError.red * colorError.red * 30 + colorError.green * colorError.green * 59 +
                colorError.blue * colorError.blue * 11 + colorError.alpha * colorError.alpha * 50;
        if (error < nearestError)
        {
            nearestColor = i;
            nearestError = error;
        }
        palette++;
    }

    return nearestColor;
}

RwImage *_rwImageSetFromRaster8888(RwImage *image, RwUInt8 *rasPixels, RwInt32 rasStride)
{
    RwInt32 x, y, width, height;
    RwUInt8 *imagePixels;
    RwInt32 imageStride;

    width = image->width;
    height = image->height;
    imagePixels = image->cpPixels;
    imageStride = image->stride;

    for (y = 0; y < height; y++)
    {
        RwRGBA *rpOut = (RwRGBA *)imagePixels;
        RwUInt32 *npIn = (RwUInt32 *)rasPixels;

        for (x = 0; x < width; x++)
        {
            RwUInt32 pixel = *npIn++;

            // original bug: the shifts are one byte short for alpha and red (ARGB's are 24 and 16), so alpha gets red
            // and red gets green
            rpOut->alpha = (RwUInt8)(pixel >> 16);
            rpOut->red = (RwUInt8)(pixel >> 8);
            rpOut->green = (RwUInt8)(pixel >> 8);
            rpOut->blue = (RwUInt8)(pixel);
            rpOut++;
        }

        imagePixels += imageStride;
        rasPixels += rasStride;
    }

    return image;
}

RwImage *_rwImageSetFromRaster888(RwImage *image, RwUInt8 *rasPixels, RwInt32 rasStride)
{
    RwInt32 x, y, width, height;
    RwUInt8 *imagePixels;
    RwInt32 imageStride;

    width = image->width;
    height = image->height;
    imagePixels = image->cpPixels;
    imageStride = image->stride;

    for (y = 0; y < height; y++)
    {
        RwRGBA *rpOut = (RwRGBA *)imagePixels;
        RwUInt32 *npIn = (RwUInt32 *)rasPixels;

        for (x = 0; x < width; x++)
        {
            RwUInt32 pixel = *npIn++;

            rpOut->alpha = (RwUInt8)(0xff);
            rpOut->red = (RwUInt8)(pixel >> 8);  // original bug: green's byte (red's is pixel >> 16), as in 8888
            rpOut->green = (RwUInt8)(pixel >> 8);
            rpOut->blue = (RwUInt8)(pixel);
            rpOut++;
        }

        imagePixels += imageStride;
        rasPixels += rasStride;
    }

    return image;
}

RwImage *_rwImageSetFromRaster4444(RwImage *image, RwUInt8 *rasPixels, RwInt32 rasStride)
{
    RwInt32 x, y, width, height;
    RwUInt8 *imagePixels;
    RwInt32 imageStride;

    width = image->width;
    height = image->height;
    imagePixels = image->cpPixels;
    imageStride = image->stride;

    for (y = 0; y < height; y++)
    {
        RwRGBA *rpOut = (RwRGBA *)imagePixels;
        RwUInt16 *npIn = (RwUInt16 *)rasPixels;

        for (x = 0; x < width; x++)
        {
            RwUInt16 inPixel = *npIn++;
            RwUInt32 pixelAs8888;

            // pixelAs8888 has no location; its expression is unconfirmed, it gives the rows' order (512, 513, then the
            // four byte stores on one row, 515)
            // original bug: the nibbles land one channel off (ARGB 4444 has alpha in bits 12-15): alpha gets red's
            // nibble, red and green both green's, blue blue's
            pixelAs8888 = (inPixel & 0xf0) | ((inPixel << 4) & 0xf0) << 8;
            rpOut->alpha = (RwUInt8)((inPixel >> 4) & 0xf0);
            rpOut->red = (RwUInt8)(pixelAs8888);
            rpOut->green = (RwUInt8)(pixelAs8888);
            rpOut->blue = (RwUInt8)(pixelAs8888 >> 8);
            rpOut++;
        }

        imagePixels += imageStride;
        rasPixels += rasStride;
    }

    return image;
}

RwImage *_rwImageSetFromRaster1555(RwImage *image, RwUInt8 *rasPixels, RwInt32 rasStride)
{
    RwInt32 x, y, width, height;
    RwUInt8 *imagePixels;
    RwInt32 imageStride;

    width = image->width;
    height = image->height;
    imagePixels = image->cpPixels;
    imageStride = image->stride;

    for (y = 0; y < height; y++)
    {
        RwRGBA *rpOut = (RwRGBA *)imagePixels;
        RwUInt16 *npIn = (RwUInt16 *)rasPixels;

        for (x = 0; x < width; x++)
        {
            RwUInt16 pixel = *npIn++;

            rpOut->alpha = (RwUInt8)((pixel & 0x8000) ? 0xff : 0x00);
            rpOut->red = (RwUInt8)((pixel >> 7) & 0xf8);
            rpOut->green = (RwUInt8)((pixel >> 2) & 0xf8);
            rpOut->blue = (RwUInt8)(pixel << 3);
            rpOut++;
        }

        imagePixels += imageStride;
        rasPixels += rasStride;
    }

    return image;
}

RwImage *_rwImageSetFromRaster565(RwImage *image, RwUInt8 *rasPixels, RwInt32 rasStride)
{
    RwInt32 x, y, width, height;
    RwUInt8 *imagePixels;
    RwInt32 imageStride;

    width = image->width;
    height = image->height;
    imagePixels = image->cpPixels;
    imageStride = image->stride;

    for (y = 0; y < height; y++)
    {
        RwRGBA *rpOut = (RwRGBA *)imagePixels;
        RwUInt16 *npIn = (RwUInt16 *)rasPixels;

        for (x = 0; x < width; x++)
        {
            RwUInt16 pixel = *npIn++;

            rpOut->alpha = (RwUInt8)(0xff);
            rpOut->red = (RwUInt8)((pixel >> 8) & 0xf8);
            rpOut->green = (RwUInt8)((pixel >> 3) & 0xfc);
            rpOut->blue = (RwUInt8)(pixel << 3);
            rpOut++;
        }

        imagePixels += imageStride;
        rasPixels += rasStride;
    }

    return image;
}

RwBool _rwMipmapRasterSetFromImage8888(RwUInt8 *rasPixels, RwInt32 rasStride, RwImage *image, RwInt32 level)
{
    mipmapPixFn getMipmapTexel;
    RwUInt8 *imagePixels;
    RwInt32 x, y, targetWidth, targetHeight, xStep, yStep;

    getMipmapTexel = mipmapPixFns[image->depth - 1];
    imagePixels = image->cpPixels;
    targetHeight = image->height >> level;
    targetWidth = image->width >> level;
    yStep = image->stride << level;
    xStep = 1 << level;

    for (y = 0; y < targetHeight; y++)
    {
        RwUInt8 *inCur = imagePixels;
        RwUInt32 *outCur = (RwUInt32 *)rasPixels;

        for (x = 0; x < targetWidth; x++)
        {
            RwRGBA colOut;

            getMipmapTexel(&colOut, inCur, image, level);
            *outCur++ = (RwUInt32)((colOut.alpha << 24) | (colOut.red << 16) | (colOut.green << 8) | colOut.blue);
            inCur += xStep;
        }

        imagePixels += yStep;
        rasPixels += rasStride;
    }

    return TRUE;
}

RwBool _rwMipmapRasterSetFromImage888(RwUInt8 *rasPixels, RwInt32 rasStride, RwImage *image, RwInt32 level)
{
    mipmapPixFn getMipmapTexel;
    RwUInt8 *imagePixels;
    RwInt32 x, y, targetWidth, targetHeight, xStep, yStep;

    getMipmapTexel = mipmapPixFns[image->depth - 1];
    imagePixels = image->cpPixels;
    targetHeight = image->height >> level;
    targetWidth = image->width >> level;
    yStep = image->stride << level;
    xStep = 1 << level;

    for (y = 0; y < targetHeight; y++)
    {
        RwUInt8 *inCur = imagePixels;
        RwUInt32 *outCur = (RwUInt32 *)rasPixels;

        for (x = 0; x < targetWidth; x++)
        {
            RwRGBA colOut;

            getMipmapTexel(&colOut, inCur, image, level);
            *outCur++ = (RwUInt32)((colOut.red << 16) | (colOut.green << 8) | colOut.blue | 0xff000000);
            inCur += xStep;
        }

        imagePixels += yStep;
        rasPixels += rasStride;
    }

    return TRUE;
}

RwBool _rwMipmapRasterSetFromImage4444(RwUInt8 *rasPixels, RwInt32 rasStride, RwImage *image, RwInt32 level)
{
    mipmapPixFn getMipmapTexel;
    RwUInt8 *imagePixels;
    RwInt32 x, y, targetWidth, targetHeight, xStep, yStep;

    getMipmapTexel = mipmapPixFns[image->depth - 1];
    imagePixels = image->cpPixels;
    targetHeight = image->height >> level;
    targetWidth = image->width >> level;
    yStep = image->stride << level;
    xStep = 1 << level;

    for (y = 0; y < targetHeight; y++)
    {
        RwUInt8 *inCur = imagePixels;
        RwUInt16 *outCur = (RwUInt16 *)rasPixels;

        for (x = 0; x < targetWidth; x++)
        {
            RwRGBA colOut;

            getMipmapTexel(&colOut, inCur, image, level);
            *outCur++ = (RwUInt16)(((colOut.alpha << 8) & 0xf000) | ((colOut.red << 4) & 0xf00) |
                                   (colOut.green & 0xf0) | (colOut.blue >> 4));
            inCur += xStep;
        }

        imagePixels += yStep;
        rasPixels += rasStride;
    }

    return TRUE;
}

RwBool _rwMipmapRasterSetFromImage1555(RwUInt8 *rasPixels, RwInt32 rasStride, RwImage *image, RwInt32 level)
{
    mipmapPixFn getMipmapTexel;
    RwUInt8 *imagePixels;
    RwInt32 x, y, targetWidth, targetHeight, xStep, yStep;

    getMipmapTexel = mipmapPixFns[image->depth - 1];
    imagePixels = image->cpPixels;
    targetHeight = image->height >> level;
    targetWidth = image->width >> level;
    yStep = image->stride << level;
    xStep = 1 << level;

    for (y = 0; y < targetHeight; y++)
    {
        RwUInt8 *inCur = imagePixels;
        RwUInt16 *outCur = (RwUInt16 *)rasPixels;

        for (x = 0; x < targetWidth; x++)
        {
            RwRGBA colOut;

            getMipmapTexel(&colOut, inCur, image, level);
            *outCur++ = (RwUInt16)(((colOut.alpha << 8) & 0x8000) | ((colOut.red << 7) & 0x7c00) |
                                   ((colOut.green << 2) & 0x3e0) | (colOut.blue >> 3));
            inCur += xStep;
        }

        imagePixels += yStep;
        rasPixels += rasStride;
    }

    return TRUE;
}

RwBool _rwMipmapRasterSetFromImage565(RwUInt8 *rasPixels, RwInt32 rasStride, RwImage *image, RwInt32 level)
{
    mipmapPixFn getMipmapTexel;
    RwUInt8 *imagePixels;
    RwInt32 x, y, targetWidth, targetHeight, xStep, yStep;

    getMipmapTexel = mipmapPixFns[image->depth - 1];
    imagePixels = image->cpPixels;
    targetHeight = image->height >> level;
    targetWidth = image->width >> level;
    yStep = image->stride << level;
    xStep = 1 << level;

    for (y = 0; y < targetHeight; y++)
    {
        RwUInt8 *inCur = imagePixels;
        RwUInt16 *outCur = (RwUInt16 *)rasPixels;

        for (x = 0; x < targetWidth; x++)
        {
            RwRGBA colOut;

            getMipmapTexel(&colOut, inCur, image, level);
            *outCur++ = (RwUInt16)(((colOut.red << 8) & 0xf800) | ((colOut.green << 3) & 0x7e0) | (colOut.blue >> 3));
            inCur += xStep;
        }

        imagePixels += yStep;
        rasPixels += rasStride;
    }

    return TRUE;
}

RwBool _rwRasterSetFromImage8888(RwUInt8 *rasPixels, RwInt32 rasStride, RwImage *image)
{
    RwInt32 width = image->width, height = image->height, y, x;
    RwUInt8 *imagePixels = image->cpPixels;
    RwInt32 imageStride = image->stride;

    switch (image->depth)
    {
    case 4:
    case 8:
    {
        RwRGBA *palette = image->palette;

        for (y = 0; y < height; y++)
        {
            RwUInt32 *npOut = (RwUInt32 *)rasPixels;

            for (x = 0; x < width; x++)
            {
                RwRGBA *rpIn = &palette[imagePixels[x]];

                npOut[x] = (RwUInt32)((rpIn->alpha << 24) | (rpIn->red << 16) | (rpIn->green << 8) | rpIn->blue);
            }

            rasPixels += rasStride;
            imagePixels += imageStride;
        }
        break;
    }
    case 32:
    {
        for (y = 0; y < height; y++)
        {
            RwRGBA *rpIn = (RwRGBA *)imagePixels;
            RwUInt32 *npOut = (RwUInt32 *)rasPixels;

            for (x = 0; x < width; x++)
            {
                *npOut++ = (RwUInt32)((rpIn->alpha << 24) | (rpIn->red << 16) | (rpIn->green << 8) | rpIn->blue);
                rpIn++;
            }

            rasPixels += rasStride;
            imagePixels += imageStride;
        }
        break;
    }
    default:
    {
        return FALSE;
    }
    }

    return TRUE;
}

RwBool _rwRasterSetFromImage888(RwUInt8 *rasPixels, RwInt32 rasStride, RwImage *image)
{
    RwInt32 width = image->width, height = image->height, y, x;
    RwUInt8 *imagePixels = image->cpPixels;
    RwInt32 imageStride = image->stride;

    switch (image->depth)
    {
    case 4:
    case 8:
    {
        RwRGBA *palette = image->palette;

        for (y = 0; y < height; y++)
        {
            RwUInt32 *npOut = (RwUInt32 *)rasPixels;

            for (x = 0; x < width; x++)
            {
                RwRGBA *rpIn = &palette[imagePixels[x]];

                npOut[x] = (RwUInt32)((rpIn->red << 16) | (rpIn->green << 8) | rpIn->blue | 0xff000000);
            }

            rasPixels += rasStride;
            imagePixels += imageStride;
        }
        break;
    }
    case 32:
    {
        for (y = 0; y < height; y++)
        {
            RwRGBA *rpIn = (RwRGBA *)imagePixels;
            RwUInt32 *npOut = (RwUInt32 *)rasPixels;

            for (x = 0; x < width; x++)
            {
                *npOut++ = (RwUInt32)((rpIn->red << 16) | (rpIn->green << 8) | rpIn->blue | 0xff000000);
                rpIn++;
            }

            rasPixels += rasStride;
            imagePixels += imageStride;
        }
        break;
    }
    default:
    {
        return FALSE;
    }
    }

    return TRUE;
}

RwBool _rwRasterSetFromImage4444(RwUInt8 *rasPixels, RwInt32 rasStride, RwImage *image)
{
    RwInt32 width = image->width, height = image->height, y, x;
    RwUInt8 *imagePixels = image->cpPixels;
    RwInt32 imageStride = image->stride;

    switch (image->depth)
    {
    case 4:
    case 8:
    {
        RwRGBA *palette = image->palette;

        for (y = 0; y < height; y++)
        {
            RwUInt16 *npOut = (RwUInt16 *)rasPixels;

            for (x = 0; x < width; x++)
            {
                RwRGBA *rpIn = &palette[imagePixels[x]];

                npOut[x] = (RwUInt16)(((rpIn->alpha << 8) & 0xf000) | ((rpIn->red << 4) & 0xf00) |
                                      (rpIn->green & 0xf0) | (rpIn->blue >> 4));
            }

            rasPixels += rasStride;
            imagePixels += imageStride;
        }
        break;
    }
    case 32:
    {
        for (y = 0; y < height; y++)
        {
            RwRGBA *rpIn = (RwRGBA *)imagePixels;
            RwUInt16 *npOut = (RwUInt16 *)rasPixels;

            for (x = 0; x < width; x++)
            {
                *npOut++ = (RwUInt16)(((rpIn->alpha << 8) & 0xf000) | ((rpIn->red << 4) & 0xf00) |
                                      (rpIn->green & 0xf0) | (rpIn->blue >> 4));
                rpIn++;
            }

            rasPixels += rasStride;
            imagePixels += imageStride;
        }
        break;
    }
    default:
    {
        return FALSE;
    }
    }

    return TRUE;
}

RwBool _rwRasterSetFromImage1555(RwUInt8 *rasPixels, RwInt32 rasStride, RwImage *image)
{
    RwInt32 width = image->width, height = image->height, y, x;
    RwUInt8 *imagePixels = image->cpPixels;
    RwInt32 imageStride = image->stride;

    switch (image->depth)
    {
    case 4:
    case 8:
    {
        RwRGBA *palette = image->palette;

        for (y = 0; y < height; y++)
        {
            RwUInt16 *npOut = (RwUInt16 *)rasPixels;

            for (x = 0; x < width; x++)
            {
                RwRGBA *rpIn = &palette[imagePixels[x]];

                npOut[x] = (RwUInt16)(((rpIn->alpha << 8) & 0x8000) | ((rpIn->red << 7) & 0x7c00) |
                                      ((rpIn->green << 2) & 0x3e0) | (rpIn->blue >> 3));
            }

            rasPixels += rasStride;
            imagePixels += imageStride;
        }
        break;
    }
    case 32:
    {
        for (y = 0; y < height; y++)
        {
            RwRGBA *rpIn = (RwRGBA *)imagePixels;
            RwUInt16 *npOut = (RwUInt16 *)rasPixels;

            for (x = 0; x < width; x++)
            {
                *npOut++ = (RwUInt16)(((rpIn->alpha << 8) & 0x8000) | ((rpIn->red << 7) & 0x7c00) |
                                      ((rpIn->green << 2) & 0x3e0) | (rpIn->blue >> 3));
                rpIn++;
            }

            rasPixels += rasStride;
            imagePixels += imageStride;
        }
        break;
    }
    default:
    {
        return FALSE;
    }
    }

    return TRUE;
}

RwBool _rwRasterSetFromImage565(RwUInt8 *rasPixels, RwInt32 rasStride, RwImage *image)
{
    RwInt32 width = image->width, height = image->height, y, x;
    RwUInt8 *imagePixels = image->cpPixels;
    RwInt32 imageStride = image->stride;

    switch (image->depth)
    {
    case 4:
    case 8:
    {
        RwRGBA *palette = image->palette;

        for (y = 0; y < height; y++)
        {
            RwUInt16 *npOut = (RwUInt16 *)rasPixels;

            for (x = 0; x < width; x++)
            {
                RwRGBA *rpIn = &palette[imagePixels[x]];

                npOut[x] = (RwUInt16)(((rpIn->red << 8) & 0xf800) | ((rpIn->green << 3) & 0x7e0) | (rpIn->blue >> 3));
            }

            rasPixels += rasStride;
            imagePixels += imageStride;
        }
        break;
    }
    case 32:
    {
        for (y = 0; y < height; y++)
        {
            RwRGBA *rpIn = (RwRGBA *)imagePixels;
            RwUInt16 *npOut = (RwUInt16 *)rasPixels;

            for (x = 0; x < width; x++)
            {
                *npOut++ = (RwUInt16)(((rpIn->red << 8) & 0xf800) | ((rpIn->green << 3) & 0x7e0) | (rpIn->blue >> 3));
                rpIn++;
            }

            rasPixels += rasStride;
            imagePixels += imageStride;
        }
        break;
    }
    default:
    {
        return FALSE;
    }
    }

    return TRUE;
}

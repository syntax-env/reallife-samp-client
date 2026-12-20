// The OpenGL driver's raster/image conversions and pixel colour packing.
#include <string.h>

#include "../common/palquant.h"
#include "../../src/baimage.h"
#include "../../src/baraster.h"
#include "../../src/plcore/baerr.h"
#include "../../src/plcore/batypes.h"

// defined in baintogl.cpp
RwBool _rwOpenGLGetRasterFormat(void *inOut, void *ras, RwInt32 flags);
// defined in bautilgl.cpp
RwInt32 _rwOpenGLGetMaxSupportedTextureSize();

RwBool _rwOpenGLImageSetRaster(void *inImage, void *inRaster, RwInt32 num)
{
    RwRaster *raster = (RwRaster *)inRaster;
    RwImage *image = (RwImage *)inImage;
    RwBool alreadyPixelLocked = FALSE;
    RwBool alreadyPaletteLocked = FALSE;

    if (image->cpPixels)
    {
        RwInt32 x, y;
        RwUInt8 *srcPixels;
        RwUInt8 *dstPixels = image->cpPixels;
        RwRasterFormat format = (RwRasterFormat)RwRasterGetFormat(raster);

        if (image->width < raster->width || image->height < raster->height)
            return FALSE;

        if (!(format & (rwRASTERFORMATPAL4 | rwRASTERFORMATPAL8)))
        {
            if (image->depth != 32)
                return FALSE;
        }

        if ((format & rwRASTERFORMATPAL8) && image->depth < 8)
            return FALSE;

        if (raster->privateFlags & rwRASTERPIXELLOCKEDREAD)
        {
            alreadyPixelLocked = TRUE;
        }

        if (!alreadyPixelLocked)
        {
            if (!RwRasterLock(raster, 0, rwRASTERLOCKREAD))
                return FALSE;
        }

        srcPixels = raster->cpPixels;

        switch (format & (rwRASTERFORMATPIXELFORMATMASK | rwRASTERFORMATPAL4 | rwRASTERFORMATPAL8))
        {
        case rwRASTERFORMAT888:
        {
            for (y = 0; y < raster->height; y++)
            {
                RwRGBA *imageRGBAs = (RwRGBA *)dstPixels;
                RwUInt8 *rasterPixels = srcPixels;

                for (x = 0; x < raster->width; x++)
                {
                    RwUInt8 *nIn = rasterPixels;

                    imageRGBAs->alpha = 0xff;
                    imageRGBAs->red = nIn[0];
                    imageRGBAs->green = nIn[1];
                    imageRGBAs->blue = nIn[2];
                    imageRGBAs++;
                    rasterPixels += 3;
                }

                dstPixels += image->stride;
                srcPixels += raster->stride;
            }
            break;
        }
        case rwRASTERFORMAT8888:
        {
            for (y = 0; y < raster->height; y++)
            {
                RwRGBA *imageRGBAs = (RwRGBA *)dstPixels;
                RwUInt8 *rasterPixels = srcPixels;

                memcpy(imageRGBAs, rasterPixels, raster->width * sizeof(RwRGBA));

                dstPixels += image->stride;
                srcPixels += raster->stride;
            }
            break;
        }
        case rwRASTERFORMATPAL4 | rwRASTERFORMAT888:
        {
            if (image->depth == 4 || image->depth == 8)
            {
                RwRGBA *imagePalette = image->palette;
                RwUInt8 *rasterPalette = raster->palette;

                for (x = 0; x < 16; x++)
                {
                    imagePalette[x].red = rasterPalette[0];
                    imagePalette[x].green = rasterPalette[1];
                    imagePalette[x].blue = rasterPalette[2];
                    imagePalette[x].alpha = 0xff;
                    rasterPalette += 3;
                }

                for (y = 0; y < raster->height; y++)
                {
                    RwUInt8 *imagePixels = dstPixels;
                    RwUInt8 *rasterPixels = srcPixels;

                    for (x = 0; x < raster->width; x++)
                    {
                        *imagePixels = *rasterPixels;
                        imagePixels++;
                        rasterPixels++;
                    }

                    dstPixels += image->stride;
                    srcPixels += raster->stride;
                }
            }
            else if (image->depth == 32)
            {
                RwUInt8 *rasterPalette = raster->palette;

                for (y = 0; y < raster->height; y++)
                {
                    RwRGBA *imagePixels = (RwRGBA *)dstPixels;
                    RwUInt8 *rasterPixels = srcPixels;

                    for (x = 0; x < raster->width; x++)
                    {
                        RwUInt8 *rasterPixel = &rasterPalette[*rasterPixels * 3];

                        imagePixels->red = rasterPixel[0];
                        imagePixels->green = rasterPixel[1];
                        imagePixels->blue = rasterPixel[2];
                        imagePixels->alpha = 0xff;
                        imagePixels++;
                        rasterPixels++;
                    }

                    dstPixels += image->stride;
                    srcPixels += raster->stride;
                }
            }
            else
            {
                RWERROR((E_RW_INVIMAGEDEPTH));
            }
            break;
        }
        case rwRASTERFORMATPAL4 | rwRASTERFORMAT8888:
        {
            if (image->depth == 4 || image->depth == 8)
            {
                RwRGBA *imagePalette = image->palette;
                RwRGBA *rasterPalette = (RwRGBA *)raster->palette;

                for (x = 0; x < 16; x++)
                {
                    imagePalette[x].red = rasterPalette[x].red;
                    imagePalette[x].green = rasterPalette[x].green;
                    imagePalette[x].blue = rasterPalette[x].blue;
                    imagePalette[x].alpha = rasterPalette[x].alpha;
                }

                for (y = 0; y < raster->height; y++)
                {
                    RwUInt8 *imagePixels = dstPixels;
                    RwUInt8 *rasterPixels = srcPixels;

                    for (x = 0; x < raster->width; x++)
                    {
                        *imagePixels = *rasterPixels;
                        imagePixels++;
                        rasterPixels++;
                    }

                    dstPixels += image->stride;
                    srcPixels += raster->stride;
                }
            }
            else if (image->depth == 32)
            {
                RwRGBA *rasterPalette = (RwRGBA *)raster->palette;

                for (y = 0; y < raster->height; y++)
                {
                    RwRGBA *imagePixels = (RwRGBA *)dstPixels;
                    RwUInt8 *rasterPixels = srcPixels;

                    for (x = 0; x < raster->width; x++)
                    {
                        *imagePixels = rasterPalette[*rasterPixels];
                        imagePixels++;
                        rasterPixels++;
                    }

                    dstPixels += image->stride;
                    srcPixels += raster->stride;
                }
            }
            else
            {
                RWERROR((E_RW_INVIMAGEDEPTH));
            }
            break;
        }
        case rwRASTERFORMATPAL8 | rwRASTERFORMAT888:
        {
            if (image->depth == 8)
            {
                RwRGBA *imagePalette = image->palette;
                RwUInt8 *rasterPalette = raster->palette;

                for (x = 0; x < 256; x++)
                {
                    imagePalette[x].red = rasterPalette[0];
                    imagePalette[x].green = rasterPalette[1];
                    imagePalette[x].blue = rasterPalette[2];
                    imagePalette[x].alpha = 0xff;
                    rasterPalette += 3;
                }

                for (y = 0; y < raster->height; y++)
                {
                    RwUInt8 *imagePixels = dstPixels;
                    RwUInt8 *rasterPixels = srcPixels;

                    for (x = 0; x < raster->width; x++)
                    {
                        *imagePixels = *rasterPixels;
                        imagePixels++;
                        rasterPixels++;
                    }

                    dstPixels += image->stride;
                    srcPixels += raster->stride;
                }
            }
            else if (image->depth == 32)
            {
                RwUInt8 *rasterPalette = raster->palette;

                for (y = 0; y < raster->height; y++)
                {
                    RwRGBA *imagePixels = (RwRGBA *)dstPixels;
                    RwUInt8 *rasterPixels = srcPixels;

                    for (x = 0; x < raster->width; x++)
                    {
                        RwUInt8 *rasterPixel = &rasterPalette[*rasterPixels * 3];

                        imagePixels->red = rasterPixel[0];
                        imagePixels->green = rasterPixel[1];
                        imagePixels->blue = rasterPixel[2];
                        imagePixels->alpha = 0xff;
                        imagePixels++;
                        rasterPixels++;
                    }

                    dstPixels += image->stride;
                    srcPixels += raster->stride;
                }
            }
            else
            {
                RWERROR((E_RW_INVIMAGEDEPTH));
            }
            break;
        }
        case rwRASTERFORMATPAL8 | rwRASTERFORMAT8888:
        {
            if (image->depth == 8)
            {
                RwRGBA *imagePalette = image->palette;
                RwRGBA *rasterPalette = (RwRGBA *)raster->palette;

                for (x = 0; x < 256; x++)
                {
                    imagePalette[x].red = rasterPalette[x].red;
                    imagePalette[x].green = rasterPalette[x].green;
                    imagePalette[x].blue = rasterPalette[x].blue;
                    imagePalette[x].alpha = rasterPalette[x].alpha;
                }

                for (y = 0; y < raster->height; y++)
                {
                    RwUInt8 *imagePixels = dstPixels;
                    RwUInt8 *rasterPixels = srcPixels;

                    for (x = 0; x < raster->width; x++)
                    {
                        *imagePixels = *rasterPixels;
                        imagePixels++;
                        rasterPixels++;
                    }

                    dstPixels += image->stride;
                    srcPixels += raster->stride;
                }
            }
            else if (image->depth == 32)
            {
                RwRGBA *rasterPalette = (RwRGBA *)raster->palette;

                for (y = 0; y < raster->height; y++)
                {
                    RwRGBA *imagePixels = (RwRGBA *)dstPixels;
                    RwUInt8 *rasterPixels = srcPixels;

                    for (x = 0; x < raster->width; x++)
                    {
                        *imagePixels = rasterPalette[*rasterPixels];
                        imagePixels++;
                        rasterPixels++;
                    }

                    dstPixels += image->stride;
                    srcPixels += raster->stride;
                }
            }
            else
            {
                RWERROR((E_RW_INVIMAGEDEPTH));
            }
            break;
        }
        default:
        {
            RWERROR((E_RW_INVRASTERFORMAT));
            break;
        }
        }

        if (!alreadyPixelLocked)
            RwRasterUnlock(raster);

        if (format & (rwRASTERFORMATPAL4 | rwRASTERFORMATPAL8))
        {
            if (!alreadyPaletteLocked)
                RwRasterUnlockPalette(raster);
        }

        return TRUE;
    }

    return FALSE;
}

static RwBool OpenGLRasterNormalSetImage(RwRaster *raster, RwImage *image)
{
    RwRasterFormat format = (RwRasterFormat)RwRasterGetFormat(raster);

    if (image->depth == 4 || image->depth == 8)
    {
        RwUInt8 *imgPixels = image->cpPixels;
        RwRGBA *palette = image->palette;
        RwUInt8 *rasPixels = raster->cpPixels;
        RwInt32 y, x;

        switch (format & rwRASTERFORMATPIXELFORMATMASK)
        {
        case rwRASTERFORMAT888:
        {
            for (y = 0; y < image->height; y++)
            {
                RwUInt8 *imgPixelsCur = imgPixels;
                RwUInt8 *rasPixelsCur = rasPixels;

                for (x = 0; x < image->width; x++)
                {
                    RwRGBA *col = &palette[*imgPixelsCur];

                    rasPixelsCur[0] = col->red;
                    rasPixelsCur[1] = col->green;
                    rasPixelsCur[2] = col->blue;
                    imgPixelsCur++;
                    rasPixelsCur += 3;
                }

                imgPixels += image->stride;
                rasPixels += raster->stride;
            }
            break;
        }
        case rwRASTERFORMAT8888:
        {
            for (y = 0; y < image->height; y++)
            {
                RwUInt8 *imgPixelsCur = imgPixels;
                RwUInt8 *rasPixelsCur = rasPixels;

                for (x = 0; x < image->width; x++)
                {
                    RwRGBA *col = &palette[*imgPixelsCur];

                    rasPixelsCur[0] = col->red;
                    rasPixelsCur[1] = col->green;
                    rasPixelsCur[2] = col->blue;
                    rasPixelsCur[3] = col->alpha;
                    imgPixelsCur++;
                    rasPixelsCur += 4;
                }

                imgPixels += image->stride;
                rasPixels += raster->stride;
            }
            break;
        }
        default:
        {
            RWERROR((E_RW_INVRASTERFORMAT));
            return FALSE;
        }
        }
    }
    else
    {
        RwUInt8 *rasPixels = raster->cpPixels;
        RwUInt8 *imgPixels = image->cpPixels;
        RwInt32 y, x;

        switch (format & rwRASTERFORMATPIXELFORMATMASK)
        {
        case rwRASTERFORMAT888:
        {
            for (y = 0; y < image->height; y++)
            {
                RwRGBA *col = (RwRGBA *)imgPixels;
                RwUInt8 *rasPixelsCur = rasPixels;

                for (x = 0; x < image->width; x++)
                {
                    rasPixelsCur[0] = col->red;
                    rasPixelsCur[1] = col->green;
                    rasPixelsCur[2] = col->blue;
                    col++;
                    rasPixelsCur += 3;
                }

                imgPixels += image->stride;
                rasPixels += raster->stride;
            }
            break;
        }
        case rwRASTERFORMAT8888:
        {
            for (y = 0; y < image->height; y++)
            {
                RwRGBA *col = (RwRGBA *)imgPixels;
                RwUInt8 *rasPixelsCur = rasPixels;

                for (x = 0; x < image->width; x++)
                {
                    rasPixelsCur[0] = col->red;
                    rasPixelsCur[1] = col->green;
                    rasPixelsCur[2] = col->blue;
                    rasPixelsCur[3] = col->alpha;
                    col++;
                    rasPixelsCur += 4;
                }

                imgPixels += image->stride;
                rasPixels += raster->stride;
            }
            break;
        }
        default:
        {
            RWERROR((E_RW_INVRASTERFORMAT));
            return FALSE;
        }
        }
    }

    return TRUE;
}

static RwBool OpenGLRasterPalettisedSetFromImage(RwRaster *raster, RwImage *image)
{
    RwRasterFormat format;
    RwInt32 imageDepth, rasterPalSize, i;
    RwUInt8 *OGLpal = raster->palette;
    RwUInt8 *imgPixels = image->cpPixels;

    format = (RwRasterFormat)RwRasterGetFormat(raster);
    imageDepth = image->depth;
    if (format & rwRASTERFORMATPAL4)
        rasterPalSize = 16;
    else
        rasterPalSize = 256;

    if (((imageDepth != 4) && (rasterPalSize == 16)) || ((imageDepth != 8) && (rasterPalSize == 256)))
    {
        rwPalQuant palQuant;
        RwRGBA palette[256];
        RwBool palQuantInitState;

        palQuantInitState = _rwPalQuantInit(&palQuant);
        _rwPalQuantAddImage(&palQuant, image, 1.0f);
        _rwPalQuantResolvePalette(palette, rasterPalSize, &palQuant);
        _rwPalQuantMatchImage(raster->cpPixels, raster->stride, raster->depth, FALSE, &palQuant, image);

        switch (format & rwRASTERFORMATPIXELFORMATMASK)
        {
        case rwRASTERFORMAT888:
        {
            for (i = 0; i < rasterPalSize; i++)
            {
                OGLpal[i * 3 + 0] = palette[i].red;
                OGLpal[i * 3 + 1] = palette[i].green;
                OGLpal[i * 3 + 2] = palette[i].blue;
            }
            break;
        }
        case rwRASTERFORMAT8888:
        {
            for (i = 0; i < rasterPalSize; i++)
            {
                OGLpal[i * 4 + 0] = palette[i].red;
                OGLpal[i * 4 + 1] = palette[i].green;
                OGLpal[i * 4 + 2] = palette[i].blue;
                OGLpal[i * 4 + 3] = palette[i].alpha;
            }
            break;
        }
        default:
        {
            RWERROR((E_RW_INVRASTERFORMAT));
            return FALSE;
        }
        }

        _rwPalQuantTerm(&palQuant);
    }
    else
    {
        switch (format & rwRASTERFORMATPIXELFORMATMASK)
        {
        case rwRASTERFORMAT888:
        {
            for (i = 0; i < rasterPalSize; i++)
            {
                OGLpal[i * 3 + 0] = image->palette[i].red;
                OGLpal[i * 3 + 1] = image->palette[i].green;
                OGLpal[i * 3 + 2] = image->palette[i].blue;
            }
            break;
        }
        case rwRASTERFORMAT8888:
        {
            for (i = 0; i < rasterPalSize; i++)
            {
                OGLpal[i * 4 + 0] = image->palette[i].red;
                OGLpal[i * 4 + 1] = image->palette[i].green;
                OGLpal[i * 4 + 2] = image->palette[i].blue;
                OGLpal[i * 4 + 3] = image->palette[i].alpha;
            }
            break;
        }
        default:
        {
            RWERROR((E_RW_INVRASTERFORMAT));
            return FALSE;
        }
        }

        memcpy(raster->cpPixels, imgPixels, image->height * image->width);
    }

    return TRUE;
}

RwBool _rwOpenGLRasterSetImage(void *rasterIn, void *imageIn, RwInt32 flags)
{
    RwRaster *raster = (RwRaster *)rasterIn;
    RwImage *image = (RwImage *)imageIn;
    RwBool status;
    RwRasterFormat format;
    RwBool alreadyPixelLocked = FALSE;
    RwBool alreadyPaletteLocked = FALSE;

    format = (RwRasterFormat)RwRasterGetFormat(raster);

    if (raster->privateFlags & rwRASTERPIXELLOCKEDWRITE)
    {
        alreadyPixelLocked = TRUE;
    }

    if (!alreadyPixelLocked)
    {
        if (!RwRasterLock(raster, 0, rwRASTERLOCKWRITE | rwRASTERLOCKNOFETCH))
            return FALSE;
    }

    if (format & (rwRASTERFORMATPAL4 | rwRASTERFORMATPAL8))
        status = OpenGLRasterPalettisedSetFromImage(raster, image);
    else
        status = OpenGLRasterNormalSetImage(raster, image);

    if (format & (rwRASTERFORMATPAL4 | rwRASTERFORMATPAL8))
    {
        if (!alreadyPaletteLocked)
            RwRasterUnlockPalette(raster);
    }

    if (!alreadyPixelLocked)
        RwRasterUnlock(raster);

    return status;
}

RwBool _rwOpenGLRGBToPixel(void *pPixel, void *pCol, RwInt32 nFormat)
{
    RwRGBA *rpCol = (RwRGBA *)pCol;
    RwInt32 *npOut = (RwInt32 *)pPixel;

    switch (nFormat & rwRASTERFORMATPIXELFORMATMASK)
    {
    case rwRASTERFORMATDEFAULT:
    case rwRASTERFORMAT8888:
        *npOut = (rpCol->red << 24) | (rpCol->green << 16) | (rpCol->blue << 8) | rpCol->alpha;
        break;
    case rwRASTERFORMAT888:
        *npOut = (rpCol->red << 24) | (rpCol->green << 16) | (rpCol->blue << 8) | 0xff;
        break;
    default:
        RWERROR((E_RW_INVRASTERFORMAT));
        return FALSE;
    }

    return TRUE;
}

RwBool _rwOpenGLPixelToRGB(void *pRGB, void *pPixel, RwInt32 nFormat)
{
    RwRGBA *rpRGB = (RwRGBA *)pRGB;
    RwInt32 nPixel = *(RwInt32 *)pPixel;

    switch (nFormat & rwRASTERFORMATPIXELFORMATMASK)
    {
    case rwRASTERFORMATDEFAULT:
    case rwRASTERFORMAT8888:
        rpRGB->red = (RwUInt8)(nPixel >> 24);
        rpRGB->green = (RwUInt8)(nPixel >> 16);
        rpRGB->blue = (RwUInt8)(nPixel >> 8);
        rpRGB->alpha = (RwUInt8)nPixel;
        break;
    case rwRASTERFORMAT888:
        rpRGB->red = (RwUInt8)(nPixel >> 24);
        rpRGB->green = (RwUInt8)(nPixel >> 16);
        rpRGB->blue = (RwUInt8)(nPixel >> 8);
        rpRGB->alpha = 0xff;
        break;
    default:
        RWERROR((E_RW_INVRASTERFORMAT));
        return FALSE;
    }

    return TRUE;
}

static RwInt32 OpenGLFindMSB(RwInt32 nInt)
{
    RwInt32 nPos = -1;

    while (nInt)
    {
        nPos++;
        nInt >>= 1;
    }

    return nPos;
}

static void OpenGLImageFindFormat(RwImage *image, RwInt32 *format)
{
    RwInt32 width = image->width;
    RwInt32 height = image->height;
    RwInt32 depth = image->depth;
    RwInt32 stride = image->stride;
    RwUInt8 *pixels = image->cpPixels;
    RwInt32 x, y;

    if (depth == 4 || depth == 8)
    {
        RwRGBA *palette = image->palette;

        for (y = 0; y < height; y++)
        {
            RwUInt8 *currPixel = pixels;

            // walked with a pointer (the DWARF's currPixel), so x stays 32-bit on arm64
            for (x = 0; x < width; x++)
            {
                if (palette[*currPixel].alpha != 0xff)
                {
                    *format = rwRASTERFORMAT8888;
                    return;
                }
                currPixel++;
            }
            pixels += stride;
        }
    }
    else
    {
        for (y = 0; y < height; y++)
        {
            RwRGBA *currPixel = (RwRGBA *)pixels;

            for (x = 0; x < width; x++)
            {
                if (currPixel->alpha != 0xff)
                {
                    *format = rwRASTERFORMAT8888;
                    return;
                }
                currPixel++;
            }
            pixels += stride;
        }
    }

    *format = rwRASTERFORMAT888;
}

RwBool _rwOpenGLImageFindRasterFormat(void *pRaster, void *pImage, RwInt32 flags)
{
    RwRaster *rpRas = (RwRaster *)pRaster;
    RwImage *ipImage = (RwImage *)pImage;

    rpRas->width = ipImage->width;
    rpRas->height = ipImage->height;
    rpRas->depth = 0;

    if (!_rwOpenGLGetRasterFormat(NULL, rpRas, flags))
        return FALSE;

    switch (rpRas->cType)
    {
    case rwRASTERTYPETEXTURE:
    {
        RwInt32 format;
        RwInt32 maxTexSize = _rwOpenGLGetMaxSupportedTextureSize();

        if (rpRas->width > maxTexSize)
            rpRas->width = maxTexSize;
        if (rpRas->height > maxTexSize)
            rpRas->height = maxTexSize;

        // textures are rounded down to powers of two
        rpRas->width = 1 << OpenGLFindMSB(rpRas->width);
        rpRas->height = 1 << OpenGLFindMSB(rpRas->height);

        // 8888 if any pixel isn't opaque, else 888; cFormat keeps the format's high byte (RwRasterGetFormat)
        OpenGLImageFindFormat(ipImage, &format);
        rpRas->cFormat = (RwUInt8)((format | (flags & (rwRASTERFORMATMIPMAP | rwRASTERFORMATAUTOMIPMAP))) >> 8);

        return TRUE;
    }
    case rwRASTERTYPENORMAL:
    {
        RwInt32 maxTexSize = _rwOpenGLGetMaxSupportedTextureSize();

        if (rpRas->width > maxTexSize)
            rpRas->width = maxTexSize;
        if (rpRas->height > maxTexSize)
            rpRas->height = maxTexSize;

        return TRUE;
    }
    case rwRASTERTYPEZBUFFER:
    case rwRASTERTYPECAMERA:
        return TRUE;
    default:
        RWERROR((E_RW_INVRASTERFORMAT));
        return FALSE;
    }
}

#include "baimras.h"
#include "baresamp.h"
#include "plcore/balibtyp.h"

RwImage *RwImageSetFromRaster(RwImage *image, RwRaster *raster)
{
    if (RWSRCGLOBAL(stdFunc[rwSTANDARDIMAGEGETRASTER])(image, raster, 0))
    {
        return image;
    }

    return NULL;
}

RwRaster *RwRasterSetFromImage(RwRaster *raster, RwImage *image)
{
    if (RWSRCGLOBAL(stdFunc[rwSTANDARDRASTERSETIMAGE])(raster, image, 0))
    {
        return raster;
    }

    return NULL;
}

RwImage *RwImageFindRasterFormat(RwImage *ipImage, RwInt32 nRasterType, RwInt32 *npWidth, RwInt32 *npHeight,
                                 RwInt32 *npDepth, RwInt32 *npFormat)
{
    RwRaster rRaster;

    if (RWSRCGLOBAL(stdFunc[rwSTANDARDIMAGEFINDRASTERFORMAT])(&rRaster, ipImage, nRasterType))
    {
        *npFormat = RwRasterGetFormat(&rRaster) | rRaster.cType;
        *npWidth = RwRasterGetWidth(&rRaster);
        *npHeight = RwRasterGetHeight(&rRaster);
        *npDepth = rRaster.depth;

        return ipImage;
    }

    return NULL;
}

RwRGBA *RwRGBAGetRasterPixel(RwRGBA *rgbOut, RwRaster *raster, RwInt32 x, RwInt32 y)
{
    RwRaster *subRaster;

    subRaster = RwRasterCreate(0, 0, 0, rwRASTERTYPENORMAL);
    if (subRaster)
    {
        RwRect rRect;

        rRect.x = x;
        rRect.y = y;
        rRect.w = 1;
        rRect.h = 1;

        if (RwRasterSubRaster(subRaster, raster, &rRect))
        {
            RwImage *ipImage;

            ipImage = RwImageCreate(1, 1, 32);
            if (ipImage)
            {
                ipImage->cpPixels = (RwUInt8 *)rgbOut;
                RwImageSetFromRaster(ipImage, subRaster);
                RwImageDestroy(ipImage);
                RwRasterDestroy(subRaster);

                return rgbOut;
            }
        }

        RwRasterDestroy(subRaster);
        return NULL;
    }

    return NULL;
}

RwRaster *RwRasterRead(const RwChar *filename)
{
    RwImage *ipImage;
    RwInt32 width, height, depth, format;
    RwRaster *raster;

    ipImage = RwImageRead(filename);
    if (!ipImage)
    {
        return NULL;
    }

    RwImageFindRasterFormat(ipImage, rwRASTERTYPENORMAL, &width, &height, &depth, &format);

    if ((width != ipImage->width) || (height != ipImage->height))
    {
        RwImage *imageResampled;

        imageResampled = RwImageCreateResample(ipImage, width, height);
        RwImageDestroy(ipImage);
        ipImage = imageResampled;
    }

    raster = RwRasterCreate(width, height, depth, format);
    if (!raster)
    {
        RwImageDestroy(ipImage);
        return NULL;
    }

    RwRasterSetFromImage(raster, ipImage);
    RwImageDestroy(ipImage);

    return raster;
}

RwRaster *RwRasterReadMaskedRaster(const RwChar *filename, const RwChar *maskname)
{
    RwRaster *raster;
    RwImage *ipImage;
    RwInt32 width, height, depth;  // depth is unused (the DWARF gives it no location)

    ipImage = RwImageReadMaskedImage(filename, maskname);
    if (!ipImage)
    {
        return NULL;
    }

    width = ipImage->width;
    height = ipImage->height;

    raster = RwRasterCreate(width, height, 0, rwRASTERTYPENORMAL);
    if (!raster)
    {
        RwImageDestroy(ipImage);
        return NULL;
    }

    RwRasterSetFromImage(raster, ipImage);
    RwImageDestroy(ipImage);

    return raster;
}

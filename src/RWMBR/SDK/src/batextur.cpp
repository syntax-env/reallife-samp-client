#include "batextur.h"
#include "baimras.h"
#include "baresamp.h"
#include "../driver/common/palquant.h"
#include "plcore/baerr.h"
#include "plcore/balibtyp.h"
#include "plcore/batype.h"
#include "plcore/baimmedi.h"
#include "plcore/rwstring.h"
#include "texdb/batexdb.h"
#include <string.h>

#define RWTEXTUREGLOBAL(var) (RWPLUGINOFFSET(rwTextureGlobals, RwEngineInstance, textureModule.globalsOffset)->var)

// RenderWare's bounded string copy (a macro: it leaves only its block locals n, trunc and _rwErrorCode in the DWARF;
// the name is ours)
#define rwstrncpyChecked(_dst, _src, _size) \
    { \
        const size_t n = (_size); \
        rwstrncpy(_dst, _src, n); \
        { \
            const size_t trunc = n - 1; \
            if (rwstrlen(_src) > trunc) \
            { \
                RWERROR((E_RW_STRING_TRUNCATION, _src, n, trunc, (_src)[trunc])); \
                (_dst)[trunc] = '\0'; \
            } \
        } \
    }

#define rwTEXTUREBASENAMELENGTH 32
#define rwTEXTUREMIPMAPNAMELENGTH 256

extern "C" RwPluginRegistry textureTKList = {sizeof(RwTexture), sizeof(RwTexture), 0, 0, NULL, NULL};
extern "C" RwPluginRegistry texDictTKList = {sizeof(RwTexDictionary), sizeof(RwTexDictionary), 0, 0, NULL, NULL};

static RwTexDictionary *dummyTexDict;

static RwModuleInfo textureModule;

static RwChar CalculateIndexCharacter(RwUInt8 mipLevel)
{
    static const RwChar character[] = "0123456789abcdef";
    RwChar result = '\0';

    if (mipLevel > 0 && mipLevel < 16)
    {
        result = character[mipLevel];
    }

    return result;
}

static RwBool TextureDefaultMipmapName(RwChar *name, RwChar *maskName, RwUInt8 mipLevel, RwInt32 format)
{
    RwChar mipCharacterString[3];

    mipCharacterString[0] = 'm';
    mipCharacterString[1] = CalculateIndexCharacter(mipLevel);
    mipCharacterString[2] = '\0';

    if (mipCharacterString[1])
    {
        rwstrcat(name, mipCharacterString);

        if (maskName && maskName[0])
        {
            rwstrcat(maskName, mipCharacterString);
        }
    }

    return TRUE;
}

static RwBool PalettizeImage(RwImage **image, RwInt32 depth)
{
    RwRGBA palette[256];
    RwImage *palImage;
    rwPalQuant palQuant;

    if (!_rwPalQuantInit(&palQuant))
    {
        return FALSE;
    }

    _rwPalQuantAddImage(&palQuant, *image, 1.0f);
    _rwPalQuantResolvePalette(palette, 1UL << depth, &palQuant);

    palImage = RwImageCreate((*image)->width, (*image)->height, depth);
    if (!palImage)
    {
        return FALSE;
    }

    RwImageAllocatePixels(palImage);
    _rwPalQuantMatchImage(palImage->cpPixels, palImage->stride, palImage->depth, FALSE, &palQuant, *image);
    memcpy(palImage->palette, palette, sizeof(RwRGBA) * (1UL << depth));

    RwImageDestroy(*image);
    *image = palImage;

    _rwPalQuantTerm(&palQuant);

    return TRUE;
}

static RwBool PalettizeMipmaps(RwRGBA *MipPalette, RwImage *sourceImage, RwImage **mipArray, RwInt32 totalMipLevels,
                               RwInt32 logpalsize)
{
    RwInt32 mipLevel, i;
    rwPalQuant palQuant;

    // Every level sharing the first level's palette keeps it: a difference sets mipLevel past any level count, which
    // ends both loops and fails the test after them
    if (mipArray[0]->palette)
    {
        for (mipLevel = 1; mipLevel < totalMipLevels; mipLevel++)
        {
            RwUInt32 *pal1 = (RwUInt32 *)mipArray[0]->palette;
            RwUInt32 *pal2 = (RwUInt32 *)mipArray[mipLevel]->palette;

            if (!pal2)
            {
                mipLevel = 64;
                break;
            }

            for (i = 0; i < (1 << logpalsize); i++)
            {
                if (pal1[i] != pal2[i])
                {
                    mipLevel = 64;
                    break;
                }
            }
        }

        if (mipLevel == totalMipLevels)
        {
            memcpy(MipPalette, mipArray[0]->palette, sizeof(RwRGBA) << mipArray[0]->depth);

            return TRUE;
        }
    }

    if (!_rwPalQuantInit(&palQuant))
    {
        return FALSE;
    }

    for (i = 0; i < totalMipLevels; i++)
    {
        _rwPalQuantAddImage(&palQuant, mipArray[i], 1.0f);
    }

    _rwPalQuantResolvePalette(MipPalette, 1 << logpalsize, &palQuant);

    for (i = 0; i < totalMipLevels; i++)
    {
        RwImage *dcimg = mipArray[i];
        RwImage *palImage = RwImageCreate(dcimg->width, dcimg->height, logpalsize);

        if (!palImage)
        {
            return FALSE;
        }

        RwImageAllocatePixels(palImage);
        _rwPalQuantMatchImage(palImage->cpPixels, palImage->stride, palImage->depth, FALSE, &palQuant, dcimg);
        palImage->palette = MipPalette;
        mipArray[i] = palImage;

        if (dcimg != sourceImage)
        {
            RwImageDestroy(dcimg);
        }
    }

    _rwPalQuantTerm(&palQuant);

    return TRUE;
}

static RwImage *TextureImageReadAndSize(const RwChar *name, const RwChar *maskName, RwInt32 format,
                                        RwInt32 *rasterWidth, RwInt32 *rasterHeight, RwInt32 *rasterDepth,
                                        RwInt32 *rasterFlags)
{
    RwChar mipName[rwTEXTUREMIPMAPNAMELENGTH];
    RwChar mipmaskName[rwTEXTUREMIPMAPNAMELENGTH];
    const RwChar *filenameExt;
    const RwChar *masknameExt;
    RwImage *image;

    rwstrncpyChecked(mipName, name, rwTEXTUREMIPMAPNAMELENGTH);

    filenameExt = RwImageFindFileType(name);
    if (filenameExt)
    {
        rwstrcat(mipName, filenameExt);
    }

    mipmaskName[0] = '\0';
    if (maskName && maskName[0])
    {
        rwstrncpyChecked(mipmaskName, maskName, rwTEXTUREMIPMAPNAMELENGTH);

        masknameExt = RwImageFindFileType(maskName);
        if (masknameExt)
        {
            rwstrcat(mipmaskName, masknameExt);
        }
    }

    image = RwImageReadMaskedImage(mipName, mipmaskName);
    if (!image)
    {
        return NULL;
    }

    if (*rasterWidth == 0 || *rasterHeight == 0)
    {
        if (!RwImageFindRasterFormat(image, format, rasterWidth, rasterHeight, rasterDepth, rasterFlags))
        {
            RwImageDestroy(image);
            RWERROR((E_RW_INVIMAGEFORMAT));
            return NULL;
        }
    }

    if (image->width != *rasterWidth || image->height != *rasterHeight)
    {
        RwImage *resampledImage;
        RwImage *origImage;
        RwInt32 originalDepth;

        originalDepth = image->depth;

        if (originalDepth != 32)
        {
            origImage = image;

            image = RwImageCreate(origImage->width, origImage->height, 32);
            if (!image)
            {
                RwImageDestroy(origImage);
                return NULL;
            }

            if (!RwImageAllocatePixels(image))
            {
                RwImageDestroy(image);
                RwImageDestroy(origImage);
                return NULL;
            }

            RwImageCopy(image, origImage);
            RwImageDestroy(origImage);
        }

        resampledImage = RwImageCreate(*rasterWidth, *rasterHeight, 32);
        if (!resampledImage)
        {
            RwImageDestroy(image);
            return NULL;
        }

        if (!RwImageAllocatePixels(resampledImage))
        {
            RwImageDestroy(resampledImage);
            RwImageDestroy(image);
            return NULL;
        }

        RwImageResample(resampledImage, image);
        RwImageDestroy(image);
        image = resampledImage;

        if (originalDepth == 4)
        {
            PalettizeImage(&image, 4);
        }
        else if (originalDepth == 8)
        {
            PalettizeImage(&image, 8);
        }
    }

    return image;
}

static RwTexture *TextureDefaultNormalRead(const RwChar *name, const RwChar *maskName)
{
    RwRGBA MipPalette[256];
    RwChar mipName[rwTEXTUREMIPMAPNAMELENGTH];
    RwChar mipmaskName[rwTEXTUREMIPMAPNAMELENGTH];
    RwImage *image;
    RwInt32 rasterWidth, rasterHeight, rasterDepth, rasterFlags;
    RwRaster *raster;
    RwTexture *texture;

    rwstrncpyChecked(mipName, name, rwTEXTUREMIPMAPNAMELENGTH);

    mipmaskName[0] = '\0';
    if (maskName && maskName[0])
    {
        rwstrncpyChecked(mipmaskName, maskName, rwTEXTUREMIPMAPNAMELENGTH);
    }

    RwTextureGenerateMipmapName(mipName, mipmaskName, 0, rwRASTERTYPETEXTURE);

    rasterWidth = 0;
    rasterHeight = 0;
    image = TextureImageReadAndSize(mipName, mipmaskName, rwRASTERTYPETEXTURE, &rasterWidth, &rasterHeight,
                                    &rasterDepth, &rasterFlags);
    if (!image)
    {
        return NULL;
    }

    raster = RwRasterCreate(rasterWidth, rasterHeight, rasterDepth, rasterFlags);
    if (!raster)
    {
        RwImageDestroy(image);
        return NULL;
    }

    if (RwRasterGetFormat(raster) & (rwRASTERFORMATPAL4 | rwRASTERFORMATPAL8))
    {
        if (RwRasterGetFormat(raster) & rwRASTERFORMATPAL4)
        {
            PalettizeMipmaps(MipPalette, NULL, &image, 1, 4);
        }
        else
        {
            PalettizeMipmaps(MipPalette, NULL, &image, 1, 8);
        }

        image->palette = MipPalette;
    }

    RwImageGammaCorrect(image);

    if (!RwRasterSetFromImage(raster, image))
    {
        RwRasterDestroy(raster);
        RwImageDestroy(image);
        return NULL;
    }

    RwImageDestroy(image);

    texture = RwTextureCreate(raster);
    if (!texture)
    {
        RwRasterDestroy(raster);
        return NULL;
    }

    RwTextureSetName(texture, name);

    if (maskName)
    {
        RwTextureSetMaskName(texture, maskName);
    }
    else
    {
        RwTextureSetMaskName(texture, "");
    }

    return texture;
}

static RwTexture *TextureDefaultMipmapRead(const RwChar *name, const RwChar *maskName)
{
    RwImage *mipArray[16];
    RwRGBA MipPalette[256];
    RwChar mipName[rwTEXTUREMIPMAPNAMELENGTH];
    RwChar mipmaskName[rwTEXTUREMIPMAPNAMELENGTH];
    RwInt32 format;
    RwInt32 rasterWidth, rasterHeight, rasterDepth, rasterFlags;
    RwRaster *raster;
    RwTexture *texture;

    rwstrncpyChecked(mipName, name, rwTEXTUREMIPMAPNAMELENGTH);

    mipmaskName[0] = '\0';
    if (maskName && maskName[0])
    {
        rwstrncpyChecked(mipmaskName, maskName, rwTEXTUREMIPMAPNAMELENGTH);
    }

    format = rwRASTERTYPETEXTURE;
    if (RWTEXTUREGLOBAL(haveTexMipmaps))
    {
        format |= rwRASTERFORMATMIPMAP;

        if (RWTEXTUREGLOBAL(generateTexMipmaps))
        {
            format |= rwRASTERFORMATAUTOMIPMAP;
        }
    }

    RwTextureGenerateMipmapName(mipName, mipmaskName, 0, format);

    rasterWidth = 0;
    rasterHeight = 0;
    mipArray[0] =
        TextureImageReadAndSize(mipName, mipmaskName, format, &rasterWidth, &rasterHeight, &rasterDepth, &rasterFlags);
    if (!mipArray[0])
    {
        return NULL;
    }

    raster = RwRasterCreate(rasterWidth, rasterHeight, rasterDepth, rasterFlags);
    if (!raster)
    {
        RwImageDestroy(mipArray[0]);
        return NULL;
    }

    if (rasterFlags & rwRASTERFORMATMIPMAP)
    {
        if (!(rasterFlags & rwRASTERFORMATAUTOMIPMAP))
        {
            RwInt32 mipLevel;
            RwInt32 totalMipLevels;

            totalMipLevels = RwRasterGetNumLevels(raster);

            for (mipLevel = 1; mipLevel < totalMipLevels; mipLevel++)
            {
                rwstrncpyChecked(mipName, name, rwTEXTUREMIPMAPNAMELENGTH);

                mipmaskName[0] = '\0';
                if (maskName && maskName[0])
                {
                    rwstrncpyChecked(mipmaskName, maskName, rwTEXTUREMIPMAPNAMELENGTH);
                }

                RwTextureGenerateMipmapName(mipName, mipmaskName, (RwUInt8)mipLevel, format);

                RwRasterLock(raster, (RwUInt8)mipLevel, rwRASTERLOCKWRITE | rwRASTERLOCKNOFETCH);
                rasterWidth = raster->width;
                rasterHeight = raster->height;
                rasterDepth = raster->depth;
                rasterFlags = RwRasterGetFormat(raster) | raster->cType;
                RwRasterUnlock(raster);

                mipArray[mipLevel] = TextureImageReadAndSize(mipName, mipmaskName, format, &rasterWidth, &rasterHeight,
                                                             &rasterDepth, &rasterFlags);
                if (!mipArray[mipLevel])
                {
                    while (mipLevel-- > 0)
                    {
                        RwImageDestroy(mipArray[mipLevel]);
                    }

                    RwRasterDestroy(raster);
                    return NULL;
                }
            }

            if (RwRasterGetFormat(raster) & (rwRASTERFORMATPAL4 | rwRASTERFORMATPAL8))
            {
                if (RwRasterGetFormat(raster) & rwRASTERFORMATPAL4)
                {
                    PalettizeMipmaps(MipPalette, NULL, mipArray, totalMipLevels, 4);
                }
                else
                {
                    PalettizeMipmaps(MipPalette, NULL, mipArray, totalMipLevels, 8);
                }

                // The levels share MipPalette: correcting the first level's corrects them all
                RwImageGammaCorrect(mipArray[0]);
            }
            else
            {
                for (mipLevel = 0; mipLevel < totalMipLevels; mipLevel++)
                {
                    RwImageGammaCorrect(mipArray[mipLevel]);
                }
            }

            for (mipLevel = 0; mipLevel < totalMipLevels; mipLevel++)
            {
                if (RwRasterLock(raster, (RwUInt8)mipLevel, rwRASTERLOCKWRITE | rwRASTERLOCKNOFETCH))
                {
                    if (!RwRasterSetFromImage(raster, mipArray[mipLevel]))
                    {
                        for (; mipLevel < totalMipLevels; mipLevel++)
                        {
                            RwImageDestroy(mipArray[mipLevel]);
                        }

                        RwRasterDestroy(raster);
                        return NULL;
                    }

                    RwRasterUnlock(raster);
                }

                RwImageDestroy(mipArray[mipLevel]);
            }
        }
        else
        {
            if (!RwRasterSetFromImage(raster, mipArray[0]))
            {
                RwRasterDestroy(raster);
                RwImageDestroy(mipArray[0]);
                return NULL;
            }

            RwImageDestroy(mipArray[0]);
        }
    }
    else
    {
        RwImageGammaCorrect(mipArray[0]);

        if (!RwRasterSetFromImage(raster, mipArray[0]))
        {
            RwRasterDestroy(raster);
            RwImageDestroy(mipArray[0]);
            return NULL;
        }

        RwImageDestroy(mipArray[0]);
    }

    texture = RwTextureCreate(raster);
    if (!texture)
    {
        RwRasterDestroy(raster);
        return NULL;
    }

    RwTextureSetName(texture, name);

    if (maskName)
    {
        RwTextureSetMaskName(texture, maskName);
    }
    else
    {
        RwTextureSetMaskName(texture, "");
    }

    return texture;
}

static RwTexture *TextureDefaultRead(const RwChar *name, const RwChar *maskName)
{
    RwTexture *texture;

    if (RWTEXTUREGLOBAL(haveTexMipmaps))
    {
        texture = TextureDefaultMipmapRead(name, maskName);
    }
    else
    {
        texture = TextureDefaultNormalRead(name, maskName);
    }

    return texture;
}

static RwRaster *TextureRasterDefaultBuildMipmaps(RwRaster *raster, RwImage *sourceImage)
{
    RwInt32 mipLevel, totalMipLevels;
    RwImage *mipArray[16];
    RwInt32 rasterWidth;
    RwInt32 rasterHeight;
    RwInt32 rasterDepth;  // unused (the DWARF gives it no location)
    RwUInt32 autoMipmap;
    RwRGBA MipPalette[256];

    rasterWidth = RwRasterGetWidth(raster);
    rasterHeight = RwRasterGetHeight(raster);

    if (!sourceImage)
    {
        mipArray[0] = RwImageCreate(rasterWidth, rasterHeight, 32);
        if (mipArray[0])
        {
            if (RwImageAllocatePixels(mipArray[0]) == NULL)
            {
                return NULL;
            }
            RwImageSetFromRaster(mipArray[0], raster);
        }
    }
    else
    {
        if (RwImageGetDepth(sourceImage) != 32)
        {
            mipArray[0] = RwImageCreate(rasterWidth, rasterHeight, 32);
            if (mipArray[0])
            {
                if (RwImageAllocatePixels(mipArray[0]) == NULL)
                {
                    return NULL;
                }
                RwImageCopy(mipArray[0], sourceImage);
            }
        }
        else
        {
            mipArray[0] = sourceImage;
        }
    }

    if (!mipArray[0])
    {
        return NULL;
    }

    // The levels are built here: auto-mipmapping is off until they're written, and restored after
    autoMipmap = raster->cFormat & (rwRASTERFORMATAUTOMIPMAP >> 8);
    raster->cFormat &= ~autoMipmap;

    totalMipLevels = RwRasterGetNumLevels(raster);

    for (mipLevel = 1; mipLevel < totalMipLevels; mipLevel++)
    {
        mipArray[mipLevel] = NULL;

        if (RwRasterLock(raster, (RwUInt8)mipLevel, rwRASTERLOCKREAD))
        {
            mipArray[mipLevel] =
                RwImageCreateResample(mipArray[mipLevel - 1], RwRasterGetWidth(raster), RwRasterGetHeight(raster));
            RwRasterUnlock(raster);
        }

        if (!mipArray[mipLevel])
        {
            while (mipLevel-- > 0)
            {
                if (mipArray[mipLevel] != sourceImage)
                {
                    RwImageDestroy(mipArray[mipLevel]);
                }
            }

            raster->cFormat |= autoMipmap;
            return NULL;
        }
    }

    if (RwRasterGetFormat(raster) & (rwRASTERFORMATPAL4 | rwRASTERFORMATPAL8))
    {
        if (RwRasterGetFormat(raster) & rwRASTERFORMATPAL4)
        {
            if (!PalettizeMipmaps(MipPalette, sourceImage, mipArray, totalMipLevels, 4))
            {
                for (mipLevel = 0; mipLevel < totalMipLevels; mipLevel++)
                {
                    if (mipArray[mipLevel] != sourceImage)
                    {
                        RwImageDestroy(mipArray[mipLevel]);
                    }

                    raster->cFormat |= autoMipmap;
                    return NULL;
                }
            }
        }
        else
        {
            if (!PalettizeMipmaps(MipPalette, sourceImage, mipArray, totalMipLevels, 8))
            {
                for (mipLevel = 0; mipLevel < totalMipLevels; mipLevel++)
                {
                    if (mipArray[mipLevel] != sourceImage)
                    {
                        RwImageDestroy(mipArray[mipLevel]);
                    }

                    raster->cFormat |= autoMipmap;
                    return NULL;
                }
            }
        }

        // The levels share MipPalette: correcting the first level's corrects them all
        RwImageGammaCorrect(mipArray[0]);
    }
    else
    {
        for (mipLevel = 0; mipLevel < totalMipLevels; mipLevel++)
        {
            RwImageGammaCorrect(mipArray[mipLevel]);
        }
    }

    for (mipLevel = 0; mipLevel < totalMipLevels; mipLevel++)
    {
        if (RwRasterLock(raster, (RwUInt8)mipLevel, rwRASTERLOCKWRITE | rwRASTERLOCKNOFETCH))
        {
            RwRasterSetFromImage(raster, mipArray[mipLevel]);
            RwRasterUnlock(raster);
        }

        if (mipArray[mipLevel] != sourceImage)
        {
            RwImageDestroy(mipArray[mipLevel]);
        }
    }

    raster->cFormat |= autoMipmap;

    return raster;
}

RwBool TextureAnnihilate(RwTexture *texture)
{
    // Held by one more reference while the plugins' destructors run, so none of them destroys it again
    texture->refCount++;

    _rwPluginRegistryDeInitObject(&textureTKList, texture);

    if (texture->dict)
    {
        rwLinkListRemoveLLLink(&texture->lInDictionary);
    }

    if (texture->raster)
    {
        RwRasterDestroy(texture->raster);
        texture->raster = NULL;
    }

    texture->refCount--;

    RwFreeListFree(RWTEXTUREGLOBAL(textureFreeList), texture);

    return TRUE;
}

static RwBool StringCompare(const RwChar *cpA, const RwChar *cpB)
{
    while (*cpA && *cpB)
    {
        RwChar cA = *cpA;
        RwChar cB = *cpB;

        if ((cA >= 'a') && (cA <= 'z'))
        {
            cA = cA - 'a' + 'A';
        }

        if ((cB >= 'a') && (cB <= 'z'))
        {
            cB = cB - 'a' + 'A';
        }

        if (cA != cB)
        {
            return FALSE;
        }

        cpA++;
        cpB++;
    }

    if (*cpA == *cpB)
    {
        return TRUE;
    }

    return FALSE;
}

static RwTexture *TextureDefaultFind(const RwChar *name)
{
    RwTexDictionary *dict;
    RwTexture *result;

    dict = RWTEXTUREGLOBAL(currentTexDict);
    if (dict)
    {
        result = RwTexDictionaryFindNamedTexture(dict, name);
        return result;
    }
    else
    {
        RwLLLink *end, *cur;

        end = rwLinkListGetTerminator(&RWTEXTUREGLOBAL(texDictList));
        cur = rwLinkListGetFirstLLLink(&RWTEXTUREGLOBAL(texDictList));

        while (cur != end)
        {
            dict = rwLLLinkGetData(cur, RwTexDictionary, lInInstance);

            result = RwTexDictionaryFindNamedTexture(dict, name);
            if (result)
            {
                return result;
            }

            cur = rwLLLinkGetNext(cur);
        }
    }

    return NULL;
}

RwBool RwTextureSetFindCallBack(RwTextureCallBackFind callBack)
{
    RWTEXTUREGLOBAL(textureFindFunc) = callBack;

    return TRUE;
}

RwTextureCallBackFind RwTextureGetFindCallBack()
{
    return RWTEXTUREGLOBAL(textureFindFunc);
}

RwBool RwTextureSetReadCallBack(RwTextureCallBackRead fpCallBack)
{
    RWTEXTUREGLOBAL(textureReadFunc) = fpCallBack;

    return TRUE;
}

RwTextureCallBackRead RwTextureGetReadCallBack()
{
    return RWTEXTUREGLOBAL(textureReadFunc);
}

RwBool RwTextureSetMipmapping(RwBool enable)
{
    RWTEXTUREGLOBAL(haveTexMipmaps) = enable;

    return TRUE;
}

RwBool RwTextureGetMipmapping()
{
    return RWTEXTUREGLOBAL(haveTexMipmaps);
}

RwBool RwTextureSetAutoMipmapping(RwBool enable)
{
    RWTEXTUREGLOBAL(generateTexMipmaps) = enable;

    return TRUE;
}

RwBool RwTextureGetAutoMipmapping()
{
    return RWTEXTUREGLOBAL(generateTexMipmaps);
}

RwBool _rwTextureSetAutoMipMapState(RwBool enable)
{
    RwTextureSetMipmapping(enable);
    RwTextureSetAutoMipmapping(enable);

    return TRUE;
}

RwBool _rwTextureGetAutoMipMapState()
{
    return RWTEXTUREGLOBAL(generateTexMipmaps);
}

RwTexture *RwTextureSetRaster(RwTexture *texture, RwRaster *raster)
{
    if (raster)
    {
        if (RWSRCGLOBAL(stdFunc[rwSTANDARDTEXTURESETRASTER])(texture, raster, 0))
        {
            return texture;
        }

        return NULL;
    }

    texture->raster = raster;

    return texture;
}

RwTexDictionary *RwTexDictionaryCreate()
{
    RwTexDictionary *dict;

    dict = (RwTexDictionary *)RwFreeListAlloc(RWTEXTUREGLOBAL(texDictFreeList), 0);
    if (!dict)
    {
        return NULL;
    }

    rwObjectInitialize(dict, rwTEXDICTIONARY, 0);

    rwLinkListAddLLLink(&RWTEXTUREGLOBAL(texDictList), &dict->lInInstance);

    rwLinkListInitialize(&dict->texturesInDict);

    _rwPluginRegistryInitObject(&texDictTKList, dict);

    return dict;
}

RwBool RwTexDictionaryDestroy(RwTexDictionary *dict)
{
    if (RWTEXTUREGLOBAL(currentTexDict) == dict)
    {
        RWTEXTUREGLOBAL(currentTexDict) = NULL;
    }

    RwTexDictionaryForAllTextures(dict, (RwTextureCallBack)RwTextureDestroy, NULL);

    _rwPluginRegistryDeInitObject(&texDictTKList, dict);

    rwLinkListRemoveLLLink(&dict->lInInstance);

    RwFreeListFree(RWTEXTUREGLOBAL(texDictFreeList), dict);

    return TRUE;
}

const RwTexDictionary *RwTexDictionaryForAllTextures(const RwTexDictionary *dict, RwTextureCallBack fpCallBack,
                                                     void *pData)
{
    RwLLLink *cur, *next;
    const RwLLLink *end;

    end = rwLinkListGetTerminator(&dict->texturesInDict);
    cur = rwLinkListGetFirstLLLink(&dict->texturesInDict);

    while (cur != end)
    {
        RwTexture *texture = rwLLLinkGetData(cur, RwTexture, lInDictionary);

        next = rwLLLinkGetNext(cur);

        if (!fpCallBack(texture, pData))
        {
            break;
        }

        cur = next;
    }

    return dict;
}

RwBool RwTexDictionaryForAllTexDictionaries(RwTexDictionaryCallBack fpCallBack, void *pData)
{
    RwLLLink *cur, *next;
    const RwLLLink *end;

    end = rwLinkListGetTerminator(&RWTEXTUREGLOBAL(texDictList));
    cur = rwLinkListGetFirstLLLink(&RWTEXTUREGLOBAL(texDictList));

    while (cur != end)
    {
        RwTexDictionary *dict = rwLLLinkGetData(cur, RwTexDictionary, lInInstance);

        next = rwLLLinkGetNext(cur);

        if (!fpCallBack(dict, pData))
        {
            break;
        }

        cur = next;
    }

    return TRUE;
}

RwTexture *RwTextureCreate(RwRaster *raster)
{
    RwTexture *texture;

    texture = (RwTexture *)RwFreeListAlloc(RWTEXTUREGLOBAL(textureFreeList), 0);
    if (texture)
    {
        texture->dict = NULL;
        texture->name[0] = '\0';
        texture->mask[0] = '\0';
        texture->raster = raster;
        texture->refCount = 1;
        texture->filterAddressing = 0;

        if (raster->cType == rwRASTERTYPECAMERATEXTURE)
        {
            RwTextureSetAddressing(texture, rwTEXTUREADDRESSCLAMP);
        }
        else
        {
            RwTextureSetAddressing(texture, rwTEXTUREADDRESSWRAP);
        }

        RwTextureSetFilterMode(texture, rwFILTERLINEAR);

        _rwPluginRegistryInitObject(&textureTKList, texture);
    }

    return texture;
}

RwBool RwTextureDestroy(RwTexture *texture)
{
    RwBool result = TRUE;

    texture->refCount--;

    // The game's texture database keeps the textures it loaded (one reference back) and is told when one could be
    // unloaded
    if (texture->refCount <= 0)
    {
        if (texture->raster && texture->raster->dbEntry)
        {
            texture->refCount = 1;
            TextureDatabaseRuntime::CanUnloadTextureEntry(texture->raster->dbEntry);
        }
        else
        {
            result = TextureAnnihilate(texture);
        }
    }
    else if (texture->refCount == 1)
    {
        if (texture->raster && texture->raster->dbEntry)
        {
            TextureDatabaseRuntime::CanUnloadTextureEntry(texture->raster->dbEntry);
        }
    }

    return result;
}

RwTexture *RwTextureSetName(RwTexture *texture, const RwChar *name)
{
    rwstrncpyChecked(texture->name, name, rwTEXTUREBASENAMELENGTH);

    return texture;
}

RwTexture *RwTextureSetMaskName(RwTexture *texture, const RwChar *maskName)
{
    rwstrncpyChecked(texture->mask, maskName, rwTEXTUREBASENAMELENGTH);

    return texture;
}

RwTexture *RwTexDictionaryAddTexture(RwTexDictionary *dict, RwTexture *texture)
{
    if (texture->dict)
    {
        rwLinkListRemoveLLLink(&texture->lInDictionary);
    }

    texture->dict = dict;

    rwLinkListAddLLLink(&dict->texturesInDict, &texture->lInDictionary);

    return texture;
}

RwTexture *RwTexDictionaryRemoveTexture(RwTexture *texture)
{
    if (texture->dict)
    {
        texture->dict = NULL;
        rwLinkListRemoveLLLink(&texture->lInDictionary);
    }

    return texture;
}

RwTexture *RwTexDictionaryFindNamedTexture(RwTexDictionary *dict, const RwChar *name)
{
    RwTexture *result;
    RwLLLink *cur, *end;

    cur = rwLinkListGetFirstLLLink(&dict->texturesInDict);
    end = rwLinkListGetTerminator(&dict->texturesInDict);

    while (cur != end)
    {
        // The name's address tested on an if of its own, as the original's line rows have it (PC tests it too, #2410)
        result = rwLLLinkGetData(cur, RwTexture, lInDictionary);

        if (result->name)
        {
            if (StringCompare(result->name, name))
            {
                return result;
            }
        }

        cur = rwLLLinkGetNext(cur);
    }

    return NULL;
}

RwInt32 RwTexDictionaryGetNumTextures(RwTexDictionary *dict)
{
    RwLLLink *end, *cur;
    RwInt32 result;

    end = rwLinkListGetTerminator(&dict->texturesInDict);
    cur = rwLinkListGetFirstLLLink(&dict->texturesInDict);
    result = 0;

    while (cur != end)
    {
        result++;
        cur = rwLLLinkGetNext(cur);
    }

    return result;
}

RwTexture *RwTexDictionaryGetTextureByIndex(RwTexDictionary *dict, RwInt32 index)
{
    RwLLLink *cur, *end;
    RwInt32 curIndex;

    cur = rwLinkListGetFirstLLLink(&dict->texturesInDict);
    end = rwLinkListGetTerminator(&dict->texturesInDict);
    curIndex = 0;

    while (cur != end)
    {
        if (curIndex == index)
        {
            return rwLLLinkGetData(cur, RwTexture, lInDictionary);
        }

        curIndex++;
        cur = rwLLLinkGetNext(cur);
    }

    return NULL;
}

RwTexDictionary *RwTexDictionarySetCurrent(RwTexDictionary *dict)
{
    RWTEXTUREGLOBAL(currentTexDict) = dict;

    return dict;
}

RwTexDictionary *RwTexDictionaryGetCurrent()
{
    return RWTEXTUREGLOBAL(currentTexDict);
}

RwBool RwTextureGenerateMipmapName(RwChar *name, RwChar *maskName, RwUInt8 mipLevel, RwInt32 format)
{
    if (RWTEXTUREGLOBAL(mipmapNameCallback))
    {
        return RWTEXTUREGLOBAL(mipmapNameCallback)(name, maskName, mipLevel, format);
    }

    return FALSE;
}

RwTexture *RwTextureRead(const RwChar *name, const RwChar *maskName)
{
    RwTexture *result;

    result = TextureDatabaseRuntime::GetTexture(name);
    if (!result)
    {
        result = RWTEXTUREGLOBAL(textureFindFunc)(name);
    }

    if (result)
    {
        RwTextureAddRef(result);
        return result;
    }

    result = RWTEXTUREGLOBAL(textureReadFunc)(name, maskName);
    if (!result)
    {
        return NULL;
    }

    if (RWTEXTUREGLOBAL(currentTexDict))
    {
        RwTexDictionaryAddTexture(RWTEXTUREGLOBAL(currentTexDict), result);
    }

    return result;
}

RwInt32 RwTextureRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                                RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPlugin(&textureTKList, size, pluginID, constructCB, destructCB, copyCB);

    return plug;
}

RwInt32 RwTextureGetPluginOffset(RwUInt32 pluginID)
{
    RwInt32 offset;

    offset = _rwPluginRegistryGetPluginOffset(&textureTKList, pluginID);

    return offset;
}

RwBool RwTextureValidatePlugins(const RwTexture *texture)
{
    return TRUE;
}

RwInt32 RwTexDictionaryRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                                      RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPlugin(&texDictTKList, size, pluginID, constructCB, destructCB, copyCB);

    return plug;
}

RwInt32 RwTexDictionaryGetPluginOffset(RwUInt32 pluginID)
{
    RwInt32 offset;

    offset = _rwPluginRegistryGetPluginOffset(&texDictTKList, pluginID);

    return offset;
}

RwBool RwTexDictionaryValidatePlugins(const RwTexDictionary *dict)
{
    return TRUE;
}

RwBool RwTextureSetMipmapGenerationCallBack(RwTextureCallBackMipmapGeneration callback)
{
    RWTEXTUREGLOBAL(mipmapCallback) = callback;

    return TRUE;
}

RwTextureCallBackMipmapGeneration RwTextureGetMipmapGenerationCallBack()
{
    return RWTEXTUREGLOBAL(mipmapCallback);
}

RwBool RwTextureSetMipmapNameCallBack(RwTextureCallBackMipmapName callback)
{
    RWTEXTUREGLOBAL(mipmapNameCallback) = callback;

    return TRUE;
}

RwTextureCallBackMipmapName RwTextureGetMipmapNameCallBack()
{
    return RWTEXTUREGLOBAL(mipmapNameCallback);
}

RwBool RwTextureRasterGenerateMipmaps(RwRaster *raster, RwImage *image)
{
    if (RWTEXTUREGLOBAL(mipmapCallback)(raster, image))
    {
        return TRUE;
    }

    return FALSE;
}

void *_rwTextureClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (RWTEXTUREGLOBAL(scratchMem))
    {
        RwFree(RWTEXTUREGLOBAL(scratchMem));
        RWTEXTUREGLOBAL(scratchMem) = NULL;
        RWTEXTUREGLOBAL(scratchMemSize) = 0;
    }

    if (RWTEXTUREGLOBAL(textureFreeList) && RWTEXTUREGLOBAL(texDictFreeList))
    {
        RwLLLink *cur, *end;
        RwBool texDictsExistOnShutdown;  // unused in this build (the DWARF gives it no location)

        cur = rwLinkListGetFirstLLLink(&RWTEXTUREGLOBAL(texDictList));
        end = rwLinkListGetTerminator(&RWTEXTUREGLOBAL(texDictList));

        while (cur != end)
        {
            RwTexDictionary *dict = rwLLLinkGetData(cur, RwTexDictionary, lInInstance);
            RwLLLink *next = rwLLLinkGetNext(cur);

            if (dict == dummyTexDict)
            {
                RwTexDictionaryDestroy(dummyTexDict);
                dummyTexDict = NULL;
                break;
            }

            cur = next;
        }
    }

    if (RWTEXTUREGLOBAL(textureFreeList))
    {
        RwFreeListDestroy(RWTEXTUREGLOBAL(textureFreeList));
        RWTEXTUREGLOBAL(textureFreeList) = NULL;
    }

    if (RWTEXTUREGLOBAL(texDictFreeList))
    {
        RwFreeListDestroy(RWTEXTUREGLOBAL(texDictFreeList));
        RWTEXTUREGLOBAL(texDictFreeList) = NULL;
    }

    textureModule.numInstances--;

    return instance;
}

static RwInt32 _rwTextureFreeListBlockSize = 128;
static RwInt32 _rwTextureFreeListPreallocBlocks = 1;
static RwFreeList _rwTextureFreeList;

void RwTextureSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rwTextureFreeListBlockSize = blockSize;
    _rwTextureFreeListPreallocBlocks = numBlocksToPrealloc;
}

static RwInt32 _rwTexDictionaryFreeListBlockSize = 5;
static RwInt32 _rwTexDictionaryFreeListPreallocBlocks = 1;
static RwFreeList _rwTexDictionaryFreeList;

void RwTexDictionarySetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rwTexDictionaryFreeListBlockSize = blockSize;
    _rwTexDictionaryFreeListPreallocBlocks = numBlocksToPrealloc;
}

void *_rwTextureOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    textureModule.globalsOffset = offset;

    RWTEXTUREGLOBAL(textureFreeList) =
        RwFreeListCreateAndPreallocateSpace(textureTKList.sizeOfStruct, _rwTextureFreeListBlockSize, sizeof(void *),
                                            _rwTextureFreeListPreallocBlocks, &_rwTextureFreeList);
    if (!RWTEXTUREGLOBAL(textureFreeList))
    {
        return NULL;
    }

    RWTEXTUREGLOBAL(texDictFreeList) = RwFreeListCreateAndPreallocateSpace(
        texDictTKList.sizeOfStruct, _rwTexDictionaryFreeListBlockSize, sizeof(void *),
        _rwTexDictionaryFreeListPreallocBlocks, &_rwTexDictionaryFreeList);
    if (!RWTEXTUREGLOBAL(texDictFreeList))
    {
        RwFreeListDestroy(RWTEXTUREGLOBAL(textureFreeList));
        RWTEXTUREGLOBAL(textureFreeList) = NULL;
        return NULL;
    }

    rwLinkListInitialize(&RWTEXTUREGLOBAL(texDictList));

    textureModule.numInstances++;

    dummyTexDict = RwTexDictionaryCreate();
    RWTEXTUREGLOBAL(currentTexDict) = dummyTexDict;
    if (!RWTEXTUREGLOBAL(currentTexDict))
    {
        RwFreeListDestroy(RWTEXTUREGLOBAL(texDictFreeList));
        RWTEXTUREGLOBAL(texDictFreeList) = NULL;
        RwFreeListDestroy(RWTEXTUREGLOBAL(textureFreeList));
        RWTEXTUREGLOBAL(textureFreeList) = NULL;
        return NULL;
    }

    RWTEXTUREGLOBAL(haveTexMipmaps) = FALSE;
    RWTEXTUREGLOBAL(generateTexMipmaps) = FALSE;

    RwTextureSetFindCallBack(TextureDefaultFind);
    RwTextureSetReadCallBack(TextureDefaultRead);
    RwTextureSetMipmapGenerationCallBack(TextureRasterDefaultBuildMipmaps);
    RwTextureSetMipmapNameCallBack(TextureDefaultMipmapName);

    RWTEXTUREGLOBAL(scratchMem) = NULL;
    RWTEXTUREGLOBAL(scratchMemSize) = 0;

    return instance;
}

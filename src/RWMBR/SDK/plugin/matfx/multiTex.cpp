#include "multiTex.h"
#include <string.h>
#include "rpmatfx.h"
#include "../../src/babintex.h"
#include "../../src/plcore/babinary.h"
#include "../../src/plcore/badevice.h"
#include "../../src/plcore/baerr.h"

typedef struct _MultiTextureExt MultiTextureExt;

struct _MultiTextureExt
{
    RpMultiTexture *multiTexture;
};

enum _MultiTextureStreamFlag
{
    MULTITEXTURESTREAMEFFECT = 1,
};

typedef struct _MultiTextureStreamHdr MultiTextureStreamHdr;

struct _MultiTextureStreamHdr
{
    RwUInt8 platformID;
    RwUInt8 numTextures;
    RwUInt8 flags;
    RwUInt8 pad;
};

// RenderWare's (macros, not in the DWARF)
#define MULTITEXTUREEXT(object, offset) RWPLUGINOFFSET(MultiTextureExt, object, offset)
#define MULTITEXTUREEXTCONST(object, offset) RWPLUGINOFFSET(const MultiTextureExt, object, offset)

rpMultiTextureRegEntry RegEntries[9];
RwModuleInfo _rpMultiTextureModule;

static void *MultiTextureOpen(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    _rpMultiTextureModule.numInstances++;

    _rpMTEffectOpen();

    return object;
}

static void *MultiTextureClose(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    _rpMTEffectClose();

    _rpMultiTextureModule.numInstances--;

    return object;
}

static RpMultiTexture *MultiTextureCreate(rpMultiTextureRegEntry *regEntry, RwUInt32 numTextures)
{
    RpMultiTexture *multiTexture;
    RwUInt32 size;

    size = sizeof(RpMultiTexture) + regEntry->extensionSize;
    multiTexture = (RpMultiTexture *)RwMalloc(size, 0);

    if (!multiTexture)
    {
        RWERROR((E_RW_NOMEM, size));
        return NULL;
    }

    memset(multiTexture, 0, size);

    multiTexture->regEntry = regEntry;
    multiTexture->numTextures = numTextures;

    if (regEntry->extensionSize)
    {
        multiTexture->extension = (void *)(multiTexture + 1);
    }

    return multiTexture;
}

static void MultiTextureDestroy(RpMultiTexture *multiTexture)
{
    RwUInt32 i;

    for (i = 0; i < multiTexture->numTextures; i++)
    {
        if (multiTexture->textures[i])
        {
            RwTextureDestroy(multiTexture->textures[i]);
            multiTexture->textures[i] = NULL;
        }
    }

    if (multiTexture->effect)
    {
        RpMTEffectDestroy(multiTexture->effect);
        multiTexture->effect = NULL;
    }

    RwFree(multiTexture);
}

static void *MultiTextureConstructor(void *object, RwInt32 offset, RwInt32 size)
{
    MultiTextureExt *ext = MULTITEXTUREEXT(object, offset);

    ext->multiTexture = NULL;

    return object;
}

static void *MultiTextureDestructor(void *object, RwInt32 offset, RwInt32 size)
{
    MultiTextureExt *ext = MULTITEXTUREEXT(object, offset);

    if (ext->multiTexture)
    {
        MultiTextureDestroy(ext->multiTexture);
        ext->multiTexture = NULL;
    }

    return object;
}

static void *MultiTextureCopy(void *dstObject, const void *srcObject, RwInt32 offset, RwInt32 size)
{
    const RpMultiTexture *srcMT;
    RpMultiTexture *dstMT;
    RwUInt32 i;

    srcMT = MULTITEXTUREEXTCONST(srcObject, offset)->multiTexture;

    if (srcMT)
    {
        dstMT = MultiTextureCreate(srcMT->regEntry, srcMT->numTextures);

        if (!dstMT)
        {
            return NULL;
        }

        MULTITEXTUREEXT(dstObject, offset)->multiTexture = dstMT;

        for (i = 0; i < srcMT->numTextures; i++)
        {
            RpMultiTextureSetTexture(dstMT, i, RpMultiTextureGetTexture(srcMT, i));
            RpMultiTextureSetCoords(dstMT, i, RpMultiTextureGetCoords(srcMT, i));
        }

        RpMultiTextureSetEffect(dstMT, RpMultiTextureGetEffect(srcMT));
    }

    return dstObject;
}

static RwInt32 MultiTextureStreamGetSize(const void *object, RwInt32 offset, RwInt32 sizeInObj)
{
    RpMultiTexture *multiTexture;
    RwUInt32 size;

    size = 0;

    multiTexture = MULTITEXTUREEXTCONST(object, offset)->multiTexture;

    if (multiTexture)
    {
        RwUInt32 i;

        size = sizeof(RwInt32) + sizeof(MultiTextureStreamHdr);
        size += multiTexture->numTextures;

        for (i = 0; i < multiTexture->numTextures; i++)
        {
            size += _rpMatFXStreamSizeTexture(multiTexture->textures[i]);
        }

        if (multiTexture->effect)
        {
            size += rwCHUNKHEADERSIZE;
            size += _rwStringStreamGetSize(multiTexture->effect->name);
        }
    }

    return size;
}

static RwStream *MultiTextureStreamWrite(RwStream *stream, RwInt32 length, const void *object, RwInt32 offset,
                                         RwInt32 sizeInObj)
{
    RpMultiTexture *multiTexture;

    multiTexture = MULTITEXTUREEXTCONST(object, offset)->multiTexture;

    if (multiTexture)
    {
        RwInt32 version;
        MultiTextureStreamHdr header;
        RwUInt32 i;

        version = RwEngineGetVersion();

        if (!RwStreamWriteInt32(stream, &version, sizeof(RwInt32)))
        {
            return NULL;
        }

        header.platformID = (RwUInt8)multiTexture->regEntry->platformID;
        header.numTextures = (RwUInt8)multiTexture->numTextures;
        header.flags = multiTexture->effect ? MULTITEXTURESTREAMEFFECT : 0;
        header.pad = 0;

        if (!RwStreamWrite(stream, &header, sizeof(MultiTextureStreamHdr)))
        {
            return NULL;
        }

        if (multiTexture->numTextures)
        {
            if (!RwStreamWrite(stream, multiTexture->coordMap, multiTexture->numTextures))
            {
                return NULL;
            }

            for (i = 0; i < multiTexture->numTextures; i++)
            {
                _rpMatFXStreamWriteTexture(stream, multiTexture->textures[i]);
            }
        }

        if (multiTexture->effect)
        {
            if (!_rwStringStreamWrite(multiTexture->effect->name, stream))
            {
                return NULL;
            }
        }
    }

    return stream;
}

static RwStream *MultiTextureStreamRead(RwStream *stream, RwInt32 length, void *object, RwInt32 offset,
                                        RwInt32 sizeInObj)
{
    RwInt32 version;
    MultiTextureStreamHdr header;
    rpMultiTextureRegEntry *regEntry;
    RpMultiTexture *multiTexture;

    if (!RwStreamReadInt32(stream, &version, sizeof(RwInt32)))
    {
        return NULL;
    }

    if (!RwStreamRead(stream, &header, sizeof(MultiTextureStreamHdr)))
    {
        return NULL;
    }

    regEntry = &RegEntries[header.platformID];

    multiTexture = MultiTextureCreate(regEntry, header.numTextures);

    if (!multiTexture)
    {
        return NULL;
    }

    if (header.numTextures)
    {
        RwUInt32 i;

        if (!RwStreamRead(stream, multiTexture->coordMap, multiTexture->numTextures))
        {
            MultiTextureDestroy(multiTexture);
            return NULL;
        }

        for (i = 0; i < multiTexture->numTextures; i++)
        {
            if (!_rpMatFXStreamReadTexture(stream, &multiTexture->textures[i]))
            {
                MultiTextureDestroy(multiTexture);
                return NULL;
            }
        }
    }

    if (header.flags & MULTITEXTURESTREAMEFFECT)
    {
        RwChar name[32];
        RpMTEffect *effect;

        if (!_rwStringStreamFindAndRead(name, stream))
        {
            MultiTextureDestroy(multiTexture);
            return NULL;
        }

        effect = RpMTEffectFind(name);

        if (!effect)
        {
            effect = RpMTEffectCreateDummy();

            if (!effect)
            {
                MultiTextureDestroy(multiTexture);
                return NULL;
            }

            RpMTEffectSetName(effect, name);
        }

        RpMultiTextureSetEffect(multiTexture, effect);

        RpMTEffectDestroy(effect);
    }

    MULTITEXTUREEXT(object, offset)->multiTexture = multiTexture;

    return stream;
}

RwBool _rpMultiTexturePluginAttach()
{
    if (!_rpMTEffectSystemInit())
    {
        return FALSE;
    }

    memset(RegEntries, 0, sizeof(RegEntries));

    _rpMultiTextureModule.globalsOffset =
        RwEngineRegisterPlugin(sizeof(rpMultiTextureGlobals), rwID_MULTITEXPLUGIN, MultiTextureOpen, MultiTextureClose);

    return _rpMultiTextureModule.globalsOffset >= 0;
}

RwBool _rpMaterialRegisterMultiTexturePlugin(RwPlatformID platformID, RwUInt32 pluginID, RwUInt32 extensionSize)
{
    RwInt32 offset;
    rpMultiTextureRegEntry *regEntry;

    offset = RpMaterialRegisterPlugin(sizeof(MultiTextureExt), pluginID, MultiTextureConstructor,
                                      MultiTextureDestructor, MultiTextureCopy);

    if (offset < 0)
    {
        return FALSE;
    }

    RegEntries[platformID].materialOffset = offset;

    offset = RpMaterialRegisterPluginStream(pluginID, MultiTextureStreamRead, MultiTextureStreamWrite,
                                            MultiTextureStreamGetSize);

    if (offset < 0)
    {
        return FALSE;
    }

    regEntry = &RegEntries[platformID];
    regEntry->platformID = platformID;
    regEntry->pluginID = pluginID;
    regEntry->extensionSize = extensionSize;

    return TRUE;
}

RwUInt32 RpMultiTextureGetNumTextures(const RpMultiTexture *multiTexture)
{
    return multiTexture->numTextures;
}

RpMultiTexture *RpMultiTextureSetEffect(RpMultiTexture *multiTexture, RpMTEffect *effect)
{
    if (multiTexture->effect)
    {
        RpMTEffectDestroy(multiTexture->effect);
    }

    multiTexture->effect = effect;

    if (effect)
    {
        RpMTEffectAddRef(effect);
    }

    return multiTexture;
}

RpMTEffect *RpMultiTextureGetEffect(const RpMultiTexture *multiTexture)
{
    return multiTexture->effect;
}

RpMultiTexture *RpMultiTextureSetTexture(RpMultiTexture *multiTexture, RwUInt32 index, RwTexture *texture)
{
    if (multiTexture->textures[index])
    {
        RwTextureDestroy(multiTexture->textures[index]);
    }

    multiTexture->textures[index] = texture;

    if (texture)
    {
        RwTextureAddRef(texture);
    }

    return multiTexture;
}

RwTexture *RpMultiTextureGetTexture(const RpMultiTexture *multiTexture, RwUInt32 index)
{
    return multiTexture->textures[index];
}

RpMultiTexture *RpMultiTextureSetCoords(RpMultiTexture *multiTexture, RwUInt32 index, RwUInt32 texCoordIndex)
{
    multiTexture->coordMap[index] = (RwUInt8)texCoordIndex;

    return multiTexture;
}

RwUInt32 RpMultiTextureGetCoords(const RpMultiTexture *multiTexture, RwUInt32 index)
{
    return multiTexture->coordMap[index];
}

RpMaterial *RpMaterialCreateMultiTexture(RpMaterial *material, RwPlatformID platformID, RwUInt32 numTextures)
{
    rpMultiTextureRegEntry *regEntry;
    MultiTextureExt *ext;

    regEntry = &RegEntries[platformID];
    ext = MULTITEXTUREEXT(material, regEntry->materialOffset);

    if (ext->multiTexture)
    {
        MultiTextureDestroy(ext->multiTexture);
    }

    ext->multiTexture = MultiTextureCreate(regEntry, numTextures);

    return ext->multiTexture == NULL ? NULL : material;
}

RpMaterial *RpMaterialDestroyMultiTexture(RpMaterial *material, RwPlatformID platformID)
{
    rpMultiTextureRegEntry *regEntry;
    MultiTextureExt *ext;

    regEntry = &RegEntries[platformID];
    ext = MULTITEXTUREEXT(material, regEntry->materialOffset);

    if (ext->multiTexture)
    {
        MultiTextureDestroy(ext->multiTexture);
        ext->multiTexture = NULL;
    }

    return material;
}

RpMultiTexture *RpMaterialGetMultiTexture(const RpMaterial *material, RwPlatformID platformID)
{
    rpMultiTextureRegEntry *regEntry;

    regEntry = &RegEntries[platformID];

    if (!regEntry->pluginID)
    {
        return NULL;
    }

    {
        const MultiTextureExt *ext = MULTITEXTUREEXTCONST(material, regEntry->materialOffset);

        return ext->multiTexture;
    }
}

RwBool RpMaterialQueryMultiTexturePlatform(RwPlatformID platformID)
{
    return RegEntries[platformID].pluginID != 0;
}

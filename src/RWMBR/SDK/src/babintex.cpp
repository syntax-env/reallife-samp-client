#include "babintex.h"
#include "baraster.h"
#include "plcore/babinary.h"
#include "plcore/baerr.h"
#include "plcore/balibtyp.h"
#include "plcore/batype.h"
#include "plcore/rwstring.h"
#include <string.h>

typedef struct _rwStreamTexture rwStreamTexture;

struct _rwStreamTexture
{
    // bits 0-7: the RwTextureFilterMode; 8-11 and 12-15: the U and V RwTextureAddressMode; 16-23: the
    // RwTextureStreamFlags
    RwUInt32 filterAndAddress;
};

typedef struct _rwStreamTexDictionary rwStreamTexDictionary;

struct _rwStreamTexDictionary
{
    RwUInt16 numTextures;
    RwUInt16 deviceId;
};

typedef union _unionStreamSize unionStreamSize;

union _unionStreamSize
{
    RwStream *stream;
    RwUInt32 size;
};

typedef struct _nativeTextureWriteInfo nativeTextureWriteInfo;

struct _nativeTextureWriteInfo
{
    unionStreamSize u;
    RwBool allOK;
};

static const RwChar nullString[1] = {0};

RwBool _rwStringDestroy(RwChar *string)
{
    RwFree(string);
    return TRUE;
}

RwUInt32 _rwStringStreamGetSize(const RwChar *string)
{
    if (!string)
    {
        string = nullString;
    }

    return (rwstrlen(string) + sizeof(void *)) & ~(sizeof(void *) - 1);
}

const RwChar *_rwStringStreamWrite(const RwChar *string, RwStream *stream)
{
    RwUInt32 stringSize;

    if (!string)
    {
        string = nullString;
    }

    stringSize = _rwStringStreamGetSize(string);

    if (!RwStreamWriteChunkHeader(stream, rwID_STRING, stringSize))
    {
        return NULL;
    }

    if (!RwStreamWrite(stream, string, stringSize))
    {
        return NULL;
    }

    return string;
}

static RwChar *StringStreamRead(RwChar *nativeString, RwStream *stream, RwUInt32 length)
{
    char multiByteString[64];
    RwChar *baseString;
    RwBool mallocced;  // never set or read: the DWARF lists it with no location (UnicodeStringStreamRead uses its own)

    if (!nativeString)
    {
        nativeString = (RwChar *)RwMalloc(length, rwID_STRING);
        if (!nativeString)
        {
            RWERROR((E_RW_NOMEM, sizeof(RwChar) * length));
            return NULL;
        }
    }

    baseString = nativeString;

    while (length > 0)
    {
        RwUInt32 bytesToRead;
        RwUInt32 i;

        bytesToRead = (length > (RwUInt32)sizeof(multiByteString)) ? (RwUInt32)sizeof(multiByteString) : length;

        if (RwStreamRead(stream, multiByteString, bytesToRead) != bytesToRead)
        {
            // original bug: a string allocated above leaks here (UnicodeStringStreamRead frees it)
            return NULL;
        }

        length -= bytesToRead;

        for (i = 0; i < bytesToRead; i++)
        {
            baseString[i] = multiByteString[i];
        }

        baseString += bytesToRead;
    }

    return nativeString;
}

static RwChar *UnicodeStringStreamRead(RwChar *nativeString, RwStream *stream, RwUInt32 length)
{
    unsigned short uniCodeString[64];
    RwChar *baseString;
    RwBool mallocced = FALSE;

    if (!nativeString)
    {
        nativeString = (RwChar *)RwMalloc(length, rwID_STRING);
        if (!nativeString)
        {
            RWERROR((E_RW_NOMEM, length));
            return NULL;
        }
        mallocced = TRUE;
    }

    baseString = nativeString;

    while (length > 0)
    {
        RwUInt32 bytesToRead;
        RwUInt32 i;
        RwUInt32 CharCount;

        bytesToRead = (length > (RwUInt32)sizeof(uniCodeString)) ? (RwUInt32)sizeof(uniCodeString) : length;

        if (RwStreamRead(stream, uniCodeString, bytesToRead) != bytesToRead)
        {
            if (mallocced)
            {
                RwFree(nativeString);
            }
            return NULL;
        }

        length -= bytesToRead;

        CharCount = bytesToRead >> 1;
        for (i = 0; i < CharCount; i++)
        {
            baseString[i] = (RwChar)uniCodeString[i];
        }

        baseString += CharCount;
    }

    return nativeString;
}

RwChar *_rwStringStreamFindAndRead(RwChar *string, RwStream *stream)
{
    RwUInt32 type, length, version;

    while (_rwStreamReadChunkHeader(stream, &type, &length, &version, NULL))
    {
        // the DWARF lists it (no location), but nothing in Android's code tests it; the PC 1.0 build returns NULL with
        // E_RW_BADVERSION when it's false (#2502)
        const RwBool valid = (version >= rwLIBRARYBASEVERSION) && (version <= rwLIBRARYCURRENTVERSION);

        switch (type)
        {
        case rwID_STRING:
            return StringStreamRead(string, stream, length);
        case rwID_UNICODESTRING:
            return UnicodeStringStreamRead(string, stream, length);
        default:
            if (!RwStreamSkip(stream, length))
            {
                return NULL;
            }
            break;
        }
    }

    return NULL;
}

RwInt32 RwTextureRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                      RwPluginDataChunkWriteCallBack writeCB,
                                      RwPluginDataChunkGetSizeCallBack getSizeCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPluginStream(&textureTKList, pluginID, readCB, writeCB, getSizeCB);

    return plug;
}

RwInt32 RwTextureSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPlgnStrmlwysCB(&textureTKList, pluginID, alwaysCB);

    return plug;
}

RwUInt32 RwTextureStreamGetSize(const RwTexture *texture)
{
    RwUInt32 size;

    size = rwCHUNKHEADERSIZE + sizeof(rwStreamTexture);
    size += rwCHUNKHEADERSIZE + _rwStringStreamGetSize(texture->name);
    size += rwCHUNKHEADERSIZE + _rwStringStreamGetSize(texture->mask);
    size += rwCHUNKHEADERSIZE + _rwPluginRegistryGetSize(&textureTKList, texture);

    return size;
}

const RwTexture *RwTextureStreamWrite(const RwTexture *texture, RwStream *stream)
{
    RwTextureStreamFlags flags;
    rwStreamTexture texFiltAddr;

    if (!RwStreamWriteChunkHeader(stream, rwID_TEXTURE, RwTextureStreamGetSize(texture)))
    {
        return NULL;
    }

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, sizeof(rwStreamTexture)))
    {
        return NULL;
    }

    if (texture->raster && !(RwRasterGetFormat(texture->raster) & rwRASTERFORMATAUTOMIPMAP))
    {
        flags = rwTEXTURESTREAMFLAGSUSERMIPMAPS;
    }
    else
    {
        flags = rwNATEXTURESTREAMFLAG;
    }

    texFiltAddr.filterAndAddress = texture->filterAddressing & (rwTEXTUREFILTERMODEMASK | rwTEXTUREADDRESSINGMASK);

    texFiltAddr.filterAndAddress |= (flags << 16) & 0xFF0000;

    RwMemLittleEndian32(&texFiltAddr, sizeof(rwStreamTexture));

    if (!RwStreamWrite(stream, &texFiltAddr, sizeof(rwStreamTexture)))
    {
        return NULL;
    }

    if (!_rwStringStreamWrite(texture->name, stream))
    {
        return NULL;
    }

    if (!_rwStringStreamWrite(texture->mask, stream))
    {
        return NULL;
    }

    if (!_rwPluginRegistryWriteDataChunks(&textureTKList, stream, texture))
    {
        return NULL;
    }

    return texture;
}

RwTexture *RwTextureStreamRead(RwStream *stream)
{
    RwUInt32 size, version;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
    {
        return NULL;
    }

    if ((version >= rwLIBRARYBASEVERSION) && (version <= rwLIBRARYCURRENTVERSION))
    {
        RwTexture *texture;
        RwChar textureName[128];
        RwChar textureMask[128];
        RwTextureFilterMode filtering;
        RwTextureAddressMode addressingU;
        RwTextureAddressMode addressingV;
        rwStreamTexture texFiltAddr;
        RwBool mipmapState;
        RwBool autoMipmapState;
        RwTextureStreamFlags flags;

        memset(&texFiltAddr, 0, sizeof(texFiltAddr));
        // original bug: reads the whole chunk into texFiltAddr, past its end if the chunk is bigger
        if (RwStreamRead(stream, &texFiltAddr, size) != size)
        {
            return NULL;
        }

        RwMemNative32(&texFiltAddr, sizeof(texFiltAddr));

        filtering = (RwTextureFilterMode)(texFiltAddr.filterAndAddress & rwTEXTUREFILTERMODEMASK);
        addressingU = (RwTextureAddressMode)((texFiltAddr.filterAndAddress >> 8) & 0x0F);
        addressingV = (RwTextureAddressMode)((texFiltAddr.filterAndAddress >> 12) & 0x0F);

        // older streams only stored one addressing mode, for both directions
        if (addressingV == rwTEXTUREADDRESSNATEXTUREADDRESS)
        {
            addressingV = addressingU;
            texFiltAddr.filterAndAddress |= ((addressingV & 0x0F) << 12);
        }

        flags = (RwTextureStreamFlags)((texFiltAddr.filterAndAddress >> 16) & 0xFF);

        mipmapState = RwTextureGetMipmapping();
        autoMipmapState = RwTextureGetAutoMipmapping();

        if ((filtering == rwFILTERMIPNEAREST) || (filtering == rwFILTERMIPLINEAR) ||
            (filtering == rwFILTERLINEARMIPNEAREST) || (filtering == rwFILTERLINEARMIPLINEAR))
        {
            RwTextureSetMipmapping(TRUE);
            if (flags & rwTEXTURESTREAMFLAGSUSERMIPMAPS)
            {
                RwTextureSetAutoMipmapping(FALSE);
            }
            else
            {
                RwTextureSetAutoMipmapping(TRUE);
            }
        }
        else
        {
            RwTextureSetMipmapping(FALSE);
            RwTextureSetAutoMipmapping(FALSE);
        }

        if (!_rwStringStreamFindAndRead(textureName, stream))
        {
            RwTextureSetMipmapping(mipmapState);
            RwTextureSetAutoMipmapping(autoMipmapState);
            return NULL;
        }

        if (!_rwStringStreamFindAndRead(textureMask, stream))
        {
            RwTextureSetMipmapping(mipmapState);
            RwTextureSetAutoMipmapping(autoMipmapState);
            return NULL;
        }

        texture = RwTextureRead(textureName, textureMask);
        if (!texture)
        {
            _rwPluginRegistrySkipDataChunks(&textureTKList, stream);
            RwTextureSetMipmapping(mipmapState);
            RwTextureSetAutoMipmapping(autoMipmapState);
            return NULL;
        }

        // only a texture just created takes the stream's filtering and addressing; one already loaded keeps its own
        if (texture->refCount == 1)
        {
            texture->filterAddressing =
                texFiltAddr.filterAndAddress & (rwTEXTUREFILTERMODEMASK | rwTEXTUREADDRESSINGMASK);
        }

        RwTextureSetMipmapping(mipmapState);
        RwTextureSetAutoMipmapping(autoMipmapState);

        if (!_rwPluginRegistryReadDataChunks(&textureTKList, stream, texture))
        {
            return NULL;
        }

        return texture;
    }
    else
    {
        RWERROR((E_RW_BADVERSION));
        return NULL;
    }
}

RwInt32 RwTexDictionaryRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                            RwPluginDataChunkWriteCallBack writeCB,
                                            RwPluginDataChunkGetSizeCallBack getSizeCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPluginStream(&texDictTKList, pluginID, readCB, writeCB, getSizeCB);

    return plug;
}

RwInt32 RwTexDictionarySetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPlgnStrmlwysCB(&texDictTKList, pluginID, alwaysCB);

    return plug;
}

static RwTexture *addNativeTextureSize(RwTexture *texture, void *data)
{
    nativeTextureWriteInfo *info = (nativeTextureWriteInfo *)data;
    RwUInt32 length;

    if (!RWSRCGLOBAL(stdFunc[rwSTANDARDNATIVETEXTUREGETSIZE])((void *)&length, (void *)texture, 0))
    {
        info->allOK = FALSE;
        return NULL;
    }

    info->u.size += rwCHUNKHEADERSIZE + length;

    info->u.size += rwCHUNKHEADERSIZE + _rwPluginRegistryGetSize(&textureTKList, texture);

    return texture;
}

RwUInt32 RwTexDictionaryStreamGetSize(const RwTexDictionary *texDict)
{
    nativeTextureWriteInfo info;

    info.u.size = rwCHUNKHEADERSIZE + sizeof(rwStreamTexDictionary);

    info.allOK = TRUE;
    RwTexDictionaryForAllTextures(texDict, addNativeTextureSize, &info);

    if (!info.allOK)
    {
        return 0;
    }

    info.u.size += rwCHUNKHEADERSIZE + _rwPluginRegistryGetSize(&texDictTKList, texDict);

    return info.u.size;
}

static RwTexture *countTexturesInDictionary(RwTexture *texture, void *data)
{
    RwInt32 *countPtr = (RwInt32 *)data;
    RwInt32 count = *countPtr;

    *countPtr = count + 1;

    return texture;
}

static RwTexture *writeNativeTexture(RwTexture *texture, void *data)
{
    nativeTextureWriteInfo *info = (nativeTextureWriteInfo *)data;
    RwUInt32 length;

    if (!RWSRCGLOBAL(stdFunc[rwSTANDARDNATIVETEXTUREGETSIZE])((void *)&length, (void *)texture, 0))
    {
        info->allOK = FALSE;
        return NULL;
    }

    length += rwCHUNKHEADERSIZE + _rwPluginRegistryGetSize(&textureTKList, texture);

    if (!RwStreamWriteChunkHeader(info->u.stream, rwID_TEXTURENATIVE, length))
    {
        info->allOK = FALSE;
        return NULL;
    }

    if (!RWSRCGLOBAL(stdFunc[rwSTANDARDNATIVETEXTUREWRITE])((void *)info->u.stream, (void *)texture, length))
    {
        info->allOK = FALSE;
        return NULL;
    }

    if (!_rwPluginRegistryWriteDataChunks(&textureTKList, info->u.stream, texture))
    {
        info->allOK = FALSE;
        return NULL;
    }

    return texture;
}

const RwTexDictionary *RwTexDictionaryStreamWrite(const RwTexDictionary *texDict, RwStream *stream)
{
    rwStreamTexDictionary binTexDict;
    nativeTextureWriteInfo info;
    RwUInt32 length;

    length = RwTexDictionaryStreamGetSize(texDict);
    if (!length)
    {
        return NULL;
    }

    if (!RwStreamWriteChunkHeader(stream, rwID_TEXDICTIONARY, length))
    {
        return NULL;
    }

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, sizeof(binTexDict)))
    {
        return NULL;
    }

    // original bug: deviceId is never set, and countTexturesInDictionary counts in the 32-bit word that holds both
    // fields, so the stream gets whatever the stack held there
    binTexDict.numTextures = 0;
    RwTexDictionaryForAllTextures(texDict, countTexturesInDictionary, &binTexDict);

    RwMemLittleEndian32(&binTexDict, sizeof(binTexDict));
    if (!RwStreamWrite(stream, &binTexDict, sizeof(binTexDict)))
    {
        return NULL;
    }

    info.u.stream = stream;
    info.allOK = TRUE;
    RwTexDictionaryForAllTextures(texDict, writeNativeTexture, &info);

    if (!_rwPluginRegistryWriteDataChunks(&texDictTKList, stream, texDict))
    {
        info.allOK = FALSE;
        return NULL;
    }

    if (!info.allOK)
    {
        return NULL;
    }

    return texDict;
}

static RwTexture *destroyTexture(RwTexture *texture, void *data)
{
    RwTextureDestroy(texture);

    return texture;
}

RwTexDictionary *RwTexDictionaryStreamRead(RwStream *stream)
{
    RwUInt32 size, version;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
    {
        return NULL;
    }

    if ((version >= rwLIBRARYBASEVERSION) && (version <= rwLIBRARYCURRENTVERSION))
    {
        RwTexDictionary *texDict;
        rwStreamTexDictionary binTexDict;

        memset(&binTexDict, 0, sizeof(binTexDict));
        // original bug: reads the whole chunk into binTexDict, past its end if the chunk is bigger
        if (RwStreamRead(stream, &binTexDict, size) != size)
        {
            return NULL;
        }

        RwMemNative32(&binTexDict, sizeof(binTexDict));

        texDict = RwTexDictionaryCreate();
        if (!texDict)
        {
            return NULL;
        }

        while (binTexDict.numTextures--)
        {
            RwTexture *newTex;

            if (!RwStreamFindChunk(stream, rwID_TEXTURENATIVE, &size, &version))
            {
                RwTexDictionaryForAllTextures(texDict, destroyTexture, NULL);
                RwTexDictionaryDestroy(texDict);
                return NULL;
            }

            if ((version < rwLIBRARYBASEVERSION) || (version > rwLIBRARYCURRENTVERSION))
            {
                RwTexDictionaryForAllTextures(texDict, destroyTexture, NULL);
                RwTexDictionaryDestroy(texDict);
                RWERROR((E_RW_BADVERSION));
                return NULL;
            }

            if (!RWSRCGLOBAL(stdFunc[rwSTANDARDNATIVETEXTUREREAD])((void *)stream, (void *)&newTex, size))
            {
                RwTexDictionaryForAllTextures(texDict, destroyTexture, NULL);
                RwTexDictionaryDestroy(texDict);
                return NULL;
            }

            if (!newTex)
            {
                RwTexDictionaryForAllTextures(texDict, destroyTexture, NULL);
                RwTexDictionaryDestroy(texDict);
                return NULL;
            }

            if (!_rwPluginRegistryReadDataChunks(&textureTKList, stream, newTex))
            {
                RwTexDictionaryForAllTextures(texDict, destroyTexture, NULL);
                RwTexDictionaryDestroy(texDict);
                return NULL;
            }

            RwTexDictionaryAddTexture(texDict, newTex);
        }

        if (!_rwPluginRegistryReadDataChunks(&texDictTKList, stream, texDict))
        {
            RwTexDictionaryForAllTextures(texDict, destroyTexture, NULL);
            RwTexDictionaryDestroy(texDict);
            return NULL;
        }

        return texDict;
    }
    else
    {
        RWERROR((E_RW_BADVERSION));
        return NULL;
    }
}

RwTextureChunkInfo *_rwTextureChunkInfoRead(RwStream *stream, RwTextureChunkInfo *textureChunkInfo, RwInt32 *bytesRead)
{
    RwUInt32 size, readSize;
    rwStreamTexture texFiltAddr;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, NULL))
    {
        return NULL;
    }

    readSize = sizeof(texFiltAddr);
    memset(&texFiltAddr, 0, readSize);
    if (RwStreamRead(stream, &texFiltAddr, readSize) != readSize)
    {
        return NULL;
    }

    *bytesRead = size + rwCHUNKHEADERSIZE;

    RwStreamSkip(stream, size - readSize);

    RwMemNative32(&texFiltAddr, sizeof(texFiltAddr));

    textureChunkInfo->filtering = (RwTextureFilterMode)(texFiltAddr.filterAndAddress & rwTEXTUREFILTERMODEMASK);
    textureChunkInfo->addressingU = (RwTextureAddressMode)((texFiltAddr.filterAndAddress >> 8) & 0x0F);
    textureChunkInfo->addressingV = (RwTextureAddressMode)((texFiltAddr.filterAndAddress >> 12) & 0x0F);

    return textureChunkInfo;
}

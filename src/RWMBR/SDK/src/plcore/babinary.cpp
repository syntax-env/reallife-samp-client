#include "babinary.h"
#include "baerr.h"
#include "bastream.h"
#include "batype.h"

#include <string.h>

// RenderWare's (macros, not in the DWARF)
#define RWLIBRARYIDPACK(_version, _buildNum) \
    ((((((_version) - 0x30000) & 0x3ff00) << 14) | (((_version) & 0x3f) << 16) | ((_buildNum) & 0xffff)))

typedef struct __rwMark _rwMark;
struct __rwMark
{
    RwUInt32 type;
    RwUInt32 length;
    RwUInt32 libraryID;
};

// The chunk types that hold other chunks: camera, texture, material, material list, atomic sector, plane sector, world,
// frame list, geometry, clump, light, atomic and geometry list (RwCorePluginID values; this compile unit has no
// RwCorePluginID enum, so the cases may have been numbers in the original too)
static RwBool ChunkIsComplex(RwChunkHeaderInfo *chunkHeaderInfo)
{
    RwBool result = FALSE;

    // The chunks that contain other chunks
    switch (chunkHeaderInfo->type)
    {
    case rwID_CAMERA:
    case rwID_TEXTURE:
    case rwID_MATERIAL:
    case rwID_MATLIST:
    case rwID_ATOMICSECT:
    case rwID_PLANESECT:
    case rwID_WORLD:
    case rwID_FRAMELIST:
    case rwID_GEOMETRY:
    case rwID_CLUMP:
    case rwID_LIGHT:
    case rwID_ATOMIC:
    case rwID_GEOMETRYLIST:
        result = TRUE;
        break;
    }

    return result;
}

RwBool _rwStreamReadChunkHeader(RwStream *stream, RwUInt32 *type, RwUInt32 *length, RwUInt32 *version,
                                RwUInt32 *buildNum)
{
    RwBool status;
    _rwMark mark;

    status = (RwStreamRead(stream, &mark, sizeof(_rwMark)) == sizeof(_rwMark));
    if (!status)
    {
        // the core plugin's ID here, unlike the other errors of this file
        RwError _rwErrorCode;
        _rwErrorCode.pluginID = rwID_COREPLUGIN;
        _rwErrorCode.errorCode = _rwerror(E_RW_READ);
        RwErrorSet(&_rwErrorCode);
        return FALSE;
    }

    RwMemNative32(&mark, sizeof(mark));

    if (type)
    {
        *type = mark.type;
    }
    if (length)
    {
        *length = mark.length;
    }
    // older streams store a plain version number (its top half clear) and no build number; newer ones pack both
    // (RWLIBRARYIDPACK)
    if (!(mark.libraryID & 0xffff0000))
    {
        if (version)
        {
            *version = mark.libraryID << 8;
        }
        if (buildNum)
        {
            *buildNum = 0;
        }
    }
    else
    {
        if (version)
        {
            *version = (((mark.libraryID >> 14) & 0x3ff00) + 0x30000) | ((mark.libraryID >> 16) & 0x3f);
        }
        if (buildNum)
        {
            *buildNum = mark.libraryID & 0xffff;
        }
    }

    return TRUE;
}

RwStream *_rwStreamWriteVersionedChunkHeader(RwStream *stream, RwInt32 type, RwInt32 size, RwUInt32 version,
                                             RwUInt32 buildNum)
{
    _rwMark mark;
    RwStream *streamRet;

    mark.type = type;
    mark.length = size;
    mark.libraryID = RWLIBRARYIDPACK(version, buildNum);
    RwMemLittleEndian32(&mark, sizeof(mark));

    streamRet = RwStreamWrite(stream, &mark, sizeof(mark));

    return streamRet;
}

RwBool RwStreamFindChunk(RwStream *stream, RwUInt32 type, RwUInt32 *lengthOut, RwUInt32 *versionOut)
{
    RwUInt32 readType;
    RwUInt32 readLength;
    RwUInt32 readVersion;

    while (_rwStreamReadChunkHeader(stream, &readType, &readLength, &readVersion, NULL))
    {
        // a chunk of another type ends the search unless it's a UV animation dictionary (0x2b) or a core chunk type up
        // to the atomic (0x14)
        if (readType != 0x2b && readType != type && readType > 0x14)
        {
            return FALSE;
        }

        if (readType == type)
        {
            if (readVersion < rwLIBRARYBASEVERSION)
            {
                RWERROR((E_RW_BADVERSION));
                return FALSE;
            }

            if (readVersion > rwLIBRARYCURRENTVERSION)
            {
                readVersion = rwLIBRARYCURRENTVERSION;
            }

            if (lengthOut)
            {
                *lengthOut = readLength;
            }
            if (versionOut)
            {
                *versionOut = readVersion;
            }

            return TRUE;
        }

        if (!RwStreamSkip(stream, readLength))
        {
            return FALSE;
        }
    }

    return FALSE;
}

void *RwMemLittleEndian32(void *mem, RwUInt32 size)
{
    return mem;
}

void *RwMemLittleEndian16(void *mem, RwUInt32 size)
{
    return mem;
}

void *RwMemNative32(void *mem, RwUInt32 size)
{
    return mem;
}

void *RwMemNative16(void *mem, RwUInt32 size)
{
    return mem;
}

void *RwMemRealToFloat32(void *mem, RwUInt32 size)
{
    RwUInt32 *memInt = (RwUInt32 *)mem;  // nothing to convert: RwReal is a 32-bit float here

    return mem;
}

void *RwMemFloat32ToReal(void *mem, RwUInt32 size)
{
    RwUInt32 *memInt = (RwUInt32 *)mem;  // nothing to convert: RwReal is a 32-bit float here

    return mem;
}

RwStream *RwStreamWriteReal(RwStream *stream, const RwReal *reals, RwUInt32 numBytes)
{
    RwUInt8 convertBuffer[256];

    while (numBytes > 0)
    {
        // in 32 bits on arm64 (a size_t select otherwise)
        RwUInt32 bytesToWrite =
            (numBytes >= (RwUInt32)sizeof(convertBuffer)) ? (RwUInt32)sizeof(convertBuffer) : numBytes;

        memcpy(convertBuffer, reals, bytesToWrite);
        RwMemRealToFloat32(convertBuffer, bytesToWrite);
        RwMemLittleEndian32(convertBuffer, bytesToWrite);

        if (!RwStreamWrite(stream, convertBuffer, bytesToWrite))
        {
            return NULL;
        }

        numBytes -= bytesToWrite;
        reals = (const RwReal *)(((const RwUInt8 *)reals) + bytesToWrite);
    }

    return stream;
}

RwStream *RwStreamWriteInt32(RwStream *stream, const RwInt32 *ints, RwUInt32 numBytes)
{
    RwStreamWrite(stream, ints, numBytes);

    return stream;
}

RwStream *RwStreamWriteInt16(RwStream *stream, const RwInt16 *ints, RwUInt32 numBytes)
{
    RwStreamWrite(stream, ints, numBytes);

    return stream;
}

RwStream *RwStreamReadInt16(RwStream *stream, RwInt16 *ints, RwUInt32 numBytes)
{
    if (!RwStreamRead(stream, ints, numBytes))
    {
        RWERROR((E_RW_READ));
        return NULL;
    }

    RwMemNative16(ints, numBytes);

    return stream;
}

RwStream *RwStreamReadReal(RwStream *stream, RwReal *reals, RwUInt32 numBytes)
{
    if (!RwStreamRead(stream, reals, numBytes))
    {
        RWERROR((E_RW_READ));
        return NULL;
    }

    RwMemNative32(reals, numBytes);
    RwMemFloat32ToReal(reals, numBytes);

    return stream;
}

RwStream *RwStreamReadInt32(RwStream *stream, RwInt32 *ints, RwUInt32 numBytes)
{
    if (!RwStreamRead(stream, ints, numBytes))
    {
        RWERROR((E_RW_READ));
        return NULL;
    }

    RwMemNative32(ints, numBytes);

    return stream;
}

RwStream *RwStreamReadChunkHeaderInfo(RwStream *stream, RwChunkHeaderInfo *chunkHeaderInfo)
{
    RwUInt32 readType, readLength, readVersion, readBuildNum;

    if (!_rwStreamReadChunkHeader(stream, &readType, &readLength, &readVersion, &readBuildNum))
    {
        return NULL;
    }

    chunkHeaderInfo->type = readType;
    chunkHeaderInfo->length = readLength;
    chunkHeaderInfo->version = readVersion;
    chunkHeaderInfo->buildNum = readBuildNum;
    chunkHeaderInfo->isComplex = ChunkIsComplex(chunkHeaderInfo);

    return stream;
}

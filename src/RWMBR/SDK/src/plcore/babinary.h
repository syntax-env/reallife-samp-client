// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../../os/mbr/ostypes.h"
#include "bastream.h"

typedef struct RwChunkHeaderInfo RwChunkHeaderInfo;

struct RwChunkHeaderInfo
{
    RwUInt32 type;
    RwUInt32 length;
    RwUInt32 version;
    RwUInt32 buildNum;
    RwBool isComplex;
};

// defined in babinary.cpp
RwStream *RwStreamWriteInt16(RwStream *stream, const RwInt16 *ints, RwUInt32 numBytes);
RwStream *RwStreamReadInt16(RwStream *stream, RwInt16 *ints, RwUInt32 numBytes);
RwStream *RwStreamReadChunkHeaderInfo(RwStream *stream, RwChunkHeaderInfo *chunkHeaderInfo);
void *RwMemLittleEndian16(void *mem, RwUInt32 size);
void *RwMemNative16(void *mem, RwUInt32 size);
RwStream *RwStreamWriteReal(RwStream *stream, const RwReal *reals, RwUInt32 numBytes);
RwStream *RwStreamWriteInt32(RwStream *stream, const RwInt32 *ints, RwUInt32 numBytes);
RwStream *RwStreamReadReal(RwStream *stream, RwReal *reals, RwUInt32 numBytes);
RwStream *RwStreamReadInt32(RwStream *stream, RwInt32 *ints, RwUInt32 numBytes);
RwStream *_rwStreamWriteVersionedChunkHeader(RwStream *stream, RwInt32 type, RwInt32 size, RwUInt32 version,
                                             RwUInt32 buildNum);
void *RwMemLittleEndian32(void *mem, RwUInt32 size);
void *RwMemNative32(void *mem, RwUInt32 size);
void *RwMemRealToFloat32(void *mem, RwUInt32 size);
void *RwMemFloat32ToReal(void *mem, RwUInt32 size);
RwBool RwStreamFindChunk(RwStream *stream, RwUInt32 type, RwUInt32 *lengthOut, RwUInt32 *versionOut);
RwBool _rwStreamReadChunkHeader(RwStream *stream, RwUInt32 *type, RwUInt32 *length, RwUInt32 *version,
                                RwUInt32 *buildNum);

// an inline function in this build (the DWARF records it inlined), not RenderWare's macro
inline RwStream *RwStreamReadUInt32(RwStream *stream, RwUInt32 *ints, RwUInt32 numBytes)
{
    return RwStreamReadInt32(stream, (RwInt32 *)ints, numBytes);
}

// RenderWare's (macros and constants, not in the DWARF)
#define rwCHUNKHEADERSIZE (sizeof(RwUInt32) * 3)
#define rwLIBRARYBASEVERSION 0x34000
#define rwLIBRARYCURRENTVERSION 0x36003
#define rwLIBRARYBUILD 0xffff
#define RwStreamWriteChunkHeader(stream, type, size) \
    _rwStreamWriteVersionedChunkHeader(stream, type, size, rwLIBRARYCURRENTVERSION, rwLIBRARYBUILD)

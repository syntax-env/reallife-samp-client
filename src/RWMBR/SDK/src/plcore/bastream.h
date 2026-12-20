#pragma once

#include "../../os/mbr/ostypes.h"
#include "bamemory.h"

enum RwStreamType
{
    rwNASTREAM,
    rwSTREAMFILE,
    rwSTREAMFILENAME,
    rwSTREAMMEMORY,
    rwSTREAMCUSTOM,
    rwSTREAMTYPEFORCEENUMSIZEINT = 2147483647,
};

typedef RwStreamType RwStreamType;

enum RwStreamAccessType
{
    rwNASTREAMACCESS,
    rwSTREAMREAD,
    rwSTREAMWRITE,
    rwSTREAMAPPEND,
    rwSTREAMACCESSTYPEFORCEENUMSIZEINT = 2147483647,
};

typedef RwStreamAccessType RwStreamAccessType;

typedef struct RwStreamMemory RwStreamMemory;

struct RwStreamMemory
{
    RwUInt32 position;
    RwUInt32 nSize;
    RwUInt8 *memBlock;
};

typedef union RwStreamFile RwStreamFile;

union RwStreamFile
{
    void *fpFile;
    const void *constfpFile;
};

typedef RwBool (*rwCustomStreamFnClose)(void *);

typedef RwUInt32 (*rwCustomStreamFnRead)(void *, void *, RwUInt32);

typedef RwBool (*rwCustomStreamFnWrite)(void *, const void *, RwUInt32);

typedef RwBool (*rwCustomStreamFnSkip)(void *, RwUInt32);

typedef struct RwStreamCustom RwStreamCustom;

struct RwStreamCustom
{
    rwCustomStreamFnClose sfnclose;
    rwCustomStreamFnRead sfnread;
    rwCustomStreamFnWrite sfnwrite;
    rwCustomStreamFnSkip sfnskip;
    void *data;
};

typedef union RwStreamUnion RwStreamUnion;

union RwStreamUnion
{
    RwStreamMemory memory;
    RwStreamFile file;
    RwStreamCustom custom;
};

typedef struct RwStream RwStream;

struct RwStream
{
    RwStreamType type;
    RwStreamAccessType accessType;
    RwInt32 position;
    RwStreamUnion Type;
    RwBool rwOwned;
};

typedef struct RwMemory RwMemory;

struct RwMemory
{
    RwUInt8 *start;
    RwUInt32 length;
};

typedef struct rwStreamGlobals rwStreamGlobals;

struct rwStreamGlobals
{
    RwFreeList *streamFreeList;
};

// functions (defined in bastream.cpp)
typedef union _rwvoidptr _rwvoidptr;

union _rwvoidptr
{
    const void *constvoidptr;
    void *voidptr;
};

// static RwInt32 _rwStreamFreeListBlockSize;

// static RwInt32 _rwStreamFreeListPreallocBlocks;

// static RwFreeList _rwStreamFreeList;

void RwStreamSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);

void *_rwStreamModuleOpen(void *instance, RwInt32 offset, RwInt32 size);

void *_rwStreamModuleClose(void *instance, RwInt32 offset, RwInt32 size);

RwStream *_rwStreamInitialize(RwStream *stream, RwBool rwOwned, RwStreamType type, RwStreamAccessType accessType,
                              const void *pData);

RwUInt32 RwStreamRead(RwStream *stream, void *buffer, RwUInt32 length);

RwStream *RwStreamWrite(RwStream *stream, const void *buffer, RwUInt32 length);

RwStream *RwStreamSkip(RwStream *stream, RwUInt32 offset);

RwBool RwStreamClose(RwStream *stream, void *pData);

RwStream *RwStreamOpen(RwStreamType type, RwStreamAccessType accessType, const void *pData);

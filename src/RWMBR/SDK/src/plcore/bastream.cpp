#include "bastream.h"
#include "baerr.h"
#include "balibtyp.h"
#include "batype.h"
#include "rwdbgerr.h"

#include <stdio.h>
#include <string.h>

#define RWSTREAMGLOBAL(var) (RWPLUGINOFFSET(rwStreamGlobals, RwEngineInstance, streamModule.globalsOffset)->var)

// RenderWare's (not in the DWARF): a memory stream grows by at least this much
#define rwSTREAMSTACKSIZE 512

static RwModuleInfo streamModule;

static RwInt32 _rwStreamFreeListBlockSize = 16;
static RwInt32 _rwStreamFreeListPreallocBlocks = 1;
static RwFreeList _rwStreamFreeList;

void RwStreamSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rwStreamFreeListBlockSize = blockSize;
    _rwStreamFreeListPreallocBlocks = numBlocksToPrealloc;
}

void *_rwStreamModuleOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    streamModule.globalsOffset = offset;

    RWSTREAMGLOBAL(streamFreeList) =
        RwFreeListCreateAndPreallocateSpace(sizeof(RwStream), _rwStreamFreeListBlockSize, sizeof(RwUInt32),
                                            _rwStreamFreeListPreallocBlocks, &_rwStreamFreeList);
    if (!RWSTREAMGLOBAL(streamFreeList))
    {
        return NULL;
    }

    streamModule.numInstances++;

    return instance;
}

void *_rwStreamModuleClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (RWSTREAMGLOBAL(streamFreeList))
    {
        RwFreeListDestroy(RWSTREAMGLOBAL(streamFreeList));
    }

    streamModule.numInstances--;

    return instance;
}

static RwStream *StreamFileInitialize(RwStream *stream, const void *pData)
{
    _rwvoidptr voidptr;

    // the file functions take a non-const pointer
    voidptr.constvoidptr = pData;

    // RwFtell fails on a handle that isn't an open file
    if (RwFtell(voidptr.voidptr) == -1)
    {
        return NULL;
    }

    stream->Type.file.fpFile = voidptr.voidptr;

    return stream;
}

static RwStream *StreamFileNameInitialize(RwStream *stream, RwStreamAccessType accessType, const void *pData)
{
    RwStream *result;
    void *fp;
    const RwChar *cpFile = (const RwChar *)pData;

    switch (accessType)
    {
    case rwSTREAMREAD:
        fp = RwFopen(cpFile, "rb");
        break;
    case rwSTREAMWRITE:
        fp = RwFopen(cpFile, "wb");
        break;
    case rwSTREAMAPPEND:
        fp = RwFopen(cpFile, "ab");
        break;
    default:
        RWERROR((E_RW_INVSTREAMACCESSTYPE));
        return NULL;
    }

    result = NULL;
    if (fp)
    {
        stream->Type.file.fpFile = fp;
        result = stream;
    }

    return result;
}

static RwStream *StreamMemoryInitialize(RwStream *stream, RwStreamAccessType accessType, const void *pData)
{
    RwStream *result = stream;
    const RwMemory *mepMem = (const RwMemory *)pData;

    switch (accessType)
    {
    case rwSTREAMREAD:
        stream->Type.memory.position = 0;
        stream->Type.memory.nSize = mepMem->length;
        stream->Type.memory.memBlock = mepMem->start;
        break;
    case rwSTREAMWRITE:
        // the block is allocated on the first write
        stream->Type.memory.position = 0;
        stream->Type.memory.nSize = 0;
        stream->Type.memory.memBlock = NULL;
        break;
    case rwSTREAMAPPEND:
        stream->Type.memory.position = mepMem->length;
        stream->Type.memory.nSize = mepMem->length;
        stream->Type.memory.memBlock = mepMem->start;
        break;
    default:
        RWERROR((E_RW_INVSTREAMACCESSTYPE));
        result = NULL;
        break;
    }

    return result;
}

static RwStream *StreamCustomInitialize(RwStream *stream, const void *pData)
{
    memcpy(&stream->Type.custom, pData, sizeof(RwStreamCustom));

    return stream;
}

RwStream *_rwStreamInitialize(RwStream *stream, RwBool rwOwned, RwStreamType type, RwStreamAccessType accessType,
                              const void *pData)
{
    RwStream *result = NULL;

    if (!stream)
    {
        return NULL;
    }

    stream->type = type;
    stream->accessType = accessType;
    stream->rwOwned = rwOwned;

    switch (type)
    {
    case rwSTREAMFILE:
        result = StreamFileInitialize(stream, pData);
        break;
    case rwSTREAMFILENAME:
        result = StreamFileNameInitialize(stream, accessType, pData);
        break;
    case rwSTREAMMEMORY:
        result = StreamMemoryInitialize(stream, accessType, pData);
        break;
    case rwSTREAMCUSTOM:
        result = StreamCustomInitialize(stream, pData);
        break;
    default:
        RWERROR((E_RW_INVSTREAMTYPE));
        break;
    }

    return result;
}

RwUInt32 RwStreamRead(RwStream *stream, void *buffer, RwUInt32 length)
{
    switch (stream->type)
    {
    case rwSTREAMFILE:
    case rwSTREAMFILENAME:
    {
        void *fp = stream->Type.file.fpFile;
        RwUInt32 nBytesRead = RwFread(buffer, 1, length, fp);

        if (nBytesRead != length)
        {
            if (RwFeof(fp))
            {
                RWERROR((E_RW_ENDOFSTREAM));
            }
            else
            {
                RWERROR((E_RW_READ));
            }

            return nBytesRead;
        }

        return length;
    }
    case rwSTREAMMEMORY:
    {
        RwStreamMemory *smpMem = &stream->Type.memory;

        // a short read: only what's left
        if ((smpMem->nSize - smpMem->position) < length)
        {
            length = smpMem->nSize - smpMem->position;
            RWERRORCORE((E_RW_ENDOFSTREAM));
        }

        memcpy(buffer, smpMem->memBlock + smpMem->position, length);
        smpMem->position += length;

        return length;
    }
    case rwSTREAMCUSTOM:
        return stream->Type.custom.sfnread(stream->Type.custom.data, buffer, length);
    default:
        RWERROR((E_RW_INVSTREAMTYPE));
        return 0;
    }
}

RwStream *RwStreamWrite(RwStream *stream, const void *buffer, RwUInt32 length)
{
    switch (stream->type)
    {
    case rwSTREAMFILE:
    case rwSTREAMFILENAME:
    {
        void *fp = stream->Type.file.fpFile;
        RwUInt32 nBytesWritten = RwFwrite(buffer, 1, length, fp);  // a 32-bit compare on arm64

        if (nBytesWritten != length)
        {
            RWERROR((E_RW_WRITE));
            return NULL;
        }

        return stream;
    }
    case rwSTREAMMEMORY:
    {
        RwStreamMemory *smpMem = &stream->Type.memory;

        if (!smpMem->memBlock)
        {
            smpMem->memBlock = (RwUInt8 *)RwMalloc(rwSTREAMSTACKSIZE, 0);
            if (!smpMem->memBlock)
            {
                RWERROR((E_RW_NOMEM, rwSTREAMSTACKSIZE));
                return NULL;
            }

            smpMem->nSize = rwSTREAMSTACKSIZE;
        }

        // grow the block by at least rwSTREAMSTACKSIZE
        if ((smpMem->nSize - smpMem->position) < length)
        {
            RwUInt32 nAllocSize = smpMem->nSize + ((length > rwSTREAMSTACKSIZE) ? length : rwSTREAMSTACKSIZE);
            void *pData = RwRealloc(smpMem->memBlock, nAllocSize, 0);

            if (!pData)
            {
                RWERROR((E_RW_NOMEM, nAllocSize - smpMem->nSize));
                return NULL;
            }

            smpMem->memBlock = (RwUInt8 *)pData;
            smpMem->nSize = nAllocSize;
        }

        memcpy(smpMem->memBlock + smpMem->position, buffer, length);
        smpMem->position += length;

        return stream;
    }
    case rwSTREAMCUSTOM:
        if (!stream->Type.custom.sfnwrite(stream->Type.custom.data, buffer, length))
        {
            return NULL;
        }

        return stream;
    default:
        RWERROR((E_RW_INVSTREAMTYPE));
        return NULL;
    }
}

RwStream *RwStreamSkip(RwStream *stream, RwUInt32 offset)
{
    if (offset == 0)
    {
        return stream;
    }

    switch (stream->type)
    {
    case rwSTREAMFILE:
    case rwSTREAMFILENAME:
    {
        void *fp = stream->Type.file.fpFile;
        RwStream *retVal;

        if (RwFseek(fp, offset, SEEK_CUR))
        {
            if (RwFeof(fp))
            {
                RWERROR((E_RW_ENDOFSTREAM));
            }

            return NULL;
        }

        return stream;
    }
    case rwSTREAMMEMORY:
    {
        RwStreamMemory *smpMem = &stream->Type.memory;

        if (offset + smpMem->position > smpMem->nSize)
        {
            smpMem->position = smpMem->nSize;
            RWERROR((E_RW_ENDOFSTREAM));
            return NULL;
        }

        smpMem->position += offset;

        return stream;
    }
    case rwSTREAMCUSTOM:
        if (!stream->Type.custom.sfnskip(stream->Type.custom.data, offset))
        {
            return NULL;
        }

        return stream;
    default:
        RWERROR((E_RW_INVSTREAMTYPE));
        return NULL;
    }
}

RwBool RwStreamClose(RwStream *stream, void *pData)
{
    RwBool result;

    switch (stream->type)
    {
    case rwSTREAMFILE:
        result = TRUE;
        break;
    case rwSTREAMFILENAME:
        result = (RwFclose(stream->Type.file.fpFile) == 0);
        break;
    case rwSTREAMMEMORY:
    {
        RwMemory *mepMem = (RwMemory *)pData;

        if (stream->accessType != rwSTREAMREAD)
        {
            if (mepMem)
            {
                mepMem->start = stream->Type.memory.memBlock;
                mepMem->length = stream->Type.memory.position;
            }
        }

        result = TRUE;
        break;
    }
    case rwSTREAMCUSTOM:
        if (stream->Type.custom.sfnclose)
        {
            stream->Type.custom.sfnclose(stream->Type.custom.data);
        }

        result = TRUE;
        break;
    default:
        RWERROR((E_RW_INVSTREAMTYPE));
        return FALSE;
    }

    if (stream->rwOwned)
    {
        RwFreeListFree(RWSTREAMGLOBAL(streamFreeList), stream);
    }

    return result;
}

RwStream *RwStreamOpen(RwStreamType type, RwStreamAccessType accessType, const void *pData)
{
    RwStream *stream = (RwStream *)RwFreeListAlloc(RWSTREAMGLOBAL(streamFreeList), 0);

    if (!_rwStreamInitialize(stream, TRUE, type, accessType, pData))
    {
        RwFreeListFree(RWSTREAMGLOBAL(streamFreeList), stream);
        return NULL;
    }

    return stream;
}

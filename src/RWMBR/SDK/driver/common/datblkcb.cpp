#include "datblkcb.h"
#include "barwtyp.h"
#include "../../src/plcore/baerr.h"

RwDataBlockMgr *_rwDataBlockMgrCreate()
{
    RwDataBlockMgr *blockMgr = (RwDataBlockMgr *)RwDriverMalloc(sizeof(RwDataBlockMgr));

    if (!blockMgr)
    {
        RWERROR((E_RW_NOMEM, sizeof(RwDataBlockMgr)));
        return NULL;
    }

    blockMgr->dataBlocks = NULL;
    blockMgr->dataBlocksSize = 0;
    blockMgr->dataBlocksLevel = 0;
    blockMgr->dataBlockOffsets = NULL;
    blockMgr->dataBlockOffsetSize = 0;
    blockMgr->numDataBlockEntries = 0;
    blockMgr->sampleNum = 0;
    blockMgr->peakLevel = 0;

    return blockMgr;
}

RwBool _rwDataBlockMgrDestroy(RwDataBlockMgr *blockMgr)
{
    if (blockMgr->dataBlocks)
    {
        RwDriverFree(blockMgr->dataBlocks);
        blockMgr->dataBlocks = NULL;
    }
    blockMgr->dataBlocksSize = 0;
    blockMgr->dataBlocksLevel = 0;

    if (blockMgr->dataBlockOffsets)
    {
        RwDriverFree(blockMgr->dataBlockOffsets);
        blockMgr->dataBlockOffsets = NULL;
    }
    blockMgr->dataBlockOffsetSize = 0;
    blockMgr->numDataBlockEntries = 0;

    RwDriverFree(blockMgr);

    return TRUE;
}

// Each block is its callback followed by nSize bytes of data (what the caller gets), packed into one growing buffer;
// dataBlockOffsets holds each block's offset (grown 5 entries at a time) for the recall
void *_rwDataBlockMgrCreateBlock(RwDataBlockMgr *blockMgr, RwUInt32 nSize, RwDataBlockCallBack callBack)
{
    RwUInt32 realSizeWanted;
    RwDataBlockCallBack *newDataBlock;

    // Rounded to a pointer's alignment: +7 & ~3 on armv7, +15 & ~7 on arm64. The columns (the second `+` at 59, the `&`
    // at 71) leave 8 characters for the rounding term, a macro perhaps (unconfirmed)
    realSizeWanted = (nSize + sizeof(RwDataBlockCallBack) + (sizeof(void *) - 1)) & ~(sizeof(void *) - 1);

    if (blockMgr->dataBlocksLevel + realSizeWanted > blockMgr->dataBlocksSize)
    {
        RwUInt8 *newDataBlocks;
        size_t memSize = blockMgr->dataBlocksLevel + realSizeWanted;

        if (blockMgr->dataBlocks)
            newDataBlocks = (RwUInt8 *)RwDriverRealloc(blockMgr->dataBlocks, memSize);
        else
            newDataBlocks = (RwUInt8 *)RwDriverMalloc(memSize);

        if (!newDataBlocks)
        {
            RWERROR((E_RW_NOMEM, memSize));
            return NULL;
        }

        blockMgr->dataBlocks = newDataBlocks;
        blockMgr->dataBlocksSize = blockMgr->dataBlocksLevel + realSizeWanted;
    }

    if (blockMgr->numDataBlockEntries >= blockMgr->dataBlockOffsetSize)
    {
        RwUInt32 *newDataBlockOffsets;
        size_t memSize = (blockMgr->dataBlockOffsetSize + 5) * sizeof(RwUInt32);

        if (blockMgr->dataBlockOffsets)
            newDataBlockOffsets = (RwUInt32 *)RwDriverRealloc(blockMgr->dataBlockOffsets, memSize);
        else
            newDataBlockOffsets = (RwUInt32 *)RwDriverMalloc(memSize);

        if (!newDataBlockOffsets)
        {
            RWERROR((E_RW_NOMEM, memSize));
            return NULL;
        }

        blockMgr->dataBlockOffsets = newDataBlockOffsets;
        blockMgr->dataBlockOffsetSize += 5;
    }

    blockMgr->dataBlockOffsets[blockMgr->numDataBlockEntries] = blockMgr->dataBlocksLevel;
    newDataBlock = (RwDataBlockCallBack *)(blockMgr->dataBlocks + blockMgr->dataBlocksLevel);
    *newDataBlock = callBack;
    blockMgr->numDataBlockEntries++;
    blockMgr->dataBlocksLevel += realSizeWanted;

    return newDataBlock + 1;
}

RwDataBlockMgr *_rwDataBlockMgrRecallBlocks(RwDataBlockMgr *blockMgr, RwRecallDirection direction)
{
    if (direction == rwDIRFIFO)
    {
        RwInt32 dataBlockNum = blockMgr->numDataBlockEntries;
        RwUInt32 *offsets = blockMgr->dataBlockOffsets;

        while (dataBlockNum--)
        {
            RwDataBlockCallBack *fppFunction;

            fppFunction = (RwDataBlockCallBack *)(blockMgr->dataBlocks + *offsets++);
            (*fppFunction)(fppFunction + 1);
        }
    }
    else
    {
        RwInt32 dataBlockNum = blockMgr->numDataBlockEntries;
        RwUInt32 *offsets = &blockMgr->dataBlockOffsets[dataBlockNum - 1];

        while (dataBlockNum--)
        {
            RwDataBlockCallBack *fppFunction;

            fppFunction = (RwDataBlockCallBack *)(blockMgr->dataBlocks + *offsets--);
            (*fppFunction)(fppFunction + 1);
        }
    }

    return blockMgr;
}

RwDataBlockMgr *_rwDataBlockMgrEmptyBlocks(RwDataBlockMgr *blockMgr)
{
    if (blockMgr->dataBlocksLevel > blockMgr->peakLevel)
        blockMgr->peakLevel = blockMgr->dataBlocksLevel;

    // Every 64 empties, the buffer shrinks to the peak level seen since when it's more than half as big again
    blockMgr->sampleNum = (blockMgr->sampleNum + 1) & 63;
    if (!blockMgr->sampleNum)
    {
        if (blockMgr->dataBlocksSize > blockMgr->peakLevel + (blockMgr->peakLevel >> 1))
        {
            RwUInt8 *newDataBlocks;

            if (blockMgr->peakLevel)
            {
                newDataBlocks = (RwUInt8 *)RwDriverRealloc(blockMgr->dataBlocks, blockMgr->peakLevel);
                if (newDataBlocks)
                {
                    blockMgr->dataBlocks = newDataBlocks;
                    blockMgr->dataBlocksSize = blockMgr->peakLevel;
                }
            }
            else
            {
                RwDriverFree(blockMgr->dataBlocks);
                blockMgr->dataBlocks = NULL;
                blockMgr->dataBlocksSize = blockMgr->peakLevel;
            }
        }
        blockMgr->peakLevel = 0;
    }

    blockMgr->dataBlocksLevel = 0;
    blockMgr->numDataBlockEntries = 0;

    return blockMgr;
}

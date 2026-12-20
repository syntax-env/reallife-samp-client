#pragma once

#include "../../os/mbr/ostypes.h"

enum RwRecallDirection
{
    rwDIRNADIR,
    rwDIRFIFO,
    rwDIRLIFO,
    rwRECALLDIRECTIONFORCEENUMSIZEINT = 2147483647,
};

typedef RwRecallDirection RwRecallDirection;

typedef void (*RwDataBlockCallBack)(void *);

typedef struct RwDataBlockMgr RwDataBlockMgr;

struct RwDataBlockMgr
{
    RwUInt8 *dataBlocks;
    RwUInt32 dataBlocksSize;
    RwUInt32 dataBlocksLevel;
    RwUInt32 *dataBlockOffsets;
    RwUInt32 dataBlockOffsetSize;
    RwUInt32 numDataBlockEntries;
    RwUInt32 sampleNum;
    RwUInt32 peakLevel;
};

RwDataBlockMgr *_rwDataBlockMgrCreate();
RwBool _rwDataBlockMgrDestroy(RwDataBlockMgr *blockMgr);
void *_rwDataBlockMgrCreateBlock(RwDataBlockMgr *blockMgr, RwUInt32 nSize, RwDataBlockCallBack callBack);
RwDataBlockMgr *_rwDataBlockMgrRecallBlocks(RwDataBlockMgr *blockMgr, RwRecallDirection direction);
RwDataBlockMgr *_rwDataBlockMgrEmptyBlocks(RwDataBlockMgr *blockMgr);

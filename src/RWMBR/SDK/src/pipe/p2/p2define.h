// Partial: declarations are added as decompiled units need them.
#pragma once

#include "p2core.h"

typedef RxPipeline RxLockedPipe;

typedef struct P2MemoryLimits P2MemoryLimits;

struct P2MemoryLimits
{
    RwUInt8 *StalacTiteBase;
    RwUInt8 *StalacMiteBase;
};

typedef struct tagTopSortData TopSortData;

struct tagTopSortData
{
    RxPipeline *pipeline;
    RwUInt32 nodesArraySlot;
};

// RenderWare's (a macro, not in the DWARF)
#define RXNODEMAXCLUSTERSOFINTEREST 32

// The stalactite/stalagmite allocator's unit: allocations round up to a pointer's size, and _rxChaseDependencies sizes
// the nodes' RwUInt32 slot arrays (slotsContinue, inputToClusterSlot) at a pointer's size per entry: arm64's
// `(size + 7) & ~7` and `n << 3` where armv7 has 3 and `n << 2`. The original's spelling is unknown (a macro, not in
// the DWARF); the line tables' columns (the same on both builds) leave 8 characters for the mask in
// `(size + MASK) & ~MASK`. The name here is ours.
#define rxSTALACUNIT sizeof(void *)
#define rxSTALACMASK (rxSTALACUNIT - 1)
// _NodeClone's block parts are rounded the same way (each part one row of the line table: a function-like macro; the
// name is ours)
#define rxP2ALIGN(_size) (((_size) + rxSTALACMASK) & ~rxSTALACMASK)
// _NodeClone's first size sum rounds its fixed part, the name and the cluster references as RwUInt32s: arm64's 32-bit
// `add w8, w0, #8` and `lsl w9, w27, #4` under a 64-bit mask (0xfffffff8), against the 64-bit validity part (a
// longer macro name in the original: its columns put the name 13 characters before the `(`). The name is ours.
#define rxP2ALIGNSIZE(_size) ((((RwUInt32)(_size)) + rxSTALACMASK) & ~rxSTALACMASK)

// functions (defined in p2define.cpp)
void *StalacTiteAlloc(RwUInt32 size);
void *StalacMiteAlloc(RwUInt32 size);
RwUInt32 PipelineCalcNumUniqueClusters(RxPipeline *pipeline);
RxNodeDefinition *RxPipelineNodeCloneDefinition(RxPipelineNode *node, RxClusterDefinition *cluster2add);
RwUInt32 *RxPipelineNodeFindOutputByName(RxPipelineNode *node, const RwChar *outputname);
RwUInt32 *RxPipelineNodeFindOutputByIndex(RxPipelineNode *node, RwUInt32 outputindex);
RxPipelineNode *RxPipelineNodeFindInput(RxPipelineNode *node);
RxPipeline *RxPipelineNodeRequestCluster(RxPipeline *pipeline, RxPipelineNode *node, RxClusterDefinition *clusterDef);
RxPipeline *RxPipelineNodeReplaceCluster(RxPipeline *pipeline, RxPipelineNode *node, RxClusterDefinition *oldClusterDef,
                                         RxClusterDefinition *newClusterDef);
void *RxPipelineNodeCreateInitData(RxPipelineNode *node, RwUInt32 size);
void *RxPipelineNodeGetInitData(RxPipelineNode *node);
RxPipeline *RxLockedPipeUnlock(RxPipeline *pipeline);
RxPipeline *RxPipelineLock(RxPipeline *pipeline);
RxPipeline *RxPipelineClone(RxPipeline *pipeline);
RxPipelineNode *RxPipelineFindNodeByName(RxPipeline *pipeline, const RwChar *name, RxPipelineNode *start,
                                         RwInt32 *nodeIndex);
RxPipelineNode *RxPipelineFindNodeByIndex(RxPipeline *pipeline, RwUInt32 nodeindex);
RxPipeline *RxLockedPipeAddFragment(RxPipeline *pipeline, RwUInt32 *firstIndex, RxNodeDefinition *nodeDef0, ...);
RxPipeline *RxLockedPipeReplaceNode(RxPipeline *pipeline, RxPipelineNode *node, RxNodeDefinition *nodeDef);
RxPipeline *RxLockedPipeDeleteNode(RxPipeline *pipeline, RxPipelineNode *node);
RxPipeline *RxLockedPipeSetEntryPoint(RxPipeline *pipeline, RxPipelineNode *in);
RxPipelineNode *RxLockedPipeGetEntryPoint(RxPipeline *pipeline);
RxPipeline *RxLockedPipeAddPath(RxPipeline *pipeline, RwUInt32 *out, RxPipelineNode *in);
RxPipeline *RxLockedPipeDeletePath(RxPipeline *pipeline, RwUInt32 *out, RxPipelineNode *in);
RxPipeline *RxPipelineInsertDebugNode(RxPipeline *pipeline, RxPipelineNode *before, RxPipelineNode *after,
                                      RxNodeDefinition *debugNodeDef);

// defined in p2dep.cpp
RwUInt32 _rxChaseDependencies(RxPipeline *pipeline);

// RxLockedPipeUnlock matches (with a stand-in at its start, see there). Its shape follows the line table's
// columns: the parameter checks are one `pipeline && pipeline->locked` test (the body is two levels in, line 1707's
// numNodes test one), the locals are declared inside the numNodes block (their DWARF block starts after that test),
// the errors come after the body (1995 and 1999), and the failures after the second ReallocAndFixupSuperBlock (1873)
// and the termination loop (1957) reach LockPipelineExpandData at the end of the function (inlined at 2009: a
// `goto`). error and doneNodes are initialised where declared (both are const 0 from the block's start in the DWARF).
// Each init failure sets doneNodes itself (`pipeline->numNodes - 1 - i`) before its break: BranchFolding merges the
// two copies (the original's rows there are line 0, column 33), and with one assignment after the loop the nodeTerm
// call after a failed pipelineNodeInit (line 1920) was if-converted (a cbz/blx in the original) and error's location
// list had two more ranges. A doneNodes++ in the loop makes LSR keep it as the IV (8 bytes longer). The nodeInit and
// nodeTerm tests are written `NULL != ...` (columns 54 and 62; the other method-pointer tests are plain).
// The final ReallocAndFixupSuperBlock's size goes through unlockEndBlockSize (r1 at the call in the DWARF).
// PipelineTallyInputs (inlined) walks a `nodes` pointer (its DWARF locals: nodes, i; `nodes->topSortData` at
// column 20, `nodes++` at 823:14) and counts the outputs down in a do-while under `if (nodes->numOutputs != 0)`.
// CalcNodesOutputsCompactedMemSize (inlined) has the DWARF's `i, size` locals (line 397) and a loop over the nodes (the
// original's distributed arithmetic). CalcUnlockPersistentMemSize's blockSize starts at 0 (`=0` in its inlined location
// list; the first sum has no line of its own in the original), then its four sums are separate statements: the two
// per-cluster sizes (their add at 434:15 on armv7), `numNodes * numClusters * sizeof(RxPipelineCluster *)` (437:
// arm64's `lsl #3` and add) and `numNodes * (numClusters + 1) * sizeof(RwUInt32)` (442: arm64's `mul` at the first `*`,
// column 36, and the add); grouped as one `numNodes * (...)` sum, arm64 gets a `madd` chain instead. Its locals are
// blockSize, node, i (lines 419-421), and the loop reads `node->nodeDef` (449:19, 449:28) and adds the private size
// under `if (node->nodeDef->pipelineNodePrivateDataSize)`: the add's row is two lines on (451:23, a `+=` one level
// deeper), as on PC (#2421), where InstCombine folds the test away. The packet size keeps its `numClusters != 0` test
// (Android's `cmp r12, #0` / `ittt ne` at 458:5), which the PC build doesn't have.
// PipelineCalcNumUniqueClusters' addresses are RxClusterDefinition pointers (their DWARF type; a pointer constant gets
// a register location, not a const).
// RxLockedPipeAddFragment matched with its errors in an `else` after the body (`if (pipeline == NULL)` NULLP, else
// UNLOCKEDPIPE: lines 2529 and 2533) and its clean-up as `while (n--)` (line 2511, columns 24/25).
// RxPipelineInsertDebugNode matched with the `before == NULL` and `after == NULL` cases first (lines 3032-3034,
// 3052-3054), outputNum/afterNum/debugNum initialised where declared, PipelineNode2Index returning early, and the
// cluster search's "found" value `numClustersToRequest + 1` (the original's `addeq r3, r11, #1` before the loop's
// `j++`). The parameter checks are written `pipeline && pipeline->locked && ...` (perm-tested).
// PipelineCalcNumUniqueClusters matched with its declarations on the DWARF's lines (newAddress and lastAddress on
// one line, then numUniqueClusters, then i, j).
// arm64: RxPipelineInsertDebugNode's lock part is an `if (lpipe != NULL)` block (lines 3157-3200: from 3163 on the
// original's columns are one level deeper, 3161's call col 17 a continuation line after `lpipe =`), with no `else`:
// a failed lock falls to the function's last `return NULL`. With an early `return NULL` instead, block placement's
// tail merge keeps another `return NULL` copy and the `after` index test came out `b.ls` / `b` (`b.hi` / `b`).
// _NodeClone's size is two statements, each a parenthesised sum
// over continuation lines (the columns: 497:53, 498:13/53 and 499:13, then 501:10/14/63 and 502:14), the first
// rounding its parts as RwUInt32s (rxP2ALIGNSIZE: the 32-bit `lsl w9` and the 0x78 added last) and the second the
// validity and outputs parts; the cluster block step reads result->io.numClustersOfInterest, so EarlyCSE doesn't
// share the size's `destnumcli * 16` with it (the original recomputes `x27, lsl #4` there). _NodeCreate's outputs
// loop walks the pointer.
#include "p2define.h"
#include "bapipe.h"
#include "../../plcore/baerr.h"
#include "../../plcore/balibtyp.h"
#include "../../plcore/rwdbgerr.h"
#ifdef SAMP_BUILD
#include <stddef.h>
#endif

#include <stdarg.h>
#include <string.h>

// The unlock's scratch memory: one block used from both ends, stalactites growing down from its top and stalagmites
// up from its bottom; an allocation fails when the two would meet.
static P2MemoryLimits gMemoryLimits;

void *StalacTiteAlloc(RwUInt32 size)
{
    size = (size + rxSTALACMASK) & ~rxSTALACMASK;

    gMemoryLimits.StalacTiteBase -= size;

    if (gMemoryLimits.StalacTiteBase < gMemoryLimits.StalacMiteBase)
    {
        gMemoryLimits.StalacTiteBase += size;

        RWERROR((E_RW_NOMEM, size));
        return NULL;
    }

    return gMemoryLimits.StalacTiteBase;
}

void *StalacMiteAlloc(RwUInt32 size)
{
    size = (size + rxSTALACMASK) & ~rxSTALACMASK;

    gMemoryLimits.StalacMiteBase += size;

    if (gMemoryLimits.StalacMiteBase > gMemoryLimits.StalacTiteBase)
    {
        gMemoryLimits.StalacMiteBase -= size;

        RWERROR((E_RW_NOMEM, size));
        return NULL;
    }

    return gMemoryLimits.StalacMiteBase - size;
}

RwUInt32 PipelineCalcNumUniqueClusters(RxPipeline *pipeline)
{
    RxClusterDefinition *newAddress, *lastAddress;
    RwUInt32 numUniqueClusters;
    RwUInt32 i, j;

    numUniqueClusters = 0;
    newAddress = NULL;

    for (;;)
    {
        lastAddress = newAddress;
        newAddress = (RxClusterDefinition *)0xFFFFFFFF;

        for (i = 0; i < pipeline->numNodes; i++)
        {
            RxNodeDefinition *nodeDef = pipeline->nodes[i].nodeDef;

            for (j = 0; j < nodeDef->io.numClustersOfInterest; j++)
            {
                RxClusterDefinition *address = nodeDef->io.clustersOfInterest[j].clusterDef;

                if (address > lastAddress && address < newAddress)
                {
                    newAddress = address;
                }
            }
        }

        if (newAddress == (RxClusterDefinition *)0xFFFFFFFF)
        {
            break;
        }

        numUniqueClusters++;
    }

    return numUniqueClusters;
}

static RwBool ReallocAndFixupSuperBlock(RxPipeline *pipeline, RwUInt32 newSize)
{
    void *oldBlock, *newBlock;
    RwUInt32 i;

    oldBlock = pipeline->superBlock;
    newBlock = RwRealloc(oldBlock, newSize, 0);
    if (newBlock != NULL)
    {
        const RwUInt32 numNodes = pipeline->numNodes;
#ifdef SAMP_BUILD
        ptrdiff_t diff;
#else
        RwInt32 diff;
#endif

        diff = (RwUInt8 *)newBlock - (RwUInt8 *)oldBlock;

        pipeline->superBlock = newBlock;
        pipeline->superBlockSize = newSize;

        pipeline->nodes = (RxPipelineNode *)newBlock;
        if (pipeline->embeddedPacket != NULL)
            pipeline->embeddedPacket = (RxPacket *)((RwUInt8 *)pipeline->embeddedPacket + diff);
        if (pipeline->inputRequirements != NULL)
            pipeline->inputRequirements = (RxPipelineRequiresCluster *)((RwUInt8 *)pipeline->inputRequirements + diff);

        for (i = 0; i < numNodes; i++)
        {
            if (pipeline->nodes[i].outputs != NULL)
                pipeline->nodes[i].outputs = (RwUInt32 *)((RwUInt8 *)pipeline->nodes[i].outputs + diff);
            if (pipeline->nodes[i].slotClusterRefs != NULL)
                pipeline->nodes[i].slotClusterRefs =
                    (RxPipelineCluster **)((RwUInt8 *)pipeline->nodes[i].slotClusterRefs + diff);
            if (pipeline->nodes[i].slotsContinue != NULL)
                pipeline->nodes[i].slotsContinue = (RwUInt32 *)((RwUInt8 *)pipeline->nodes[i].slotsContinue + diff);
            if (pipeline->nodes[i].privateData != NULL)
                pipeline->nodes[i].privateData = (void *)((RwUInt8 *)pipeline->nodes[i].privateData + diff);
            if (pipeline->nodes[i].inputToClusterSlot != NULL)
                pipeline->nodes[i].inputToClusterSlot =
                    (RwUInt32 *)((RwUInt8 *)pipeline->nodes[i].inputToClusterSlot + diff);
            if (pipeline->nodes[i].topSortData != NULL)
                pipeline->nodes[i].topSortData =
                    (RxPipelineNodeTopSortData *)((RwUInt8 *)pipeline->nodes[i].topSortData + diff);
        }

        return TRUE;
    }

    RWERROR((E_RW_NOMEM, newSize));
    return FALSE;
}

static RwBool LockPipelineExpandData(RxPipeline *dstPipe, RxPipeline *srcPipe)
{
    RwInt32 i;
    RwUInt32 *outputs;
    RxPipelineNodeTopSortData *topSortArray;

    if (dstPipe != srcPipe)
    {
        for (i = srcPipe->numNodes - 1; i >= 0; i--)
        {
            dstPipe->nodes[i] = srcPipe->nodes[i];

            dstPipe->nodes[i].slotClusterRefs = NULL;
            dstPipe->nodes[i].slotsContinue = NULL;
            dstPipe->nodes[i].privateData = NULL;
            dstPipe->nodes[i].inputToClusterSlot = NULL;

            if (dstPipe->nodes[i].initializationDataSize != 0)
            {
                dstPipe->nodes[i].initializationData = RwMalloc(dstPipe->nodes[i].initializationDataSize, 0);
                if (dstPipe->nodes[i].initializationData == NULL)
                {
                    RWERROR((E_RW_NOMEM, dstPipe->nodes[i].initializationDataSize));
                    return FALSE;
                }

                memcpy(dstPipe->nodes[i].initializationData, srcPipe->nodes[i].initializationData,
                       dstPipe->nodes[i].initializationDataSize);
            }
        }

        dstPipe->numNodes = srcPipe->numNodes;
    }

    outputs = (RwUInt32 *)&dstPipe->nodes[RXPIPELINEGLOBAL(maxNodesPerPipe)];

    for (i = srcPipe->numNodes - 1; i >= 0; i--)
    {
        dstPipe->nodes[i].outputs = &outputs[i * RXNODEMAXOUTPUTS];
        if (srcPipe->nodes[i].outputs != NULL)
        {
            memcpy(dstPipe->nodes[i].outputs, srcPipe->nodes[i].outputs, RXNODEMAXOUTPUTS * sizeof(RwUInt32));
        }
    }

    topSortArray = (RxPipelineNodeTopSortData *)&outputs[RXPIPELINEGLOBAL(maxNodesPerPipe) * RXNODEMAXOUTPUTS];

    for (i = 0; (RwUInt32)i < srcPipe->numNodes; i++)
    {
        topSortArray[i].numIns = 0;
        topSortArray[i].numInsVisited = 0;
        topSortArray[i].req = NULL;
        dstPipe->nodes[i].topSortData = &topSortArray[i];
    }

    return TRUE;
}

static RwUInt32 CalcNodesOutputsCompactedMemSize(RxPipeline *pipeline)
{
    RwUInt32 i, size;

    size = pipeline->numNodes * sizeof(RxPipelineNode);
    for (i = 0; i < pipeline->numNodes; i++)
    {
        // original bug: every pass adds the first node's output count, not node i's
        size += pipeline->nodes->numOutputs * sizeof(RwUInt32);
    }

    return size;
}

static RwUInt32 CalcUnlockPersistentMemSize(RxPipeline *pipeline, RwUInt32 numClusters)
{
    RwUInt32 blockSize;
    RxPipelineNode *node;
    RwUInt32 i;

    blockSize = 0;

    blockSize += numClusters * sizeof(RxPipelineCluster);

    blockSize += numClusters * sizeof(RxPipelineRequiresCluster);

    blockSize += pipeline->numNodes * numClusters * sizeof(RxPipelineCluster *);

    blockSize += pipeline->numNodes * (numClusters + 1) * sizeof(RwUInt32);

    for (i = 0; i < pipeline->numNodes; i++)
    {
        node = &pipeline->nodes[i];
        if (node->nodeDef->pipelineNodePrivateDataSize)
        {
            blockSize += node->nodeDef->pipelineNodePrivateDataSize;
        }

        blockSize += node->nodeDef->io.numClustersOfInterest * sizeof(RwUInt32);
    }

    if (numClusters != 0)
    {
        blockSize += sizeof(RxPacket) + (numClusters - 1) * sizeof(RxCluster);
    }

    return blockSize;
}

static RxNodeDefinition *_NodeClone(RxPipelineNode *node, RxClusterDefinition *cluster2add)
{
    RxNodeDefinition *result;
    RxNodeDefinition *source;
    RwUInt32 destnumcli, size, i;
    RwUInt8 *block;

    source = node->nodeDef;

    destnumcli = source->io.numClustersOfInterest;
    if (cluster2add != NULL)
    {
        destnumcli++;
    }

    size = (rxP2ALIGNSIZE(sizeof(RxNodeDefinition)) + rxP2ALIGNSIZE(strlen(source->name) + 1) +
            rxP2ALIGNSIZE(destnumcli * sizeof(RxClusterRef)));

    size += (rxP2ALIGN(destnumcli * sizeof(RxClusterValidityReq)) +
             rxP2ALIGN(source->io.numOutputs * sizeof(RxOutputSpec)));

    for (i = 0; i < source->io.numOutputs; i++)
    {
        size += rxP2ALIGN(strlen(source->io.outputs[i].name) + 1);
        size += rxP2ALIGN(destnumcli * sizeof(RxClusterValid));
    }

    block = (RwUInt8 *)RwMalloc(size, 0);

    if (block != NULL)
    {
        result = (RxNodeDefinition *)block;
        block += sizeof(RxNodeDefinition);

        result->name = (RwChar *)block;
        block += rxP2ALIGN(strlen(source->name) + 1);
        strcpy(result->name, source->name);

        result->nodeMethods = source->nodeMethods;

        result->io.numClustersOfInterest = destnumcli;
        result->io.clustersOfInterest = (RxClusterRef *)block;
        block += result->io.numClustersOfInterest * sizeof(RxClusterRef);

        for (i = 0; i < source->io.numClustersOfInterest; i++)
        {
            result->io.clustersOfInterest[i].forcePresent = source->io.clustersOfInterest[i].forcePresent;

            result->io.clustersOfInterest[i].clusterDef = source->io.clustersOfInterest[i].clusterDef;

            result->io.clustersOfInterest[i].reserved = source->io.clustersOfInterest[i].reserved;
        }

        if (cluster2add != NULL)
        {
            result->io.clustersOfInterest[i].forcePresent = rxCLALLOWABSENT;

            result->io.clustersOfInterest[i].clusterDef = cluster2add;

            result->io.clustersOfInterest[i].reserved = 0;
        }

        result->io.inputRequirements = (RxClusterValidityReq *)block;
        block += rxP2ALIGN(destnumcli * sizeof(RxClusterValidityReq));
        memcpy(result->io.inputRequirements, source->io.inputRequirements,
               source->io.numClustersOfInterest * sizeof(RxClusterValidityReq));

        if (cluster2add != NULL)
        {
            result->io.inputRequirements[destnumcli - 1] = rxCLREQ_DONTWANT;
        }

        result->io.numOutputs = source->io.numOutputs;
        result->io.outputs = (RxOutputSpec *)block;
        block += source->io.numOutputs * sizeof(RxOutputSpec);

        for (i = 0; i < source->io.numOutputs; i++)
        {
            RxOutputSpec *outputspec;

            result->io.outputs[i].name = (RwChar *)block;
            block += rxP2ALIGN(strlen(source->io.outputs[i].name) + 1);
            strcpy(result->io.outputs[i].name, source->io.outputs[i].name);

            result->io.outputs[i].outputClusters = (RxClusterValid *)block;
            block += rxP2ALIGN(destnumcli * sizeof(RxClusterValid));
            memcpy(result->io.outputs[i].outputClusters, source->io.outputs[i].outputClusters,
                   source->io.numClustersOfInterest * sizeof(RxClusterValid));

            if (cluster2add != NULL)
            {
                result->io.outputs[i].outputClusters[destnumcli - 1] = source->io.outputs[i].allOtherClusters;
            }

            result->io.outputs[i].allOtherClusters = source->io.outputs[i].allOtherClusters;
        }

        result->pipelineNodePrivateDataSize = source->pipelineNodePrivateDataSize;
        result->editable = rxNODEDEFEDITABLE;

        result->InputPipesCnt = 0;

        if (source->InputPipesCnt == 0 && source->editable)
        {
            RwFree(source);
        }

        node->nodeDef = result;

        return result;
    }

    RWERROR((E_RW_NOMEM, size));
    return NULL;
}

static RwUInt32 IoSpecSearchForCluster(RxIoSpec *iospec, RxClusterDefinition *clusterDef)
{
    RwUInt32 n, result = (RwUInt32)-1;

    for (n = 0; n < iospec->numClustersOfInterest; n++)
    {
        if (iospec->clustersOfInterest[n].clusterDef == clusterDef)
        {
            result = n;
            break;
        }
    }

    return result;
}

static RwBool _NodeCreate(RxPipeline *pipeline, RxPipelineNode *node, RxNodeDefinition *nodespec)
{
    RxPipelineNodeTopSortData *topSortData;
    RwUInt32 *outputs;
    RwBool result;
    RwUInt32 n;

    n = nodespec->io.numOutputs;

    memset(node, 0, sizeof(RxPipelineNode));

    result = TRUE;

    if (n > RXNODEMAXOUTPUTS)
    {
        RWERROR((E_RX_NODETOOMANYOUTPUTS));
        result = FALSE;
    }

    if (nodespec->io.numClustersOfInterest > RXNODEMAXCLUSTERSOFINTEREST)
    {
        result = FALSE;
        RWERROR((E_RX_NODETOOMANYCLUSTERSOFINTEREST));
    }

    // original bug: tests the new node's output count against the node limit, not pipeline->numNodes
    if (n >= RXPIPELINEGLOBAL(maxNodesPerPipe))
    {
        RWERROR((E_RX_PIPELINETOOMANYNODES));
        return FALSE;
    }

    if (!result)
    {
        return FALSE;
    }

    outputs = (RwUInt32 *)&pipeline->nodes[RXPIPELINEGLOBAL(maxNodesPerPipe)];
    outputs += pipeline->numNodes * RXNODEMAXOUTPUTS;

    node->outputs = outputs;
    node->numOutputs = n;

    for (n = 0; n < node->numOutputs; n++)
    {
        *outputs++ = (RwUInt32)-1;
    }

    topSortData = (RxPipelineNodeTopSortData *)((RwUInt32 *)&pipeline->nodes[RXPIPELINEGLOBAL(maxNodesPerPipe)] +
                                                RXPIPELINEGLOBAL(maxNodesPerPipe) * RXNODEMAXOUTPUTS);
    topSortData += pipeline->numNodes;

    topSortData->numIns = 0;
    topSortData->numInsVisited = 0;
    topSortData->req = NULL;

    node->topSortData = topSortData;
    node->initializationData = NULL;
    node->initializationDataSize = 0;

    node->nodeDef = nodespec;

    pipeline->numNodes++;

    return result;
}

static void PipelineTallyInputs(RxPipeline *pipeline)
{
    RxPipelineNode *nodes;
    RwUInt32 i;

    nodes = pipeline->nodes;
    for (i = 0; i < pipeline->numNodes; i++)
    {
        if (nodes->nodeDef != NULL)
        {
            nodes->topSortData->numInsVisited = 0;

            nodes->topSortData->numIns = 0;
        }
        nodes++;
    }

    nodes = pipeline->nodes;
    for (i = 0; i < pipeline->numNodes; i++)
    {
        if (nodes->nodeDef != NULL)
        {
            if (nodes->numOutputs != 0)
            {
                int j;
                RwUInt32 *outputs = nodes->outputs;

                j = nodes->numOutputs;
                do
                {
                    if (*outputs != (RwUInt32)-1)
                    {
                        pipeline->nodes[*outputs].topSortData->numIns++;
                    }
                    outputs++;
                } while (--j);
            }
        }
        nodes++;
    }
}

// Places node nodeIndex at the next slot of the sorted order (data->nodesArraySlot), swapping it with the node there
// and renumbering the outputs that point at either, then visits each of its outputs whose inputs have all been
// visited: a depth-first topological sort that reorders the nodes in place. j holds nodeIndex and i is the last loop's
// counter, as the original's location lists have them; the numOutputs test is its own line row, as on PC (#2408).
static void PipelineTopSort(TopSortData *data, RwUInt32 nodeIndex)
{
    RxPipelineNode *curNode;
    RwUInt32 i;
    RwUInt32 j;

    i = data->nodesArraySlot;
    j = nodeIndex;

    if (i != j)
    {
        RwUInt32 tmpOutput;
        RwUInt32 *outputsI, *outputsJ;
        RxPipelineNodeTopSortData tempTopSortData;
        RxPipelineNodeTopSortData *topSortDataI, *topSortDataJ;
        RxPipelineNode tmpNode;
        RwUInt32 k, l;

        outputsI = data->pipeline->nodes[i].outputs;
        outputsJ = data->pipeline->nodes[j].outputs;
        for (k = 0; k < RXNODEMAXOUTPUTS; k++)
        {
            tmpOutput = outputsI[k];
            outputsI[k] = outputsJ[k];
            outputsJ[k] = tmpOutput;
        }

        data->pipeline->nodes[i].outputs = outputsJ;
        data->pipeline->nodes[j].outputs = outputsI;

        topSortDataI = data->pipeline->nodes[i].topSortData;
        topSortDataJ = data->pipeline->nodes[j].topSortData;
        tempTopSortData = *topSortDataI;
        *topSortDataI = *topSortDataJ;
        *topSortDataJ = tempTopSortData;

        data->pipeline->nodes[i].topSortData = topSortDataJ;
        data->pipeline->nodes[j].topSortData = topSortDataI;

        tmpNode = data->pipeline->nodes[i];
        data->pipeline->nodes[i] = data->pipeline->nodes[j];
        data->pipeline->nodes[j] = tmpNode;

        for (k = 0; k < data->pipeline->numNodes; k++)
        {
            RxPipelineNode *node = &data->pipeline->nodes[k];

            for (l = 0; l < node->numOutputs; l++)
            {
                if (node->outputs[l] == i)
                {
                    node->outputs[l] = j;
                }
                else if (node->outputs[l] == j)
                {
                    node->outputs[l] = i;
                }
            }
        }
    }

    curNode = &data->pipeline->nodes[data->nodesArraySlot];
    data->nodesArraySlot++;

    if (curNode->numOutputs != 0)
    {
        for (i = 0; i < curNode->numOutputs; i++)
        {
            RwUInt32 outIndex = curNode->outputs[i];

            if (outIndex != (RwUInt32)-1)
            {
                RxPipelineNode *outNode = &data->pipeline->nodes[outIndex];

                outNode->topSortData->numInsVisited++;
                if (outNode->topSortData->numIns == outNode->topSortData->numInsVisited)
                {
                    PipelineTopSort(data, outIndex);
                }
            }
        }
    }
}

static RwUInt32 PipelineNode2Index(RxPipeline *pipeline, RxPipelineNode *node)
{
    RwUInt32 nodeIndex = node - pipeline->nodes;

    // The index must give the node back (arm64 keeps that test, line 947; armv7's 32-bit arithmetic folds it away)
    if (&pipeline->nodes[nodeIndex] == node && nodeIndex < pipeline->numNodes)
    {
        return nodeIndex;
    }

    return (RwUInt32)-1;
}

static RxPipeline *PipelineUnlockTopSort(RxPipeline *pipeline)
{
    RwUInt32 i;
    TopSortData data;

    data.pipeline = pipeline;
    data.nodesArraySlot = 0;

    PipelineTallyInputs(pipeline);

    if (pipeline->nodes[pipeline->entryPoint].topSortData->numIns != 0)
    {
        RWERROR((E_RX_INVALIDENTRYPOINT));
        return NULL;
    }

    for (i = 0; i < pipeline->numNodes; i++)
    {
        if (i != pipeline->entryPoint && pipeline->nodes[i].topSortData->numIns == 0)
        {
            RWERROR((E_RX_FRAGMENTEDPIPELINE));
            return NULL;
        }
    }

    PipelineTopSort(&data, pipeline->entryPoint);

    for (i = 0; i < pipeline->numNodes; i++)
    {
        if (pipeline->nodes[i].topSortData->numIns != pipeline->nodes[i].topSortData->numInsVisited)
        {
            RWERROR((E_RX_CYCLICPIPELINE));
            return NULL;
        }
    }

    pipeline->entryPoint = 0;

    return pipeline;
}

// The PC 1.0 build tests the index after the search and clones from there (#2410); here the original's DWARF has
// clusteralreadypresent and no location for clusterindex, which only the return from the search block gives.
RxNodeDefinition *RxPipelineNodeCloneDefinition(RxPipelineNode *node, RxClusterDefinition *cluster2add)
{
    RxNodeDefinition *result = NULL;

    if (node != NULL)
    {
        if (cluster2add != NULL)
        {
            RwUInt32 clusterindex = IoSpecSearchForCluster(&node->nodeDef->io, cluster2add);
            RwBool clusteralreadypresent = (clusterindex != (RwUInt32)-1);

            if (clusteralreadypresent)
            {
                return NULL;
            }
        }

        result = _NodeClone(node, cluster2add);
    }

    return result;
}

RwUInt32 *RxPipelineNodeFindOutputByName(RxPipelineNode *node, const RwChar *outputname)
{
    if (node != NULL && node->nodeDef != NULL && outputname != NULL)
    {
        int n;
        int numouts = node->nodeDef->io.numOutputs;
        RxOutputSpec *out;

        // `out` is set and stepped by the loop (line 1153:45, and 1154's increments: arm64's 32-bit counter)
        for (n = 0, out = node->nodeDef->io.outputs; n < numouts; n++, out++)
        {
            if (!rwstrcmp(out->name, outputname))
            {
                return &node->outputs[n];
            }
        }
    }

    return NULL;
}

RwUInt32 *RxPipelineNodeFindOutputByIndex(RxPipelineNode *node, RwUInt32 outputindex)
{
    if (node != NULL && node->nodeDef != NULL && outputindex < node->numOutputs)
    {
        return &node->outputs[outputindex];
    }

    return NULL;
}

RxPipelineNode *RxPipelineNodeFindInput(RxPipelineNode *node)
{
    if (node != NULL && node->nodeDef != NULL)
    {
        return node;
    }

    return NULL;
}

RxPipeline *RxPipelineNodeRequestCluster(RxPipeline *pipeline, RxPipelineNode *node, RxClusterDefinition *clusterDef)
{
    if (pipeline != NULL && pipeline->locked && node != NULL && node->nodeDef != NULL && clusterDef != NULL)
    {
        RxIoSpec *iospec = &node->nodeDef->io;
        RxNodeDefinition *nodespec;
        RwUInt32 i;

        for (i = 0; i < iospec->numClustersOfInterest; i++)
        {
            if (iospec->clustersOfInterest[i].clusterDef == clusterDef)
            {
                return NULL;
            }
        }

        nodespec = _NodeClone(node, clusterDef);

        if (nodespec == NULL)
        {
            return NULL;
        }

        nodespec->io.inputRequirements[nodespec->io.numClustersOfInterest - 1] = rxCLREQ_OPTIONAL;

        return pipeline;
    }

    return NULL;
}

RxPipeline *RxPipelineNodeReplaceCluster(RxPipeline *pipeline, RxPipelineNode *node, RxClusterDefinition *oldClusterDef,
                                         RxClusterDefinition *newClusterDef)
{
    if (pipeline != NULL && pipeline->locked && node != NULL && node->nodeDef != NULL && oldClusterDef != NULL &&
        newClusterDef != NULL)
    {
        RxIoSpec *iospec = &node->nodeDef->io;
        RwUInt32 i;

        for (i = 0; i < iospec->numClustersOfInterest; i++)
        {
            if (iospec->clustersOfInterest[i].clusterDef == oldClusterDef)
            {
                break;
            }
        }

        if (i != iospec->numClustersOfInterest)
        {
            RxNodeDefinition *nodespec = _NodeClone(node, NULL);

            if (nodespec != NULL)
            {
                nodespec->io.clustersOfInterest[i].clusterDef = newClusterDef;

                return pipeline;
            }
        }
    }

    return NULL;
}

void *RxPipelineNodeCreateInitData(RxPipelineNode *node, RwUInt32 size)
{
    if (node->initializationData != NULL)
    {
        RwFree(node->initializationData);
        node->initializationData = NULL;
        node->initializationDataSize = 0;
    }

    node->initializationData = RwMalloc(size, 0);
    if (node->initializationData == NULL)
    {
        RWERROR((E_RW_NOMEM, size));
        return NULL;
    }

    node->initializationDataSize = size;

    return node->initializationData;
}

void *RxPipelineNodeGetInitData(RxPipelineNode *node)
{
    return node->initializationData;
}

// The unlock's block sizes are macros (names ours, unconfirmed): every instruction of topSortBlockSize's right-hand
// side has its first column in the original (1761:32, the maxNodesPerPipe load, both products and their sum), and so
// do the rxReq and cluster products in depChaseBlockSize's second sum (1767:34); written out, each product takes its
// operator's column. The `* sizeof(RxPipelineNodeTopSortData)` term is a product of its own in the first macro: the
// later `depChaseBlockSize = ... * sizeof(RxPipelineNodeTopSortData)` is CSE'd into it, which puts that product at
// 1761:32 too, and InstCombine folds the two products of the sum into one multiply by 180 at the sum's location.
// Factored (`maxNodes * (... + sizeof(RxPipelineNodeTopSortData))`, or the cluster terms as one product), the code
// differs.
#define RXUNLOCKSTARTBLOCKSIZE() \
    (RXPIPELINEGLOBAL(maxNodesPerPipe) * (sizeof(RxPipelineNode) + RXNODEMAXOUTPUTS * sizeof(RwUInt32)) + \
     RXPIPELINEGLOBAL(maxNodesPerPipe) * sizeof(RxPipelineNodeTopSortData))
#define RXUNLOCKDEPCHASEBLOCKSIZE(pipeline, numUniqueClusters) \
    ((pipeline)->numNodes * sizeof(rxReq) + (pipeline)->numNodes * (numUniqueClusters) * sizeof(RwReqEntry) + \
     (pipeline)->numNodes * (numUniqueClusters) * sizeof(RwScopeTrace))

RxPipeline *RxLockedPipeUnlock(RxPipeline *pipeline)
{
    // A stand-in for code the release build compiled out (maintainer's decision, #1298). The original's line table
    // has no rows between the opening brace (1638) and the parameter test (1704), and its mem2reg needs one more
    // alloca that isn't promoted on the quick path, created before totalOutputs's: with it, totalOutputs stays at the
    // end of the alloca list and the outputs-compaction loop's phis come out as i, outputs, newOutputs, totalOutputs,
    // which gives the original's r4/r6 there (docs/decompiling.md §4.9, tools/m2rorder.py --search). A local in a
    // block that ends up with no code leaves no DWARF, so any such code-less local gives the same code and DWARF on
    // armv7 and arm64, and the binary can't say what the original had in those 65 lines. This one reads nothing
    // (a loop over pipeline->numNodes behind a NULL test took the real test's row and merged the numNodes load's to
    // line 0), so the rows are the original's. Without it armv7 swaps r4 and r6, as it does with
    // CalcUnlockPersistentMemSize's PC-form local, `totalOutputs = 0` at its declaration, the outputs loop's
    // `0 ==` test or topSortBlockSize's statement first; an if/else max needs none but the rows rule it out.
    {
        RwUInt32 n;

        for (n = 0; n < 2; n++)
        {
        }
    }

    if (pipeline != NULL && pipeline->locked)
    {
        if (pipeline->numNodes != 0)
        {
            RxPipelineNodeTopSortData *newTopSortData;
            RxPipelineNodeTopSortData *topSortData;
            RwUInt32 numUniqueClusters;
            RwUInt32 unlockStartBlockSize;
            RwUInt32 unlockEndBlockSize;
            RwUInt32 topSortBlockSize;
            RwUInt32 depChaseBlockSize;
            RwUInt32 totalOutputs;
            RwUInt32 *newOutputs;
            RwUInt32 *outputs;
            RwBool error = FALSE;
            RwUInt32 doneNodes = 0;
            RwInt32 i;

            if (pipeline->entryPoint >= pipeline->numNodes || pipeline->nodes[pipeline->entryPoint].nodeDef == NULL)
            {
                RWERROR((E_RX_INVALIDENTRYPOINT));
                return NULL;
            }

            numUniqueClusters = PipelineCalcNumUniqueClusters(pipeline);

            // These statements agree with the DWARF's location lists (topSortBlockSize is maxNodes * 180 in r11,
            // depChaseBlockSize starts as maxNodes * 12 in r4 and accumulates the rest, unlockEndBlockSize only holds
            // the final realloc size).
            topSortBlockSize = RXUNLOCKSTARTBLOCKSIZE();
            depChaseBlockSize = RXPIPELINEGLOBAL(maxNodesPerPipe) * sizeof(RxPipelineNodeTopSortData);

            depChaseBlockSize += CalcNodesOutputsCompactedMemSize(pipeline);
            depChaseBlockSize += RXUNLOCKDEPCHASEBLOCKSIZE(pipeline, numUniqueClusters);
            depChaseBlockSize += CalcUnlockPersistentMemSize(pipeline, numUniqueClusters);

            unlockStartBlockSize = topSortBlockSize;
            if (depChaseBlockSize > unlockStartBlockSize)
            {
                unlockStartBlockSize = depChaseBlockSize;
            }

            if (unlockStartBlockSize > pipeline->superBlockSize)
            {
                // `FALSE ==`: the call's row is 9 columns past the test's (1783:30 and 1783:21; 1873:26 and 1873:17 below)
                if (FALSE == ReallocAndFixupSuperBlock(pipeline, unlockStartBlockSize))
                {
                    return NULL;
                }
            }

            gMemoryLimits.StalacTiteBase = (RwUInt8 *)pipeline->superBlock + unlockStartBlockSize;
            gMemoryLimits.StalacMiteBase = NULL;

            if (!PipelineUnlockTopSort(pipeline))
            {
                return NULL;
            }

            // Move the nodes' top-sort data to the end of the block, then pack their outputs right after the nodes
            outputs = (RwUInt32 *)&pipeline->nodes[RXPIPELINEGLOBAL(maxNodesPerPipe)];
            topSortData = (RxPipelineNodeTopSortData *)&outputs[RXPIPELINEGLOBAL(maxNodesPerPipe) * RXNODEMAXOUTPUTS];
            topSortData += pipeline->numNodes - 1;

            newTopSortData = (RxPipelineNodeTopSortData *)((RwUInt8 *)pipeline->superBlock + unlockStartBlockSize);
            newTopSortData -= 1;

            for (i = pipeline->numNodes - 1; i >= 0; i--)
            {
                *newTopSortData = *topSortData;

                pipeline->nodes[i].topSortData = newTopSortData;

                topSortData--;
                newTopSortData--;
            }

            newOutputs = (RwUInt32 *)&pipeline->nodes[pipeline->numNodes];
            totalOutputs = 0;
            for (i = 0; (RwUInt32)i < pipeline->numNodes; i++)
            {
                if (0 == pipeline->nodes[i].numOutputs)
                {
                    pipeline->nodes[i].outputs = NULL;
                }
                else
                {
                    memcpy(newOutputs, outputs, pipeline->nodes[i].numOutputs * sizeof(RwUInt32));
                    pipeline->nodes[i].outputs = newOutputs;
                }

                outputs += RXNODEMAXOUTPUTS;
                newOutputs += pipeline->nodes[i].numOutputs;
                totalOutputs += pipeline->nodes[i].numOutputs;
            }

            // The dependency chase's stalagmites (the data the unlocked pipeline keeps) start at &outputs[totalOutputs],
            // past the old outputs' slots rather than after the packed outputs (newOutputs): the final block keeps the
            // space between unused. Its stalactites (scratch) grow down from below the moved top-sort data.
            gMemoryLimits.StalacMiteBase = (RwUInt8 *)&outputs[totalOutputs];
            gMemoryLimits.StalacTiteBase = (RwUInt8 *)topSortData;

            if (_rxChaseDependencies(pipeline))
            {
                return NULL;
            }

            unlockEndBlockSize = gMemoryLimits.StalacMiteBase - (RwUInt8 *)pipeline->superBlock;

            if (FALSE == ReallocAndFixupSuperBlock(pipeline, unlockEndBlockSize))
            {
                goto failed;
            }

            for (i = 0; (RwUInt32)i < pipeline->numNodes; i++)
            {
                pipeline->nodes[i].topSortData = NULL;
            }

            // Initialise the nodes, last to first: a definition's nodeInit runs when its first pipeline unlocks
            // (InputPipesCnt counts the unlocked pipelines using it), then the node's pipelineNodeInit. On a failure,
            // doneNodes counts the nodes after this one, which the clean-up below terminates again.
            for (i = pipeline->numNodes - 1; i >= 0; i--)
            {
                RxNodeDefinition *nodeDef = pipeline->nodes[i].nodeDef;
                RxPipelineNode *node = &pipeline->nodes[i];

                if (nodeDef->InputPipesCnt++ == 0)
                {
                    if (NULL != nodeDef->nodeMethods.nodeInit)
                    {
                        if (!nodeDef->nodeMethods.nodeInit(nodeDef))
                        {
                            error = TRUE;
                            doneNodes = pipeline->numNodes - 1 - i;
                            break;
                        }
                    }
                }

                if (nodeDef->nodeMethods.pipelineNodeInit != NULL)
                {
                    if (!nodeDef->nodeMethods.pipelineNodeInit(node))
                    {
                        nodeDef->InputPipesCnt--;
                        if (nodeDef->InputPipesCnt == 0)
                        {
                            if (NULL != nodeDef->nodeMethods.nodeTerm)
                            {
                                nodeDef->nodeMethods.nodeTerm(nodeDef);
                            }
                        }

                        error = TRUE;
                        doneNodes = pipeline->numNodes - 1 - i;
                        break;
                    }
                }
            }

            if (!error)
            {
                for (i = pipeline->numNodes - 1; i >= 0; i--)
                {
                    RxNodeDefinition *nodeDef = pipeline->nodes[i].nodeDef;
                    RxPipelineNode *node = &pipeline->nodes[i];

                    if (nodeDef->nodeMethods.pipelineNodeConfig != NULL)
                    {
                        if (!nodeDef->nodeMethods.pipelineNodeConfig(node, pipeline))
                        {
                            error = TRUE;
                            doneNodes = pipeline->numNodes;
                            break;
                        }
                    }
                }
            }

            if (error)
            {
                for (i = pipeline->numNodes - doneNodes; (RwUInt32)i < pipeline->numNodes; i++)
                {
                    RxNodeDefinition *nodeDef = pipeline->nodes[i].nodeDef;
                    RxPipelineNode *node = &pipeline->nodes[i];

                    if (nodeDef->nodeMethods.pipelineNodeTerm != NULL)
                    {
                        nodeDef->nodeMethods.pipelineNodeTerm(node);
                    }

                    nodeDef->InputPipesCnt--;
                    if (nodeDef->InputPipesCnt == 0)
                    {
                        if (NULL != nodeDef->nodeMethods.nodeTerm)
                        {
                            nodeDef->nodeMethods.nodeTerm(nodeDef);
                        }
                    }
                }
                goto failed;
            }
        }

        pipeline->locked = FALSE;

        return pipeline;
    }

    if (pipeline == NULL)
    {
        RWERROR((E_RW_NULLP));
    }
    else
    {
        RWERROR((E_RX_UNLOCKEDPIPE));
    }

    return NULL;

failed:
    // The pipeline stays locked: give its nodes their locked layout back
    LockPipelineExpandData(pipeline, pipeline);

    return NULL;
}

RxPipeline *RxPipelineLock(RxPipeline *pipeline)
{
    if (!pipeline->locked)
    {
        RwUInt32 lockedBlockSize;

        lockedBlockSize =
            RXPIPELINEGLOBAL(maxNodesPerPipe) *
            (sizeof(RxPipelineNode) + RXNODEMAXOUTPUTS * sizeof(RwUInt32) + sizeof(RxPipelineNodeTopSortData));

        if (pipeline->nodes != NULL)
        {
            if (lockedBlockSize > pipeline->superBlockSize)
            {
                if (FALSE == ReallocAndFixupSuperBlock(pipeline, lockedBlockSize))
                {
                    return NULL;
                }
            }

            LockPipelineExpandData(pipeline, pipeline);
        }
        else
        {
            pipeline->superBlock = RwMalloc(lockedBlockSize, 0);
            if (pipeline->superBlock == NULL)
            {
                RWERROR((E_RW_NOMEM, lockedBlockSize));
                return NULL;
            }

            pipeline->superBlockSize = lockedBlockSize;

            pipeline->nodes = (RxPipelineNode *)pipeline->superBlock;
        }

        pipeline->locked = TRUE;

        // Terminate the nodes, undoing RxLockedPipeUnlock's initialisation
        if (pipeline->nodes != NULL)
        {
            RwUInt32 n;

            for (n = 0; n < pipeline->numNodes; n++)
            {
                const RxNodeMethods *const nodeMethods = &pipeline->nodes[n].nodeDef->nodeMethods;

                if (nodeMethods->pipelineNodeTerm != NULL)
                {
                    nodeMethods->pipelineNodeTerm(&pipeline->nodes[n]);
                }

                if (--pipeline->nodes[n].nodeDef->InputPipesCnt == 0)
                {
                    if (nodeMethods->nodeTerm != NULL)
                    {
                        nodeMethods->nodeTerm(pipeline->nodes[n].nodeDef);
                    }
                }

                pipeline->nodes[n].slotClusterRefs = NULL;
            }
        }
    }

    return pipeline;
}

RxPipeline *RxPipelineClone(RxPipeline *pipeline)
{
    if (pipeline != NULL && !pipeline->locked)
    {
        RxPipeline *clonePipe;
        RxPipeline *result;

        clonePipe = RxPipelineCreate();

        if (clonePipe != NULL)
        {
            clonePipe->pluginId = pipeline->pluginId;
            clonePipe->pluginData = pipeline->pluginData;

            if (pipeline->numNodes == 0)
            {
                return clonePipe;
            }

            result = RxPipelineLock(clonePipe);

            if (result != NULL)
            {
                if (LockPipelineExpandData(clonePipe, pipeline))
                {
                    result = RxLockedPipeUnlock(clonePipe);

                    if (result != NULL)
                    {
                        return clonePipe;
                    }
                }
            }

            _rxPipelineDestroy(clonePipe);
        }
    }

    return NULL;
}

RxPipelineNode *RxPipelineFindNodeByName(RxPipeline *pipeline, const RwChar *name, RxPipelineNode *start,
                                         RwInt32 *nodeIndex)
{
    RwBool check;

    if (pipeline != NULL && name != NULL && pipeline->numNodes != 0)
    {
        RxPipelineNode *node = pipeline->nodes;
        RwInt32 n = pipeline->numNodes;

        if (start != NULL)
        {
            do
            {
                check = (node == start);
                node++;
                n--;
            } while (!check && n >= 0);
        }

        for (; n > 0; n--)
        {
            if (node->nodeDef != NULL)
            {
                if (!rwstrcmp(node->nodeDef->name, name))
                {
                    if (nodeIndex != NULL)
                    {
                        // original bug: n counts the nodes left (numNodes for the first one), not the node's index
                        *nodeIndex = n;
                    }

                    return node;
                }
            }

            node++;
        }
    }

    if (nodeIndex != NULL)
    {
        *nodeIndex = -1;
    }

    return NULL;
}

RxPipelineNode *RxPipelineFindNodeByIndex(RxPipeline *pipeline, RwUInt32 nodeindex)
{
    if (pipeline != NULL && nodeindex < pipeline->numNodes)
    {
        return &pipeline->nodes[nodeindex];
    }

    return NULL;
}

RxPipeline *RxLockedPipeAddFragment(RxPipeline *pipeline, RwUInt32 *firstIndex, RxNodeDefinition *nodeDef0, ...)
{
    if (pipeline != NULL && pipeline->locked)
    {
        va_list va;
        RxNodeDefinition *nodeDef;
        RwUInt32 fragLength;

        va_start(va, nodeDef0);
        fragLength = 0;
        for (nodeDef = nodeDef0; nodeDef != NULL; nodeDef = va_arg(va, RxNodeDefinition *))
        {
            fragLength++;
        }
        va_end(va);

        if (fragLength != 0)
        {
            RwUInt32 oldnumnodes, n;
            RxPipelineNode *prevnode = NULL;

            oldnumnodes = pipeline->numNodes;

            if (pipeline->numNodes + fragLength > RXPIPELINEGLOBAL(maxNodesPerPipe))
            {
                RWERROR((E_RX_PIPELINETOOMANYNODES));
                return NULL;
            }

            va_start(va, nodeDef0);
            n = 0;
            for (nodeDef = nodeDef0; nodeDef != NULL; nodeDef = va_arg(va, RxNodeDefinition *))
            {
                RxPipelineNode *node = &pipeline->nodes[oldnumnodes + n];

                if (!_NodeCreate(pipeline, node, nodeDef))
                {
                    break;
                }

                if (prevnode != NULL)
                {
                    if (!RxLockedPipeAddPath(pipeline, RxPipelineNodeFindOutputByIndex(prevnode, 0),
                                             RxPipelineNodeFindInput(node)))
                    {
                        PipelineNodeDestroy(node, pipeline);
                        break;
                    }
                }

                prevnode = node;
                n++;
            }
            va_end(va);

            if (n == fragLength)
            {
                if (firstIndex != NULL)
                {
                    *firstIndex = oldnumnodes;
                }

                return pipeline;
            }
            else
            {
                while (n--)
                {
                    PipelineNodeDestroy(&pipeline->nodes[oldnumnodes + n], pipeline);
                }
            }
        }
    }
    else
    {
        if (pipeline == NULL)
        {
            RWERROR((E_RW_NULLP));
        }
        else
        {
            RWERROR((E_RX_UNLOCKEDPIPE));
        }
    }

    return NULL;
}

RxPipeline *RxLockedPipeReplaceNode(RxPipeline *pipeline, RxPipelineNode *node, RxNodeDefinition *nodeDef)
{
    if (pipeline != NULL && pipeline->locked && node != NULL && node->nodeDef != NULL && nodeDef != NULL)
    {
        RwUInt32 commonOuts, oldIndex, newIndex;
        RxPipelineNode *newNode;
        RwUInt32 i, j;

        newNode = &pipeline->nodes[pipeline->numNodes];
        if (!_NodeCreate(pipeline, newNode, nodeDef))
        {
            return NULL;
        }

        commonOuts = (newNode->numOutputs < node->numOutputs) ? newNode->numOutputs : node->numOutputs;

        if (commonOuts != 0)
        {
            memcpy(newNode->outputs, node->outputs, commonOuts * sizeof(RwUInt32));
        }

        // original bug: clears the old node's surplus outputs, not newNode's (_NodeCreate already set those to -1)
        if (newNode->numOutputs > commonOuts)
        {
            memset(&node->outputs[commonOuts], 0xFF, (newNode->numOutputs - commonOuts) * sizeof(RwUInt32));
        }

        newIndex = newNode - pipeline->nodes;
        oldIndex = node - pipeline->nodes;
        for (i = 0; i < pipeline->numNodes; i++)
        {
            for (j = 0; j < pipeline->nodes[i].numOutputs; j++)
            {
                if (pipeline->nodes[i].outputs[j] == oldIndex)
                {
                    pipeline->nodes[i].outputs[j] = newIndex;
                }
            }
        }

        PipelineNodeDestroy(node, pipeline);

        return pipeline;
    }

    return NULL;
}

RxPipeline *RxLockedPipeDeleteNode(RxPipeline *pipeline, RxPipelineNode *node)
{
    RwBool deletable;

    if (pipeline != NULL && pipeline->locked && node != NULL)
    {
        deletable = (node->nodeDef != NULL);

        if (deletable)
        {
            PipelineNodeDestroy(node, pipeline);

            return pipeline;
        }
    }

    return NULL;
}

RxPipeline *RxLockedPipeSetEntryPoint(RxPipeline *pipeline, RxPipelineNode *in)
{
    if (pipeline != NULL && pipeline->locked && in != NULL && in->nodeDef != NULL)
    {
        const RwUInt32 nodeIndex = PipelineNode2Index(pipeline, in);

        if (nodeIndex != (RwUInt32)-1)
        {
            pipeline->entryPoint = nodeIndex;

            return pipeline;
        }
    }

    return NULL;
}

RxPipelineNode *RxLockedPipeGetEntryPoint(RxPipeline *pipeline)
{
    RxPipelineNode *entryNode = NULL;

    if (pipeline != NULL && pipeline->locked && pipeline->entryPoint != (RwUInt32)-1)
    {
        entryNode = RxPipelineFindNodeByIndex(pipeline, pipeline->entryPoint);
    }

    return entryNode;
}

RxPipeline *RxLockedPipeAddPath(RxPipeline *pipeline, RwUInt32 *out, RxPipelineNode *in)
{
    if (pipeline != NULL && pipeline->locked && out != NULL && *out == (RwUInt32)-1 && in != NULL &&
        in->nodeDef != NULL)
    {
        const RwUInt32 nodeIndex = PipelineNode2Index(pipeline, in);

        if (nodeIndex != (RwUInt32)-1)
        {
            *out = nodeIndex;

            return pipeline;
        }
    }

    return NULL;
}

RxPipeline *RxLockedPipeDeletePath(RxPipeline *pipeline, RwUInt32 *out, RxPipelineNode *in)
{
    if (pipeline != NULL && pipeline->locked && out != NULL && in != NULL && &pipeline->nodes[*out] == in)
    {
        *out = (RwUInt32)-1;

        return pipeline;
    }

    return NULL;
}

RxPipeline *RxPipelineInsertDebugNode(RxPipeline *pipeline, RxPipelineNode *before, RxPipelineNode *after,
                                      RxNodeDefinition *debugNodeDef)
{
    if (pipeline != NULL && (before != NULL || after != NULL) && debugNodeDef != NULL)
    {
        RxLockedPipe *lpipe;
        RxPipelineNode *debugNode;
        RxClusterDefinition **clusterRefs;
        RwUInt32 i, j, numClustersToRequest;
        RwUInt32 outputNum = (RwUInt32)-1;
        RwUInt32 afterNum = (RwUInt32)-1;
        RwUInt32 debugNum = (RwUInt32)-1;

        if (before == NULL)
        {
            if (after != &pipeline->nodes[0])
            {
                return NULL;
            }
        }
        else
        {
            if (PipelineNode2Index(pipeline, before) == (RwUInt32)-1)
            {
                return NULL;
            }
        }

        if (after == NULL)
        {
            if (before->numOutputs != 0)
            {
                return NULL;
            }
        }
        else
        {
            afterNum = PipelineNode2Index(pipeline, after);
            if (afterNum == (RwUInt32)-1)
            {
                return NULL;
            }
        }

        if (before != NULL && after != NULL)
        {
            for (i = 0; i < before->numOutputs; i++)
            {
                if (before->outputs[i] == afterNum)
                {
                    outputNum = i;
                    i = before->numOutputs;
                }
            }

            if (outputNum == (RwUInt32)-1)
            {
                return NULL;
            }
        }

        clusterRefs =
            (RxClusterDefinition **)RwMalloc(pipeline->packetNumClusterSlots * 2 * sizeof(RxClusterDefinition *), 0);
        if (clusterRefs == NULL)
        {
            RWERROR((E_RW_NOMEM, pipeline->packetNumClusterSlots * 2 * sizeof(RxClusterDefinition *)));
            return NULL;
        }

        numClustersToRequest = 0;
        if (before != NULL)
        {
            for (i = 0; i < pipeline->packetNumClusterSlots; i++)
            {
                if (before->slotClusterRefs[i] != NULL)
                {
                    RxClusterDefinition *newClusterRef = before->slotClusterRefs[i]->clusterRef;

                    for (j = 0; j < numClustersToRequest; j++)
                    {
                        if (clusterRefs[j] == newClusterRef)
                        {
                            j = numClustersToRequest + 1;
                        }
                    }

                    if (j == numClustersToRequest)
                    {
                        clusterRefs[numClustersToRequest] = newClusterRef;
                        numClustersToRequest++;
                    }
                }
            }
        }

        if (after != NULL)
        {
            for (i = 0; i < pipeline->packetNumClusterSlots; i++)
            {
                if (after->slotClusterRefs[i] != NULL)
                {
                    RxClusterDefinition *newClusterRef = after->slotClusterRefs[i]->clusterRef;

                    for (j = 0; j < numClustersToRequest; j++)
                    {
                        if (clusterRefs[j] == newClusterRef)
                        {
                            j = numClustersToRequest + 1;
                        }
                    }

                    if (j == numClustersToRequest)
                    {
                        clusterRefs[numClustersToRequest] = newClusterRef;
                        numClustersToRequest++;
                    }
                }
            }
        }

        lpipe = RxPipelineLock(pipeline);
        if (lpipe != NULL)
        {
            // original bug: a failed RxLockedPipeAddFragment leaves lpipe NULL, and it's used regardless
            lpipe = RxLockedPipeAddFragment(lpipe, &debugNum, debugNodeDef, NULL);

            debugNode = &(lpipe->nodes[debugNum]);

            for (i = 0; i < numClustersToRequest; i++)
            {
                RxPipelineNodeRequestCluster(pipeline, debugNode, clusterRefs[i]);
            }

            if (before != NULL)
            {
                RxLockedPipeDeletePath(lpipe, RxPipelineNodeFindOutputByIndex(before, outputNum), after);
                RxLockedPipeAddPath(lpipe, RxPipelineNodeFindOutputByIndex(before, outputNum), debugNode);
            }

            if (after != NULL)
            {
                RxLockedPipeAddPath(lpipe, RxPipelineNodeFindOutputByIndex(debugNode, 0), after);
            }

            pipeline = RxLockedPipeUnlock(lpipe);
            if (pipeline == NULL)
            {
                _rxPipelineDestroy(lpipe);
            }

            RwFree(clusterRefs);

            return pipeline;
        }
    }

    return NULL;
}

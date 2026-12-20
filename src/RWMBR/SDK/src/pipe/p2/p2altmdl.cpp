// _rxPacketDestroy matches with its cluster pointer started at clusters[-1] and advanced at the top of the loop body.
// The DWARF backs a pointer that isn't the loop's induction variable: `cl` has no location in the original (out of
// line and inlined), while a pointer started at clusters[0] and advanced at the bottom keeps one (it is the IV) and
// gives the IV at the cluster's start; the original's pointer set-up and increment have no rows of their own (266:5,
// the `do`, and 270:12, `--n`: instructions loop strength reduction made). The clearing is one macro (every row of the
// body is line 268, column 9).
// _rxEmbeddedPacketBetweenNodes: its whole body is one macro in the original (every row is line 212, column 5; the
// DWARF's blocks hold outputIndex, nodeTo, packet, outputMask and n, no cluster pointer). Its clearing loop's base
// register (the cluster's numAlloced) comes from LSR's tie-break on the use-list order of `n - 1`
// (docs/symptoms/lsr-base-register-from-use-list-order.md); the macro's one-word flags/stride clear gets it, and is
// the original's shape (#1062): both builds clear the two halfwords with one 4-byte store at the cluster-index base
// (arm64 `str wzr` at +0x28, next to a separate `data` store), and that store must already be one i32 store (or a
// 4-byte memset) in the frontend's IR. LSR picks the base from the stores it sees, and nothing between the frontend
// and LSR turns two i16 stores into one: InstCombine doesn't merge stores, MemCpyOpt's MemsetRange::
// isProfitableToUseMemset declines a pair ("the code generator is capable of merging pairs") and with `data`'s store
// next to them makes an 8-byte memset (arm64 `str xzr`, 292 bytes), and DAGCombiner's MergeConsecutiveStores runs
// after LSR. Its spelling can't be decided: memset((_cl), 0, 4) gives the same object as this cast on armv7 (every
// function) and the same code on arm64 (memset isn't declared by this unit's headers).
#include "p2altmdl.h"
#include "p2heap.h"

// Clears one cluster of a packet (a macro: its body has one line row; the name is ours)
#define RXPACKETCLUSTERRESET(_cl) \
    { \
        if ((_cl)->clusterRef != NULL) \
        { \
            if ((_cl)->data != NULL && !((_cl)->flags & rxCLFLAGS_EXTERNAL)) \
            { \
                RxHeapFree(_rxHeapGlobal, (_cl)->data); \
            } \
            /* flags and stride cleared as one word: the original's one 4-byte store (#1062) */ \
            *(RwUInt32 *)&(_cl)->flags = 0; \
            (_cl)->data = NULL; \
            (_cl)->numAlloced = 0; \
            (_cl)->numUsed = 0; \
            (_cl)->clusterRef = NULL; \
        } \
    }

RxExecutionContext _rxExecCtxGlobal;

static void rxPacketCrossPipelineAlignClusters(RxPacket *packet, RxPipeline *toPipeline, RxPacket *oldPacket)
{
    RwUInt32 i, j;

    for (i = 0; i < toPipeline->numInputRequirements; i++)
    {
        RxPipelineRequiresCluster *reqdCluster = &toPipeline->inputRequirements[i];

        for (j = 0; j < oldPacket->numClusters; j++)
        {
            if (oldPacket->clusters[j].clusterRef != NULL &&
                oldPacket->clusters[j].clusterRef->clusterRef == reqdCluster->clusterDef)
            {
                break;
            }
        }

        if (j != oldPacket->numClusters && oldPacket->clusters[j].data != NULL)
        {
            packet->clusters[reqdCluster->slotIndex] = oldPacket->clusters[j];
            packet->clusters[reqdCluster->slotIndex].clusterRef =
                toPipeline->nodes[0].slotClusterRefs[reqdCluster->slotIndex];

            oldPacket->clusters[j].data = NULL;
        }
    }
}

void _rxEmbeddedPacketBetweenPipelines(RxPipeline *fromPipeline, RxPipeline *toPipeline)
{
    if (fromPipeline->embeddedPacketState > rxPKST_UNUSED)
    {
        RxPacket *oldPacket = fromPipeline->embeddedPacket;
        RxPacket *newPacket = toPipeline->embeddedPacket;

        rxPacketCrossPipelineAlignClusters(newPacket, toPipeline, oldPacket);

        _rxPacketDestroy(oldPacket);

        newPacket->slotClusterRefs = toPipeline->nodes[0].slotClusterRefs;
        newPacket->inputToClusterSlot = toPipeline->nodes[0].inputToClusterSlot;
        newPacket->slotsContinue = toPipeline->nodes[0].slotsContinue;

        toPipeline->embeddedPacketState = rxPKST_PENDING;
    }
}

RxPipelineNode *_rxEmbeddedPacketBetweenNodes(RxPipeline *pipeline, RxPipelineNode *nodeFrom, RwUInt32 whichOutput)
{
    RxPipelineNode *result;

    {
        RwUInt32 outputIndex = nodeFrom->outputs[whichOutput];

        if (outputIndex != (RwUInt32)-1)
        {
            RxPipelineNode *nodeTo = &pipeline->nodes[outputIndex];
            RxPacket *packet;
            RwUInt32 outputMask;

            if (pipeline->embeddedPacketState > rxPKST_UNUSED)
            {
                packet = pipeline->embeddedPacket;
                outputMask = 1 << whichOutput;

                // slotsContinue[0] is every slot's mask ANDed (p2dep), slot n's mask is slotsContinue[n + 1]: unless
                // this output carries every cluster on, reset the ones it doesn't
                if (!(packet->slotsContinue[0] & outputMask))
                {
                    RwUInt32 n = packet->numClusters;

                    do
                    {
                        if (!(packet->slotsContinue[n] & outputMask))
                        {
                            RXPACKETCLUSTERRESET(&packet->clusters[n - 1]);
                        }
                    } while (--n);
                }

                packet->inputToClusterSlot = nodeTo->inputToClusterSlot;
                packet->slotsContinue = nodeTo->slotsContinue;
                packet->slotClusterRefs = nodeTo->slotClusterRefs;

                pipeline->embeddedPacketState = rxPKST_PENDING;
            }

            result = nodeTo;
        }
        else
        {
            result = NULL;
        }
    }

    return result;
}

void _rxPacketDestroy(RxPacket *packet)
{
    RxPipeline *pipeline;
    RwUInt32 n;
    RxCluster *cl;

    pipeline = packet->pipeline;
    pipeline->embeddedPacketState = rxPKST_UNUSED;

    n = packet->numClusters;
    cl = &packet->clusters[-1];
    do
    {
        cl++;
        RXPACKETCLUSTERRESET(cl);
    } while (--n);

    packet->flags = 0;
}

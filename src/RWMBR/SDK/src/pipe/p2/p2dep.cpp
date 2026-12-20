// Both functions match. Shapes taken from the DWARF and the line table's columns (RenderWare is indented with four
// spaces): _IoSpecSearch4Cluster returns (RwUInt32)-1 when the cluster isn't found, and the callers test that sentinel.
// Only a constant lets jump threading fold the caller's test on both paths, which the original's code shows (the search
// loop's exits go straight to outputClusters[n] and allOtherClusters, and LSR then keeps 4*i as the IV with a separate
// counter); returning numClustersOfInterest keeps a compare. The passes keep `iospec` (523, 674) and `outspec` (564,
// 703) locals, the k loops a `reqentry` pointer (574, 708, abstract only), presinout is one conditional expression, and
// the node loops step in the while (`node--, --i`: 654:16 and 654:20). The NULL-cluster error passes j to _rwerror: the
// original shares that call with the duplicate-cluster error (j sits in r2, the third argument, for the whole j loop).
// _ReqCreate's result is tested as assigned (`if ((... = _ReqCreate(...)) == NULL)`, 552:20 and 552:37), so its NULL
// return threads to the error. _ScopeTraceMerge unlinks with `*headref = (*headref)->next` (319:32), the scope trace's
// AddEntry branch comes before the Merge one (828 < 835, `reqentry->st == NULL` at 826:43), and the slot search shifts
// before counting (889, 890) with the numslotsused update before the second walk (893).
// _ForAllNodesWriteClusterAllocations reuses i for the memset size and j for the private data size (their location
// lists hold those values), declares node at function scope and clusterSize at 1111, and walks a reqEntry pointer
// (1198:45); _WriteHeadNodeRqdsAndOpts2PipelineRequirements fills a RxPipelineRequiresCluster *reqcl (1014) taken with
// count++ (1015:52).
#include "p2core.h"
#include "p2define.h"
#include "p2resort.h"
#include "../../plcore/baerr.h"
#include "../../plcore/rwdbgerr.h"

#include <string.h>

static rxReq *_ReqCreate(RxPipelineNode *node, RwUInt32 numClusters)
{
    rxReq *req;

    req = (rxReq *)StalacTiteAlloc(sizeof(rxReq));
    if (req == NULL)
    {
        return NULL;
    }

    req->reqentries = (RwReqEntry *)StalacTiteAlloc(numClusters * sizeof(RwReqEntry));
    if (req->reqentries == NULL)
    {
        return NULL;
    }

    req->numused = 0;
    req->numalloced = numClusters;
    req->node = node;
    req->unavailslots = 0;

    return req;
}

static RwReqEntry *_ReqSearch4Cluster(rxReq *req, RxClusterDefinition *clusterDef)
{
    if (req->numused)
    {
        RwReqEntry *reqentry = req->reqentries;
        RwUInt32 n;

        for (n = 0; n < req->numused; n++)
        {
            if (reqentry->clusterDef == clusterDef)
            {
                return reqentry;
            }

            reqentry++;
        }
    }

    return NULL;
}

static RwReqEntry *_ReqAddEntry(rxReq *req, RxClusterDefinition *clusterDef, RxClusterValidityReq required,
                                RwUInt32 inputs, RxPipelineNode *originatingNode)
{
    RwReqEntry *reqentry;

    reqentry = _ReqSearch4Cluster(req, clusterDef);

    if (reqentry != NULL)
    {
        if (required == rxCLREQ_REQUIRED)
        {
            reqentry->required = rxCLREQ_REQUIRED;
            reqentry->originatingNode = originatingNode;
        }

        return reqentry;
    }

    reqentry = &req->reqentries[req->numused];
    req->numused++;

    reqentry->clusterDef = clusterDef;
    reqentry->required = required;
    reqentry->inputs = inputs;
    reqentry->st = NULL;
    reqentry->next = NULL;
    reqentry->req = req;
    reqentry->outbf = 0;
    reqentry->assignedslot = (RwUInt32)-1;
    reqentry->originatingNode = originatingNode;

    return reqentry;
}

static void _ReqDeleteEntry(rxReq *req, RwReqEntry *reqentry)
{
    if (reqentry != &req->reqentries[req->numused - 1])
    {
        *reqentry = req->reqentries[req->numused - 1];
    }

    req->numused--;
}

static RwUInt32 _IoSpecSearch4Cluster(RxIoSpec *iospec, RxClusterDefinition *clusterDef)
{
    RwUInt32 i;

    for (i = 0; i < iospec->numClustersOfInterest; i++)
    {
        if (iospec->clustersOfInterest[i].clusterDef == clusterDef)
        {
            return i;
        }
    }

    return (RwUInt32)-1;
}

static void _PropDownElimPath(RxPipeline *pipeline, RxPipelineNode *node, RxClusterDefinition *clusterDef)
{
    RwUInt32 i;
    RxIoSpec *iospec = &node->nodeDef->io;
    RwReqEntry *reqentry = _ReqSearch4Cluster(node->topSortData->req, clusterDef);

    if (reqentry != NULL)
    {
        reqentry->inputs--;

        if (reqentry->inputs == 0)
        {
            _ReqDeleteEntry(node->topSortData->req, reqentry);

            for (i = 0; i < node->numOutputs; i++)
            {
                if (node->outputs[i] != (RwUInt32)-1)
                {
                    RxOutputSpec *outspec = &node->nodeDef->io.outputs[i];
                    RwUInt32 n = _IoSpecSearch4Cluster(iospec, clusterDef);
                    RxClusterValid presinout;

                    if (n != (RwUInt32)-1)
                    {
                        presinout = outspec->outputClusters[n];
                    }
                    else
                    {
                        presinout = outspec->allOtherClusters;
                    }

                    if (presinout == rxCLVALID_NOCHANGE)
                    {
                        _PropDownElimPath(pipeline, &pipeline->nodes[node->outputs[i]], clusterDef);
                    }
                }
            }
        }
    }
}

static RwScopeTrace *_ScopeTraceCreate(RwScopeTrace **headref)
{
    RwScopeTrace *scopetrace;

    scopetrace = (RwScopeTrace *)StalacTiteAlloc(sizeof(RwScopeTrace));
    if (scopetrace)
    {
        scopetrace->head = NULL;
        scopetrace->continuation = NULL;
        scopetrace->parent = NULL;
        scopetrace->next = *headref;
        *headref = scopetrace;
    }

    return scopetrace;
}

static void _ScopeTraceAddEntry(RwScopeTrace *scopetrace, RwReqEntry *reqentry)
{
    reqentry->next = scopetrace->head;
    scopetrace->head = reqentry;
}

static void _ScopeTraceMerge(RwScopeTrace **headref, RwScopeTrace *p, RwScopeTrace *q)
{
    RwScopeTrace *proot, *qroot;

    proot = p;
    while (proot->parent != NULL)
    {
        proot = proot->parent;
    }

    qroot = q;
    while (qroot->parent != NULL)
    {
        qroot = qroot->parent;
    }

    if (proot != qroot)
    {
        RwScopeTrace *prootfinalpage = proot;

        while (prootfinalpage->continuation != NULL)
        {
            prootfinalpage = prootfinalpage->continuation;
        }

        prootfinalpage->continuation = qroot;

        qroot->parent = proot;

        while (*headref != qroot)
        {
            headref = &(*headref)->next;
        }

        *headref = (*headref)->next;
    }
}

static RwUInt32 _PropagateDependenciesAndKillDeadPaths(RxPipeline *pipeline)
{
    RwUInt32 numUniqueClusters;
    RwUInt32 i, j, k;
    RxPipelineNode *node;

    i = pipeline->numNodes;
    node = &pipeline->nodes[pipeline->numNodes - 1];

    do
    {
        RxIoSpec *iospec = &node->nodeDef->io;

        for (j = 0; j < iospec->numClustersOfInterest; j++)
        {
            // clang-format off
            RxClusterDefinition *cluster;
            cluster     = iospec->clustersOfInterest[j].clusterDef;
            // clang-format on

            if (cluster == NULL)
            {
                RWERROR((E_RX_DEP_NULLCLUSTERDEF, node->nodeDef->name, j));
                return E_RX_DEP_NULLCLUSTERDEF;
            }

            for (k = j + 1; k < iospec->numClustersOfInterest; k++)
            {
                // clang-format off
                RxClusterDefinition *cluster2;
                cluster2    = iospec->clustersOfInterest[k].clusterDef;
                // clang-format on

                if (cluster == cluster2)
                {
                    RWERROR((E_RX_DEP_DUPLICATECLUSTERDEFS, node->nodeDef->name, cluster2->name));
                    return E_RX_DEP_DUPLICATECLUSTERDEFS;
                }
            }
        }

        numUniqueClusters = PipelineCalcNumUniqueClusters(pipeline);
        if ((node->topSortData->req = _ReqCreate(node, numUniqueClusters)) == NULL)
        {
            RWERROR((E_RX_DEP_OUTOFMEMORY));
            return E_RX_DEP_OUTOFMEMORY;
        }

        for (j = 0; j < node->numOutputs; j++)
        {
            if (node->outputs[j] != (RwUInt32)-1)
            {
                RxPipelineNode *outnode = &pipeline->nodes[node->outputs[j]];
                RxOutputSpec *outspec = &node->nodeDef->io.outputs[j];

                for (k = 0; k < outnode->topSortData->req->numused; k++)
                {
                    RwReqEntry *reqentry = &outnode->topSortData->req->reqentries[k];
                    RwUInt32 n = _IoSpecSearch4Cluster(iospec, reqentry->clusterDef);
                    RxClusterValid presinout =
                        (n != (RwUInt32)-1) ? outspec->outputClusters[n] : outspec->allOtherClusters;

                    if (presinout == rxCLVALID_NOCHANGE)
                    {
                        if (!_ReqAddEntry(node->topSortData->req, reqentry->clusterDef, reqentry->required,
                                          node->topSortData->numIns, reqentry->originatingNode))
                        {
                            RWERROR((E_RX_DEP_OUTOFMEMORY));
                            return E_RX_DEP_OUTOFMEMORY;
                        }
                    }
                    else
                    {
                        if (reqentry->required == rxCLREQ_REQUIRED)
                        {
                            if (presinout != rxCLVALID_VALID)
                            {
                                RWERROR((E_RX_DEP_DEPENDENCIESMISMATCH, reqentry->clusterDef->name,
                                         reqentry->originatingNode->nodeDef->name, node->nodeDef->name, j,
                                         outspec->name));
                                return E_RX_DEP_DEPENDENCIESMISMATCH;
                            }
                        }
                        else
                        {
                            if (presinout == rxCLVALID_INVALID)
                            {
                                _PropDownElimPath(pipeline, outnode, reqentry->clusterDef);
                            }
                        }
                    }
                }
            }
        }

        for (j = 0; j < iospec->numClustersOfInterest; j++)
        {
            if (iospec->inputRequirements[j] != rxCLREQ_DONTWANT)
            {
                if (!_ReqAddEntry(node->topSortData->req, iospec->clustersOfInterest[j].clusterDef,
                                  iospec->inputRequirements[j], node->topSortData->numIns, node))
                {
                    RWERROR((E_RX_DEP_OUTOFMEMORY));
                    return E_RX_DEP_OUTOFMEMORY;
                }
            }
        }
    } while (node--, --i);

    return 0;
}

static RwUInt32 _ForAllNodeReqsAddOutputClustersAndBuildContinuityBitfields(RxPipeline *pipeline)
{
    RwUInt32 i, j, k;
    RxPipelineNode *node;

    i = pipeline->numNodes;
    node = pipeline->nodes;

    do
    {
        RxIoSpec *iospec = &node->nodeDef->io;

        for (j = 0; j < iospec->numClustersOfInterest; j++)
        {
            if (iospec->clustersOfInterest[j].forcePresent != rxCLALLOWABSENT)
            {
                if (!_ReqAddEntry(node->topSortData->req, iospec->clustersOfInterest[j].clusterDef, rxCLREQ_DONTWANT, 1,
                                  node))
                {
                    RWERROR((E_RX_DEP_OUTOFMEMORY));
                    return E_RX_DEP_OUTOFMEMORY;
                }
            }
        }

        for (j = 0; j < node->numOutputs; j++)
        {
            if (node->outputs[j] != (RwUInt32)-1)
            {
                RxPipelineNode *outnode = &pipeline->nodes[node->outputs[j]];
                RxOutputSpec *outspec = &node->nodeDef->io.outputs[j];

                for (k = 0; k < outnode->topSortData->req->numused; k++)
                {
                    RwReqEntry *reqentry = &outnode->topSortData->req->reqentries[k];
                    RwUInt32 n = _IoSpecSearch4Cluster(iospec, reqentry->clusterDef);
                    RxClusterValid presinout =
                        (n != (RwUInt32)-1) ? outspec->outputClusters[n] : outspec->allOtherClusters;

                    if (presinout != rxCLVALID_INVALID)
                    {
                        RwReqEntry *drivingreqe;

                        if (presinout != rxCLVALID_NOCHANGE)
                        {
                            if (!(drivingreqe = _ReqAddEntry(node->topSortData->req, reqentry->clusterDef,
                                                             rxCLREQ_DONTWANT, 1, node)))
                            {
                                RWERROR((E_RX_DEP_OUTOFMEMORY));
                                return E_RX_DEP_OUTOFMEMORY;
                            }
                        }
                        else
                        {
                            drivingreqe = _ReqSearch4Cluster(node->topSortData->req, reqentry->clusterDef);
                        }

                        if (drivingreqe)
                        {
                            drivingreqe->outbf |= 1 << j;
                        }
                    }
                }
            }
        }
    } while (node++, --i);

    return 0;
}

static RwUInt32 _TraceClusterScopes(RxPipeline *pipeline, RwScopeTrace **stheadref)
{
    RxPipelineNode *node;
    RwUInt32 i, j, k;

    i = pipeline->numNodes;
    node = pipeline->nodes;

    do
    {
        for (k = 0; k < node->topSortData->req->numused; k++)
        {
            RwReqEntry *reqentry = &node->topSortData->req->reqentries[k];

            if (reqentry->st == NULL)
            {
                reqentry->st = _ScopeTraceCreate(stheadref);
                if (reqentry->st == NULL)
                {
                    RWERROR((E_RX_DEP_OUTOFMEMORY));
                    return E_RX_DEP_OUTOFMEMORY;
                }

                _ScopeTraceAddEntry(reqentry->st, reqentry);
            }
        }

        for (j = 0; j < node->numOutputs; j++)
        {
            if (node->outputs[j] != (RwUInt32)-1)
            {
                RxPipelineNode *outnode = &pipeline->nodes[node->outputs[j]];

                for (k = 0; k < outnode->topSortData->req->numused; k++)
                {
                    RwReqEntry *reqentry = &outnode->topSortData->req->reqentries[k];

                    if (reqentry->required != rxCLREQ_DONTWANT)
                    {
                        RwReqEntry *drivingreqe = _ReqSearch4Cluster(node->topSortData->req, reqentry->clusterDef);

                        if (drivingreqe && (drivingreqe->outbf & (1 << j)))
                        {
                            if (reqentry->st == NULL)
                            {
                                _ScopeTraceAddEntry(drivingreqe->st, reqentry);
                                reqentry->st = drivingreqe->st;
                            }
                            else
                            {
                                _ScopeTraceMerge(stheadref, reqentry->st, drivingreqe->st);
                            }
                        }
                    }
                }
            }
        }
    } while (node++, --i);

    return 0;
}

static RwUInt32 _AssignClusterSlots(RxPipeline *pipeline, RwScopeTrace **stheadref)
{
    RwUInt32 numslotsused = 0;
    RwScopeTrace *st;

    for (st = *stheadref; st != NULL; st = st->next)
    {
        RwScopeTrace *st2;
        RwUInt32 unavailslots = 0;
        RwUInt32 assignedslot;

        st2 = st;
        do
        {
            RwReqEntry *reqentry;

            for (reqentry = st2->head; reqentry != NULL; reqentry = reqentry->next)
            {
                unavailslots |= reqentry->req->unavailslots;
            }

            st2 = st2->continuation;
        } while (st2 != NULL);

        assignedslot = 0;
        while (unavailslots & 1)
        {
            unavailslots >>= 1;
            assignedslot++;
        }

        if (assignedslot >= numslotsused)
        {
            numslotsused = assignedslot + 1;
        }

        st2 = st;
        do
        {
            RwReqEntry *reqentry;

            for (reqentry = st2->head; reqentry != NULL; reqentry = reqentry->next)
            {
                reqentry->assignedslot = assignedslot;
                reqentry->req->unavailslots |= 1 << assignedslot;
            }

            st2 = st2->continuation;
        } while (st2 != NULL);
    }

    pipeline->packetNumClusterSlots = numslotsused;

    return 0;
}

typedef void (*EnumPipelineClustersCallBack)(RxClusterDefinition *, RwUInt32, void *);

static RwUInt32 _EnumPipelineClusters(RwScopeTrace *head, EnumPipelineClustersCallBack fp, void *callbackprivatedata)
{
    RwScopeTrace *st;
    RwUInt32 numpipelineclusters = 0;

    for (st = head; st != NULL; st = st->next)
    {
        RwScopeTrace *stdedupe;

        for (stdedupe = head; stdedupe != st; stdedupe = stdedupe->next)
        {
            if (stdedupe->head->clusterDef == st->head->clusterDef)
            {
                break;
            }
        }

        if (stdedupe == st)
        {
            if (fp != NULL)
            {
                fp(st->head->clusterDef, numpipelineclusters, callbackprivatedata);
            }

            numpipelineclusters++;
        }
    }

    return numpipelineclusters;
}

static RwUInt32 _CountHeadNodeRqdsAndOpts(RxPipeline *pipeline)
{
    RxPipelineNode *node = &pipeline->nodes[0];
    RwUInt32 i, count = 0;

    for (i = 0; i < node->topSortData->req->numused; i++)
    {
        RwReqEntry *reqentry = &node->topSortData->req->reqentries[i];

        if ((reqentry->required == rxCLREQ_REQUIRED) || (reqentry->required == rxCLREQ_OPTIONAL))
        {
            count++;
        }
    }

    return count;
}

static void _WriteHeadNodeRqdsAndOpts2PipelineRequirements(RxPipeline *pipeline)
{
    RxPipelineNode *node = &pipeline->nodes[0];
    RwUInt32 i, count = 0;

    for (i = 0; i < node->topSortData->req->numused; i++)
    {
        RwReqEntry *reqentry = &node->topSortData->req->reqentries[i];

        if ((reqentry->required == rxCLREQ_REQUIRED) || (reqentry->required == rxCLREQ_OPTIONAL))
        {
            RxPipelineRequiresCluster *reqcl;

            reqcl = &pipeline->inputRequirements[count++];

            reqcl->clusterDef = reqentry->clusterDef;
            reqcl->rqdOrOpt = reqentry->required;
            reqcl->slotIndex = reqentry->assignedslot;
        }
    }

    pipeline->numInputRequirements = count;

    _rx_rxRadixExchangeSort(pipeline->inputRequirements, count, sizeof(RxPipelineRequiresCluster), 0, 0, 0xFFFFFFFF);
}

static void _MyEnumPipelineClustersCallBack(RxClusterDefinition *clusterdef, RwUInt32 pipelineclusterindex, void *data)
{
    RxPipelineCluster **array = (RxPipelineCluster **)data;
    RxPipelineCluster *pipelineCluster = (RxPipelineCluster *)StalacMiteAlloc(sizeof(RxPipelineCluster));

    pipelineCluster->clusterRef = clusterdef;
    pipelineCluster->creationAttributes = clusterdef->defaultAttributes;

    if (*array == NULL)
    {
        *array = pipelineCluster;
    }
}

static RwUInt32 _ForAllNodesWriteClusterAllocations(RxPipeline *pipeline, RwScopeTrace *stHead)
{
    RwUInt32 numPipelineRequiresClusters;
    RwUInt32 numPipelineClusters;
    RxPipelineCluster *pipelineClusters;
    RxPipelineNode *node;
    RwUInt8 *titeBase, *miteBase;
    RwUInt32 slotsContinueAND;
    RwUInt32 i, j, k;

    numPipelineRequiresClusters = _CountHeadNodeRqdsAndOpts(pipeline);
    numPipelineClusters = _EnumPipelineClusters(stHead, NULL, NULL);

    titeBase = (RwUInt8 *)StalacTiteAlloc(0);

    miteBase = (RwUInt8 *)StalacMiteAlloc(0);

    i = titeBase - miteBase;

    memset(miteBase, 0, i);

    int clusterSize = (pipeline->packetNumClusterSlots)
                          ? sizeof(RxPacket) + (pipeline->packetNumClusterSlots - 1) * sizeof(RxCluster)
                          : sizeof(RxPacket);
    pipeline->embeddedPacket = (RxPacket *)StalacMiteAlloc(clusterSize);

    pipeline->embeddedPacket->numClusters = (RwUInt16)pipeline->packetNumClusterSlots;
    pipeline->embeddedPacket->pipeline = pipeline;
    pipeline->embeddedPacketState = rxPKST_PACKETLESS;

    pipelineClusters = NULL;
    _EnumPipelineClusters(stHead, _MyEnumPipelineClustersCallBack, &pipelineClusters);

    for (i = 0; i < pipeline->numNodes; i++)
    {
        node = &pipeline->nodes[i];

        if (pipeline->packetNumClusterSlots)
        {
            node->slotClusterRefs =
                (RxPipelineCluster **)StalacMiteAlloc(pipeline->packetNumClusterSlots * sizeof(RxPipelineCluster *));
        }

        node->slotsContinue =
            (RwUInt32 *)StalacMiteAlloc(rxSTALACUNIT + pipeline->packetNumClusterSlots * rxSTALACUNIT);

        if (node->nodeDef->io.numClustersOfInterest)
        {
            node->inputToClusterSlot =
                (RwUInt32 *)StalacMiteAlloc(node->nodeDef->io.numClustersOfInterest * rxSTALACUNIT);
        }

        if (node->nodeDef->pipelineNodePrivateDataSize)
        {
            j = (node->nodeDef->pipelineNodePrivateDataSize + rxSTALACMASK) & ~rxSTALACMASK;
            node->privateData = (void *)StalacMiteAlloc(j);
        }

        slotsContinueAND = 0xFFFFFFFF;

        for (j = 0; j < node->topSortData->req->numused; j++)
        {
            RxPipelineCluster *pipelineCluster;
            RwReqEntry *reqEntry;

            reqEntry = &node->topSortData->req->reqentries[j];

            pipelineCluster = NULL;
            for (k = 0; k < numPipelineClusters; k++)
            {
                if (pipelineClusters[k].clusterRef == reqEntry->clusterDef)
                {
                    pipelineCluster = &pipelineClusters[k];
                    break;
                }
            }

            node->slotClusterRefs[reqEntry->assignedslot] = pipelineCluster;

            node->slotsContinue[reqEntry->assignedslot + 1] = reqEntry->outbf;

            slotsContinueAND &= reqEntry->outbf;
        }

        node->slotsContinue[0] = slotsContinueAND;

        for (j = 0; j < node->nodeDef->io.numClustersOfInterest; j++)
        {
            node->inputToClusterSlot[j] = (RwUInt32)-1;
            for (k = 0; k < pipeline->packetNumClusterSlots; k++)
            {
                if ((node->slotClusterRefs[k] != NULL) &&
                    (node->slotClusterRefs[k]->clusterRef == node->nodeDef->io.clustersOfInterest[j].clusterDef))
                {
                    node->inputToClusterSlot[j] = k;
                    break;
                }
            }
        }
    }

    if (numPipelineRequiresClusters)
    {
        pipeline->inputRequirements = (RxPipelineRequiresCluster *)StalacMiteAlloc(numPipelineRequiresClusters *
                                                                                   sizeof(RxPipelineRequiresCluster));
    }

    _WriteHeadNodeRqdsAndOpts2PipelineRequirements(pipeline);

    return 0;
}

RwUInt32 _rxChaseDependencies(RxPipeline *pipeline)
{
    RwScopeTrace *sthead = NULL;
    RwUInt32 result;

    result = _PropagateDependenciesAndKillDeadPaths(pipeline);
    if (result != 0)
    {
        return result;
    }

    result = _ForAllNodeReqsAddOutputClustersAndBuildContinuityBitfields(pipeline);
    if (result != 0)
    {
        return result;
    }

    result = _TraceClusterScopes(pipeline, &sthead);
    if (result != 0)
    {
        return result;
    }

    result = _AssignClusterSlots(pipeline, &sthead);
    if (result != 0)
    {
        return result;
    }

    result = _ForAllNodesWriteClusterAllocations(pipeline, sthead);

    return result;
}

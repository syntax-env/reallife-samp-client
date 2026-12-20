#pragma once

#include "../../../os/mbr/ostypes.h"
#include "p2heap.h"
#include "../../plcore/bamemory.h"

enum RxClusterValidityReq
{
    rxCLREQ_DONTWANT,
    rxCLREQ_REQUIRED,
    rxCLREQ_OPTIONAL,
    rxCLUSTERVALIDITYREQFORCEENUMSIZEINT = 2147483647,
};

enum RxClusterValid
{
    rxCLVALID_NOCHANGE,
    rxCLVALID_VALID,
    rxCLVALID_INVALID,
    rxCLUSTERVALIDFORCEENUMSIZEINT = 2147483647,
};

typedef struct RxClusterDefinition RxClusterDefinition;

typedef struct rxReq rxReq;

typedef struct RwReqEntry RwReqEntry;

typedef struct RwScopeTrace RwScopeTrace;

typedef RxClusterValidityReq RxClusterValidityReq;

typedef RxClusterValid RxClusterValid;

typedef struct RxOutputSpec RxOutputSpec;

typedef struct RxClusterRef RxClusterRef;

typedef struct RxIoSpec RxIoSpec;

typedef struct RxNodeMethods RxNodeMethods;

typedef struct RxNodeDefinition RxNodeDefinition;

typedef struct RxCluster RxCluster;

typedef struct RxPipelineCluster RxPipelineCluster;

typedef struct RxPacket RxPacket;

typedef struct RxPipelineNode RxPipelineNode;

typedef struct RxPipelineNodeTopSortData RxPipelineNodeTopSortData;

typedef struct RxPipelineNode RxPipelineNodeInstance;

typedef struct RxPipelineNodeParam RxPipelineNodeParam;

typedef struct RxExecutionContext RxExecutionContext;

typedef struct RxPipelineRequiresCluster RxPipelineRequiresCluster;

typedef struct RxPipeline RxPipeline;

struct RxClusterDefinition
{
    RwChar *name;
    RwUInt32 defaultStride;
    RwUInt32 defaultAttributes;
    const RwChar *attributeSet;
};

struct rxReq
{
    RwUInt32 numused;
    RwUInt32 numalloced;
    RwUInt32 unavailslots;
    RwReqEntry *reqentries;
    RxPipelineNode *node;
};

struct RwReqEntry
{
    RxClusterDefinition *clusterDef;
    RxClusterValidityReq required;
    RwUInt32 inputs;
    RwScopeTrace *st;
    RwReqEntry *next;
    rxReq *req;
    RwUInt32 outbf;
    RwUInt32 assignedslot;
    RxPipelineNode *originatingNode;
};

struct RwScopeTrace
{
    RwReqEntry *head;
    RwScopeTrace *continuation;
    RwScopeTrace *next;
    RwScopeTrace *parent;
};

struct RxOutputSpec
{
    RwChar *name;
    RxClusterValid *outputClusters;
    RxClusterValid allOtherClusters;
};

enum RxClusterForcePresent
{
    rxCLALLOWABSENT,
    rxCLFORCEPRESENT,
    rxCLUSTERFORCEPRESENTFORCEENUMSIZEINT = 2147483647,
};

typedef RxClusterForcePresent RxClusterForcePresent;

struct RxClusterRef
{
    RxClusterDefinition *clusterDef;
    RxClusterForcePresent forcePresent;
    RwUInt32 reserved;
};

struct RxIoSpec
{
    RwUInt32 numClustersOfInterest;
    RxClusterRef *clustersOfInterest;
    RxClusterValidityReq *inputRequirements;
    RwUInt32 numOutputs;
    RxOutputSpec *outputs;
};

typedef RwBool (*RxNodeBodyFn)(RxPipelineNode *, const RxPipelineNodeParam *);

typedef RwBool (*RxNodeInitFn)(RxNodeDefinition *);

typedef void (*RxNodeTermFn)(RxNodeDefinition *);

typedef RwBool (*RxPipelineNodeInitFn)(RxPipelineNode *);

typedef void (*RxPipelineNodeTermFn)(RxPipelineNode *);

typedef RwBool (*RxPipelineNodeConfigFn)(RxPipelineNode *, RxPipeline *);

typedef RwUInt32 (*RxConfigMsgHandlerFn)(RxPipelineNode *, RwUInt32, RwUInt32, void *);

struct RxNodeMethods
{
    RxNodeBodyFn nodeBody;
    RxNodeInitFn nodeInit;
    RxNodeTermFn nodeTerm;
    RxPipelineNodeInitFn pipelineNodeInit;
    RxPipelineNodeTermFn pipelineNodeTerm;
    RxPipelineNodeConfigFn pipelineNodeConfig;
    RxConfigMsgHandlerFn configMsgHandler;
};

enum RxNodeDefEditable
{
    rxNODEDEFCONST,
    rxNODEDEFEDITABLE,
    rxNODEDEFEDITABLEFORCEENUMSIZEINT = 2147483647,
};

typedef RxNodeDefEditable RxNodeDefEditable;

struct RxNodeDefinition
{
    RwChar *name;
    RxNodeMethods nodeMethods;
    RxIoSpec io;
    RwUInt32 pipelineNodePrivateDataSize;
    RxNodeDefEditable editable;
    RwInt32 InputPipesCnt;
};

struct RxPipelineCluster
{
    RxClusterDefinition *clusterRef;
    RwUInt32 creationAttributes;
};

struct RxCluster
{
    RwUInt16 flags;
    RwUInt16 stride;
    void *data;
    void *currentData;
    RwUInt32 numAlloced;
    RwUInt32 numUsed;
    RxPipelineCluster *clusterRef;
    RwUInt32 attributes;
};

// RenderWare's limits and cluster flags (macros, not in the DWARF)
#define RXNODEMAXOUTPUTS 32
#define rxCLFLAGS_NULL 0x00
#define rxCLFLAGS_CLUSTERVALID 0x01
#define rxCLFLAGS_EXTERNAL 0x02
#define rxCLFLAGS_EXTERNALMODIFIABLE (rxCLFLAGS_EXTERNAL | 0x04)
#define rxCLFLAGS_MODIFIED 0x08

struct RxPacket
{
    RwUInt16 flags;
    RwUInt16 numClusters;
    RxPipeline *pipeline;
    RwUInt32 *inputToClusterSlot;
    RwUInt32 *slotsContinue;
    RxPipelineCluster **slotClusterRefs;
    RxCluster clusters[1];
};

struct RxPipelineNode
{
    RxNodeDefinition *nodeDef;
    RwUInt32 numOutputs;
    RwUInt32 *outputs;
    RxPipelineCluster **slotClusterRefs;
    RwUInt32 *slotsContinue;
    void *privateData;
    RwUInt32 *inputToClusterSlot;
    RxPipelineNodeTopSortData *topSortData;
    void *initializationData;
    RwUInt32 initializationDataSize;
};

struct RxPipelineNodeTopSortData
{
    RwUInt32 numIns;
    RwUInt32 numInsVisited;
    rxReq *req;
};

struct RxPipelineNodeParam
{
    void *dataParam;
    RxHeap *heap;
};

// RenderWare's (macros, not in the DWARF)
#define RxPipelineNodeParamGetData(_param) ((_param)->dataParam)

enum rxEmbeddedPacketState
{
    rxPKST_PACKETLESS,
    rxPKST_UNUSED,
    rxPKST_INUSE,
    rxPKST_PENDING,
    rxEMBEDDEDPACKETSTATEFORCEENUMSIZEINT = 2147483647,
};

typedef rxEmbeddedPacketState rxEmbeddedPacketState;

struct RxExecutionContext
{
    RxPipeline *pipeline;
    RxPipelineNode *currentNode;
    RwInt32 exitCode;
    RwUInt32 pad;
    RxPipelineNodeParam params;
};

struct RxPipelineRequiresCluster
{
    RxClusterDefinition *clusterDef;
    RxClusterValidityReq rqdOrOpt;
    RwUInt32 slotIndex;
};

struct RxPipeline
{
    RwBool locked;
    RwUInt32 numNodes;
    RxPipelineNode *nodes;
    RwUInt32 packetNumClusterSlots;
    rxEmbeddedPacketState embeddedPacketState;
    RxPacket *embeddedPacket;
    RwUInt32 numInputRequirements;
    RxPipelineRequiresCluster *inputRequirements;
    void *superBlock;
    RwUInt32 superBlockSize;
    RwUInt32 entryPoint;
    RwUInt32 pluginId;
    RwUInt32 pluginData;
};

typedef RxPipelineNode *(*RxPipelineNodeOutputCallBack)(RxPipelineNode *, RxPipelineNode *, void *);

// functions (defined in p2core.cpp)
extern "C" RwInt32 _rxHeapInitialSize;

extern "C" RwInt32 _rxPipelineMaxNodes;

extern "C" RwBool RxPipelineInstanced;

extern "C" RxHeap *_rxHeapGlobal;

RwBool _rxPipelineClose();

// static RwInt32 _rxPipesFreeListBlockSize;

// static RwInt32 _rxPipesFreeListPreallocBlocks;

// static RwFreeList _rxPipesFreeList;

void RxPipelineSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);

RwBool _rxPipelineOpen();

RxPipelineNode *PipelineNodeDestroy(RxPipelineNode *node, RxPipeline *pipeline);

RxHeap *RxHeapGetGlobalHeap();

RxPacket *RxPacketCreate(RxPipelineNode *self);

RxCluster *RxClusterSetStride(RxCluster *cluster, RwInt32 stride);

RxCluster *RxClusterSetExternalData(RxCluster *cluster, void *data, RwInt32 stride, RwInt32 numElements);

RxCluster *RxClusterSetData(RxCluster *cluster, void *data, RwInt32 stride, RwInt32 numElements);

RxCluster *RxClusterInitializeData(RxCluster *cluster, RwUInt32 numElements, RwUInt16 stride);

RxCluster *RxClusterResizeData(RxCluster *cluster, RwUInt32 numElements);

RxCluster *RxClusterDestroyData(RxCluster *cluster);

RxCluster *RxClusterLockWrite(RxPacket *packet, RwUInt32 clusterIndex, RxPipelineNode *node);

void RxClusterUnlock(RxCluster *cluster);

RwUInt32 RxPipelineNodeSendConfigMsg(RxPipelineNode *dest, RwUInt32 msg, RwUInt32 intparam, void *ptrparam);

RxPipelineNode *RxPipelineNodeForAllConnectedOutputs(RxPipelineNode *node, RxPipeline *pipeline,
                                                     RxPipelineNodeOutputCallBack callbackfn, void *callbackdata);

void _rwPipelineCheckForTramplingOfNodePrivateSpace(RxPipeline *pipeline);

RxPipelineCluster *RxPipelineNodeGetPipelineCluster(RxPipelineNode *node, RwUInt32 clustersOfInterestIndex);

RwUInt32 RxPipelineClusterGetCreationAttributes(RxPipelineCluster *cluster);

RxPipelineCluster *RxPipelineClusterSetCreationAttributes(RxPipelineCluster *cluster, RwUInt32 creationAttributes);

RwUInt32 RxClusterGetAttributes(RxCluster *cluster);

RxCluster *RxClusterSetAttributes(RxCluster *cluster, RwUInt32 attributes);

RxPipeline *RxPipelineExecute(RxPipeline *pipeline, void *data, RwBool heapReset);

RxPipeline *RxPipelineCreate();

void _rxPipelineDestroy(RxPipeline *Pipeline);
#define RxPipelineDestroy(_pipeline) _rxPipelineDestroy(_pipeline)

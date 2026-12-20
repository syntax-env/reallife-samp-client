// Partial: declarations are added as decompiled units need them.
#pragma once

#include "p2core.h"

// functions (defined in p2altmdl.cpp)
extern "C" RxExecutionContext _rxExecCtxGlobal;
void _rxEmbeddedPacketBetweenPipelines(RxPipeline *fromPipeline, RxPipeline *toPipeline);
RxPipelineNode *_rxEmbeddedPacketBetweenNodes(RxPipeline *pipeline, RxPipelineNode *nodeFrom, RwUInt32 whichOutput);
void _rxPacketDestroy(RxPacket *packet);

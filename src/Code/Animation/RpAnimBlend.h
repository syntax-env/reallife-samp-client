// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../../RWMBR/SDK/world/baclump.h"
#include "../../RWMBR/SDK/include/mbr/rtquat.h"
#include "../../RWMBR/SDK/plugin/hanim/rphanim.h"

struct RpHAnimBlendInterpFrame
{
    RtQuat q;
    RwV3d t;
};

class CAnimBlendHierarchy;
class CAnimBlendAssociation;

// Defined in RpAnimBlendClump.cpp; which header declares it isn't in the DWARF (this one, unconfirmed)
CAnimBlendAssociation *RpAnimBlendClumpGetAssociation(RpClump *pClump, const char *pName);
CAnimBlendAssociation *RpAnimBlendClumpGetAssociation(RpClump *pClump, uint32 animId);
void RpAnimBlendClumpSetBlendDeltas(RpClump *pClump, uint32 flags, float fBlendDelta);
CAnimBlendAssociation *RpAnimBlendClumpGetAssociation(RpClump *pClump, bool bStopFunctionConfusion,
                                                      CAnimBlendHierarchy *pHierarchy);
void RpAnimBlendClumpInit(RpClump *pClump);
bool RpAnimBlendClumpIsInitialized(RpClump *pClump);
void RpAnimBlendClumpRemoveAllAssociations(RpClump *pClump);
void RpAnimBlendClumpRemoveAssociations(RpClump *pClump, uint32 flag);
void RpAnimBlendAllocateData(RpClump *pClump);
RpHAnimAnimation *RpAnimBlendCreateAnimationForHierarchy(RpHAnimHierarchy *pHierarchy);
struct AnimBlendFrameData *RpAnimBlendClumpFindBone(RpClump *pClump, uint32 boneTag);
struct AnimBlendFrameData *RpAnimBlendClumpFindFrameFromHashKey(RpClump *pClump, uint32 key);
void RpAnimBlendClumpFillFrameArray(RpClump *pClump, struct AnimBlendFrameData **ppFrameArray);
CAnimBlendAssociation *RpAnimBlendClumpExtractAssociations(RpClump *pClump);
void RpAnimBlendClumpGiveAssociations(RpClump *pClump, CAnimBlendAssociation *pAssociations);

// Defined in RpAnimBlend.cpp; that this header declares it is unconfirmed
extern RwInt32 ClumpOffset;

class CAnimBlendClumpData;
#define RPANIMBLENDCLUMPDATA(clump) (RWPLUGINOFFSET(CAnimBlendClumpData *, clump, ClumpOffset))
CAnimBlendAssociation *RpAnimBlendClumpGetFirstAssociation(RpClump *pClump, uint32 flag);
CAnimBlendAssociation *RpAnimBlendClumpGetFirstAssociation(RpClump *pClump);
// Defined in AnimBlendUpdate.cpp; that this header declares it is unconfirmed
void RpAnimBlendClumpUpdateAnimations(RpClump *pClump, float timeStep, bool bOnScreen);
CAnimBlendAssociation *RpAnimBlendGetNextAssociation(CAnimBlendAssociation *pAnimBlendAssoc);
CAnimBlendAssociation *RpAnimBlendGetNextAssociation(CAnimBlendAssociation *pAnimBlendAssoc, uint32 flag);

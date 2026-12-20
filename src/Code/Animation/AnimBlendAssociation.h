// Partial: declarations are added as decompiled units need them.
#pragma once

#include "List.h"
#include "AnimBlendHierarchy.h"
#include "../Core/dma.h"
#include "../../RWMBR/SDK/world/baclump.h"

class CAnimBlendAssociation;
class CAnimBlendHierarchy;
class CAnimBlendNode;
class CAnimBlendSequence;

enum AnimBlendCallbackType
{
    ABCB_NONE,
    ABCB_FINISH,
    ABCB_DELETE,
};

typedef void (*CAnimBlendAssocationCallback)(CAnimBlendAssociation *, void *);

// m_bitsFlag bits: names of our own from before the DWARF's ABA_FLAG_* enum (below) was found
#define ASSOC_RUNNING 0x1
#define ASSOC_REPEAT 0x2
#define ASSOC_DELETEFADEDOUT 0x4
#define ASSOC_FADEOUTWHENDONE 0x8
// a partial animation (RpAnimBlendClumpGetMainPartialAssociation picks among these); a partial one's blend amount
// isn't scaled by the caller's partial scale (CAnimBlendNode)
#define ASSOC_PARTIAL 0x10
#define ASSOC_MOVEMENT 0x20
// names ours, not the original's (unconfirmed), from the velocity extraction in AnimBlendUpdate.cpp: the animation's
// translation moves the clump (goes to the extracted velocity) instead of its root frame; the sideways (x) part too;
// a partial animation whose blend amount takes no weight from the others; translation ignored altogether
#define ASSOC_HAS_TRANSLATION 0x40
#define ASSOC_HAS_X_TRANSLATION 0x80
// a player idle animation (CTaskSimplePlayerOnFoot::PlayIdleAnimations); the name is ours
#define ASSOC_IDLE 0x200
#define ASSOC_PARTIAL_NO_BLEND_WEIGHT 0x400
#define ASSOC_IGNORE_TRANSLATION 0x2000
#define ASSOC_REFERENCED_ANIM_BLOCK 0x4000
#define ASSOC_FACIAL 0x8000

// the same bits as the DWARF names them: an anonymous enum (AnimBlendAssociation.h:49). The ASSOC_* macros above
// came first; no unit uses them any more (each unit that tests the bits has this enum in its compile unit)
enum
{
    ABA_FLAG_ISPLAYING = 0x1,
    ABA_FLAG_ISLOOPED = 0x2,
    ABA_FLAG_ISBLENDAUTOREMOVE = 0x4,
    ABA_FLAG_ISFINISHAUTOREMOVE = 0x8,
    ABA_FLAG_ISPARTIAL = 0x10,
    ABA_FLAG_ISSYNCRONISED = 0x20,
    ABA_FLAG_CANEXTRACTVELOCITY = 0x40,
    ABA_FLAG_CANEXTRACTXVELOCITY = 0x80,
    ABA_FLAG_USER1 = 0x100,
    ABA_FLAG_USER2 = 0x200,
    ABA_FLAG_USER3 = 0x400,
    ABA_FLAG_USER4 = 0x800,
    ABA_FLAG_USER5 = 0x1000,
    ABA_FLAG_IGNORE_ROOT_TRANSLATION = 0x2000,
    ABA_FLAG_REFERENCE_BLOCK = 0x4000,
    ABA_FLAG_FACIAL = 0x8000,
};

class CAnimBlendStaticAssociation
{
    friend class CAnimBlendAssociation;
    friend class CAnimBlendAssocGroup;

    int16 m_iNumAnimBlendNodes;
    int16 m_animId;
    int16 m_animGrp;
    uint16 m_bitsFlag;
    CAnimBlendSequence **m_pAnimBlendSequences;
    CAnimBlendHierarchy *m_pAnimBlendHierarchy;

public:
    CAnimBlendStaticAssociation();
    CAnimBlendStaticAssociation(RpClump *pClump, CAnimBlendHierarchy *pAnimBlendHierarchy);
    virtual ~CAnimBlendStaticAssociation();
    void Init(RpClump *pClump, CAnimBlendHierarchy *pAnimBlendHierarchy);
    void AllocateSequenceArray(int32 num);
    void FreeSequenceArray();
    CAnimBlendHierarchy *GetAnimHierarchy() { return m_pAnimBlendHierarchy; }
    uint32 GetAnimHashKey() { return m_pAnimBlendHierarchy->GetHashKey(); }
    int32 GetAnimId() { return m_animId; }
    int32 GetAnimGrp() { return m_animGrp; }
    bool IsValid() { return m_pAnimBlendSequences != NULL; }
    void SetFlag(uint32 flag) { m_bitsFlag |= flag; }
    bool IsFlagSet(uint32 flag) { return (m_bitsFlag & flag) != 0; }

private:
    void SetAnimId(int32 id) { m_animId = id; }
    void SetAnimGrp(int32 grp) { m_animGrp = grp; }
};

class CAnimBlendAssociation
{
    friend class CAnimBlendNode;

    ListLink m_list;
    int16 m_iNumAnimBlendNodes;
    int16 m_animGrp;
    CAnimBlendNode *m_pAnimBlendNodes;
    CAnimBlendHierarchy *m_pAnimBlendHierarchy;
    float m_fBlendAmount;
    float m_fBlendDelta;
    float m_fCurrentTime;
    float m_fSpeed;
    float m_fTimeStep;
    int16 m_animId;
    uint16 m_bitsFlag;
    AnimBlendCallbackType m_cbType;
    CAnimBlendAssocationCallback m_cb;
    void *m_pCBData;

public:
    CAnimBlendAssociation();
    CAnimBlendAssociation(RpClump *pClump, CAnimBlendHierarchy *pAnimBlendHierarchy);
    CAnimBlendAssociation(CAnimBlendAssociation &assoc);
    explicit CAnimBlendAssociation(CAnimBlendStaticAssociation &assoc);
    virtual ~CAnimBlendAssociation();
    void Init(RpClump *pClump, CAnimBlendHierarchy *pAnimBlendHierarchy);
    void Init(CAnimBlendAssociation &assoc);
    void Init(CAnimBlendStaticAssociation &assoc);
    void AllocateAnimBlendNodeArray(int32 num);
    void FreeAnimBlendNodeArray();
    void ReferenceAnimBlock();
    // defined in AnimBlendUpdate.cpp
    void UpdateTimeStep(float fTimeStep, float oneOverTotalTime);
    bool UpdateTime(float fTimeStep, float oneOverTotalTime);
    bool UpdateBlend(float fTimeStep);
    // The inline bodies aren't in the DWARF; from their uses (phones.cpp, this unit)
    ListLink *GetList() { return &m_list; }
    CAnimBlendHierarchy *GetAnimHierarchy() { return m_pAnimBlendHierarchy; }
    uint32 GetAnimHashKey() { return m_pAnimBlendHierarchy->GetHashKey(); }
    int32 GetAnimId() { return m_animId; }
    int32 GetAnimGrp() { return m_animGrp; }
    void SetFlags(uint32 flags) { m_bitsFlag = flags; }
    void SetFlag(uint32 flag) { m_bitsFlag |= flag; }
    void ClearFlag(uint32 flag) { m_bitsFlag &= ~flag; }
    bool IsFlagSet(uint32 flag) { return (m_bitsFlag & flag) != 0; }
    void SetBlendAmount(float fBlendAmount) { m_fBlendAmount = fBlendAmount; }
    float GetBlendAmount() const { return m_fBlendAmount; }
    float GetTimeStep() const { return m_fTimeStep; }
    void SetBlendDelta(float fBlendDelta) { m_fBlendDelta = fBlendDelta; }
    float GetBlendDelta() const { return m_fBlendDelta; }
    void SetSpeed(float fSpeed) { m_fSpeed = fSpeed; }
    float GetSpeed() const { return m_fSpeed; }
    void SetCurrentTime(float fCurrentTime);
    float GetCurrentTime() { return m_fCurrentTime; }
    float GetTotalTime() { return m_pAnimBlendHierarchy->GetTotalTime(); }
    void SyncAnimation(CAnimBlendAssociation *pAssociation);
    CAnimBlendNode *GetNode(int32 iNodeNum);
    void SetBlend(float fBlendAmount, float fBlendDelta);
    void SetBlendTo(float fBlendToAmount, float fBlendDelta);
    void Start(float fStartTime);
    void SetFinishCallback(CAnimBlendAssocationCallback cb, void *pData);
    // AnimBlendAssociation.h:266 and 271 in the original (CTaskSimpleRunNamedAnim's users)
    AnimBlendCallbackType GetCallbackType() { return m_cbType; }
    bool HasCallBackDataPtr() const { return m_pCBData != NULL; }
    void SetDeleteCallback(CAnimBlendAssocationCallback cb, void *pData);
};

// the association a list link belongs to (the link follows the vtable pointer); not in the DWARF (a macro: the
// subtraction is on its users' lines)
#define ANIMBLENDASSOC_FROM_LINK(pLink) ((CAnimBlendAssociation *)((uint8 *)(pLink) - sizeof(void *)))

// Partial: declarations are added as decompiled units need them.
#pragma once

#include "List.h"
#include "../Core/dma.h"
#include "../../RWMBR/SDK/src/baframe.h"
#include "../../RWMBR/SDK/src/plcore/batypes.h"

struct RpHAnimBlendInterpFrame;
struct RpClump;
class CAnimBlendAssociation;
class CAnimBlendHierarchy;
struct AnimBlendFrameData;

typedef void (*AnimBlendFrameCallback)(AnimBlendFrameData *, void *);

// AnimBlendFrameData::Flags bits: not in the DWARF (macros?); names ours, not the original's (unconfirmed), from their
// uses. The updates leave a frame's rotation or translation alone; the root (frame 0) gets the clump's translation as
// its extracted velocity (2D, or 3D: SetExtract3dVelocity). On frame 0 only: the last update was off screen (only
// the velocity was extracted, so the keyframes are found again on screen), the clump's animations run compressed (a
// cutscene's), and it has been updated at least once
#define ANIMFRAME_IGNORE_ROTATION 0x2
#define ANIMFRAME_IGNORE_TRANSLATION 0x4
#define ANIMFRAME_VELOCITY_EXTRACTION 0x8
#define ANIMFRAME_VELOCITY_EXTRACTION_3D 0x10
#define ANIMFRAME_UPDATED_OFFSCREEN 0x20
#define ANIMFRAME_COMPRESSED 0x40
#define ANIMFRAME_UPDATED 0x80

struct AnimBlendFrameData
{
    RwInt8 Flags;
    union
    {
        RwV3d posn;
        RwV3d bonePosition;
    };
    union
    {
        RwFrame *pFrame;
        RpHAnimBlendInterpFrame *pStdKeyFrame;
    };
    int32 boneTag;
};

class CAnimBlendClumpData
{
    // not in the DWARF (friends never are): RpAnimBlendClump.cpp walks the association list
    friend CAnimBlendAssociation *RpAnimBlendClumpAddAssociation(RpClump *pClump, CAnimBlendAssociation *pAssociation,
                                                                 uint32 PlayFlags, float fStartTime,
                                                                 float fBlendAmount);
    friend void RpAnimBlendClumpSetBlendDeltas(RpClump *pClump, uint32 flag, float delta);
    friend void RpAnimBlendClumpRemoveAssociations(RpClump *pClump, uint32 flag);
    friend CAnimBlendAssociation *RpAnimBlendClumpGetAssociation(RpClump *pClump, const char *pName);
    friend CAnimBlendAssociation *RpAnimBlendClumpGetAssociation(RpClump *pClump, uint32 id);
    friend CAnimBlendAssociation *RpAnimBlendClumpGetAssociation(RpClump *pClump, bool bStopFunctionConfusion,
                                                                 CAnimBlendHierarchy *pHierarchy);
    friend CAnimBlendAssociation *RpAnimBlendClumpGetMainAssociation(RpClump *pClump, CAnimBlendAssociation **pp2ndAnim,
                                                                     float *pBlendVal2nd);
    friend CAnimBlendAssociation *RpAnimBlendClumpGetMainPartialAssociation(RpClump *pClump);
    friend CAnimBlendAssociation *RpAnimBlendClumpGetMainAssociation_N(RpClump *pClump, Int32 N);
    friend CAnimBlendAssociation *RpAnimBlendClumpGetMainPartialAssociation_N(RpClump *pClump, Int32 N);
    friend CAnimBlendAssociation *RpAnimBlendClumpGetFirstAssociation(RpClump *pClump, uint32 flag);
    friend CAnimBlendAssociation *RpAnimBlendClumpGetFirstAssociation(RpClump *pClump);
    friend void RpAnimBlendClumpUpdateAnimations(RpClump *pClump, float fTimeStep, bool bOnScreen);
    friend void RpAnimBlendClumpPauseAllAnimations(RpClump *pClump);
    friend void RpAnimBlendClumpUnPauseAllAnimations(RpClump *pClump);
    friend int32 RpAnimBlendClumpGetNumAssociations(RpClump *pClump);
    friend int32 RpAnimBlendClumpGetNumPartialAssociations(RpClump *pClump);
    friend int32 RpAnimBlendClumpGetNumNonPartialAssociations(RpClump *pClump);
    friend CAnimBlendAssociation *RpAnimBlendClumpExtractAssociations(RpClump *pClump);
    friend void RpAnimBlendClumpGiveAssociations(RpClump *pClump, CAnimBlendAssociation *pAssociations);

    ListLink m_list;
    union
    {
        int32 m_numFrames;
        int32 m_numBones;
    };
    float *m_pExtractedVelocity;
    AnimBlendFrameData *m_pFrameDataArray;
public:
    CAnimBlendClumpData();
    ~CAnimBlendClumpData();
    void SetNumberOfBones(int32 num);
    int32 GetNumberOfBones() { return m_numBones; }
    // inline (AnimBlendClumpData.h:93): RpAnimBlendClumpInit's copy calls SetNumberOfBones
    void SetNumberOfFrames(int32 num) { SetNumberOfBones(num); }
    int32 GetNumberOfFrames() { return m_numFrames; }
    // The inline body isn't in the DWARF; from its users (IKChain_c::Init)
    AnimBlendFrameData *GetFrameDataArray() { return m_pFrameDataArray; }
    void ForAllFrames(AnimBlendFrameCallback cb, void *pData);
    void SetVelocityPtr(float *pVelocity) { m_pExtractedVelocity = pVelocity; }
    float *GetVelocityPtr() { return m_pExtractedVelocity; }
    // inline (AnimBlendClumpData.h line 104 in the DWARF): its one user (CCutsceneObject::SetModelIndex) sets the
    // first frame's 0x10 flag; the clearing branch is unconfirmed
    void SetExtract3dVelocity(bool extract)
    {
        if (extract)
            m_pFrameDataArray[0].Flags |= ANIMFRAME_VELOCITY_EXTRACTION_3D;
        else
            m_pFrameDataArray[0].Flags &= ~ANIMFRAME_VELOCITY_EXTRACTION_3D;
    }
    ListLink *GetList() { return &m_list; }
    void LoadFramesIntoSPR();
    void ForAllFramesInSPR(AnimBlendFrameCallback cb, void *pData, uint32 addr);
};

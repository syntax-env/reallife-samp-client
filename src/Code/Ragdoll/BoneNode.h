#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "../Effects/fxList.h"
#include "../../RWMBR/SDK/include/mbr/rtquat.h"
#include "../../RWMBR/SDK/src/plcore/bamatrix.h"
#include "../../RWMBR/SDK/src/plcore/batypes.h"

// names ours, not the original's (unconfirmed)
#define MAX_BONE_NODES 128  // BoneNodeManager_c's pool
#define NUM_BONE_INFOS 32  // the bones ms_boneInfos describes

class BoneNode_c;
struct RpHAnimBlendInterpFrame;

typedef struct
{
    int16 boneTag;
    int16 parentBoneTag;
    float poseRots[3];
    float xLimits[2];
    float yLimits[2];
    float zLimits[2];
} BoneInfo_t;

class BoneNode_c : public ListItem_c
{
    int32 m_boneTag;
    RpHAnimBlendInterpFrame *m_pAnimKeyFrame;
    RtQuat m_keyFrameQuat;
    RwV3d m_keyFrameTrans;
    BoneNode_c *m_parent;
    List_c m_childList;
    RwMatrix m_wldMat;
    RwV3d m_minLimit;
    RwV3d m_maxLimit;
    float m_speed;
public:
    BoneNode_c();
    ~BoneNode_c();
    bool8 Init(int32 boneTag, RpHAnimBlendInterpFrame *pAnimKeyFrame);
    void AddChild(BoneNode_c *pChildBoneNode);
    void InitLimits();
    void ClampLimitsCurrent(bool8 xAxis, bool8 yAxis, bool8 zAxis);
    void ClampLimitsDefault(bool8 xAxis, bool8 yAxis, bool8 zAxis);
    void GetLimits(int32 axis, float *min, float *max);
    void SetLimits(int32 axis, float min, float max);
    void Limit(float blend);
    float GetSpeed();
    void SetSpeed(float speed);
    void CalcWldMat(RwMatrix *pParentMat);
    void BlendKeyframe(float blend);
private:
    static void QuatToEuler(RtQuat *quat, RwV3d *euler);
    static void EulerToQuat(RwV3d *euler, RtQuat *quat);
    static int32 GetIdFromBoneTag(int32 boneTag);

    // IKChain_c reads the nodes' members and GetIdFromBoneTag (not in the DWARF)
    friend class IKChain_c;
};

class BoneNodeManager_c
{
    BoneNode_c m_boneNodes[MAX_BONE_NODES];
    List_c m_boneNodePool;
    static BoneInfo_t ms_boneInfos[NUM_BONE_INFOS];
public:
    BoneNodeManager_c();
    ~BoneNodeManager_c();
    bool8 Init();
    void Exit();
    void Reset();
    BoneNode_c *GetBoneNode();
    void ReturnBoneNode(BoneNode_c *pBoneNode);
    int32 GetNumBoneNodesLeft();

    // BoneNode_c and IKChain_c read ms_boneInfos (not in the DWARF)
    friend class BoneNode_c;
    friend class IKChain_c;
};

// Defined in BoneNode.cpp
extern BoneNodeManager_c g_boneNodeMan;
